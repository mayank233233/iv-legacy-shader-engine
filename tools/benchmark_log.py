#!/usr/bin/env python
"""Append manually observed BioShock test results to CSV. Python 2.7+ / 3."""
from __future__ import print_function
import csv
import os
import sys
import time

FIELDS = ["timestamp", "run_id", "game_build", "resolution", "compatibility_path",
          "scene", "average_fps", "minimum_fps", "notes"]

def ask(label):
    try:
        return input(label).strip()
    except EOFError:
        return ""

def main():
    output = sys.argv[1] if len(sys.argv) > 1 else "bioshock_benchmarks.csv"
    exists = os.path.exists(output)
    values = {
        "timestamp": time.strftime("%Y-%m-%d %H:%M:%S"),
        "run_id": ask("Run ID (e.g. B0): "),
        "game_build": ask("Game edition/build: "),
        "resolution": ask("Resolution: "),
        "compatibility_path": ask("Compatibility path (retail/patch): "),
        "scene": ask("Repeatable scene/location: "),
        "average_fps": ask("Average FPS (blank if unavailable): "),
        "minimum_fps": ask("Minimum FPS (blank if unavailable): "),
        "notes": ask("Launch result, artifacts, stability, measurement method: ")
    }
    with open(output, "a", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=FIELDS)
        if not exists:
            writer.writeheader()
        writer.writerow(values)
    print("Appended one record to " + os.path.abspath(output))
    print("Manual observations only; do not enter estimated FPS as measured data.")
    return 0

if __name__ == "__main__":
    sys.exit(main())
