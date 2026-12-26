"""What a linker map says, read from a program database instead, for a program that has a .pdb but no .map.

The database lists every public symbol, and every piece the linker put into the program with its size and its object. The game's objects
have no debug symbols, so a static function is a piece of code without a name: it is called sub_XXXXXXXX after its address until
symbols.txt has a name for it."""

import bisect
import struct

from linker_map import Contribution, Symbol
from read_pdb import Pdb
from xbe import load

PUBLIC = 0x1009
CODE, UNINITIALIZED = 0x20, 0x80  # section flags
NAMELESS = "sub_"


class PdbMap:
    def __init__(self, path, executable):
        program, pdb = load(executable), Pdb(path)
        signature, = struct.unpack_from("<I", pdb.stream(1), 4)
        if b"NB10\0\0\0\0" + struct.pack("<I", signature) not in program.data:
            raise SystemExit(f"{path} does not belong to {executable}")
        self.timestamp, self.base = program.pe_timestamp, program.pe_base
        info = pdb.stream(3)
        modules, pieces = struct.unpack_from("<2I", info, 24)
        homes, at = [], 64
        while at < 64 + modules:
            stop = info.index(b"\0", at + 64)
            end = info.index(b"\0", stop + 1)
            name, library = info[at + 64:stop].decode("latin1"), info[stop + 1:end].decode("latin1")
            # An object that is linked without a library has its own name in place of the library's.
            library = "" if library == name else library.rpartition("\\")[2].rpartition(".")[0]
            homes.append((library, name.rpartition("\\")[2]))
            at = end + 4 & ~3
        records = [struct.unpack_from("<HxxIIIH", info, 68 + modules + 28 * i) for i in range((pieces - 4) // 28)]
        records = sorted(r for r in records if r[2] and 0 < r[0] <= len(program.sections))
        starts = [r[:2] for r in records]

        names, symbols, at = {}, pdb.stream(struct.unpack_from("<H", info, 20)[0]), 0
        while at + 4 <= len(symbols):
            size, kind = struct.unpack_from("<2H", symbols, at)
            if kind == PUBLIC:
                offset, segment, length = struct.unpack_from("<IHB", symbols, at + 8)
                names.setdefault((segment, offset), set()).add(symbols[at + 15:at + 15 + length].decode("latin1"))
            at += 2 + size

        self.symbols = []

        def add(segment, offset, name, function, static, home):
            address = program.sections[segment - 1].va + offset
            self.symbols.append(Symbol(segment, offset, name or f"{NAMELESS}{address:08X}", address, function, False, static, *home))

        for (segment, offset), found in sorted(names.items()):
            i = bisect.bisect_right(starts, (segment, offset)) - 1
            if i >= 0 and records[i][0] == segment and offset < records[i][1] + records[i][2]:
                for name in sorted(found):
                    add(segment, offset, name, bool(records[i][3] & CODE), False, homes[records[i][4]])
        for segment, offset, _, flags, module in records:
            if flags & CODE and (segment, offset) not in names and homes[module][0] == "":
                add(segment, offset, None, True, True, homes[module])

        self.contributions = [Contribution(i, 0, s.vsize, s.name) for i, s in enumerate(program.sections, 1)]
        data = next(i for i, s in enumerate(program.sections, 1) if s.name == ".data")
        filled = max(r[1] + r[2] for r in records if r[0] == data and not r[3] & UNINITIALIZED)
        empty = [r for r in records if r[0] == data and r[3] & UNINITIALIZED and r[1] >= filled]
        self.contributions.append(Contribution(data, empty[0][1], empty[-1][1] + empty[-1][2] - empty[0][1], ".bss"))
