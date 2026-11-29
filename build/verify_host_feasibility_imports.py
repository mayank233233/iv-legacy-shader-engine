#!/usr/bin/env python3
"""Check the harness PE32 import surface against the reviewed Win8.1 manifest."""
import json
import struct
import sys
from pathlib import Path

MANIFEST = Path(__file__).with_name("host_feasibility_win81_imports.json")


def parse_imports(path):
    data = Path(path).read_bytes()

    def u16(offset):
        if offset < 0 or offset + 2 > len(data):
            raise ValueError("truncated PE field")
        return struct.unpack_from("<H", data, offset)[0]

    def u32(offset):
        if offset < 0 or offset + 4 > len(data):
            raise ValueError("truncated PE field")
        return struct.unpack_from("<I", data, offset)[0]

    if len(data) < 64 or data[:2] != b"MZ":
        raise ValueError("missing DOS header")
    pe = u32(0x3C)
    if pe < 0x40 or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("invalid PE header")
    coff = pe + 4
    if u16(coff) != 0x14C:
        raise ValueError("image is not I386")
    section_count, optional_size = u16(coff + 2), u16(coff + 16)
    optional = coff + 20
    if u16(optional) != 0x10B or optional + optional_size > len(data):
        raise ValueError("image is not a complete PE32 image")
    if u32(optional + 92) < 2 or optional_size < 112:
        raise ValueError("PE32 import directory is missing")
    import_rva, import_size = u32(optional + 104), u32(optional + 108)
    if not import_rva or import_size < 20:
        raise ValueError("empty import directory")

    table = optional + optional_size
    if table + section_count * 40 > len(data):
        raise ValueError("truncated section table")
    sections = []
    for i in range(section_count):
        s = table + i * 40
        va, extent = u32(s + 12), max(u32(s + 8), u32(s + 16))
        raw_size, raw_ptr = u32(s + 16), u32(s + 20)
        sections.append((va, extent, raw_size, raw_ptr))

    def file_offset(rva, size=1):
        for va, extent, raw_size, raw_ptr in sections:
            if va <= rva and rva + size <= va + extent:
                delta = rva - va
                if delta + size > raw_size or raw_ptr + delta + size > len(data):
                    break
                return raw_ptr + delta
        raise ValueError("RVA outside file-backed section: 0x%X" % rva)

    def cstring(rva):
        result = bytearray()
        for i in range(4096):
            value = data[file_offset(rva + i)]
            if value == 0:
                return result.decode("ascii")
            result.append(value)
        raise ValueError("unterminated import string")

    result = {}
    for index in range(min(import_size // 20, 4096)):
        # Resolve every descriptor independently so a malicious or corrupt
        # directory size cannot make the parser read past the mapped section.
        descriptor_rva = import_rva + index * 20
        d = file_offset(descriptor_rva, 20)
        original, stamp, forward, name_rva, first_thunk = struct.unpack_from("<IIIII", data, d)
        if not any((original, stamp, forward, name_rva, first_thunk)):
            break
        if not name_rva or not (original or first_thunk):
            raise ValueError("malformed import descriptor")
        module = cstring(name_rva).upper()
        thunk_rva = original or first_thunk
        names = []
        for item in range(16384):
            thunk = u32(file_offset(thunk_rva + item * 4, 4))
            if thunk == 0:
                break
            if thunk & 0x80000000:
                raise ValueError("ordinal import is not in the reviewed manifest")
            file_offset(thunk, 3)  # Validate hint plus first name byte.
            names.append(cstring(thunk + 2))
        else:
            raise ValueError("unterminated thunk table")
        if module in result or len(names) != len(set(names)):
            raise ValueError("duplicate DLL descriptor or imported symbol")
        result[module] = sorted(names)
    else:
        raise ValueError("import descriptor table has no null terminator")
    return result


def main():
    if len(sys.argv) != 2:
        print("usage: verify_host_feasibility_imports.py <HostFeasibility.exe>", file=sys.stderr)
        return 2
    try:
        raw_expected = json.loads(MANIFEST.read_text(encoding="utf-8"))["modules"]
        expected = {}
        for name, names in raw_expected.items():
            key = name.upper()
            if key in expected or len(names) != len(set(names)):
                raise ValueError("manifest contains duplicate DLLs or symbols")
            expected[key] = sorted(names)
        actual = parse_imports(sys.argv[1])
    except (OSError, ValueError, KeyError, TypeError, struct.error, json.JSONDecodeError) as error:
        print("ERROR: import audit failed: %s" % error, file=sys.stderr)
        return 1

    problems = []
    for module in sorted(set(actual) | set(expected)):
        got, want = set(actual.get(module, [])), set(expected.get(module, []))
        if module not in expected:
            problems.append("unexpected DLL: " + module)
        elif module not in actual:
            problems.append("missing DLL: " + module)
        if got - want:
            problems.append("unreviewed %s imports: %s" % (module, ", ".join(sorted(got - want))))
        if want - got:
            problems.append("missing %s imports: %s" % (module, ", ".join(sorted(want - got))))
    if problems:
        print("ERROR: binary import surface differs from the reviewed Windows 8.1 manifest")
        for problem in problems:
            print(" - " + problem)
        return 1

    print("PASS: PE32/I386 imports match the Windows 8.1 review manifest (%d named imports)." %
          sum(len(names) for names in actual.values()))
    print("Modules: " + ", ".join(sorted(actual)))
    print("No unreviewed DLL/API additions or ordinal imports were found.")
    print("Static imports only; dynamically resolved APIs and target-host execution remain separate gates.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
