#!/usr/bin/env python
"""Read-only inventory of BioShock INI sections and keys. Python 2.7+ / 3."""
from __future__ import print_function
import io
import os
import sys
import hashlib

def main():
    if len(sys.argv) != 2:
        print("Usage: python inspect_bioshock_ini.py <BioShock.ini>")
        return 2
    path = os.path.abspath(sys.argv[1])
    if not os.path.isfile(path):
        print("ERROR: file not found: " + path)
        return 2
    with io.open(path, "rb") as handle:
        raw = handle.read()
    print("File: " + path)
    print("Bytes: " + str(len(raw)))
    print("SHA-256: " + hashlib.sha256(raw).hexdigest())
    try:
        content = raw.decode("utf-8-sig")
    except Exception:
        content = raw.decode("cp1252", "replace")
    section = ""
    count = 0
    for number, line in enumerate(content.splitlines(), 1):
        value = line.strip()
        if not value or value.startswith(";") or value.startswith("#"):
            continue
        if value.startswith("[") and value.endswith("]"):
            section = value[1:-1].strip()
            print("\n[" + section + "]")
        elif "=" in value:
            key = value.split("=", 1)[0].strip()
            print("  " + key + "  (line " + str(number) + ")")
            count += 1
    print("\nTotal keys: " + str(count))
    print("READ-ONLY: no settings were changed.")
    return 0

if __name__ == "__main__":
    sys.exit(main())
