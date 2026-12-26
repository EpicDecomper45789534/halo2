# Halo 1

| Version | Folder in `config/` | Objects | Functions |
|---|---|--:|--:|
| `h1_1749_cachebeta` | `halo1_xbox_01.08.15.1749_Aug_15_2001_cachebeta` | 388 | 6,943 |
| `h1_2247_cachebeta` | `halo1_xbox_01.09.25.2247_Sep_25_2001_cachebeta` | 390 | 7,538 |
| `h1_2247_cache` | `halo1_xbox_01.09.25.2247_Sep_25_2001_cache` | 379 | 7,177 |
| `h1_2342_cachebeta` | `halo1_xbox_01.01.14.2342_Jan_14_2002_cachebeta` | 390 | 7,561 |

The first three came with their linker maps, which list static functions too. The two of Sep 25 are the same source with and without asserts, so
they share `versions/01.09.25.2247/source`: a file is right when it matches in both.

The build of Jan 14 2002 is an `.exe` with a `.pdb` and no map: see [below](#the-pdb-of-2342).

## Setting up

Put the `xbox` folder of Xbox SDK 3823 in `external_libraries/xdk_3823`, then copy the original files:

```shell
python bootstrap.py --orig "path/to/1749"    # 1749betaP.xbe, cachebeta.map
python bootstrap.py --orig "path/to/2247"    # cachebeta.xbe, cachebeta.map, cache.xbe, cache.map
python bootstrap.py --orig "path/to/2342"    # cachebeta.exe, cachebeta.pdb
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

## What is open

- `symbols.txt` names the static variables of the files that have source. The others are still called `data_XXXXXXXX`.
- Of the libraries, `gzio.c` and `tif_fax3`, `tif_next`, `tif_print`, `tif_thunder` and `tif_version` have no source yet.
