# Halo 1

| Version | Folder in `config/` | Objects | Functions |
|---|---|--:|--:|
| `h1_1749_cachebeta` | `halo1_xbox_01.08.15.1749_Aug_15_2001_cachebeta` | 388 | 6,943 |
| `h1_2247_cachebeta` | `halo1_xbox_01.09.25.2247_Sep_25_2001_cachebeta` | 390 | 7,538 |
| `h1_2247_cache` | `halo1_xbox_01.09.25.2247_Sep_25_2001_cache` | 379 | 7,177 |
| `h1_2342_cachebeta` | `halo1_xbox_01.01.14.2342_Jan_14_2002_cachebeta` | 390 | 7,561 |
| `h1_0621_halo_cache` | `halo1_win32_01.00.10.0621_Nov_23_2020_halo_cache` | 443 | 10,448 |
| `h1_0621_sapien` | `halo1_win32_01.00.10.0621_Nov_23_2020_sapien` | 426 | 21,123 |

The first three came with their linker maps, which list static functions too. The two of Sep 25 are the same source with and without asserts, so
they share `versions/01.09.25.2247/source`: a file is right when it matches in both.

The build of Jan 14 2002 is an `.exe` with a `.pdb` and no map: see [below](#the-pdb-of-2342).

The last two are programs of the mod tools for the Master Chief Collection, with neither: see [below](#the-programs-of-the-mcc).

## Setting up

Put the `xbox` folder of Xbox SDK 3823 in `external_libraries/xdk_3823`, then copy the original files:

```shell
python bootstrap.py --orig "path/to/1749"    # 1749betaP.xbe, cachebeta.map
python bootstrap.py --orig "path/to/2247"    # cachebeta.xbe, cachebeta.map, cache.xbe, cache.map
python bootstrap.py --orig "path/to/2342"    # cachebeta.exe, cachebeta.pdb
python bootstrap.py --orig "path/to/h1_tags" # halo_cache_symbols.exe, sapien_symbols.exe
ninja
tools/match.py -v h1_2247_cache memory/circular_queue.c
```

## Which builds

A build is here when it has a map or a `.pdb` and was compiled object by object. With link-time code generation the compiler sees the whole
program at once, so there are no objects to compare. That leaves out the trial of Halo PC, 01.00.00.0578: its `.pdb` marks 501 objects as
compiled that way, and a third of its public functions take arguments in registers of the compiler's choice. In the Xbox builds only static
functions do, which this compiler also does within one object.

## The compiler

- **cl 13.00.9254**, by the Rich header. The builds of Sep 25 and Jan 14 were linked with SDK 3911, which is not available: the headers of 3823 take its place.
- **The code is C**, but for `main/d3d_intimacy.cpp`.
- **Asserts are written as in Halo 2**: `match_assert(THIS_FILE, line, expression)` with the original's line, see [matching.md](matching.md#asserts).
  `THIS_FILE` is a full path here, `"c:\\halo\\SOURCE\\memory\\circular_queue.c"`.
- **zlib and libtiff use `__FILE__` and `__LINE__`** for their allocations. `tools/cl.py` gives them the original's path with the flag `/source-root`.
- **Statement order shows** where statements do not depend on each other: see the two copies in `circular_queue_queue_data`.
- **A static function that does nothing without asserts** stays as `ret 4`: `circular_queue_verify` in the cache build.

## The .pdb of 2342

It is in the older format, "program database 2.00". `tools/pdb_map.py` reads from it what a map would say: the public names, and every piece of the
program with its size and object. The objects of the game have no debug symbols, so there are no types, parameters or line numbers of the game.

2,851 functions are static and have no name in it. 2,784 of them have one in `symbols.txt`: two are functions of our source, the others come from the map
of `h1_2247_cachebeta`, by comparing the code of each object's functions in order. Done with the public functions, whose names are known, that gave 4,627 right
names of 4,628. The remaining 67 are called `sub_XXXXXXXX` after their address.

The objects are the same 390 as on Sep 25, so the source paths are, too.

## The programs of the MCC

`halo_cache_symbols.exe` (the game) and `sapien_symbols.exe` (the level editor) are both build 01.00.10.0621 of Nov 23 2020 and share
`versions/01.00.10.0621/source`. So far that has zlib, libtiff, and `math` and `memory`, which came from 2342 and were corrected where the original differs.

**Compiler.** The Rich header names cl 19.00.24234, and 24245 for 10 objects of Sapien. Microsoft no longer offers the first. `bootstrap.py` gets
24245 from Microsoft's packages for Visual Studio 2019, which needs `7z`. The flags, with the evidence for each, are in the two `config.json`.
Sapien was built for Edit and Continue (`/ZI`), whose .pdb the compiler cannot write under wibo: `/d1ZI /d2ZI` give the same code without one.

**Names.** Both `map.txt` were rebuilt, with the evidence for each name on its line. In `h1_0621_halo_cache`

- the object of a function comes from the file names in its asserts. All functions of an object are in one piece, in the order of their names.
- its name comes from the source of 2247 and 2342 compiled with the flags of this program, and from the strings, calls and callers of the functions in
  the `.pdb` of the PC trial and of Halo Anniversary for the Xbox 360, always in that order of names. 6,928 of 10,448 functions have one.
- the two kinds of sources were also compared with each other: where both name a function, they agree on 97% to 99%, and on 89% to 95% for the
  weakest. Most of those are marked `maybe`.

`h1_0621_sapien` has the same functions with other stack frames, so 5,904 of its names come from there. For 2,118 more the line gives the address of the
same function in `h1_0621_halo_cache`, which has no name either. The rest is mostly the editor's own code and its templates.

**The source.** What differs from the Xbox builds:

- The game's `.c` files are C++ here, built with `/TP`: `fabs` of a `real` is the overload for `float`, a comparison gives a byte, and
  `rasterizer_transparent_geometry_get_groups2` lies before `..._get_groups`, as only their mangled names are ordered. zlib and libtiff are C.
- So the names in `map.txt` have to be mangled for the functions that have source. `tools/mangle_map.py -v h1_0621_halo_cache` takes them from the
  compiled objects. After new source or a changed declaration: `ninja`, this, `bootstrap.py`, `ninja`, for both versions.
- A failed assert has an `int 3` before `system_exit`. The game names its files `memory\crc.c`, Sapien `d:\p4\halo1\source\memory\crc.c`:
  `THIS_FILE` is defined for both, by `SAPIEN_BUILD`.
- Asserts have the original's line numbers. In Sapien's code the line is a variable of the function plus a distance, because of `/ZI`, so a function
  with asserts does not match there. It is right when it matches in `h1_0621_halo_cache`.
- `/RTC1` keeps the original names of some locals, those whose address is taken and those that may lack a value: they stand behind the function.
  Locals lie in the order of their declaration, so the frame gives that order, too.

**What is uncertain**

- The object of a function without a name is that of the function before it. At the end of an object it can belong to the next one.
- Functions with equal code, such as `ai_dispose` and others that do nothing, are told apart only by their place.
- C++ starts variables with the functions `h1_init_` and `h1s_init_`. Which object they belong to is not known.
- 2,385 functions of Sapien, `h1s_gltf_`, are taken for Microsoft's glTF-SDK because of their messages. The last ones can belong to `tool/error_geometry`.
- There are no headers of the Windows SDK and DirectX for this compiler here: the files of the rasterizer, sound and input and Sapien's own need them.

## Source paths

Asserts name about 300 files of each beta build. Most others come from the `.pdb` of the trial, which agrees with the asserts except where the PC
has a file of its own. libtiff and zlib were recognized by name. The folders of these 28 are guesses from their neighbours in the link order, which is by folder and then by name:

`collision_bsp_definitions`, `connected_geometry`, `contrail_definitions`, `data_compress`, `dialogue_definitions`, `editor_stubs`,
`effect_definitions`, `game_engine_list`, `HaloAutoTest`, `headers`, `hs_globals_external`, `hud_definitions`, `ima_adpcm`, `object_deleted_procs`,
`object_shadows`, `overhead_map`, `placeholder_definitions`, `projectile_definitions`, `rasterizer_xbox_errors`,
`rasterizer_xbox_vertex_shaders`, `render_detail_objects`, `render_media`, `shell_xbox`, `sound_aiff`, `sound_environment_definitions`,
`sound_preferences`, `spheroids`, `telnet_console`.

The least certain is `headers`, which has only a variable.

## zlib and libtiff

zlib is 1.1.3, libtiff that of 1992. Both came from Halo 2's folders in this repository (`tif_getimage.c` from Sep 15 2004, the rest from
May 3 2003), and every function that is here matches in all four builds. What is different in Halo 1:

- They use the game's own functions: `csmemcpy`, `csmemset`, `csstrlen` and, for memory, `debug_malloc` with file and line, or `system_malloc`
  without asserts. `zutil.h` and `tiffcompat.h` do that. Blank lines put those calls on the original's lines.
- `z_error` ends in `display_assert`, and `zlibVersion` and `zError` have their usual names.
- `TIFFFieldWithTag` still ends in `exit(-1)`, and `TIFFBufferSetup` does not set `TIFF_MYBUFFER`.

In the programs of the MCC they are different again:

- zlib is 1.2.11, unchanged. Every function of it that has a name matches in `h1_0621_halo_cache`.
- libtiff calls the C runtime itself, has its asserts, and does not include `<io.h>` and `<stdlib.h>`: `exit` and `_close` are called without a declaration.

## What is open

- `symbols.txt` names the static variables of the files that have source. The others are still called `data_XXXXXXXX`.
