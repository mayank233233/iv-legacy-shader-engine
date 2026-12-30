#!/usr/bin/env python3
"""Summarize VoxelCraft renderer_benchmark.csv captures without third-party packages.

Reports per-path frame/render median and nearest-rank P99. Rows with pending mesh
work are excluded; the most common fixed-scene signature is retained.
"""
from __future__ import annotations

import argparse
import csv
import math
import statistics
import sys
from collections import Counter
from pathlib import Path

REQUIRED = {
    "frame", "frame_ms", "render_ms", "mesh_queue", "resident_chunks",
    "visible_chunks", "culled_chunks", "draw_calls", "vertices",
    "width", "height", "player_x", "player_y", "player_z", "yaw",
    "pitch", "render_distance", "renderer_path",
}
SCENE_FIELDS = (
    "width", "height", "player_x", "player_y", "player_z", "yaw",
    "pitch", "render_distance", "resident_chunks", "visible_chunks",
    "culled_chunks",
)


def number(row: dict[str, str], key: str) -> float:
    value = float(row[key])
    if not math.isfinite(value):
        raise ValueError(f"{key} is not finite")
    return value


def nearest_rank(values: list[float], percentile: float) -> float:
    ordered = sorted(values)
    index = max(0, math.ceil(percentile * len(ordered)) - 1)
    return ordered[index]


def warn_on_scene_mismatch(
    results: list[dict[str, object]],
    reference_signatures: dict[str, dict[str, str]],
) -> list[str]:
    warnings = []
    for item in results:
        path = str(item["path"])
        signature = item["scene_signature"]
        if not isinstance(signature, dict):
            raise ValueError("internal error: scene signature is not a mapping")
        reference = reference_signatures.get(path)
        if reference is None:
            reference_signatures[path] = signature
        elif signature != reference:
            warnings.append(
                f"{path}: fixed-scene signature differs from its previous capture; "
                "this is not a controlled A/B comparison."
            )
    return warnings


def analyze_rows(rows: list[dict[str, str]], warmup_frames: int = 120) -> list[dict[str, object]]:
    if not rows:
        raise ValueError("CSV contains no data rows")
    missing = REQUIRED.difference(rows[0])
    if missing:
        raise ValueError("missing required columns: " + ", ".join(sorted(missing)))

    eligible = []
    for row in rows:
        if int(row["frame"]) < warmup_frames or int(row["mesh_queue"]) != 0:
            continue
        if row["renderer_path"] not in {
            "per_chunk_client", "per_chunk_vbo", "per_chunk_mixed",
            "combined_multidraw_client", "combined_multidraw_vbo"
        }:
            continue
        eligible.append(row)

    results = []
    for path in sorted({r["renderer_path"] for r in eligible}):
        path_rows = [r for r in eligible if r["renderer_path"] == path]
        signatures = [tuple(r[k] for k in SCENE_FIELDS) for r in path_rows]
        signature, _ = Counter(signatures).most_common(1)[0]
        stable = [r for r, sig in zip(path_rows, signatures) if sig == signature]
        if not stable:
            continue
        frame = [number(r, "frame_ms") for r in stable]
        render = [number(r, "render_ms") for r in stable]
        duration = sum(frame) / 1000.0
        results.append({
            "path": path,
            "frames": len(stable),
            "duration_seconds": duration,
            "median_frame_ms": statistics.median(frame),
            "p99_frame_ms": nearest_rank(frame, 0.99),
            "median_render_ms": statistics.median(render),
            "p99_render_ms": nearest_rank(render, 0.99),
            "median_fps_from_frame_time": 1000.0 / statistics.median(frame),
            "median_draw_calls": statistics.median([number(r, "draw_calls") for r in stable]),
            "median_vertices": statistics.median([number(r, "vertices") for r in stable]),
            "excluded_unstable_scene_rows": len(path_rows) - len(stable),
            "scene_signature": dict(zip(SCENE_FIELDS, signature)),
        })
    return results


def self_test() -> None:
    rows = []
    for i in range(400):
        rows.append({
            "frame": str(i), "frame_ms": "10" if i % 20 else "20",
            "render_ms": "4", "mesh_queue": "0", "resident_chunks": "25",
            "visible_chunks": "12", "culled_chunks": "13", "draw_calls": "12",
            "vertices": "6000", "width": "960", "height": "540",
            "player_x": "8.5", "player_y": "70", "player_z": "8.5",
            "yaw": "0", "pitch": "0", "render_distance": "2",
            "renderer_path": "per_chunk_client",
        })
    rows[150]["mesh_queue"] = "1"
    rows[200]["yaw"] = "90"
    result = analyze_rows(rows, warmup_frames=0)
    assert len(result) == 1 and result[0]["path"] == "per_chunk_client"
    assert result[0]["frames"] == 398
    assert result[0]["excluded_unstable_scene_rows"] == 1
    assert result[0]["p99_frame_ms"] == 20.0

    # Client-array, VBO, and mixed per-chunk draws are distinct benchmark modes.
    vbo_rows = [dict(row, renderer_path="per_chunk_vbo") for row in rows]
    mixed_rows = [dict(row, renderer_path="per_chunk_mixed") for row in rows]
    mode_results = analyze_rows(rows + vbo_rows + mixed_rows, warmup_frames=0)
    assert {item["path"] for item in mode_results} == {
        "per_chunk_client", "per_chunk_vbo", "per_chunk_mixed"
    }

    # Multiple renderer paths in one file must not be compared against each
    # other as though they were separate captures of the same path.
    combined_rows = [dict(row, renderer_path="combined_multidraw_client") for row in rows]
    combined = analyze_rows(combined_rows, warmup_frames=0)
    references = {}
    assert warn_on_scene_mismatch(result, references) == []
    assert warn_on_scene_mismatch(combined, references) == []
    changed = [dict(row) for row in combined_rows]
    for row in changed:
        row["width"] = "1280"
    changed_result = analyze_rows(changed, warmup_frames=0)
    warnings = warn_on_scene_mismatch(changed_result, references)
    assert len(warnings) == 1 and "combined_multidraw_client" in warnings[0]
    print("renderer benchmark analyzer self-test: PASS")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv_files", nargs="*", type=Path)
    parser.add_argument("--warmup-frames", type=int, default=120)
    parser.add_argument("--min-seconds", type=float, default=30.0)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return 0
    if not args.csv_files:
        parser.error("provide one or more renderer_benchmark.csv files")
    if args.warmup_frames < 0 or args.min_seconds < 0:
        parser.error("warmup and minimum duration must be non-negative")

    failed = False
    reference_signatures: dict[str, dict[str, str]] = {}
    for path in args.csv_files:
        try:
            with path.open(newline="", encoding="utf-8-sig") as handle:
                results = analyze_rows(list(csv.DictReader(handle)), args.warmup_frames)
            if not results:
                raise ValueError("no stable, supported renderer-path rows remain")
            print(f"\n{path}:")
            for warning in warn_on_scene_mismatch(results, reference_signatures):
                print(f"  WARNING: {warning}")
            for item in results:
                print(
                    f"  {item['path']}: n={item['frames']} "
                    f"duration={item['duration_seconds']:.2f}s "
                    f"frame median/P99={item['median_frame_ms']:.3f}/"
                    f"{item['p99_frame_ms']:.3f} ms "
                    f"render median/P99={item['median_render_ms']:.3f}/"
                    f"{item['p99_render_ms']:.3f} ms "
                    f"median-FPS={item['median_fps_from_frame_time']:.1f} "
                    f"draws={item['median_draw_calls']} "
                    f"vertices={item['median_vertices']} "
                    f"unstable-excluded={item['excluded_unstable_scene_rows']}"
                )
                if item["duration_seconds"] < args.min_seconds:
                    print(
                        f"  WARNING: capture is shorter than the requested "
                        f"{args.min_seconds:.1f}s; do not use it as a final A/B result."
                    )
        except (OSError, ValueError, KeyError, csv.Error) as exc:
            failed = True
            print(f"{path}: ERROR: {exc}", file=sys.stderr)
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
