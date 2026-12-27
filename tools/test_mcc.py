"""Asset-free checks of the MCC byte comparison."""

import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import mcc
import progress


class MccTest(unittest.TestCase):
    def test_relative_with_trailing_immediate(self):
        for kind in range(4, 10):
            with self.subTest(kind=kind):
                code = bytearray(b"xx" + struct.pack("<i", -7) + b"y" * (kind - 4))
                mcc.relocate(code, 2, kind, 0x180000100, 0x180000200, 0x180000000)
                self.assertEqual(struct.unpack_from("<i", code, 2)[0], -0x100 - len(code) - 7)
                self.assertEqual(code[6:], b"y" * (kind - 4))

    def test_image_relative_and_absolute(self):
        code = bytearray(12)
        mcc.relocate(code, 0, 1, 0x180001000, 0, 0x180000000)
        mcc.relocate(code, 8, 3, 0x180001000, 0, 0x180000000)
        self.assertEqual(struct.unpack("<QI", code), (0x180001000, 0x1000))
        with self.assertRaises(ValueError):
            mcc.relocate(code, 0, 20, 0, 0, 0)

    def test_compiled_call(self):
        # call callee, ret. The callee is below the caller. No game files or compiler needed.
        header = struct.pack("<2H3I2H", 0x8664, 1, 0, 76, 2, 0, 0)
        section = struct.pack("<8s6I2HI", b".text", 0, 0, 6, 60, 66, 0, 1, 0, 0x60001020)
        body = b"\xe8\0\0\0\0\xc3" + struct.pack("<IIH", 1, 1, 4)
        caller = struct.pack("<8sIhH2B", b"caller", 0, 1, 0x20, 2, 0)
        callee = struct.pack("<8sIhH2B", b"callee", 0, 0, 0, 2, 0)
        with tempfile.TemporaryDirectory() as work:
            obj = Path(work) / "call.obj"
            obj.write_bytes(header + section + body + caller + callee)
            addresses = {"caller": 0x180002000, "callee": 0x180001000}
            self.assertEqual(dict(mcc.linked_functions(obj, addresses, {"caller"}, 0x180000000)),
                             {"caller": b"\xe8\xfb\xef\xff\xff\xc3"})
            del addresses["callee"]
            with self.assertRaisesRegex(ValueError, "unmapped reference"):
                list(mcc.linked_functions(obj, addresses, {"caller"}, 0x180000000))

    def test_partial_readme_preserves_other_programs(self):
        with tempfile.TemporaryDirectory() as work, patch("mcc.compare", return_value=(1, 2, 39)):
            path = Path(work) / "README.md"
            legacy = f"badge/Programs_matched-17%20of%2017-green\n{progress.START}\nold\n{progress.END}"
            path.write_text(legacy + "\nrest\n")
            progress.mcc_progress(path)
            updated = path.read_text()
            self.assertTrue(updated.startswith(legacy))
            self.assertTrue(updated.endswith("\nrest\n"))
            self.assertIn("1 of 2 mapped functions", updated)
            self.assertIn("39 bytes", updated)
            self.assertIn("Assertions in 7,615 functions", updated)
            progress.mcc_progress(path)
            self.assertEqual(path.read_text(), updated)

    def test_bad_map(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "map.txt"
            for bad in ("180001001 2 x.cpp y", "180002000 2 x.cpp x", "180002000 0 x.cpp y"):
                path.write_text(f"180001000 2 x.cpp x\n{bad}\n")
                with self.assertRaises(ValueError):
                    mcc.read_map(path)


if __name__ == "__main__":
    unittest.main()
