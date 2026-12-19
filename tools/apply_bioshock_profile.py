#!/usr/bin/env python3
"""Apply/restore a conservative, reversible BioShock (2007) low-spec INI profile.

Only edits settings documented for the original DX9 renderer. It does not
translate shaders, replace the renderer, spoof GPU capabilities, or guarantee
that an unsupported GPU can start the game.
"""
from __future__ import annotations
import argparse
import datetime as dt
import os
from pathlib import Path
import shutil
import sys

PROFILES = {
    "low": {
        "D3DDrv.D3DRenderDevice": {
            "HighDetailActors": "False",
            "SuperHighDetailActors": "False",
            "UsePrecaching": "True",
            "UseTrilinear": "False",
            "ReduceMouseLag": "False",
            "DoubleBufferMouseLag": "False",
            "LevelOfAnisotropy": "1",
            "Use8bitBackBuffer": "False",
        },
    },
    "extreme": {
        "D3DDrv.D3DRenderDevice": {
            "HighDetailActors": "False",
            "SuperHighDetailActors": "False",
            "UsePrecaching": "True",
            "UseTrilinear": "False",
            "ReduceMouseLag": "False",
            "DoubleBufferMouseLag": "False",
            "LevelOfAnisotropy": "1",
            "Use8bitBackBuffer": "True",
        },
    },
}

def decode_ini(raw: bytes) -> tuple[str, str, bool]:
    bom = raw.startswith(b"\xef\xbb\xbf")
    payload = raw[3:] if bom else raw
    try:
        text = payload.decode("utf-8")
        encoding = "utf-8"
    except UnicodeDecodeError:
        text = payload.decode("cp1252")
        encoding = "cp1252"
    newline = "\r\n" if "\r\n" in text else "\n"
    return text, encoding, bom

def encode_ini(text: str, encoding: str, bom: bool) -> bytes:
    data = text.encode(encoding)
    return (b"\xef\xbb\xbf" + data) if bom else data

def patch_ini(text: str, updates: dict[str, dict[str, str]], newline: str) -> tuple[str, list[str]]:
    lines = text.splitlines()
    changed = []
    for section, values in updates.items():
        header = "[" + section + "]"
        start = next((i for i, line in enumerate(lines)
                      if line.strip().lower() == header.lower()), None)
        if start is None:
            if lines and lines[-1].strip():
                lines.append("")
            lines.append(header)
            start = len(lines) - 1
            end = len(lines)
        else:
            end = next((i for i in range(start + 1, len(lines))
                        if lines[i].strip().startswith("[") and lines[i].strip().endswith("]")),
                       len(lines))

        for key, value in values.items():
            matches = [i for i in range(start + 1, end)
                       if "=" in lines[i]
                       and lines[i].split("=", 1)[0].strip().lower() == key.lower()
                       and not lines[i].lstrip().startswith((";", "#"))]
            replacement = key + "=" + value
            if matches:
                for index in matches:
                    if lines[index].strip() != replacement:
                        lines[index] = replacement
                        changed.append(section + "." + key)
            else:
                lines.insert(end, replacement)
                end += 1
                changed.append(section + "." + key)

    return newline.join(lines) + (newline if text.endswith(("\n", "\r")) else ""), changed

def unique_backup(path: Path) -> Path:
    stamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
    candidate = path.with_name(path.name + ".gma3100-backup-" + stamp)
    suffix = 1
    while candidate.exists():
        candidate = path.with_name(path.name + ".gma3100-backup-" + stamp + "-" + str(suffix))
        suffix += 1
    return candidate

def apply_profile(ini_path: Path, profile: str, resolution: str) -> Path:
    if not ini_path.is_file():
        raise FileNotFoundError("BioShock.ini not found: " + str(ini_path))
    raw = ini_path.read_bytes()
    text, encoding, bom = decode_ini(raw)
    newline = "\r\n" if "\r\n" in text else "\n"
    updates = {section: dict(values) for section, values in PROFILES[profile].items()}
    width, height = (int(part) for part in resolution.lower().split("x", 1))
    if width < 320 or height < 200 or width > 7680 or height > 4320:
        raise ValueError("Resolution outside safety bounds (320x200 to 7680x4320).")
    updates["WinDrv.WindowsClient"] = {
        "FullscreenViewportX": str(width),
        "FullscreenViewportY": str(height),
    }
    patched, changed = patch_ini(text, updates, newline)
    if not changed:
        raise RuntimeError("No settings changed; refusing to create a redundant backup.")
    backup = unique_backup(ini_path)
    shutil.copy2(ini_path, backup)
    try:
        ini_path.write_bytes(encode_ini(patched, encoding, bom))
    except Exception:
        shutil.copy2(backup, ini_path)
        raise
    print("Applied profile: " + profile)
    print("Resolution: " + resolution)
    print("Backup: " + str(backup))
    print("Changed/added settings: " + str(len(changed)))
    for item in changed:
        print("  " + item)
    if profile == "extreme":
        print("WARNING: 8-bit backbuffer may cause severe colour banding/tints and lost effects.")
    print("This profile does not solve the missing Shader Model 3.0 hardware path.")
    return backup

def restore_backup(ini_path: Path, backup_path: Path) -> None:
    if not ini_path.is_file():
        raise FileNotFoundError("Target BioShock.ini not found: " + str(ini_path))
    if not backup_path.is_file():
        raise FileNotFoundError("Backup not found: " + str(backup_path))
    shutil.copy2(backup_path, ini_path)
    print("Restored " + str(ini_path) + " from " + str(backup_path))

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    apply_parser = sub.add_parser("apply", help="Back up and apply a low-spec profile")
    apply_parser.add_argument("--ini", required=True, type=Path)
    apply_parser.add_argument("--profile", choices=sorted(PROFILES), default="extreme")
    apply_parser.add_argument("--resolution", default="640x480")
    restore_parser = sub.add_parser("restore", help="Restore a previously created backup")
    restore_parser.add_argument("--ini", required=True, type=Path)
    restore_parser.add_argument("--backup", required=True, type=Path)
    args = parser.parse_args()
    try:
        if args.command == "apply":
            apply_profile(args.ini, args.profile, args.resolution)
        else:
            restore_backup(args.ini, args.backup)
        return 0
    except (OSError, ValueError, RuntimeError) as exc:
        print("ERROR: " + str(exc), file=sys.stderr)
        return 2

if __name__ == "__main__":
    raise SystemExit(main())
