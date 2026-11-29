#!/usr/bin/env python3
"""Check the harness PE32 import surface against the reviewed Win8.1 manifest."""
import json
import struct
import sys
from pathlib import Path

MANIFEST = Path(__file__).with_name("host_feasibility_win81_imports.json")
U32_MAX = 0xFFFFFFFF


def parse_imports_data(data):
    """Parse normal PE32 imports with file-backed RVA and bounds validation."""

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
    if pe < 0x40 or pe > len(data) - 24 or data[pe:pe + 4] != b"PE\0\0":
        raise ValueError("invalid or truncated PE header")

    coff = pe + 4
    if u16(coff) != 0x14C:
        raise ValueError("image is not I386")
    section_count, optional_size = u16(coff + 2), u16(coff + 16)
    optional = coff + 20
    if optional_size < 96 or optional + optional_size > len(data):
        raise ValueError("truncated PE32 optional header")
    if u16(optional) != 0x10B:
        raise ValueError("image is not PE32")
    if optional_size < 112:
        raise ValueError("PE32 optional header is too short for the import directory")
    directory_count = u32(optional + 92)
    available_directory_count = (optional_size - 96) // 8
    if directory_count < 2:
        raise ValueError("PE32 import directory is missing")
    if directory_count > available_directory_count:
        raise ValueError("data-directory count exceeds the optional-header bounds")

    import_rva, import_size = u32(optional + 104), u32(optional + 108)
    if not import_rva or import_size < 20:
        raise ValueError("empty import directory")
    if import_rva > U32_MAX - import_size:
        raise ValueError("import directory RVA overflows")

    # This manifest audits normal imports only. Reject delay-load imports rather
    # than silently allowing a second static dependency surface outside it.
    if directory_count > 13:
        if optional_size < 96 + 14 * 8:
            raise ValueError("delay-import directory entry exceeds optional-header bounds")
        delay_rva = u32(optional + 96 + 13 * 8)
        delay_size = u32(optional + 96 + 13 * 8 + 4)
        if delay_rva != 0 or delay_size != 0:
            raise ValueError("delay-load import directory is not in the reviewed manifest")

    table = optional + optional_size
    if section_count == 0 or table + section_count * 40 > len(data):
        raise ValueError("missing or truncated section table")
    sections = []
    for i in range(section_count):
        s = table + i * 40
        va, virtual_size = u32(s + 12), u32(s + 8)
        raw_size, raw_ptr = u32(s + 16), u32(s + 20)
        extent = max(virtual_size, raw_size)
        if extent and va > U32_MAX - extent:
            raise ValueError("section RVA range overflows")
        if raw_size and raw_ptr > len(data) - raw_size:
            raise ValueError("section raw data is truncated")
        sections.append((va, extent, raw_size, raw_ptr))

    def file_offset(rva, size=1):
        if rva < 0 or size < 1 or rva > U32_MAX - size:
            raise ValueError("invalid RVA range")
        matches = []
        for va, extent, raw_size, raw_ptr in sections:
            if va <= rva and rva + size <= va + extent:
                delta = rva - va
                if delta + size <= raw_size and raw_ptr + delta + size <= len(data):
                    matches.append(raw_ptr + delta)
        if len(matches) != 1:
            raise ValueError("RVA is not in exactly one file-backed section: 0x%X" % rva)
        return matches[0]

    def cstring(rva):
        result = bytearray()
        for i in range(4096):
            value = data[file_offset(rva + i)]
            if value == 0:
                try:
                    return result.decode("ascii")
                except UnicodeDecodeError as error:
                    raise ValueError("non-ASCII PE import name") from error
            result.append(value)
        raise ValueError("unterminated import string")

    result = {}
    descriptor_count = min(import_size // 20, 4096)
    if descriptor_count == 0:
        raise ValueError("import directory contains no complete descriptors")
    terminated = False
    for index in range(descriptor_count):
        descriptor_rva = import_rva + index * 20
        d = file_offset(descriptor_rva, 20)
        original, stamp, forward, name_rva, first_thunk = struct.unpack_from("<IIIII", data, d)
        if not any((original, stamp, forward, name_rva, first_thunk)):
            terminated = True
            break
        if not name_rva or not (original or first_thunk):
            raise ValueError("malformed import descriptor")
        module = cstring(name_rva).upper()
        thunk_rva = original or first_thunk
        names = []
        for item in range(16384):
            thunk_rva_item = thunk_rva + item * 4
            if thunk_rva_item > U32_MAX - 4:
                raise ValueError("import thunk RVA overflows")
            thunk = u32(file_offset(thunk_rva_item, 4))
            if thunk == 0:
                break
            if thunk & 0x80000000:
                raise ValueError("ordinal import is not in the reviewed manifest")
            if thunk > U32_MAX - 3:
                raise ValueError("import-by-name RVA overflows")
            file_offset(thunk, 3)  # Hint plus at least the first name byte.
            names.append(cstring(thunk + 2))
        else:
            raise ValueError("unterminated thunk table")
        if module in result or len(names) != len(set(names)):
            raise ValueError("duplicate DLL descriptor or imported symbol")
        result[module] = sorted(names)
    if not terminated:
        raise ValueError("import descriptor table has no null terminator")
    return result


def parse_imports(path):
    return parse_imports_data(Path(path).read_bytes())


def compare_imports(actual, expected):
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
    return problems


def make_test_pe(ordinal_import=False):
    """Build a minimal PE32 image with one KERNEL32!CloseHandle import."""
    data = bytearray(0x600)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", data, 0x84,
                     0x014C, 1, 0, 0, 0, 0xE0, 0x0122)

    optional = 0x98
    struct.pack_into("<H", data, optional, 0x010B)
    struct.pack_into("<I", data, optional + 92, 16)
    struct.pack_into("<II", data, optional + 104, 0x1000, 40)

    section = optional + 0xE0
    data[section:section + 8] = b".rdata\0\0"
    struct.pack_into("<IIII", data, section + 8,
                     0x400, 0x1000, 0x400, 0x200)

    # Import descriptor and null terminator.
    struct.pack_into("<IIIII", data, 0x200,
                     0x1040, 0, 0, 0x1100, 0x1060)
    # Keep the DLL name outside both import descriptors; the second
    # descriptor must remain an all-zero terminator.
    data[0x300:0x30D] = b"KERNEL32.DLL\0"
    struct.pack_into("<I", data, 0x240,
                     0x80000001 if ordinal_import else 0x1080)
    struct.pack_into("<I", data, 0x244, 0)
    struct.pack_into("<H", data, 0x280, 0)
    data[0x282:0x28E] = b"CloseHandle\0"
    return bytes(data)


def expect_parse_error(data, expected_text):
    try:
        parse_imports_data(data)
    except ValueError as error:
        if expected_text not in str(error):
            raise AssertionError("expected error containing %r, got %r" %
                                 (expected_text, str(error))) from error
        return
    raise AssertionError("malformed PE unexpectedly parsed: " + expected_text)


def run_self_tests():
    expected = {"KERNEL32.DLL": ["CloseHandle"]}
    actual = parse_imports_data(make_test_pe())
    if actual != expected:
        raise AssertionError("synthetic PE import parse did not match the expected inventory")
    if compare_imports(actual, expected):
        raise AssertionError("matching import manifest was rejected")
    if not compare_imports(actual, {"KERNEL32.DLL": ["CloseHandle", "DeleteFileW"]}):
        raise AssertionError("an unreviewed/missing manifest entry was not detected")
    expect_parse_error(b"MZ\0", "missing DOS header")
    expect_parse_error(make_test_pe(ordinal_import=True), "ordinal import")
    truncated_descriptor = bytearray(make_test_pe())
    struct.pack_into("<I", truncated_descriptor, 0x98 + 104, 0x2000)
    expect_parse_error(bytes(truncated_descriptor), "file-backed section")
    short_optional = bytearray(make_test_pe())
    struct.pack_into("<H", short_optional, 0x84 + 16, 96)
    expect_parse_error(bytes(short_optional), "too short for the import directory")
    delay_import = bytearray(make_test_pe())
    struct.pack_into("<II", delay_import, 0x98 + 96 + 13 * 8, 0x1100, 32)
    expect_parse_error(bytes(delay_import), "delay-load import directory")
    bad_directory_count = bytearray(make_test_pe())
    struct.pack_into("<I", bad_directory_count, 0x98 + 92, 0xFFFFFFFF)
    expect_parse_error(bytes(bad_directory_count), "data-directory count exceeds")
    print("PASS: import parser self-tests (valid inventory, manifest drift, truncated DOS, "
          "ordinal import, unbacked descriptor, short optional header, delay imports, "
          "and out-of-bounds directory count).")


def main():
    if len(sys.argv) == 2 and sys.argv[1] == "--self-test":
        try:
            run_self_tests()
        except (AssertionError, OSError, ValueError, struct.error) as error:
            print("ERROR: import parser self-test failed: %s" % error, file=sys.stderr)
            return 1
        return 0
    if len(sys.argv) != 2:
        print("usage: verify_host_feasibility_imports.py <HostFeasibility.exe> | --self-test",
              file=sys.stderr)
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
    except (OSError, ValueError, KeyError, TypeError, json.JSONDecodeError, struct.error) as error:
        print("ERROR: import audit failed: %s" % error, file=sys.stderr)
        return 1

    problems = compare_imports(actual, expected)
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
