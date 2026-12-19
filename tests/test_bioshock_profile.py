import tempfile
import unittest
from pathlib import Path
from tools.apply_bioshock_profile import patch_ini, decode_ini, encode_ini

class ProfileTests(unittest.TestCase):
    def test_updates_existing_keys_and_preserves_other_lines(self):
        source = "[D3DDrv.D3DRenderDevice]\nHighDetailActors=True\nKeepMe=42\n"
        result, changed = patch_ini(source, {
            "D3DDrv.D3DRenderDevice": {
                "HighDetailActors": "False",
                "LevelOfAnisotropy": "1",
            }
        }, "\n")
        self.assertIn("HighDetailActors=False", result)
        self.assertIn("KeepMe=42", result)
        self.assertIn("LevelOfAnisotropy=1", result)
        self.assertEqual(len(changed), 2)

    def test_adds_missing_section(self):
        result, _ = patch_ini("[Existing]\nA=1\n", {"New.Section":{"B":"False"}}, "\n")
        self.assertIn("[New.Section]", result)
        self.assertIn("B=False", result)

    def test_utf8_bom_round_trip(self):
        raw = b"\xef\xbb\xbf[Section]\r\nKey=Value\r\n"
        text, encoding, bom = decode_ini(raw)
        self.assertEqual(encode_ini(text, encoding, bom), raw)

if __name__ == "__main__":
    unittest.main()
