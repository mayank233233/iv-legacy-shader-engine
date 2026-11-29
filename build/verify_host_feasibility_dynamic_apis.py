#!/usr/bin/env python3
"""Audit literal GetProcAddress lookups in the x86 host-feasibility harness."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE_ROOT = ROOT / "src" / "host_feasibility"
MANIFEST = Path(__file__).with_name("host_feasibility_win81_dynamic_apis.json")

CALL_TOKEN = re.compile(r"\bGetProcAddress\s*\(")
CALL = re.compile(
    r'\bGetProcAddress\s*\(\s*'
    r'(?:GetModuleHandleW\s*\(\s*L"(?P<direct_dll>[^"]+)"\s*\)'
    r'|(?P<module_identifier>[A-Za-z_][A-Za-z0-9_]*))'
    r'\s*,\s*"(?P<symbol>[A-Za-z_][A-Za-z0-9_]*)"\s*\)',
    re.DOTALL,
)
MODULE_BINDING = re.compile(
    r'\bHMODULE\s+{identifier}\s*=\s*GetModuleHandleW\s*\(\s*L"([^"]+)"\s*\)\s*;'
)


def strip_cpp_comments(source):
    """Remove C/C++ comments while preserving quoted strings and newlines."""
    out = []
    i = 0
    state = "code"
    while i < len(source):
        ch = source[i]
        nxt = source[i + 1] if i + 1 < len(source) else ""
        if state == "code":
            if ch == "/" and nxt == "/":
                out.extend("  ")
                i += 2
                state = "line_comment"
                continue
            if ch == "/" and nxt == "*":
                out.extend("  ")
                i += 2
                state = "block_comment"
                continue
            if ch == '"':
                out.append(ch)
                i += 1
                state = "string"
                continue
            if ch == "'":
                out.append(ch)
                i += 1
                state = "character"
                continue
            out.append(ch)
            i += 1
            continue
        if state == "line_comment":
            if ch == "\n":
                out.append(ch)
                state = "code"
            else:
                out.append("\n" if ch == "\r" else " ")
            i += 1
            continue
        if state == "block_comment":
            if ch == "*" and nxt == "/":
                out.extend("  ")
                i += 2
                state = "code"
            else:
                out.append(ch if ch in "\r\n" else " ")
                i += 1
            continue
        if state in ("string", "character"):
            out.append(ch)
            if ch == "\\" and i + 1 < len(source):
                out.append(source[i + 1])
                i += 2
                continue
            if (state == "string" and ch == '"') or (state == "character" and ch == "'"):
                state = "code"
            i += 1
    if state == "block_comment":
        raise ValueError("unterminated C/C++ block comment")
    return "".join(out)


def mask_cpp_literals(source):
    """Mask ordinary C++ string/character literal contents, preserving offsets."""
    out = list(source)
    state = "code"
    i = 0
    while i < len(source):
        ch = source[i]
        if state == "code":
            if ch == '"':
                out[i] = " "
                state = "string"
            elif ch == "'":
                out[i] = " "
                state = "character"
            i += 1
            continue

        if ch == "\\":
            out[i] = " "
            if i + 1 < len(source):
                if source[i + 1] not in "\r\n":
                    out[i + 1] = " "
                i += 2
            else:
                i += 1
            continue
        if (state == "string" and ch == '"') or (state == "character" and ch == "'"):
            out[i] = " "
            state = "code"
        elif ch in "\r\n":
            raise ValueError("unterminated C++ %s literal" % state)
        else:
            out[i] = " "
        i += 1

    if state != "code":
        raise ValueError("unterminated C++ %s literal" % state)
    return "".join(out)


def parse_dynamic_calls(source, source_path):
    clean = strip_cpp_comments(source)
    code_mask = mask_cpp_literals(clean)
    token_positions = {match.start() for match in CALL_TOKEN.finditer(code_mask)}
    # Parse arguments from the original comment-stripped source so string
    # literals remain available, but only accept matches that begin in code.
    calls = [match for match in CALL.finditer(clean) if match.start() in token_positions]
    if len(token_positions) != len(calls):
        raise ValueError(
            "%s: found %d GetProcAddress call(s), but only %d use a supported "
            "literal module/symbol form" % (source_path, len(token_positions), len(calls))
        )

    records = []
    for call in calls:
        direct_dll = call.group("direct_dll")
        identifier = call.group("module_identifier")
        if direct_dll is not None:
            module = direct_dll.upper()
        else:
            binding = MODULE_BINDING.pattern.format(identifier=re.escape(identifier))
            matches = list(re.finditer(binding, clean[:call.start()]))
            if not matches:
                raise ValueError(
                    "%s: module identifier %s has no preceding HMODULE/GetModuleHandleW binding"
                    % (source_path, identifier)
                )
            module = matches[-1].group(1).upper()

        if not module.endswith(".DLL"):
            module += ".DLL"
        records.append({
            "source": source_path.replace("\\", "/"),
            "module": module,
            "symbol": call.group("symbol"),
        })

    keys = [(r["source"], r["module"], r["symbol"]) for r in records]
    if len(keys) != len(set(keys)):
        raise ValueError("%s: duplicate dynamic API lookup record" % source_path)
    return records


def scan_sources(root=SOURCE_ROOT):
    records = []
    if not root.exists():
        raise ValueError("source directory does not exist: %s" % root)
    for path in sorted(list(root.rglob("*.cpp")) + list(root.rglob("*.h"))):
        relative = path.relative_to(ROOT).as_posix()
        source = path.read_text(encoding="utf-8")
        records.extend(parse_dynamic_calls(source, relative))
    return records


def manifest_records(path=MANIFEST):
    payload = json.loads(path.read_text(encoding="utf-8"))
    if payload.get("target") != "Windows 8.1 x86":
        raise ValueError("dynamic API manifest target must be Windows 8.1 x86")
    entries = payload.get("apis")
    if not isinstance(entries, list):
        raise ValueError("manifest 'apis' must be an array")

    expected = []
    seen = set()
    for entry in entries:
        if not isinstance(entry, dict):
            raise ValueError("manifest API entries must be objects")
        source = entry.get("source")
        module = entry.get("module")
        symbol = entry.get("symbol")
        resolution = entry.get("resolution")
        purpose = entry.get("purpose")
        if not all(isinstance(v, str) and v.strip()
                   for v in (source, module, symbol, resolution, purpose)):
            raise ValueError("each API entry requires source/module/symbol/resolution/purpose")
        if resolution not in ("optional", "required"):
            raise ValueError("resolution must be 'optional' or 'required'")
        key = (source.replace("\\", "/"), module.upper(), symbol)
        if key in seen:
            raise ValueError("duplicate API entry in dynamic manifest: %r" % (key,))
        seen.add(key)
        expected.append({"source": key[0], "module": key[1], "symbol": key[2]})
    return expected


def compare(actual, expected):
    actual_keys = {(r["source"], r["module"], r["symbol"]) for r in actual}
    expected_keys = {(r["source"], r["module"], r["symbol"]) for r in expected}
    problems = []
    for source, module, symbol in sorted(actual_keys - expected_keys):
        problems.append("unreviewed dynamic lookup: %s %s!%s" % (source, module, symbol))
    for source, module, symbol in sorted(expected_keys - actual_keys):
        problems.append("missing dynamic lookup: %s %s!%s" % (source, module, symbol))
    return problems


def run_self_tests():
    sample = r'''
        // This commented lookup must not be counted:
        // GetProcAddress(h, "CommentedOut");
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        auto rtl = GetProcAddress(ntdll, "RtlGetVersion");
        auto wow = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process");
    '''
    expected = [
        {"source": "sample.cpp", "module": "NTDLL.DLL", "symbol": "RtlGetVersion"},
        {"source": "sample.cpp", "module": "KERNEL32.DLL", "symbol": "IsWow64Process"},
    ]
    actual = parse_dynamic_calls(sample, "sample.cpp")
    if actual != expected:
        raise AssertionError("literal lookup extraction produced an unexpected inventory")
    if compare(actual, expected):
        raise AssertionError("matching dynamic API inventory was rejected")

    # Literal text that merely spells a GetProcAddress call is not executable
    # code and must not enter the source inventory.
    string_decoy = r'''
        const char* decoy = "GetProcAddress(fake, symbolName);";
        const char character = 'x';
    '''
    if parse_dynamic_calls(string_decoy, "decoy.cpp"):
        raise AssertionError("GetProcAddress text inside a string/character literal was counted")

    drift = actual + [
        {"source": "sample.cpp", "module": "KERNEL32.DLL", "symbol": "UnreviewedApi"}
    ]
    if not compare(drift, expected):
        raise AssertionError("an unreviewed dynamic API was not detected")

    malformed = [
        ('GetProcAddress(h, symbolName);', "literal module/symbol form"),
        ('GetProcAddress(LoadLibraryW(L"odd.dll"), "OddApi");', "literal module/symbol form"),
        ('GetProcAddress(unbound, "SomeApi");', "no preceding HMODULE"),
    ]
    for source, expected_error in malformed:
        try:
            parse_dynamic_calls(source, "negative.cpp")
        except ValueError as error:
            if expected_error not in str(error):
                raise AssertionError("wrong parser rejection: %s" % error) from error
        else:
            raise AssertionError("malformed dynamic lookup unexpectedly accepted")

    unterminated_comment = "/* never closed"
    try:
        strip_cpp_comments(unterminated_comment)
    except ValueError as error:
        if "unterminated" not in str(error):
            raise
    else:
        raise AssertionError("unterminated comment was not rejected")


def main():
    if len(sys.argv) == 2 and sys.argv[1] == "--self-test":
        try:
            run_self_tests()
        except (AssertionError, OSError, ValueError, json.JSONDecodeError) as error:
            print("ERROR: dynamic API auditor self-test failed: %s" % error, file=sys.stderr)
            return 1
        print("PASS: dynamic API auditor self-tests (literal lookups, comment stripping, "
              "manifest drift, non-literal symbol/module, missing module binding).")
        return 0

    if len(sys.argv) != 1:
        print("usage: verify_host_feasibility_dynamic_apis.py [--self-test]", file=sys.stderr)
        return 2
    try:
        actual = scan_sources()
        expected = manifest_records()
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print("ERROR: dynamic API inventory audit failed: %s" % error, file=sys.stderr)
        return 1
    problems = compare(actual, expected)
    if problems:
        print("ERROR: dynamic GetProcAddress inventory differs from the reviewed manifest")
        for problem in problems:
            print(" - " + problem)
        return 1
    print("PASS: dynamic GetProcAddress inventory matches the Windows 8.1 review manifest "
          "(%d lookup(s))." % len(actual))
    for record in sorted(actual, key=lambda r: (r["source"], r["module"], r["symbol"])):
        print(" - %s: %s!%s" % (record["source"], record["module"], record["symbol"]))
    print("This is a source inventory only; export availability and runtime behavior "
          "must still be verified on Windows 8.1.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
