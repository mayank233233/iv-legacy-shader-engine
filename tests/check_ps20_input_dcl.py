from pathlib import Path
import struct
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from repair_ps20_input_dcl import (  # noqa: E402
    OP_DCL, OP_END, PS2_VERSION, repair_ps20_input_dcl,
)
from audit_sm3_to_sm2 import (  # noqa: E402
    PS3_VERSION, REG_COLOROUT, REG_INPUT, audit_and_lower_ps3, audit_file,
    make_register, make_source, reg_number, reg_type,
)


def pack(*words):
    return struct.pack("<" + "I" * len(words), *words)


def main():
    source = pack(
        PS2_VERSION,
        (2 << 24) | OP_DCL, 0x8000000A, 0x900F0000,
        (2 << 24) | 1, 0x800F0800, 0x90E40000,
        OP_END,
    )
    result, changed = repair_ps20_input_dcl(source)
    words = struct.unpack("<" + "I" * (len(result) // 4), result)
    assert changed == 1
    assert len(result) == len(source) - 4
    assert words[1] == (1 << 24) | OP_DCL
    assert words[2] == 0x900F0000
    assert words[-1] == OP_END

    # End-to-end regression: the actual SM3 -> SM2 converter must emit the
    # normalized one-operand input DCL, not rely on a separate manual pass.
    source_ps3 = pack(
        PS3_VERSION,
        (2 << 24) | OP_DCL, 0x8000000A, make_register(REG_INPUT, 0),
        (2 << 24) | 1, make_register(REG_COLOROUT, 0), make_source(REG_INPUT, 0),
        OP_END,
    )
    audit = audit_and_lower_ps3(source_ps3)
    assert audit["eligible"], audit["reasons"]
    assert audit["input_dcl_repaired_count"] == 1
    candidate = audit["output_bytecode"]
    candidate_words = struct.unpack("<" + "I" * (len(candidate) // 4), candidate)
    assert candidate_words[1] == (1 << 24) | OP_DCL
    assert reg_type(candidate_words[2]) == REG_INPUT
    assert reg_number(candidate_words[2]) == 0
    assert candidate_words[3] == (2 << 24) | 1
    assert reg_type(candidate_words[5]) == REG_INPUT
    assert reg_number(candidate_words[5]) == 0

    # Exercise the real candidate-file emission path as well.
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        source_path = root / "captured_ps3.bin"
        source_path.write_bytes(source_ps3)
        output_dir = root / "fallbacks"
        record = audit_file(
            source_path, emit_dir=output_dir, max_samplers=16,
            dependent_read_limit=3, fallback_prefix="fallbacks",
        )
        assert record["eligible"], record.get("reasons")
        assert record["input_dcl_repaired_count"] == 1
        emitted = (output_dir / "captured_ps3.ps20.pso").read_bytes()
        emitted_words = struct.unpack("<" + "I" * (len(emitted) // 4), emitted)
        assert emitted_words[1] == (1 << 24) | OP_DCL
        assert len(emitted) == len(source_ps3) - 4

    print("PASS: PS 2.0 input DCL regression and integrated candidate emission")


if __name__ == "__main__":
    main()
