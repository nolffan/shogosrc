# What built each binary

This file gives the toolchain of each retail binary of Shogo 2.2. The
evidence is the Rich header of each image (`ext/tools/richhdr.py`), the
`@comp.id` of the libraries that the images link (`ext/tools/compid.py`),
and which runtime library `ext/tools/libscan.py` finds in the images. The
toolchains are in `ext/toolchains/` (`ext/toolchains/README.md`).

A Rich header row is a tool, its build number and a count of objects.
Visual C++ 5.0's compiler (cl 11.00) writes no `@comp.id` into its
objects. Thus its objects, and the objects of VC5's libraries, are the
row "id 0x00, build 0".

## Summary

| Binary | Link time (UTC) | Compiler (Rich header) | Linker | Toolchain | Status |
|---|---|---|---|---|---|
| `Client.exe` | 1999-03-05 15:13 | no `@comp.id` ×377; cl 12.00.8168 "C" ×130 | 5.10 (no row) | the hybrid (`msvc-6.00-8168-c1xx7307`), `/O2`, no `/GX` | Shown: 10 test functions (`docs/surveys/engine-client-server.md`) |
| `server.dll` | 1999-03-05 15:30 | no `@comp.id` ×338; cl 12.00.8168 "C" ×88 | 5.10; `.exp` row 7287 | the hybrid, `/O1`, no `/GX` | Shown: the test functions (`docs/surveys/engine-client-server.md`) |
| `d3d.ren` | 1999-03-09 16:56 | no `@comp.id` ×260; cl 12.00.8168 "C" ×1 | 5.10; `.exp` row 7287 | Intel C/C++ 2.4 (`icl-2.4`) `/O1`; StdLith's `struct_bank.obj` the hybrid (the 8168 row) | Shown: 6 test functions (`docs/surveys/engine-renderers.md`) |
| `soft.ren` | 1999-03-01 22:44 | no `@comp.id` ×276 | 5.10; `.exp` row 7287 | Intel C/C++ 3.0 (`icl-3.0`, build 98309) `/O2`, its `libm.lib`; `struct_bank.obj` VC5 | Shown: 4 of 6 test functions, a fifth with an `int` counter; `MyStrUpr` differs in one `lea` form (perhaps an earlier 3.0 build). The code is Blood II's `SOFT.REN` |
| `SoftSnd.dll` | 1998-12-04 00:29 | no `@comp.id` ×262 | 5.10; `.exp` row 7287 | `msvc-5.00-7303` | Provisional |
| `cdaudio.dll` | 1998-10-08 09:12 | no `@comp.id` ×579 (with MFC 4.2) | 5.10; `.exp` row 7287 | `msvc-5.00-7303` with its MFC | Provisional |
| `ima.dll` | 1998-10-08 09:11 | no `@comp.id` ×189 | 5.10; `.exp` row 7287 | `msvc-5.00-7303` | Provisional |
| `Launch.dll` | 1998-09-13 02:30 | no `@comp.id` ×188 | 5.10; `.exp` row 7287 | `msvc-5.00-7303` | Proven: all code bytes the same as retail |
| `DE_Msg.dll` | 1999-01-06 22:21 | no `@comp.id` ×92 | 5.10 (no row) | `msvc-5.00-7303` | Provisional |
| `Shogo.exe` | 1999-02-24 19:04 | no `@comp.id` ×681 (with MFC 4.2) | 5.10 (no row) | `msvc-5.00-7303` with its MFC; Monolith's `RegMgr32` library VC 4.x (`msvc-4.20-6166`, below) | Shown: every application function at object level |
| `ShogoSrv.exe` | 1999-02-06 23:29 | no `@comp.id` ×889 (with MFC 4.2) | 5.10 (no row) | `msvc-5.00-7303` with its MFC | Provisional |
| `CShell.dll` | 1999-03-09 16:54 | no `@comp.id` ×326; cl 12.00.8168 "C" ×89 | 5.10; `.exp` row 7287 | the hybrid (`msvc-6.00-8168-c1xx7307`), `msvc-5.00-7303`'s headers and runtime | Proven: all sections the same as retail |
| `Object.lto` | 1999-03-09 17:34 | no `@comp.id` ×219; cl 12.00.8168 "C" ×129 | 5.10; `.exp` row 7287 | the hybrid (`msvc-6.00-8168-c1xx7307`), `msvc-5.00-7303`'s headers and runtime | Proven: all sections the same as retail |
| `CRes.dll` | 1999-03-05 15:13 | no `@comp.id` ×90; cl 12.00.8168 "C" ×1 | 5.10 (no row) | the hybrid (`msvc-6.00-8168-c1xx7307`), `msvc-5.00-7303`'s headers and runtime | Proven: the same as retail except the time stamp |
| `SRes.dll` | 1999-03-05 15:20 | no `@comp.id` ×90; cl 12.00.8168 "C" ×1 | 5.10 (no row) | the hybrid (`msvc-6.00-8168-c1xx7307`), `msvc-5.00-7303`'s headers and runtime | Proven: the same as retail except the time stamp |

"Provisional" means that the evidence names the toolchain, and no
function has been compiled with it yet. "Shown" means that objects
compiled with it outside the build match most of the binary's functions
(below). A row becomes "proven" when the build matches functions with it.
The linker of every image is link 5.10.7287, which we do not hold
(below); `msvc-5.00-7303`'s link 5.10.7303 stands in for it.

Every image also has these rows:

| Rows | What they are |
|---|---|
| linker 5.12.8034 ×5 (×3 in `SoftSnd.dll`) | the import libraries of the DirectX 6.0 SDK (`ext/toolchains/dxsdk-6.0`: `ddraw.lib`, `dsound.lib`, `dplayx.lib` and `d3dim.lib` have `@comp.id` 0x131f62, lib 5.12 build 8034) |
| link/lib 6.00.8168 ×63 (`Client.exe` only) | an import library made with VC6's `lib.exe`: Miles' `mss32.lib` (the engine imports 59 functions of `mss32.dll`) |
| cvtres 5.00.1668 | the resource converter of Visual Studio 97 Service Pack 3 (Microsoft KB 187280 names 5.00.1668.1 as the one SP3 installs) |

## The compiler: Visual C++ 5.0

The objects without `@comp.id` are Visual C++ 5.0's (cl 11.00), and the
static C runtime with them is VC5's: `libscan.py` finds many more of the
runtime's functions with `msvc-5.00-7303`'s `libcmt.lib` than with VC6's
(`msvc-6.00-8168`): 323 against 92 in `Client.exe`, 295 against 77 in
`CShell.dll`. The Shogo source release's projects are VC5 `.dsp` files
(`docs/PLAN.md`).

`msvc-5.00-7303` is VC5 with Visual Studio 97 Service Pack 3 (c2.exe
11.00.7303). Which service pack's compiler built Shogo is not proven: the
objects carry no build number. SP3's cvtres (5.00.1668) and linker
(5.10.7303, below) point to SP3.

## The linker

Every image has version 5.10 in its PE header. The Rich header does not
name the linker. The row "id 0x02 (`Linker510`), build 7287, ×1", which
nine images have (`server.dll`, the renderers, `SoftSnd.dll`,
`cdaudio.dll`, `ima.dll`, `Launch.dll`, `CShell.dll` and `Object.lto`), is
the `.exp` object that the linker makes for a DLL with exports. A DLL with
one export linked by `msvc-5.00-7303`'s link gets the row "`Linker510`,
build 7303, ×1" (tested by the toolchains work). The images without the
row have no exports: the executables and the resource DLLs. Thus all the
images were probably linked by the same linker, **link 5.10.7287**.

**We do not hold link 5.10.7287, and we could not identify it.**
Microsoft's KB articles 170367 and 176066 list link.exe 5.00.7022 for VC5,
5.02.7132 for SP1 and SP2, and 5.10.7303 for SP3. The Platform SDK of
November 1997 has 5.10.7168, and the Windows CE 2.0 toolkit beta has
5.10.7255. No service pack shipped 7287 (`ext/toolchains/README.md`,
"Wanted: link 5.10.7287"). Until it is found, `msvc-5.00-7303`'s link
5.10.7303 is the nearest. It lays out `CShell.dll` and `Object.lto` as
the retail images (below). The `.exp` row of the Rich header is not the
same.

### The linker under Wine: use Microsoft's msvcrt.dll

The linker folds identical functions into one copy (`/OPT:ICF`, the
default with `/OPT:REF`). It sorts the functions with `qsort`, which it
imports from `msvcrt.dll`, and it keeps the copy that `qsort` puts first
in each group of equal functions. `qsort` does not keep equal elements in
their input order, and Wine's `msvcrt.dll` puts them in a different order
from Microsoft's. Thus, under Wine's `msvcrt.dll`, the linker keeps other
copies than retail. Each such copy moves all the functions that come
after it. Examples from `Object.lto`:

* The 324 `Default<Class>Destructor` functions of `DO_DEFAULT_FUNCTIONS`
  (`serverobj_de.h`) are one function. Retail keeps the copy of
  `AdvSound.obj` (0x10001a70). Under Wine's `msvcrt.dll`, the linker keeps
  the copy of `AIKey.obj`.
* Retail keeps the empty function (`ret`) of the runtime: `__fpclear` in
  `fpinit.obj` (0x1006e110). Under Wine's `msvcrt.dll`, the linker keeps a
  copy in the game code.

Tests with the same input (VC5 SP3's link 5.10.7303):

| `msvcrt.dll` | Bytes of `Object.lto` that are not retail's |
|---|--:|
| Wine's | 541,941 |
| Microsoft's, 5.00.7022 | 195, all in the PE header |
| Microsoft's, 5.00.7303 (SP3's) | 195, all in the PE header |

The kept copies do not change between link 5.10.7303 and VC6's links
6.00.8168, 8447 and 8966 under the same `msvcrt.dll`. Thus the algorithm
did not change between these versions, and the difference is not one of
link 7287 against 7303.

Thus `build/build.mk` runs each link with `WINEDLLOVERRIDES=msvcrt=n`,
and Wine loads the `msvcrt.dll` beside `link.exe`:
`msvc-5.00-7303/BIN/msvcrt.dll`, SP3's 5.00.7303. Its `qsort` gives the
same result as 5.00.7022's (VC5 RTM's, in `msvc-5.00-7022/BIN/`): with
either, `CShell.dll`, `Object.lto`, `CRes.dll`, `SRes.dll` and
`ShogoSrv.exe` differ from retail in the same 218, 195, 4, 4 and 352
bytes.

With this, `CShell.dll` and `Object.lto` are the same as retail in all
bytes of `.text`, `.rdata`, `.data` and `.reloc`. These differences
remain, all in the header:

* the time stamp (in the file header and in the export directory);
* the `.exp` row of the Rich header: build 7303, not 7287;
* the Rich header of link 5.10.7303 is 8 bytes longer (`e_lfanew` is 0xc0,
  retail 0xb8), so the PE header starts 8 bytes later.

`CRes.dll` and `SRes.dll` are the same as retail except for the time
stamp.

In 1.0 (the European disc), `CRes.dll` and `SRes.dll` have no Rich header
at all and link version 5.02 in the PE header (link 5.02.7132, VS97 SP1 or
SP2, which writes no Rich header). The other 1.0 images have the same
rows as 2.2.

## The 8168 objects (2.2 only): VC6's back end behind VC5's front end

The 2.2 builds of `Client.exe`, `server.dll`, `d3d.ren`, `CShell.dll`,
`Object.lto`, `CRes.dll` and `SRes.dll` have objects of cl 12.00.8168 (VC6
RTM) with the "C" product id (0x0a). The 1.0 builds (the European disc)
have none: all their objects are without `@comp.id`.

The counts match the game's source files: `Object.lto` has 129 such
objects, and the source release's ObjectDLL has 125 `.cpp` files and
Shared has 4; `CShell.dll` has 89, and ClientShellDLL has 88 `.cpp` files.
`CRes.dll` and `SRes.dll` have one each (their one `.cpp`).

**The compiler is a hybrid: VC6 RTM's driver and back end
(`msvc-6.00-8168`'s `cl.exe` and `c2.dll`) with VC5's C++ front end
(`msvc-5.00-7303`'s `c1xx.dll`, 11.00.7307).** `ext/toolchains/` has it as
the tree `msvc-6.00-8168-c1xx7307`. The back end writes the
`@comp.id`. VC6's own front end makes it write 0x0b1fe8 (C++) for a
`.cpp`. VC5's front end makes it write 0x0a1fe8, the "C" row of the retail
images (tested here). How it is made, and run:

* a copy of `msvc-6.00-8168/BIN` with `c1xx.dll` replaced by
  `msvc-5.00-7303`'s, and `msvc-5.00-7303`'s `mspdb50.dll` beside it. In a
  directory merged like this, `cl.exe` loads the VC5 front end. (`/Bx`
  with a path into the VC5 tree stops with D2027.)
* `INCLUDE`: `msvc-5.00-7303`'s headers.
* `/D_MSC_VER=1100`: VC6's driver gives the front end `_MSC_VER` 1200, and
  `AppHeaders/serverobj_de.h` declares a placement `operator delete` that
  VC5's front end refuses unless `_MSC_VER` is 1100. A `/D` overrides the
  driver's value; `/U` does not remove it.

The evidence. The game DLLs' `.cpp` files, unchanged, compiled with the
Release flags of the release's `.dsp` files outside the build, and the
objects searched in the retail image (`ext/tools/exematch.py`):

| Compiler | `Object.lto` | `CShell.dll` |
|---|--:|--:|
| VC5 SP3 (`msvc-5.00-7303`) | 1,821 | |
| VC6 RTM (`msvc-6.00-8168`) | 2,117 | |
| VC6 RTM with VC5's headers | 2,117 | |
| **the hybrid** | **2,495** of 2,526 | **1,216** of 1,286 |

With VC6's own front end, the most frequent difference is that VC6 inlines
an implicit constructor that the retail image keeps out of line
(`VolumeBrushTypes.cpp`: VC5 matches 83 functions, VC6 37, the hybrid 85,
all of them). Possibly Monolith had VC6 installed over VC5 with VC5's
`c1xx.dll` found first. The C runtime in all of these images is still
VC5's (`libcmt.lib`, above).

When Monolith changed to the hybrid is bounded by *Blood II* (blood2src).
Blood II 2.1 and its Nightmare Levels (early 1999) are plain VC5 SP3: with
the Release flags and no change to the source, `msvc-5.00-7303` gives
66.2 % of their scored code, the hybrid 32.2 %, VC6 RTM 25.2 %. Shogo
2.2 (March 1999) is the hybrid. So the change came between the two.

The engine images' 8168 objects (130 in `Client.exe`, 88 in `server.dll`,
1 in `d3d.ren`) are probably the same hybrid; not yet tested. Their
objects without `@comp.id` are VC5's, as all of Blood II's are.

## Monolith's libraries in Shogo.exe (src/lithshared/)

| Library | Toolchain | Evidence |
|---|---|---|
| `RegMgr`, `DibMgr`, `MusicMgr` | `msvc-5.00-7303`, `/O2 /GX` | 48 of 49 functions the same as retail (`CDib::InitBmp(BYTE*)` near by one `lea`) |
| `RegMgr32` | VC 4.x: `msvc-4.20-6166`, `/O2 /GX`, its own headers and MFC | All 6 functions the same. 4.0 (`msvc-4.00-5270`) and 4.1 (`msvc-4.10-6038`) give the same bytes; 4.2 is used because it is the last of the three, and the nearest in time. No VC5 or VC6 build (40 tried) gives them: the EH functions have an EBP frame and their funclets in the body, which is VC4's code. Run with Microsoft's `msvcrt40.dll` and `msvcrt.dll` (`WINEDLLOVERRIDES`) |

## Gaps

* **link 5.10.7287**: not held, not identified (above). `msvc-5.00-7303`'s
  linker stands in for it. It gives the same sections; the PE header (the
  Rich header and the time stamp) is different.
* **The MFC of `ShogoSrv.exe`.** Its sections differ from retail only in
  two objects of `nafxcw.lib`, `occsite.obj` and `olemsgf.obj`: the order
  of their type descriptors, interface maps and vtables. With VC5 SP3's
  MFC, 352 bytes differ. With VC5 RTM's (`msvc-5.00-7022`), 204,324; with
  SP2's (`msvc-5.00-7153`), 108,517; VC6's MFC does not link. The cause is
  possibly link 5.10.7287 (the order in which it places data), or an MFC
  build that we do not hold.

## Third-party binaries (not scored)

| Binary | What | Evidence |
|---|---|---|
| `Smackw32.dll` | RAD Game Tools' Smacker (the movies) | no Rich header; link 2.18, 1997-05-15 |
| `mss32.dll`, `mss16.dll`, `mssb16.tsk`, `*.m3d` | RAD's Miles Sound System and its 3D providers (the 2.2 patch) | `mss32.dll`: cl 12.00.8168, link 6.00.8168, 1999-02-28 |
| `IMUSIC25.DLL`, `IMRT25.DLL`, `IMRT3225.DLL`, `IMRT1625.DLL`, `MSynth25.dll`, `AM18.dll` | Microsoft's Interactive Music Architecture 2.5 (`ima.dll` plays the music with it) | no Rich header; link 4.20, 1997-05-08 (`IMRT1625.DLL` is a 16-bit NE image) |
