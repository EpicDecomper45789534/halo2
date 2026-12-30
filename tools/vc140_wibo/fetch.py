"""Download and unpack cl 19.00.24245 (Visual C++ 2015) and its headers from Microsoft. bootstrap.py calls this.

The packages are those of the Visual Studio 2019 16.8 catalog, "MSVC v140 - VS 2015 C++ build tools". They are .msi files with .cab files
beside them. 7z unpacks both. The names in the .cab files are keys: the tables of the .msi say which file and folder they are.
"""

import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

URL = "https://download.visualstudio.microsoft.com/download/pr/"
# (folder in the compiler's folder, what of the package goes there, [(URL, SHA-256)] with the .msi first)
PACKAGES = [
    ("bin", r"/VC/bin/((?:1033/)?[^/]+)$", [
        ("c85e5b35-7ac1-456a-9db2-bb8582535abf/97fd4646b063bb254db792ecd1bcf0a6/vc_tools.x86.base.msi",
         "71e1ef4896044f53dca6c1b89f88639e4d0e0c05a1cac07a51feff04c4474439"),
        ("c85e5b35-7ac1-456a-9db2-bb8582535abf/4a9446b31e16a8c8e9a89c34b47a432c/cab1.cab",
         "2d08eb73d8dca7bcda47c6759b28d88a370958e34c2543769eb1bad9fc2bebb9"),
    ]),
    ("bin", r"/VC/bin/((?:1033/)?[^/]+)$", [
        ("c9c910e3-ed80-4ed6-b13a-b608c897d068/82e375cbae23100f8c01a0a0d84693be/vc_tools.x86.nat.msi",
         "d130e5326ca70acd1909675f537520310c60fdb1748833428b5128385075f6f3"),
        ("c9c910e3-ed80-4ed6-b13a-b608c897d068/1ecbbbc5dab7a4926fb0817cd4b07fc9/cab1.cab",
         "18e1abdb4eeec4a291d9eccbae02a9538a51ef42762ed293a5d9510322ae9f93"),
    ]),
    ("bin", r"/VC/bin/((?:1033/)?[^/]+)$", [
        ("04b2d229-f66f-464c-95d8-aaff79ef03a0/3ecb775e0b577cda082a4746dc288bd9/vc_tools.x86.nat.res.msi",
         "9aa62c682550596a3c902aa7c322a9c14ce4437b4a41bf6ee23c124fb9ed8e62"),
        ("04b2d229-f66f-464c-95d8-aaff79ef03a0/288a039412107cb6127cb18311f03bc9/cab1.cab",
         "5869ced8e9512e77e906b34490f9066ce058589387f3c10d3055ebab58d16135"),
    ]),
    ("bin", r"/((?:vcruntime140|msvcp140)\.dll)$", [
        ("f127064b-1258-4521-be7c-db92fcf839f5/485bde422360bfc34c0bc15c127b659a/vc_crt.redist.x86.msi",
         "784cdd34f60b862ccf40acbd207892ffb6acf60d100d0da147db14e5594a3ab7"),
        ("f127064b-1258-4521-be7c-db92fcf839f5/9d199ae4669a28fea17c365957c5ad47/cab1.cab",
         "ebf5821b61976445c0221c0eefa10d563f28e7435292449a22be6c60cbf955cc"),
    ]),
    ("include", r"/VC/include/(.+)$", [
        ("4d4f4a2b-87af-4f40-b887-62e604cfc149/e893adf363212f91ca40475bc2b57430/vc_crt.headers.msi",
         "dd331818b3ed831d6444ff3245a90a367c6b80a921393433e4df9d68241eff9b"),
        ("4d4f4a2b-87af-4f40-b887-62e604cfc149/438f6e0a0964e6ee59d0d1ab61734d0f/cab1.cab",
         "b5e8c191e69569ee8bbadbea8a330d62188d7935caae8d47d21cfa4c9053a8be"),
    ]),
    ("ucrt", r"/Include/[\d.]+/ucrt/(.+)$", [
        ("fb762014-2a36-4840-8a24-7ff61d1ee019/975874342d151b32b3f4e0eac90db7c8/universal%20crt%20headers%20libraries%20and%20sources-x86_en-us.msi",
         "54448641eef058318b540188245a62982f97ccc462c0c1c1cf3c6d771e26f214"),
        ("4a925113-4714-47d1-8e22-1d149bb57d9f/6d97f0ae0c61820e66c6ac988de5f096/b2f03f34ff83ec013b9e45c7cd8e8a73.cab",
         "d0edd2447f7314f283f61b3db56eb65e01ca2b6f24bd4be52aaa285466fbc1ff"),
    ]),
]


def table_reader(folder):
    """The function that gives columns of a table of the .msi which 7z unpacked to `folder`, all of text."""
    def stream(name):
        return (folder / f"!{name}").read_bytes()

    pool, text = stream("_StringPool"), stream("_StringData")
    wide = 3 if struct.unpack_from("<H", pool, 2)[0] & 0x8000 else 2  # bytes of a reference to a string
    strings, at, i = [""], 0, 4
    while i < len(pool):
        size, uses = struct.unpack_from("<2H", pool, i)
        i += 4
        if not size and uses:  # a long one has its size in the next entry
            size = struct.unpack_from("<I", pool, i)[0]
            i += 4
        strings.append(text[at:at + size].decode("latin1"))
        at += size

    def column(data, start, rows, width):
        return [int.from_bytes(data[start + width * r:start + width * (r + 1)], "little") for r in range(rows)]

    data = stream("_Columns")
    rows = len(data) // (2 * wide + 4)
    tables, numbers = column(data, 0, rows, wide), column(data, wide * rows, rows, 2)
    names, types = column(data, (wide + 2) * rows, rows, wide), column(data, (2 * wide + 2) * rows, rows, 2)
    columns = {}
    for table, number, name, kind in sorted(zip(tables, numbers, names, types)):
        kind &= 0x7FFF
        columns.setdefault(strings[table], []).append((strings[name], wide if kind & 0x800 else kind & 0xFF))

    def read(table, *wanted):
        data = stream(table)
        rows = len(data) // sum(width for _, width in columns[table])
        found, start = {}, 0
        for name, width in columns[table]:
            if name in wanted:
                found[name] = [strings[v] for v in column(data, start, rows, width)]
            start += width * rows
        return list(zip(*(found[name] for name in wanted)))
    return read


def long_name(name):
    """Of `SHORT~1.H|long name.h`, or `TARGET:SOURCE` for a folder."""
    return name.split(":")[0].split("|")[-1]


def unpack(files, kept, out):
    """Unpack a package, its .msi first, and copy the files whose path matches `kept` to `out`, under the path that its group has."""
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        temp = Path(temp)
        for file in files:
            folder = temp / ("tables" if file is files[0] else "files")
            subprocess.run(["7z", "x", "-y", f"-o{folder}", file], check=True, stdout=subprocess.DEVNULL)
        read = table_reader(temp / "tables")
        folders = {key: (parent, long_name(name)) for key, parent, name in read("Directory", "Directory", "Directory_Parent", "DefaultDir")}
        homes = dict(read("Component", "Component", "Directory_"))
        count = 0
        for key, component, name in read("File", "File", "Component_", "FileName"):
            source, parts, folder = temp / "files" / key, [long_name(name)], homes[component]
            while folder and folder in folders:
                parent, part = folders[folder]
                if part not in (".", "SourceDir"):
                    parts.insert(0, part)
                folder = parent if parent != folder else ""
            match = re.search(kept, "/".join(parts), re.I)
            if match and source.is_file():
                path = out / match[1].lower()
                path.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, path)
                count += 1
    if not count:
        raise SystemExit(f"{files[0]}: nothing in it matches {kept}")
    return count


def fetch(folder, downloads, download):
    """Everything into `folder`: bin, include, ucrt. `download` is that of bootstrap.py, which checks the SHA-256."""
    if not shutil.which("7z"):
        raise SystemExit("cl 19.00 comes in .msi and .cab files: install 7z (7-Zip or p7zip) to unpack them")
    folder.mkdir(parents=True, exist_ok=True)
    for number, (name, kept, sources) in enumerate(PACKAGES):
        files = []
        for url, digest in sources:
            path = downloads / f"{number}-{url.rpartition('/')[2]}"
            download(URL + url, path, digest)
            files.append(path)
        unpack(files, kept, folder / name)
