from pathlib import Path
import struct
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from repair_ps20_input_dcl import (  # noqa: E402
    OP_DCL, OP_END, PS2_VERSION, repair_ps20_input_dcl,
    retarget_ps20_ctab_metadata,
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
    assert audit["ctab_metadata_retargeted_count"] == 0
    candidate = audit["output_bytecode"]
    candidate_words = struct.unpack("<" + "I" * (len(candidate) // 4), candidate)
    assert candidate_words[1] == (1 << 24) | OP_DCL
    assert reg_type(candidate_words[2]) == REG_INPUT
    assert reg_number(candidate_words[2]) == 0
    assert candidate_words[3] == (2 << 24) | 1
    assert reg_type(candidate_words[5]) == REG_INPUT
    assert reg_number(candidate_words[5]) == 0

    # D3D9 requires all DCL instructions to precede executable instructions.
    # The previous audit gathered declarations out of order and incorrectly
    # accepted this stream, then preserved the invalid ordering in its output.
    late_dcl_source = pack(
        PS3_VERSION,
        (2 << 24) | 1, make_register(REG_COLOROUT, 0), make_source(REG_INPUT, 0),
        (2 << 24) | OP_DCL, 0x8000000A, make_register(REG_INPUT, 0),
        OP_END,
    )
    late_dcl_audit = audit_and_lower_ps3(late_dcl_source)
    assert not late_dcl_audit["eligible"]
    assert any(
        "appears after the first executable instruction" in reason
        for reason in late_dcl_audit["reasons"]
    ), late_dcl_audit["reasons"]

    # A DCL destination must be a marked D3D shader parameter token. Without
    # bit 31 the register fields still decode, which previously let malformed
    # declarations through the remapper.
    unmarked_dest_source = pack(
        PS3_VERSION,
        (2 << 24) | OP_DCL, 0x8000000A,
        make_register(REG_INPUT, 0) & 0x7FFFFFFF,
        (2 << 24) | 1, make_register(REG_COLOROUT, 0), make_source(REG_INPUT, 0),
        OP_END,
    )
    unmarked_dest_audit = audit_and_lower_ps3(unmarked_dest_source)
    assert not unmarked_dest_audit["eligible"]
    assert any(
        "destination parameter is missing its marker bit" in reason
        for reason in unmarked_dest_audit["reasons"]
    ), unmarked_dest_audit["reasons"]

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

    # Exact prior GTA IV 1.0.4.0 capture: source reconstructed from the
    # 124-byte converter output by restoring only its PS 3.0 version token.
    actual_words = [
        0xFFFF0300, 0x0016FFFE, 0x42415443, 0x0000001C,
        0x00000023, 0xFFFF0300, 0x00000000, 0x00000000,
        0x20000108, 0x0000001C, 0x335F7370, 0x4D00305F,
        0x6F726369, 0x74666F73, 0x29522820, 0x534C4820,
        0x6853204C, 0x72656461, 0x6D6F4320, 0x656C6970,
        0x2E392072, 0x392E3332, 0x322E3934, 0x00383733,
        0x0200001F, 0x8000000A, 0x900F0000,
        0x02000001, 0x800F0800, 0x90E40000, 0x0000FFFF,
    ]
    actual_source = pack(*actual_words)
    import hashlib
    assert len(actual_source) == 124
    assert hashlib.sha256(actual_source).hexdigest() == (
        "caa2c3748bf2499a45b04431813b7d8b4063ee440ed4eac61a080cf0616a9f45"
    )
    actual_audit = audit_and_lower_ps3(actual_source)
    assert actual_audit["eligible"], actual_audit["reasons"]
    assert actual_audit["input_dcl_repaired_count"] == 1
    assert actual_audit["ctab_metadata_retargeted_count"] == 1
    actual_candidate = actual_audit["output_bytecode"]
    assert len(actual_candidate) == 120
    assert hashlib.sha256(actual_candidate).hexdigest() == (
        "aaba6252fb29d5494e17eade0459033fe4077ef5ee710e44b5fc3fb3d68f2331"
    )
    assert struct.unpack_from("<I", actual_candidate, 20)[0] == 0xFFFF0200
    assert actual_candidate[40:47] == b"ps_2_0\0"

    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        source_path = root / "PS_3_0_FAB61286135CA8B0.bin"
        source_path.write_bytes(actual_source)
        output_dir = root / "actual_candidates"
        record = audit_file(
            source_path, emit_dir=output_dir, max_samplers=16,
            dependent_read_limit=3,
        )
        assert record["eligible"], record.get("reasons")
        assert record["input_dcl_repaired_count"] == 1
        assert record["ctab_metadata_retargeted_count"] == 1
        written = (output_dir / "PS_3_0_FAB61286135CA8B0.ps20.pso").read_bytes()
        assert written == actual_candidate

    print("PASS: synthetic, exact GTA IV capture, DCL+CTAB and candidate file emission")


if __name__ == "__main__":
    main()
