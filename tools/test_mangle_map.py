#!/usr/bin/env python3
"""Tests of tools/mangle_map.py."""

import sys
import unittest
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent)]

from coff import Symbol  # noqa: E402
from mangle_map import collect, rewrite_map, rewrite_symbols  # noqa: E402

NEW = "?data_new@@YAPAXPBD@Z"
OBJECTS = [
    ("data.obj", [None, Symbol(NEW, 0, 1, 0x20, 2), Symbol("?verify@@YAXXZ", 0, 2, 0x20, 3), Symbol("_plain", 0, 3, 0x20, 2)]),
    ("game.obj", [Symbol(NEW, 0, 0, 0x20, 2), Symbol("?twice@@YAXH@Z", 0, 1, 0x20, 2), Symbol("?twice@@YAXM@Z", 0, 2, 0x20, 2)]),
]


class MangleMap(unittest.TestCase):
    def setUp(self):
        self.names = collect(OBJECTS)

    def line(self, name, owner="data.obj"):
        text, _ = rewrite_map(f"00401000 f code executable:{owner} {name}", self.names, lambda name: name != "zlib.obj")
        return text.split()[-1]

    def test_plain_and_outdated_names_are_replaced(self):
        self.assertEqual(self.line("_data_new"), NEW)
        self.assertEqual(self.line("?data_new@@YAXXZ"), NEW)
        self.assertEqual(self.line(NEW), NEW)

    def test_static_only_in_its_own_object(self):
        self.assertEqual(self.line("_verify"), "?verify@@YAXXZ")
        self.assertEqual(self.line("_verify", "game.obj"), "_verify")

    def test_what_is_not_known_stays(self):
        for name in ("_plain", "_other", "sub_00401000", "_twice", "?q@?1??data_new@@YAXXZ@4HA"):
            self.assertEqual(self.line(name), name)
        self.assertEqual(self.line("_data_new", "zlib.obj"), "_data_new")

    def test_c_runtime_keeps_its_names(self):
        line = "00401000 f hand library:- _data_new"
        self.assertEqual(rewrite_map(line, self.names, lambda name: True), (line, 0))

    def test_symbols_file(self):
        text, changed = rewrite_symbols("# comment\n_data_new = 0x00401000 data.obj size:0x4\n", self.names, lambda name: True)
        self.assertEqual((text, changed), (f"# comment\n{NEW} = 0x00401000 data.obj size:0x4\n", 1))


if __name__ == "__main__":
    unittest.main()
