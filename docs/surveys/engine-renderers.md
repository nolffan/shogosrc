# Survey of the Shogo engine-side DLLs: compilers, ranges, modules, interfaces

This report is a survey only. It does not change a file in `src/`, `build/`,
`progress/` or `ext/`. All work files are in `out/engine/survey-ren/`.

The binaries are in `out/reference/`:

| binary | link date | internal name |
|---|---|---|
| soft.ren | 1999-03-01 | `Soft.ren` |
| d3d.ren | 1999-03-09 | `d3drender.DLL` |
| SoftSnd.dll | 1998-12-04 | — |
| cdaudio.dll | 1998-10-08 | — |
| ima.dll | 1998-10-08 | — |
| Launch.dll | 1998-09-13 | — |

## 1. Results in one table

| binary | compiler of the app code | other objects | proof |
|---|---|---|---|
| d3d.ren | **icl-2.4** (P98012), `/O1` (also `/O1 /Oi-`) | StdLith `struct_bank.obj`: **msvc-6.00-8168-c1xx7307** (hybrid) or VC6, `/O2`. Intel libm of icl-2.4. libcmt. | 6 of 6 test functions byte-identical with icl-2.4. 0 of 6 with icl-4.0, VC5, hybrid. 5 of 5 struct_bank functions identical with hybrid/VC6 `/O2`. The modf of the icl-2.4 libm is byte-identical at 0x10033bd0. |
| soft.ren | **An Intel compiler that we do not hold** (a different 2.x build or 3.0). Nearest held: icl-2.4 `/O2` (`/G6`). | StdLith `struct_bank.obj`: **msvc-5.00-7303** (VC5 SP3) `/O2`. Intel libm (1996 SCCS idents, a variant we do not hold). libcmt. | 2 of 6 identical with icl-2.4 `/O2`, others near. 0 with icl-4.0/4.5 (1 with 4.5). The code is byte-identical to Blood II `SOFT.REN`. 5 of 6 struct_bank functions identical with VC5, 1 near. |
| SoftSnd.dll | **msvc-5.00** (VC5; SP3 by date) | DSndMgr library (`D:\proj\DSndMgr\DSNDMGR.CPP`), StdLith struct_bank, libcmt | 3 of 3 identical with VC5. The Rich header has no 8168 row. |
| cdaudio.dll | **msvc-5.00** (VC5; SP3 by date) | CRedMgr (lithshared redmgr), MFC 4.2 static (`nafxcw`, VC5 SP3), libcmt | 2 of 2 identical with VC5. Not identical with VC6/hybrid/icl. |
| ima.dll | **msvc-5.00** (VC5; SP3 by date) | libcmt; IMA 2.5 import libraries | 1 of 2 identical with VC5 (only VC5). The file is the same file as Blood II `IMA.DLL`. |
| Launch.dll | **msvc-5.00** (VC5; SP3 by date) | libcmt (Release) | 4 of 4 RezFind functions identical with VC5. VC6/hybrid fail (shared epilogue). icl fails. |

The engine side therefore uses three compilers:

* The Intel compiler for the two renderers (`icl-2.4` for d3d.ren, an
  unknown Intel build for soft.ren).
* VC5 for the small DLLs.
* The hybrid (or VC6) only for the one StdLith object in d3d.ren.

## 2. Method

1. Rich header. VC5 `cl` 11.00 and Intel `icl` write no `@comp.id` rows with
   a build number. The VC6 back end writes 8168 rows. The hybrid writes "C"
   rows (id 0x0a) with 8168 for each `.cpp`. Thus a binary without 8168
   rows has no VC6 back-end object.
2. Sections. The section `.data1` is Intel compiler output (float
   constants). The section `CONST` comes from the Intel libm MASM objects
   `f_sin`/`f_cos` (TBYTE 2*pi constants for the `fprem1` reduction).
3. Code shape (`scripts/classify.py`, `soft-classify.txt`,
   `d3d-classify.txt`):
   * icl: `lea` fill (`8d 76 00`, `8d b4 26 ..`, `8d bc 27 ..`), pushes in
     `edi, esi, ebp, ebx` order, register saves with `mov [esp+n],reg`,
     `mov [esp],eax` for arguments, much `fxch`.
   * MSVC: `sub esp` first, then `push ebx, ebp, esi, edi`, `nop`/`int3`
     fill.
   * VC6 back end compared with VC5: one merged stack cleanup for two
     calls, shared epilogues.
4. Compile proof. We wrote small functions in C/C++ from the disassembly
   (`t/*.cpp`). We compiled each with each candidate in the
   `shogosrc-build` container (`scripts/dk.sh`, under
   `flock out/one.lock`). Then we compared each with
   `python3 ext/tools/fndiff.py <addr> <obj> <symbol> --image=out/reference/<image>`
   (`scripts/grid.sh` runs the grid).
5. Library scan. `libscan-v5.txt` has the libcmt / nafxcw hits. The libm
   members of icl-2.4 are extracted in `lib/icl24-*`.
6. Blood II comparison (`~/src/blood2src/out/reference/`).

The candidates were: `msvc-5.00-7303` (`cl5`), `msvc-5.00-7022` (`cl5rtm`),
`msvc-5.00-7153` (`cl5sp2`), `msvc-6.00-8168` (`cl6`),
`msvc-6.00-8168-c1xx7307` (hybrid, `clh`), `icl-2.4` with `-Qvc5`
(`icl24`), `icl-4.0` (`icl40`), `icl-4.5` (`icl45`).

## 3. Compiler proof for each binary

### 3.1 d3d.ren — icl-2.4

Test source: `t/d3dfn.cpp`.

| address | function | icl-2.4 /O1 | icl-2.4 /O2 | icl-4.0 (all flags) | VC5 | hybrid |
|---|---|---|---|---|---|---|
| 0x10010150 | `dalloc` | SAME | diff | diff | diff | diff |
| 0x10010190 | `dalloc_z` | SAME | diff | diff | diff | diff |
| 0x100101e0 | `dfree` | SAME | SAME | diff | diff | diff |
| 0x10010390 | `MyStrUpr` (calls `strlen`) | SAME | diff | diff | diff | diff |
| 0x100103e0 | `CountBits` (WORD counters) | SAME | diff | diff | diff | diff |
| 0x1000fba0 | `FreeModeList` (export) | SAME | SAME | diff | diff | diff |

* `/O1 /Oi-` also gives 6 of 6. The `strlen` call in `MyStrUpr` shows that
  intrinsic functions are off. Thus the flag is `/O1` or `/O1 /Oi-`.
* `classify.py` finds the icl shape in all of 0x10001000..0x100338c0.
* The libm: the icl-2.4 `modf` member is byte-identical at 0x10033bd0. The
  icl-4.0 `modf` is not.
* Note: the NOLF d3d.ren is icl 4.0. Shogo uses the older compiler.

The one 8168 "C" Rich row is the StdLith `struct_bank.obj`
(0x100338e0..0x10033a10). Test source: `t/sbank.cpp` (copy of
`nolfsrc/src/lithshared/stdlith/struct_bank.cpp`, with `dalloc`/`dfree`).

| address | function | hybrid /O2 | VC6 /O2 | VC5 /O2 |
|---|---|---|---|---|
| 0x100338e0 | `sb_Init` | SAME | SAME | SAME |
| 0x10033930 | `sb_Init2` | SAME | SAME | diff (VC5 does not merge `add esp,0x14`) |
| 0x10033960 | `sb_Term2` | SAME | SAME | SAME |
| 0x100339a0 | `sb_Term` | SAME | SAME | SAME |
| 0x100339b0 | `sb_AllocateNewStructPage` | SAME | SAME | SAME |

The Rich row has the hybrid "C" tag. Thus the object is a hybrid build. This
agrees with the game DLLs (`progress/COMPILERS.md`). Plain VC6 gives the
same bytes for these functions.

### 3.2 soft.ren — an Intel build that we do not hold

Test source: `t/softfn.cpp`.

| address | function | icl-2.4 /O2 | icl-2.4 /O2 /G6 | icl-4.0 | icl-4.5 /O2 | VC5 / hybrid |
|---|---|---|---|---|---|---|
| 0x10004bc0 | `dfree` | SAME | SAME | diff | diff | diff |
| 0x10004410 | `FreeModeList` (export) | SAME (loop-align `lea`) | SAME | diff | SAME | diff |
| 0x10004b40 | `dalloc` | diff: retail loads `[eax+0x20]` early, `call [eax+0x20]` | diff | diff | diff | diff |
| 0x10004b70 | `dalloc_z` | near | near | diff | diff | diff |
| 0x10004d90 | `MyStrUpr` | diff | near (`movsx` against `shl`/`sar`) | diff | diff | diff |
| 0x10004df0 | `CountBits` | diff: retail counts -32..0 with `inc`/`jne` | diff | diff | diff | diff |

* The code shape is Intel in all of the app range (`.data1`, `CONST`,
  `lea` fill, push order).
* The libm has the same 1996 SCCS idents as the icl-2.4 libm
  (`floor.c 1.3.6.1 08/01/96`, `modf.c 1.2.6.1`, `support.c 1.3.6.1`). But
  `modf` has different code: `xor eax` / `fsubr` (retail) against
  `mov al` / `fchs` (icl-2.4). The icl-4.0 libm has
  `1.4.7.1 08/28/98`.
* Blood II `SOFT.REN` and `D3D.REN` have the same libm variant.
* `.text`, `.data`, `.data1`, `CONST`, `.rsrc`, `.reloc` of soft.ren are
  byte-identical to Blood II `SOFT.REN` (1999-02-24). Only 3 bytes of
  `.rdata` are different (time stamps). Thus Shogo's soft.ren is a relink
  of the Blood II renderer objects.
* Conclusion: an Intel compiler build earlier than 2.4 P98012 (or 3.0). We
  do not hold it. The nearest held compiler is icl-2.4 `/O2` (`/G6`).

The StdLith `struct_bank.obj` in soft.ren (0x100284c0..0x10028630) is VC5:

| address | function | VC5 /O2 | hybrid / VC6 |
|---|---|---|---|
| 0x100284c0 | `sb_Init` | SAME | SAME |
| 0x10028510 | `sb_Init2` | SAME | diff (merged cleanup) |
| 0x10028540 | `sb_FreeAll` | SAME | — |
| 0x10028580 | `sb_Term2` | SAME | SAME |
| 0x100285c0 | `sb_Term` | SAME | SAME |
| 0x100285d0 | `sb_AllocateNewStructPage` | near (`imul` operand order; `t/sbank2.cpp` did not fix it) | — |

### 3.3 SoftSnd.dll — VC5

Test source: `t/sndfn.cpp`.

| address | function | VC5 7303 / 7153 / 7022 | VC6 / hybrid | icl-2.4 |
|---|---|---|---|---|
| 0x10003680 | `CSndMgr::RemoveInstance` | SAME | SAME | diff |
| 0x10003700 | `CSndMgr::FreeAllSamples` | SAME | SAME | diff |
| 0x10002fb0 | `CalcBufferSize` | SAME | SAME | diff |

These functions are too simple to separate VC5 from VC6. The Rich header has
no 8168 row. Thus no object comes from the VC6 back end, and the compiler is
VC5. The struct_bank copy (0x1000eac0..0x1000ebf0) has the same function
sizes as the VC5 copy in soft.ren.

### 3.4 cdaudio.dll — VC5

Test source: `t/musfn.cpp`.

| address | function | VC5 (all 3) | VC6 / hybrid | icl-2.4 |
|---|---|---|---|---|
| 0x10001180 | `cdaudio_Term` | SAME | near / diff | diff |
| 0x10001220 | `cdaudio_Init` | SAME | near / diff | diff |

MFC 4.2 is linked static (`42s` class names). `libscan` finds 347 VC5 SP3
`nafxcw` members.

### 3.5 ima.dll — VC5

| address | function | VC5 (all 3) | VC6 / hybrid / icl |
|---|---|---|---|
| 0x100012a0 | `ima_InitInstruments` | SAME | diff |
| 0x10001280 | `ima_SetDataDirectory` | diff (source shape not found) | diff |

ima.dll is the same file as Blood II `IMA.DLL` (`cmp` equal).

### 3.6 Launch.dll — VC5

Test source: `t/rezfind.cpp` (copy of `src/Shogo/Launcher/RezFind.cpp`).

| address | function | VC5 (all 3) | VC6 / hybrid | icl-2.4 |
|---|---|---|---|---|
| 0x10001a80 | `FindRezFiles` | SAME | diff (shared epilogue, merged `add esp`) | diff |
| 0x10001c10 | `GetGameRezFile` | SAME | SAME | diff |
| 0x10001c20 | `GetSoundRezFile` | SAME | SAME | diff |
| 0x10001c30 | `ExistRezFile` | SAME | SAME | diff |
| 0x10001c90 | `ExistRezDir` | SAME | SAME | diff |

Launch.dll is a Release build (151 libcmt hits). The Blood II `LAUNCH.DLL`
is a Debug build.

### 3.7 VC5 service pack

The tests do not separate 7022, 7153 and 7303: all three give the same
bytes. The link dates (1998-09 .. 1998-12), the linker version and the
`cvtres` version agree with SP3 (7303). Use `msvc-5.00-7303`.

## 4. Ranges (app code and libraries)

### 4.1 soft.ren (.text 0x10001000..0x10033006)

| range | contents |
|---|---|
| 0x10001000..0x100284b0 | app (Intel) |
| 0x100284b0..0x100284bc | `ddraw.lib` import thunks |
| 0x100284c0..0x10028630 | StdLith `struct_bank.obj` (VC5) |
| 0x10028630..0x10028810 | Intel libm: `floor` 0x10028630, `ceil` 0x100286d0, `sin` 0x100286f0, `cos` 0x10028720 (MASM, uses `CONST`), `modf` 0x10028750 |
| 0x10028810..0x10033006 | libcmt: `operator new` 0x10028810, `operator delete` 0x10028820, `_fpmath` 0x10028830, `malloc` 0x100288a0, ... |

`progress/targets.py` now says app to 0x100288c0. The correct app end is
**0x100284b0**.

### 4.2 d3d.ren (.text 0x10001000..0x1003d3f0)

| range | contents |
|---|---|
| 0x10001000..0x100338c0 | app (icl-2.4) |
| 0x100338c0..0x100338cc | `ddraw.lib` import thunks |
| 0x100338d0..0x100338de | `operator delete` (14 bytes, calls `free`). It is a libcmt member pulled early (the same bytes as the libcmt `delete` of soft.ren). |
| 0x100338e0..0x10033a10 | StdLith `struct_bank.obj` (hybrid) |
| 0x10033a10..0x10033cb0 | Intel libm (icl-2.4): `floor` 0x10033a10, `sqrt` 0x10033ac0, `sin` 0x10033b70, `cos` 0x10033ba0, `modf` 0x10033bd0, support 0x10033c80/0x10033c90/0x10033ca0 (`CONST` 0x3c bytes) |
| 0x10033cb0..0x1003d3f0 | libcmt: `_chkstk` 0x10033cb0, `operator new` 0x10033ce0, `_fpmath` 0x10033cf0, ... |

`progress/targets.py` now says app to 0x100340a0. The correct app end is
**0x100338c0**.

### 4.3 SoftSnd.dll

| range | contents |
|---|---|
| 0x10001000..0x10003b40 | app (VC5) |
| 0x10003b40..0x1000eabc | libcmt, run 1 |
| 0x1000eac0..0x1000ebf0 | StdLith `struct_bank.obj` |
| 0x1000ebf0..0x10010cf0 | DSndMgr library (`DSNDMGR.CPP`: `CDirectSoundMgr`, `CDirectSoundMgrStreamThread`, DSERR text table, error trace at 0x100109a0 with `"%s, line %i"`) |
| 0x10010cf0..0x10012b45 | libcmt, run 2 (pulled by DSndMgr: `log.obj`, ...) |

The targets.py app end 0x10003b40 is correct.

### 4.4 cdaudio.dll

| range | contents |
|---|---|
| 0x10001000..0x10001cdc | app (VC5). 0x10001c00 is a destructor with EH; 0x10001cc0 is a scalar deleting destructor. |
| 0x10001cdc..0x10002250 | MFC, part 1 (packed functions) |
| 0x10002250..0x100095b3 | libcmt |
| 0x100095c0..0x10009b80 | CRedMgr library (lithshared `redmgr`, MCI; `"CRedMgr::Init MCI_SET"`; `SetVolume` near 0x10009b40) |
| 0x10009b80..0x10009ba4 | import thunks |
| 0x10009ba4..0x10012516 | MFC (`nafxcw`) |

`progress/targets.py` now says app to 0x10001e00. The correct app end is
**0x10001cdc**.

### 4.5 ima.dll

| range | contents |
|---|---|
| 0x10001000..0x10002cb0 | app (VC5) |
| 0x10002cb0..end | libcmt (from `_onexit`) |

The targets.py app end is correct.

### 4.6 Launch.dll

| range | contents |
|---|---|
| 0x10001000..0x10001fc0 | app (VC5): cdcheck, launch, RezFind |
| 0x10001fc0..end | libcmt (from `trnsctrl`) |

The targets.py app end is correct.

## 5. Source modules

### 5.1 Renderers (soft.ren, d3d.ren)

The two renderers share one "renderer common" layer. The same strings and
the same functions are in the two DLLs:

* The memory functions `dalloc`, `dalloc_z`, `dfree` with
  `"d3drender.dll: out of memory"` (also in soft.ren). NOLF:
  `d3dmid.cpp`, `d3dr3a.cpp`, `d3dr5b.cpp` (the same string).
* `MyStrUpr`, `CountBits`, the console-variable table (`DrawGuns`,
  `WarbleSpeed`, `FixTJunc`, ..., `LightmapsOnly`). NOLF: `big21f90.cpp`
  (the console-variable table, one function).
* The DirectDraw enumeration (`"DDRAW.DLL"`, `"DirectDrawEnumerateExA"`,
  `"DirectDrawEnumerateExA failed"`): soft.ren 0x10007660, d3d.ren
  0x1002a000. NOLF: `d3dr3b.cpp`.
* The exports and the Init/Term (`"nullrender"`, `"LPDIRECTDRAW"`,
  `"BACKBUFFER"`, `"Can't find hardware device: %s"`,
  `"Using Direct3D Device"`): soft.ren 0x10003f30..0x10004b40, d3d.ren
  0x1000f710..0x10010150. NOLF: `w26_10020fd0_osoiqip.cpp` (the
  "init TU": `GetSupportedModes`, `FreeModeList`, `RenderDLLSetup`, Init,
  Term) and `d3d.cpp`.
* The surface/blit family (`"Warning: drawing a nonoptimized surface while
  in 3D mode."`): soft.ren 0x10005214, d3d.ren 0x10016614. NOLF:
  `d3dblit.cpp`.

d3d.ren only (strings, in address order):

| d3d.ren address | evidence | NOLF counterpart |
|---|---|---|
| 0x10011d19 | `"Texture changes: %d"`, `"World Polies Drawn: %d"` (frame statistics) | `w28_100256d0_qipni.cpp` (frame draw) |
| 0x10013240 | `"Error changing gamma (0x%x)"` | `w38_100322c0_qip.cpp` (gamma ramp) |
| 0x10013850 | device caps dump (`"Driver: %s"`, `"VendorID"`) | `w38_100322c0_qip.cpp` (read device caps) |
| 0x100142f0 | `"PERMEDIA 2 DETECTED"`, `"POWERVR DETECTED"` | `w31_10032a00_qip.cpp` (chipset workarounds) |
| 0x10014530 | `LISTDEVICES`, `LISTTEXTUREFORMATS`, `LISTDEVICECAPS`, `FREETEXTURES` (RenderCommand) | `w38_100322c0_qip.cpp`, `w26_10031e10.cpp` |
| 0x10014710 | `"unable to create lightmap pages"` | `w13_1006c6e0_osoiqip.cpp` |
| 0x10014780 | `"USING DIRECT3D REFERENCE RASTERIZER"`, `"Using 2 pass lightmapping."` (device bring-up) | `w38_100322c0_qip.cpp` (`big331e0`) |
| 0x10016c30..0x10016e60 | `DDPF_*` names, pixel format print | — (not in NOLF) |
| 0x10017ab0..0x10019c80 | `"Uploading a (%dx%d) texture"`, texture create/upload, `"Selected 8 bit texture format."`, `"HD to system ticks"` | `w6_10039730_qip.cpp` (RTexture free/bind) |
| 0x1002ac54..0x1002ae30 | `"Unable to create (%dx%d) lightmap page."`, `"Lightmaps paged in %.1f seconds."` | `w13_1006c6e0_osoiqip.cpp` |

soft.ren only: palette lookups (`"Created palette lookup %d in %lu
ticks."` 0x10025900), the dither table (0x10026eb0), the display setup
(`"Tripple buffering enabled!"`, `"DirectDrawCreate failed."` 0x100240d0),
and the span/rasteriser code with C++ EH frames (0x100077b0..0x10009d90).
NOLF has no software renderer. The counterpart is Blood II `SOFT.REN`
(identical code).

The `.data1` constant pool of an icl object restarts for each object. The
script `scripts/data1seg.py` cuts `.data1` where a constant repeats. It
gives about 70 groups for soft.ren. This is an upper bound for the number of
icl objects, not a proof of the file boundaries. The files
`soft-fnmap.txt`, `d3d-fnmap.txt` (strings, calls, imports for each
function) and `soft-datarefs.txt`, `d3d-datarefs.txt` (`.data1`/`.data`/
`.bss` for each function) are the base for a full file map. A full file map
is not part of this survey.

The NOLF file names in `nolfsrc/src/engine/d3d` are invented (`w*_<addr>`).
The NOLF d3d.ren is a later, larger code base (DX7, icl 4.0). Use the NOLF
files for names and structures, not for file boundaries.

### 5.2 SoftSnd.dll

| file (guess) | range | contents |
|---|---|---|
| softsnd.cpp (app) | 0x10001000..0x10003b40 | `SoundDLLSetup` 0x10001170, wrappers 0x100011f0..0x100019f0 to a sound manager object at 0x10018eb0 and the DSndMgr object at 0x10018f18; `CSndMgr` (`RemoveInstance`, `FreeAllSamples`), `CalcBufferSize` |
| struct_bank.cpp (StdLith) | 0x1000eac0..0x1000ebf0 | |
| DSNDMGR.CPP (library) | 0x1000ebf0..0x10010cf0 | `CDirectSoundMgr` |

There is no NOLF counterpart (NOLF uses the Miles sound DLL). Blood II
ships a later SoftSnd.

### 5.3 cdaudio.dll

| file | range | counterpart |
|---|---|---|
| cdaudio.cpp | 0x10001000..0x10001cdc | `avp2src/src/engine/cdaudio/cdaudio.cpp` (a descendant: `MusicDLLSetup`, `cdaudio_Init`, `cdaudio_Term`, window and WndProc) |
| redmgr.cpp (lithshared) | 0x100095c0..0x10009b80 | `CRedMgr` in lithshared |

### 5.4 ima.dll

One app file (`ima.cpp`): `MusicDLLSetup` 0x100010e0, the IMA manager
(object at 0x100105a0, list at 0x10010590), `ima_SetDataDirectory`
0x10001280, `ima_InitInstruments` 0x100012a0. It uses IMUSIC25
(`_LoadStyleFile@12`, `_LoadSectionFile@12`, `_AllocAAEngine2@8`) and
MSYNTH25 (`SynthesizerSimpleInit`). Counterpart: Blood II `IMA.DLL` (the
same file).

### 5.5 Launch.dll

| file | range | counterpart |
|---|---|---|
| cdcheck.cpp | 0x10001000..0x100012d0 (CD check 0x10001000, `FindCd` 0x100010d0, `ExistFile` with `OpenFile` 0x100010e0) | `src/Shogo/Launcher/cdcheck.cpp`, `avp2src/src/launch/cdcheck.cpp` |
| launch.cpp | 0x100012d0..0x10001a80 (`GetLithTechCommandLine`, 1400 bytes) | `avp2src/src/launch/launch.cpp` |
| RezFind.cpp | 0x10001a80..0x10001fc0 | `src/Shogo/Launcher/RezFind.cpp` (compiles byte-identical), `avp2src/src/launch/RezFind.cpp` |

## 6. Exports and interfaces

### 6.1 Renderers

| export | soft.ren | d3d.ren |
|---|---|---|
| `GetSupportedModes` | 0x100042f0 | 0x1000fab0 |
| `FreeModeList` | 0x10004410 | 0x1000fba0 |
| `RenderDLLSetup` | 0x10004440 | 0x1000fbd0 |

* `RMode` list: `m_pNext` is at +0x1a0.
* `RenderDLLSetup(RenderStruct*)` keeps the pointer in a global (soft.ren
  0x1003bb64, d3d.ren 0x10045c84). Then it writes 34 function pointers into
  slots +0x50..+0xd4. The NOLF RenderDLLSetup writes 37 slots
  +0x6c..+0xfc. Thus the Shogo `RenderStruct` is smaller.
* Fields that the DLL reads: +0x1c, +0x24, +0x28 (console variables),
  +0x20 (`ConsolePrint`).
* The slot tables are in `slots-soft.ren.txt` and `slots-d3d.ren.txt`.
  Known slots (by strings): +0x50 Init (`"Can't find hardware device"`),
  +0x54 Term, +0x94 RenderCommand (`LISTDEVICES`), +0x98 GetRenderObject
  (`"LPDIRECTDRAW"`, `"BACKBUFFER"`). The NOLF names (`d3d.cpp`, slot list)
  give names for the other slots. The order of the other slots is not the
  same as NOLF. Thus each name must be confirmed from the engine side.
* soft.ren puts the same function (0x100142a0) in +0xa0 and +0xbc, and the
  same function (0x10027c00) in +0x94 and +0xc0. These are empty functions
  for features that the software renderer does not have.
* No header in `src/Shogo/AppHeaders` defines `RenderStruct`. It must come
  from the engine (lithtech.exe) side.

### 6.2 SoftSnd.dll

`SoundDLLSetup` 0x10001170 fills 17 function pointers (0x44 bytes).
Imports: `DSOUND!DirectSoundCreate`, `WINMM!timeGetTime`,
`USER32!MessageBeep`, `USER32!MessageBoxA`.

### 6.3 cdaudio.dll and ima.dll

The two export `MusicDLLSetup` at 0x100010e0. It fills an `SMusicMgr`:
22 function pointers 0x00..0x54 (ima). Then `ConsolePrint` at +0x58,
`m_bValid` +0x5c, `m_bEnabled` +0x5d, `m_hWnd` +0x60, `m_hInstance` +0x64,
`m_ulCaps` +0x68. The AVP2 `cdaudio.cpp` has the later form of the same
interface.

### 6.4 Launch.dll

`GetLithTechCommandLine` 0x100012d0. It reads the registry
(`RegQueryValueExA`, `RegCreateKeyExA`, `RegCloseKey`; key
`Monolith Productions`, value `CdRom Drive`). It builds the command line
with `wsprintfA` (`"%c:\GAME\SHOGO.EXE"`, `+Disable*`/`+Enable*` options,
`shogo.rez`, `sound.rez`, `shogop.rez`, `"%c:\data\shogo.rez"`).

## 7. Open points

1. soft.ren: we do not hold its Intel compiler. Options: find an older icl
   2.x/3.0 build, or treat soft.ren as a binary that we take from Blood II
   (its code is identical). The best held compiler is icl-2.4 `/O2 /G6`.
2. soft.ren `sb_AllocateNewStructPage` (0x100285d0): near (`imul` operand
   order). The other 5 struct_bank functions are identical.
3. ima.dll `ima_SetDataDirectory` (0x10001280): the source shape is not
   found. VC5 is still the compiler (the other function is identical).
4. d3d.ren `operator delete` at 0x100338d0: it is before struct_bank, not
   in the libcmt run. Possible cause: an app object references it first,
   so the linker pulls it early. The link order must make this again.
5. The VC5 service pack is not proved by code. Use 7303 (SP3).
6. The file map of the two renderers is a first cut (by strings). A full
   map needs the `.data1` groups and the call graph (the files listed in
   5.1).
7. `progress/targets.py` app ends to change: soft.ren 0x100288c0 ->
   0x100284b0; d3d.ren 0x100340a0 -> 0x100338c0; cdaudio.dll 0x10001e00 ->
   0x10001cdc. The other three are correct.

## 8. Work files

| file | contents |
|---|---|
| `scripts/dk.sh` | docker runner (`flock out/one.lock`, image `shogosrc-build`, repo at `/repo`, Wine prefix `out/engine/survey-ren/wine`), with the compiler functions `cl5`, `cl5rtm`, `cl5sp2`, `cl6`, `clh`, `icl24`, `icl40`, `icl45` |
| `scripts/icl24.cfg` | `-Qvc5` |
| `scripts/grid.sh` | fndiff grid (objects × functions) |
| `scripts/classify.py`, `scripts/pad.py`, `scripts/gaps.py` | code shape and fill |
| `scripts/seccmp.py` | section compare of two PE files |
| `scripts/fnstrings.py`, `scripts/datarefs.py`, `scripts/data1seg.py` | strings / calls / data for each function, `.data1` groups |
| `t/*.cpp`, `t/*.obj` | test sources and objects |
| `libscan-v5.txt`, `imports.txt`, `strings-*.txt` | library scan, imports, strings |
| `soft-classify.txt`, `d3d-classify.txt`, `*-fnmap.txt`, `*-datarefs.txt`, `slots-*.txt` | per-function tables |
| `lib/icl24-*` | the icl-2.4 libm members |
