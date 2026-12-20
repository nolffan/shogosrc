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
| `Client.exe` | 1999-03-05 15:13 | no `@comp.id` ×377; cl 12.00.8168 "C" ×130 | no row: link 5.10.**7303** | `msvc-5.00-7303`, and see "The 8168 objects" | Provisional |
| `server.dll` | 1999-03-05 15:30 | no `@comp.id` ×338; cl 12.00.8168 "C" ×88 | link 5.10.**7287** | **not held** (the linker) | Needed |
| `d3d.ren` | 1999-03-09 16:56 | no `@comp.id` ×260; cl 12.00.8168 "C" ×1 | link 5.10.7287 | **not held** (the linker) | Needed |
| `soft.ren` | 1999-03-01 22:44 | no `@comp.id` ×276 | link 5.10.7287 | **not held** (the linker) | Needed |
| `SoftSnd.dll` | 1998-12-04 00:29 | no `@comp.id` ×262 | link 5.10.7287 | **not held** (the linker) | Needed |
| `cdaudio.dll` | 1998-10-08 09:12 | no `@comp.id` ×579 (with MFC 4.2) | link 5.10.7287 | **not held** (the linker, VC5's MFC) | Needed |
| `ima.dll` | 1998-10-08 09:11 | no `@comp.id` ×189 | link 5.10.7287 | **not held** (the linker) | Needed |
| `Launch.dll` | 1998-09-13 02:30 | no `@comp.id` ×188 | link 5.10.7287 | **not held** (the linker) | Needed |
| `DE_Msg.dll` | 1999-01-06 22:21 | no `@comp.id` ×92 | no row: link 5.10.7303 | `msvc-5.00-7303` | Provisional |
| `Shogo.exe` | 1999-02-24 19:04 | no `@comp.id` ×681 (with MFC 4.2) | no row: link 5.10.7303 | `msvc-5.00-7303`, **not held**: VC5's MFC | Needed |
| `ShogoSrv.exe` | 1999-02-06 23:29 | no `@comp.id` ×889 (with MFC 4.2) | no row: link 5.10.7303 | `msvc-5.00-7303`, **not held**: VC5's MFC | Needed |
| `CShell.dll` | 1999-03-09 16:54 | no `@comp.id` ×326; cl 12.00.8168 "C" ×89 | link 5.10.7287 | **not held** (the linker) | Needed |
| `Object.lto` | 1999-03-09 17:34 | no `@comp.id` ×219; cl 12.00.8168 "C" ×129 | link 5.10.7287 | **not held** (the linker) | Needed |
| `CRes.dll` | 1999-03-05 15:13 | no `@comp.id` ×90; cl 12.00.8168 "C" ×1 | no row: link 5.10.7303 | `msvc-5.00-7303` | Provisional |
| `SRes.dll` | 1999-03-05 15:20 | no `@comp.id` ×90; cl 12.00.8168 "C" ×1 | no row: link 5.10.7303 | `msvc-5.00-7303` | Provisional |

"Provisional" means that the evidence names the toolchain, and no
function has been compiled with it yet. A row becomes "proven" when the
build matches functions with it. "Needed" means that a part of the
toolchain is not in `ext/toolchains/`.

Every image also has these rows:

| Rows | What they are |
|---|---|
| linker 5.12.8034 ×5 (×3 in `SoftSnd.dll`) | import libraries made with a newer `lib.exe` than VC5's: not VC5's own (`msvc-5.00-7303`'s `kernel32.lib` and the others have no such row). Probably the DirectX 6 SDK's (`ddraw.lib`, `dsound.lib`, `dinput.lib`, `dplayx.lib`, `dxguid.lib`): to be found |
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

## The two linkers

Two linkers made the images, both of version 5.10 (the PE header):

* **link 5.10.7303** (Visual Studio 97 SP3; `msvc-5.00-7303`). It writes a
  Rich header, but no row for itself. This was tested here: a DLL linked
  with `msvc-5.00-7303`'s `link.exe` under Wine has a Rich header with the
  objects' rows and no linker row. `Client.exe`, `DE_Msg.dll`, `Shogo.exe`,
  `ShogoSrv.exe`, `CRes.dll` and `SRes.dll` have no linker row.
* **link 5.10.7287** writes a row for itself (id 0x02, `Linker510`). Nine
  images have it: `server.dll`, the renderers, `SoftSnd.dll`,
  `cdaudio.dll`, `ima.dll`, `Launch.dll`, `CShell.dll` and `Object.lto`.
  **We do not hold it, and we could not identify it.** Microsoft's KB
  articles 170367 and 176066 list link.exe 5.00.7022 for VC5, 5.02.7132
  for SP1 and SP2, and 5.10.7303 for SP3: no service pack shipped 7287. The
  public Rich-header lists (`richprint`'s `comp_id.txt`) have no entry for
  build 7287. In the same KB tables, another VS97 component has build 7287
  in SP3 (Visual J++'s `emjav.dll` 1.01.7287): the build number is of the
  months just before SP3. Candidates: a pre-release of SP3, or a linker
  from another Microsoft kit of late 1997 (a Platform SDK, a DDK, a
  Visual C++ technology preview). It is a toolchain gap: see below.

Each project's linker is the same in 1.0 (the European disc) and 2.2:
`Client.exe`, `DE_Msg.dll`, `Shogo.exe` and `ShogoSrv.exe` have no linker
row in both; the other engine images, `CShell.dll` and `Object.lto` have
7287 in both. So it is probably a property of each project's build machine
or settings, not of the date. The one change is `CRes.dll` and `SRes.dll`:
1.0's have no Rich header at all and link version 5.02 in the PE header
(link 5.02.7132, VS97 SP1 or SP2, which writes no Rich header); 2.2's are
linked with 5.10 and have no linker row (7303). A linker that writes a
Rich header is thus later than 5.02.7132.

## The 8168 objects (2.2 only)

The 2.2 builds of `Client.exe`, `server.dll`, `d3d.ren`, `CShell.dll`,
`Object.lto`, `CRes.dll` and `SRes.dll` have objects of cl 12.00.8168 (VC6
RTM) with the "C" product id (0x0a). The 1.0 builds (the European disc)
have none: all their objects are without `@comp.id`.

The counts match the game's source files: `Object.lto` has 129 such
objects, and the source release's ObjectDLL has 125 `.cpp` files and
Shared has 4; `CShell.dll` has 89, and ClientShellDLL has 88 `.cpp` files.
`CRes.dll` and `SRes.dll` have one each (their one `.cpp`). So the 2.2 game
code was compiled with something that writes `@comp.id` 0x0a1fe8 for C++
sources. VC6 RTM's own `cl.exe` (`msvc-6.00-8168`) writes 0x0b1fe8 (C++)
for a `.cpp` and 0x0a1fe8 for a `.c` (tested here). Intel C/C++ 2.4 (the
VC5 plug-in, `icl-2.4`) writes no `@comp.id` (tested here). VC5's `cl.exe`
cannot be given VC6's back end (`/B2 c2.dll`), nor VC6's `cl.exe` VC5's
front end (`/Bx c1xx.dll`): both stop with D2027. **The compiler of the
2.2 code is an open question.** The source release has VC6 projects too
(`object_60.dsp`, `RiotClientShell_60.dsp`), so Monolith was changing to
VC6 at the time. The C runtime in all of these images is still VC5's.

## Gaps

* **link 5.10.7287**: not held, not identified. Needed for the nine images
  that name it. Until it is found, `msvc-5.00-7303`'s linker is the
  nearest (the code it lays out is likely the same; the Rich header will
  not be).
* **VC5's MFC 4.2** (`nafxcw.lib`, the MFC headers): `msvc-5.00-7303` has
  `BIN/`, `INCLUDE/` and `LIB/` only. `Shogo.exe`, `ShogoSrv.exe` and
  `cdaudio.dll` link MFC 4.2 statically. VC6's MFC (`msvc-6.00-8168`)
  stands in for it in `targets.py`.
* **The compiler that writes 0x0a1fe8 for C++** (the 2.2 game code and
  engine objects): not identified (above).
* **The import libraries of build 8034** (linker 5.12): probably an SDK's;
  not identified.

## Third-party binaries (not scored)

| Binary | What | Evidence |
|---|---|---|
| `Smackw32.dll` | RAD Game Tools' Smacker (the movies) | no Rich header; link 2.18, 1997-05-15 |
| `mss32.dll`, `mss16.dll`, `mssb16.tsk`, `*.m3d` | RAD's Miles Sound System and its 3D providers (the 2.2 patch) | `mss32.dll`: cl 12.00.8168, link 6.00.8168, 1999-02-28 |
| `IMUSIC25.DLL`, `IMRT25.DLL`, `IMRT3225.DLL`, `IMRT1625.DLL`, `MSynth25.dll`, `AM18.dll` | Microsoft's Interactive Music Architecture 2.5 (`ima.dll` plays the music with it) | no Rich header; link 4.20, 1997-05-08 (`IMRT1625.DLL` is a 16-bit NE image) |
