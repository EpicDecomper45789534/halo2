#!/usr/bin/env python3
"""Give the names of a rebuilt map the form that the compiler gives them.

The two Halo 1 programs of the MCC came without a map, and the names found for them are plain: _data_new. Their game code is C++,
so our objects have ?data_new@@YAPAUdata_array@@PBDFF@Z. This takes the mangled names from the objects of our source and writes
them to config/<build>/map.txt and symbols.txt. Names that our source does not have yet stay as they are.

  ninja 01.00.10.0621/sapien_pc_symbols; tools/mangle_map.py -v 0621/sapien

Run it again after a declaration has changed, and bootstrap.py after it.
"""

import argparse
import collections
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT), str(ROOT / "tools")]

MANGLED = re.compile(r"\?(\w+)@@[Y0-9]")
EXTERNAL, STATIC = 2, 3


def plain(name):
    """The name without its mangling, or None for those that have no plain form, like the variables of a function."""
    match = MANGLED.match(name)
    if match:
        return match[1]
    return name[1:] if re.fullmatch(r"_[A-Za-z_]\w*", name) else None


def collect(objects):
    """{(object or None, plain name): {mangled name}} of [(object, symbols)]. None is for names that every object can use."""
    defined, used = collections.defaultdict(set), collections.defaultdict(set)
    for name, symbols in objects:
        for symbol in symbols:
            if symbol is None or not MANGLED.match(symbol.name):
                continue
            key = plain(symbol.name)
            if symbol.storage == STATIC:
                defined[name, key].add(symbol.name)
            elif symbol.storage == EXTERNAL:
                (defined if symbol.section > 0 or symbol.value else used)[None, key].add(symbol.name)
    return {**used, **defined}


def rename(name, owner, names):
    """The mangled name of a symbol in the object `owner`, or None. Overloads have several: those are left alone."""
    key = plain(name)
    for place in (owner, None):
        found = names.get((place, key), ())
        if key and len(found) == 1:
            return next(iter(found))
    return None


def rewrite_map(text, names, cpp):
    """map.txt with the new names. `cpp` tells whether an object is C++."""
    lines, changed = [], 0
    for line in text.split("\n"):
        words = line.split()
        if len(words) >= 5 and re.fullmatch(r"[0-9a-f]{8}", words[0]) and ":" in words[3]:
            owner = words[3].split(":")[1]
            # The C runtime has functions with the names of our overloads for `real`: _cos is not ?cos@@YAMM@Z.
            library = words[3].startswith("library:")
            new = rename(words[4], owner, names) if cpp(owner) and not library else None
            if new and new != words[4]:
                line = re.sub(r"^((?:\S+\s+){4})\S+", lambda m: m[1] + new, line)
                changed += 1
        lines.append(line)
    return "\n".join(lines), changed


def rewrite_symbols(text, names, cpp):
    """The same for symbols.txt: `name = 0xADDRESS object.obj`."""
    lines, changed = [], 0
    for line in text.split("\n"):
        words = line.split()
        if len(words) >= 4 and words[1] == "=" and words[2].startswith("0x"):
            new = rename(words[0], words[3], names) if cpp(words[3]) else None
            if new and new != words[0]:
                line = new + line[len(words[0]):]
                changed += 1
        lines.append(line)
    return "\n".join(lines), changed


def main():
    import bootstrap
    from coff import Coff

    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("-v", "--version", required=True)
    args = parser.parse_args()
    bootstrap.select(args.version)
    config = bootstrap.load_json(bootstrap.CONFIG_DIR / "config.json")

    compiled, c_objects = [], set()
    for entry in bootstrap.load_json(bootstrap.CONFIG_DIR / "objects.json").values():
        for source, target in entry["objects"].items():
            name = Path(target).name
            if "/TC" in bootstrap.flags_for(config, bootstrap.cflags_of(config, entry, source)):
                c_objects.add(name)
            path = ROOT / bootstrap.OBJECT_DIR / (source.rsplit(".", 1)[0] + ".obj")
            if (ROOT / source).exists() and path.exists():
                compiled.append((name, Coff(path).symbols))
    names = collect(compiled)
    for (owner, key), found in sorted(names.items(), key=str):
        if len(found) > 1:
            print(f"{key}: {len(found)} declarations: {' '.join(sorted(found))}")

    for file, rewrite in (("map.txt", rewrite_map), ("symbols.txt", rewrite_symbols)):
        path = ROOT / bootstrap.CONFIG_DIR / file
        text, changed = rewrite(path.read_bytes().decode("latin1"), names, lambda name: name not in c_objects)
        if changed:
            path.write_bytes(text.encode("latin1"))
        print(f"{file}: {changed} names")


if __name__ == "__main__":
    main()
