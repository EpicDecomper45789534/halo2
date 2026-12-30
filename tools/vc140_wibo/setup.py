#!/usr/bin/env python3
"""Make a copy of cl 19.00 (Visual C++ 2015, HostX86/TargetX86) that runs under wibo 1.3.0.

    python tools/vc140_wibo/setup.py SOURCE OUT

SOURCE is the compiler's `bin` with vcruntime140.dll and msvcp140.dll of the same package. It stays as it is. The functions that wibo lacks
come from the same small DLLs as for the MCC compiler, see tools/mcc_wibo, and from ole.c here. A DLL gets its changed import table in a
section of its own: that of c2.dll has no room to grow, unlike in 14.16. Needs i686-w64-mingw32-gcc and -g++ and the Boost headers.
"""

import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SHIMS = HERE.parent / "mcc_wibo"
# functions in tools/mcc_wibo/nt.c and kernel.c, wherever they are imported from
MOVED = {"GetFileInformationByHandleEx", "GetFinalPathNameByHandleW", "QueryDepthSList", "_beginthreadex", "_endthreadex", "InterlockedFlushSList"}
SHIM_DLL = b"ntdir.dll"


def redirect(data):
    """The program with the functions in MOVED, and all of ntdll.dll, imported from the shim. The addresses in the code stay the same: each
    import of a library is split in two around such a function."""
    data = bytearray(data)
    pe, = struct.unpack_from("<I", data, 60)
    count, optional = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    head = pe + 24
    table = head + optional
    alignment, file_alignment = struct.unpack_from("<2I", data, head + 32)
    sections = [struct.unpack_from("<4I", data, table + 40 * i + 8) for i in range(count)]

    def at(rva):
        for size, start, raw, offset in sections:
            if start <= rva < start + max(size, raw):
                return offset + rva - start
        raise ValueError(f"no section at {rva:#x}")

    def text(rva):
        return bytes(data[at(rva):data.index(0, at(rva))])

    new = max(start + max(size, raw) for size, start, raw, _ in sections)
    new = (new + alignment - 1) // alignment * alignment
    names = bytearray(SHIM_DLL + b"\0")
    names += bytes(-len(names) % 4)
    entries, changed = [], False
    position = at(struct.unpack_from("<I", data, head + 104)[0])
    while any(data[position:position + 20]):
        lookup, _, _, library, slots = struct.unpack_from("<5I", data, position)
        position += 20
        name = text(library).lower()
        if name == b"ntdll.dll":
            library, changed = new, True
        start = index = 0
        while value := struct.unpack_from("<I", data, at(lookup) + 4 * index)[0]:
            if not value >> 31 and text(value + 2).decode() in MOVED and library != new:
                if index > start:
                    entries.append((lookup + 4 * start, 0, 0, library, slots + 4 * start))
                struct.pack_into("<I", data, at(lookup) + 4 * index, 0)  # ends the part before it
                entries.append((new + len(names), 0, 0, new, slots + 4 * index))
                names += struct.pack("<2I", value, 0)
                start, changed = index + 1, True
            index += 1
        if index > start:
            entries.append((lookup + 4 * start, 0, 0, library, slots + 4 * start))
    if not changed:
        return bytes(data)
    blob = names + b"".join(struct.pack("<5I", *e) for e in entries) + bytes(20)
    header = table + 40 * count
    if header + 40 > min(offset for _, _, raw, offset in sections if raw) or any(data[header:header + 40]):
        raise ValueError("no room for another section")
    offset = (len(data) + file_alignment - 1) // file_alignment * file_alignment
    raw = (len(blob) + file_alignment - 1) // file_alignment * file_alignment
    struct.pack_into("<8s6I2HI", data, header, b".shim", len(blob), new, raw, offset, 0, 0, 0, 0, 0xC0000040)
    struct.pack_into("<H", data, pe + 6, count + 1)
    struct.pack_into("<I", data, head + 56, (new + len(blob) + alignment - 1) // alignment * alignment)
    struct.pack_into("<2I", data, head + 104, new + len(names), 20 * (len(entries) + 1))
    return bytes(data.ljust(offset, b"\0") + blob.ljust(raw, b"\0"))


def setup(source, out):
    (out / "1033").mkdir(parents=True, exist_ok=True)
    for name in ("mspdbst.dll",):
        shutil.copyfile(source / name, out / name)
    # As for Visual C++ 2005 in bootstrap.py: mspdb140.dll hands the files of /ZI to mspdbsrv.exe, mspdbcore.dll writes them itself.
    for name in ("mspdbcore.dll", "mspdb140.dll"):
        (out / name).write_bytes(redirect((source / "mspdbcore.dll").read_bytes()))
    # Only messages, without relocations. wibo itself is where it wants to be.
    messages = bytearray((source / "1033/clui.dll").read_bytes())
    pe, = struct.unpack_from("<I", messages, 60)
    struct.pack_into("<I", messages, pe + 24 + 28, 0x42000000)
    (out / "1033/clui.dll").write_bytes(messages)
    for name in ("cl.exe", "c1.dll", "c1xx.dll", "c2.dll", "vcruntime140.dll", "msvcp140.dll"):
        (out / name).write_bytes(redirect((source / name).read_bytes()))

    cc, cxx = "i686-w64-mingw32-gcc", "i686-w64-mingw32-g++"
    dll = ["-nostdlib", "-shared", "-Os", "-Wl,--kill-at,--entry,0,--export-all-symbols"]

    def run(*args):
        subprocess.run(args, check=True, cwd=out)

    run(cc, *dll, "-o", SHIM_DLL.decode(), SHIMS / "nt.c", HERE / "kernel.c", HERE / "kernel.def", "-lkernel32")
    run(cc, *dll, "-fno-builtin", "-o", "ole32.dll", HERE / "ole.c", "-lkernel32")
    # for /ZI. It has nothing to relocate, so it needs a place where nothing else is.
    run(cc, *dll, "-Wl,--image-base,0x43000000", "-o", "rpcrt4.dll", HERE.parent / "rpcrt4.c")
    run(cc, "-nostdlib", "-shared", "-Os", "-Wl,--kill-at,--entry,0", "-o", "oleaut32.dll", SHIMS / "ole.c", SHIMS / "ole.def")
    run(cc, "-Os", "-c", HERE / "advapi.c", "-o", "advapi.o")
    run(cxx, "-std=c++17", "-fno-exceptions", "-fno-rtti", "-idirafter", "/usr/include", *dll,
        "-o", "advapi32.dll", "advapi.o", SHIMS / "hash.cpp", SHIMS / "hash.def", "-lkernel32", "-lmsvcrt")
    (out / "advapi.o").unlink()


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    setup(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
