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
| `d3d.ren` | 1999-03-09 16:56 | no `@comp.id` ×260; cl 12.00.8168 "C" ×1 | 5.10; `.exp` row 7287 | Intel C/C++ 2.4, a build between B97013 and P98012 that we do not hold (below); `icl-2.4` (P98012) `/O1` is the nearest; StdLith's `struct_bank.obj` the hybrid (the 8168 row) | Shown: 6 test functions (`docs/surveys/engine-renderers.md`) |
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

## The Intel compiler of d3d.ren: a 2.4 build that we do not hold

About 24 functions of `d3d.ren` are near only because of two code
generation marks. No flag of a held Intel compiler gives them. They are
marks of a 2.4 build earlier than P98012 (`icl-2.4`).

**Mark 1: the stack address before the argument block.** Before a call,
the Intel compiler makes the argument block with "add esp,-N". Retail
`d3d.ren` reads the stack (`lea reg,[esp+N]`, `mov reg,[esp+N]`) before
that instruction, and never between it and the call. `icl-2.4` P98012
moves the "add esp,-N" up and reads the stack after it. After the add, it
uses "mov reg,N; add reg,esp" in place of `lea` (it does not use esp as
an address just after a change of esp). Example, `d3d_GetAlphaBlendEnable`
(0x100209d0), `/O1 /Qip /Ot`:

| Retail | `icl-2.4` P98012 |
|---|---|
| `sub esp,0x14` | `sub esp,0x14` |
| `mov eax,[g_pD3DDevice]` | `mov eax,[g_pD3DDevice]` |
| `lea edx,[esp+0xc]` | `add esp,-12` |
| `add esp,-12` | `mov edx,0x18` / `add edx,esp` |

Count over the whole image (an `add esp,-N` with a stack read between it
and its call):

| Image | Date | `add esp,-N` | stack read after it | `fcom st(1)` after `fld` | `fcom mem` after `fxch` |
|---|---|--:|--:|--:|--:|
| Shogo 1.0 `D3D.REN` | 1998-09-15 | 371 | 1 | 31 | 0 |
| Blood II 1.0 `D3D.REN` | 1998-11-03 | 377 | 2 | 32 | 0 |
| Blood II 2.1 `D3D.REN` | 1999-02-24 | 413 | 76 | 0 | 46 |
| Shogo 2.2 `d3d.ren` (retail) | 1999-03-09 | 318 | 1 | 33 | 0 |
| Shogo 2.2 `d3d.ren`, our build (`icl-2.4` P98012) | | 324 | 74 | 0 | 47 |
| Shogo 2.2 `soft.ren` (retail) | 1999-03-01 | 157 | 37 | 1 | 18 |

All 74 places in our build are in near functions (24 functions). No
identical function has the mark.

**Mark 2: the x87 compare.** Retail compares two loaded values with
`fld b; fld a; fcom st(1)`. P98012 loads them in the other order and
uses `fxch st(1); fcom [mem]`. The table shows that the two marks come
together: the same images have them.

**What was tried, without a result:**

* `icl-2.4` P98012 with `/G3`, `/G4`, `/G5`, `/G6`, `/GB`, `/Qxi`, `/O1`,
  `/O2`, `/Ox`, `/Os`, `/Ot`, `/Op`, `/Oy-`, `/Oa`, `/Ow`, `/Og`, `/Gs`,
  `/Gy`, `/Gd`, `/Gr`, `/Gz`, `/Qpc32`, `/Qpc64`, `/Qprec`,
  `/Qlong_double`, `/Qscope_alloc`, `/Qrcd`, `/Qieee`, `/Qipo`, `/Qip-`.
* The internal options of `mcpcom.exe` (run with the argument list of
  `icl /#`): `-mP2OPT_optimize_call_stack`, `-mP2OPT_arg_block_alloc`,
  `-mP2OPT_local_parg_copy_alloc`, `-mP2OPT_ret_block_alloc`,
  `-mGLOB_spill_alloc`, `-mGLOB_scope_allocation`,
  `-mP3OPT_pcg_opt_level=0..3`, `-mP3OPT_opt_mask`, `-mP3OPT_pcg_srel_*`,
  `-mGLOB_machine_model=P4/P5/PA/PX`, `-mGLOB_use_base_pointer`.
* `icl-3.0` 98309: the same as P98012 (it also calls through memory,
  `call [ecx+N]`, where retail `d3d.ren` and P98012 use
  `mov ecx,[ecx+N]; call ecx`).
* `icl-4.0`, `icl-4.5`: they keep an EBP frame (also with `/Oy`).
  `icl-5.0.1`, `icl-6.0.078`: other code (`push` arguments).
* The whole of `d3d.ren` with `icl-3.0` (`/Qvc5`, the per-file flags):
  88 identical, against 222 with P98012. With P98012 and `/G6`: 109. In
  every object, these give the same number of identical functions as
  P98012 or fewer. `d3d_SetupPanCoords` (0x10021810) and
  `d3d_LockSurface` (0x100164c0) are identical with P98012 and `icl-3.0`,
  and near with P98012 `/G6`. Thus all of Shogo's `d3d.ren` is 2.4 with
  the default `/G5`. (Blood II 2.1's `D3D.REN` is `icl-3.0`: blood2src;
  its `d3d_GetAlphaBlendEnable` is the `icl-3.0` `/O1 /Ot` code.)
* Multi-file IPO: `icl-2.4`'s `xilink -qipo_c` stops with an internal
  error on the `d3d.ren` objects (`[cf]com: Illegal READ`).

**The test with an earlier build.** The Intel C Compiler 2.4 Beta B97013
(January 1997; the CD folder `INTELCPP.24`, found on discmaster at
`ibm1006.tar/ibm1006/LNDIC244.ZIP/INTCPP24.A03/INTELCPP.24/`) is not in
`ext/toolchains/`. A copy from an earlier session was used for the test
only. It has neither mark: `d3d_GetAlphaBlendEnable` (`/O1 /Ot /Qip`) is
byte-identical to retail, and `d3d_EnumDDrawCallbackEx` has the retail
order. Its objects of `d3d.ren` have 38 `lea` reads before
`add esp,-N` and `fcom st(1)` after `fld`. But B97013 is too old for
the whole build:

* It does not know `bool` (VC5's `<yvals.h>`) or `-Qvc5`; its
  `_MSC_VER` is 1000. With `--bool` and `-D_MSC_VER=1100` given to
  `mcpcom.exe` directly, it compiles the files.
* It has no member templates (`AppHeaders/dstream.h`).
* It converts float to int with `fistp dword` where retail (and P98012)
  use `fistp qword` (`d3d_SetGamma`).
* VC5's link stops on its objects (LNK1136, "invalid or corrupt file";
  LNK2005 for inline constructors, which it does not put in COMDATs).

`exematch.py` on its objects: 177 functions at one place in retail,
against 235 for P98012. It gains 22: `d3d_Clear`,
`d3d_EnumDDrawCallbackEx`, `d3d_GetAlphaBlendEnable`, `d3d_SetTransforms`
(4 of the mark-1 functions), `Mat_Identity`, `D3DMat_Identity`,
`MatMul_Inline`, `MatVMul_InPlace_3x3_Inline`, `cnt_StartCounter`,
`GetSupportedModes`, inline constructors and the libm stubs.

**The second test with B97013 (icl-beta).** All 39 files of `d3d.dsp`,
each with its `.dsp` flags, compiled with B97013 under Wine in the build
container (a scratch tree in the worktree's `out/`; not in
`ext/toolchains/`). The method:

* `ICL.EXE /#` gives the `MCPCOM.EXE` argument list. Then `MCPCOM.EXE`
  runs directly, with `-D_MSC_VER=1100`, `-D_MSC_EXTENSIONS` and `--bool`
  added (P98012 `-Qvc5` gives these). B97013 refuses `--explicit`.
* The member templates of `AppHeaders/dstream.h` were put in an `#ifndef`
  for the test only (no `d3d.ren` file uses them).
* Two driver defaults of B97013 are not those of P98012. Both were
  changed to P98012's values:
  * B97013's driver gives `-mGLOB_hw_fdiv_only=FALSE`. Then each `fdiv`
    gets the Pentium FDIV test (`cmp [flag],0; jg`, a call to the
    library divide). P98012 gives no such option, and retail has no such
    test. With `-mGLOB_hw_fdiv_only=TRUE`, 6 more functions are identical
    (`d3d_InitFrustum`, `d3d_ProjectTLVert`, `d3d_TransformVert`,
    `d3d_WarbleTransformVert`, `MatVMul_H`, `d3d_SetupPanCoords`), and
    most others are nearer.
  * B97013's driver gives `-mGLOB_opt_for_size=1` for `/O1`; P98012's
    gives `-mGLOB_opt_for_size=100`. With 100, 6 more functions are
    identical (`d3d_NodeFilter`, `d3d_LockSurface`, `d3d_LockScreen`,
    `d3d_SwapBuffers`, `d3d_AddLMPage`, `AddConsoleVariables`).
* `common_draw.cpp` with `/Qip` stops with an internal error
  (`[cf]com: Illegal READ`) when `-mIPOPT_inline_max_total_stats` is 1950
  or more (the default too). It compiles with 1900.

The functions of the address tables at the top of each file (266 that
both compilers make), compared with retail at the known address
(relocations masked):

| | Retail | P98012 | B97013 |
|---|--:|--:|--:|
| identical | | 187 | 131 (123 of P98012's 187, and 8 new) |
| `lea`/`mov` of the stack in the 3 instructions before `add esp,-N` | 89 | 17 | 96 |
| stack reads between `add esp,-N` and the call | 5 | 109 | 7 |
| `fcom`/`fcomp st(n)` | 119 | 39 | 121 |
| `fxch` then `fcom` of memory | 2 | 48 | 2 |

The 8 new identical functions: `d3d_GetAlphaBlendEnable`, `d3d_Clear`,
`d3d_SetTransforms`, `d3d_EnumDDrawCallbackEx`, `GetSupportedModes`,
`d3d_ClipModel` (6 of the 46 functions with a mark in P98012's code),
`cnt_StartCounter`, `d3d_NodeFilter`. B97013 has both marks where retail
has them. But in the large mark functions, other code of B97013 is
different: inline choices, register allocation and block order. Of the
40 other mark functions, 7 are nearer to retail than with P98012 and 33
are further.

What B97013 does differently from retail and P98012 (in the 64
functions that P98012 makes identical and B97013 does not):

* 13 functions are different only in the position of one or two
  instructions. In 6 of them it is the order of the argument stores:
  B97013 writes the lower stack slot first (`[esp+4]` before `[esp+8]`),
  retail and P98012 the higher (`d3d_DisableTexture`, `d3d_UnsetTexture`,
  `d3d_SetTextureModulate`, `d3d_ClipPoly`, `d3d_TermTextureData`,
  `d3d_DrawLineSystems`). The others have one instruction moved
  (`d3d_EnumModesCallback`, `AddDebugMessage`, `d3d_QueueGouraudPoly`,
  ...). `d3d_DrawNodes` (near with P98012) is the same as retail with
  B97013, except for one such pair of argument stores.
* Other register allocation and scheduling of loops (`d3d_GetShift`, the
  clip functions of `lmclip.cpp` and `drawmodel_tri.cpp`) and other
  inline choices (`d3d_InitViewParams`).

**Result.** The retail compiler has the frame and compare code of B97013
and the argument store order and the register allocation of P98012. It
is a build between the two, as the conclusion below says. The whole
`d3d.ren` was not linked with B97013 (VC5's link refuses its objects,
see above).

**Conclusion.** Monolith compiled Shogo 2.2's `d3d.ren` with an Intel
C/C++ 2.4 build after B97013 (it knows `bool` and member templates, and
uses `fistp qword`) and before P98012 (it does not have the new
scheduler and compare order). Shogo 1.0's and Blood
II 1.0's `D3D.REN` have the same marks. The candidates are the 2.4 release **P97176** (June
1997) and the update **P97241** (August 1997, on the VTune 2.5.2 CD). We
do not hold them (`ext/toolchains/README.md`, "Wanted: other Intel C/C++
2.4 and 3.0 builds"). Until one is found, `icl-2.4` P98012 stays: no held
tool or flag fixes a function without a loss. A file of Shogo 1.0's
`D3D.REN` or Blood II 1.0's can test a candidate build.

`soft.ren` (1999-03-01) does not have the marks: its compiler has the new
scheduler. Its `MyStrUpr` encodes `lea ebx,[ebp+esi*1+0]` (base ebp), as
the 2.4 builds do; `icl-3.0` 98309 encodes `[esi+ebp*1]`. This agrees
with an earlier 3.0 build (B98121, B98152 or B98171), also not held.

**Function order.** The `.text` of Shogo's `d3d.ren` and `soft.ren` is
in link order: the runs of each object follow the `.dsp` order, with
COMDAT copies of other objects between them. It is not a `proforder`
order (Blood II 2.1's `D3D.REN` is: blood2src).

**Multi-file IPO for `soft.ren`.** `icl-3.0` `/Qipo`, then
`xilink -qipo_c` over all the objects of `soft.ren`, gives one object
(`ipo_out.obj`) with more inlining, not less: `soft_LightModel` grows,
and `exematch.py` finds 154 functions against 172 for the objects of
one file each. The functions of all files are mixed in one object, which
does not agree with the link order of retail. Thus retail `soft.ren` is
not a multi-file IPO build of 98309.

**The flags for each file of `soft.ren`.** They are in `soft.dsp`, from
blood2src (d9ba6de to 85127b2), which tested `/Qmem` and the inline budget
(`-mIPOPT_inline_max_total_stats`) on each file. With them and the inline
form of the polygon clip, Shogo's `soft.ren` went from 211 to 221
identical functions (36,827 to 59,156 bytes). The budgets are one solution
that gives the retail code. They do not prove Monolith's options. The
tests are in blood2src's `progress/COMPILERS.md`.

## The linker: what the Rich header and the folded copies show

**Shogo.exe.** The PE header of retail and of our build both give link
5.10. The two Rich header rows that only our build has are not from the
linker. They are from the Miles import libraries that the build makes:

* "`Linker510` 7303 ×2": `out/build/launcher/mss32.lib`, made by VC5
  SP3's `lib.exe` (`@comp.id` 0x021c87).
* "`Import0` ×9": `mss32dec.lib` (`ext/tools/mkimplib.py`), short import
  members, one for each of the 9 Miles functions.

A test link with an `mss32.lib` made by VC5 RTM's `lib.exe`
(`msvc-5.00-7022`, no `@comp.id`) and no `mss32dec.lib` gives the retail
Rich header rows (no `@comp.id` ×677, cvtres ×1) and the retail
`e_lfanew` (0xb0, ours 0xc0). The bytes of `.text` that differ from
retail at the same offset go from 81,494 to 64,148. The import names are
then not decorated. Retail imports the decorated names
(`_AIL_open_3D_provider@4`) with the hints of the `mss32.dll` of Blood II
Nightmares (1999-02-03: hint 0x76 for `_AIL_open_3D_provider@4`, 0x109
for `_AIL_startup@0`, 0x11d for `_AIL_waveOutOpen@16`), not of the
Shogo 2.2 `mss32.dll` (0x81, 0x11a, 0x12e). Thus the launcher linked the
Miles SDK's own `mss32.lib` of early 1999: a library without
`@comp.id`. A library made from that DLL's export list, with
decorated import names, by a `lib.exe` that writes no `@comp.id`, can
give the retail header and hints.

**The Miles library of the build.** `src/Shogo/Launcher/libs/mss32nm.c`
has the 295 exports of that `mss32.dll`, in the order of its export name
table. VC5 RTM (`msvc-5.00-7022`) links it as a DLL, and its LINK writes
a long-format `mss32.lib` with no `@comp.id` (VC 4.2 and VC5 SP2 give the
same library). The image then has the retail hints, the decorated names,
the retail Rich rows and the retail `e_lfanew`. The Rich count is ×677;
retail has ×681. Four objects that we do not know are not in our link.

**What changes the folded copies.** Identical-code folding keeps one copy
of each group of identical functions. The copy that it keeps depends on
the order in which LINK loads the objects. Examples of groups:
`~CObject` (`cmdtarg.obj` in retail) with `~CException`;
`___init_dummy` (`setlocal.obj`) with `___init_collate` (`initcoll.obj`
in retail); `return 0` with one argument (`cmdtarg.obj` in retail). A
change in the order of the libraries on the link line changes the kept
copies. The `.text` bytes that differ from retail (same offset):

| Link | `.text` bytes that differ |
|---|--:|
| Before (VC5 SP3 `mss32.lib`, `mss32dec.lib`) | 81,493 |
| The VC5 RTM `mss32.lib` | 64,147 |
| Two source changes (`launcher.cpp`: `CString::operator=(char)`, the unwind state of `RunUninstall`); `.text` and `.rdata` have the retail sizes | 34,185 |
| The Miles imports before `nafxcw.lib`, the Miles import descriptor after `winmm.lib` | 19,586 |

The last row is the best fit of approximately 200 orders of the
libraries. It is not a proven link line. It needs the Miles library in
two parts (`build/splitimplib.py`): with the imports before `nafxcw.lib`,
the linker keeps the retail copies of `___init_dummy` and of more groups;
with the descriptor after `winmm.lib`, the import directory has the
retail DLL order (`KERNEL32`, `USER32`, `GDI32`, `SHELL32`, `COMCTL32`,
`WINMM`, `mss32`, `WINSPOOL`, `comdlg32`, `ADVAPI32`). One library cannot
do both: LINK loads the descriptor in the same search as the first import.
`~CObject` is now `wingdi.obj`'s copy (retail: `cmdtarg.obj`'s), and
the order of the imports in each DLL is not retail's. The AppWizard
library list with `nafxcw.lib` and `libcmt.lib` as default libraries
only (after `mss32.lib`) keeps the retail copies of `~CObject` and
`___init_dummy`, but gives 22,723 bytes and puts `COMCTL32` last in the
import directory. Each of these results comes from the order of the
loaded objects. The four unknown objects can be the cause.

**Folded copies in d3d.ren.** Retail has two copies of the empty
function (`ret`): 0x10009380 for `NullVertFn` and `d3d_NullPost` (both
`__fastcall`), 0x10032fa0 for `Unknown58` and `d3d_NullPre` (both
`__cdecl`). Our link also makes two copies, but in other groups:
`NullVertFn` with `Unknown58`, and the two static functions of
`drawmodel.obj` together. The COMDAT sections of the four functions are
the same (16 bytes, align 16) in the objects of P98012 and of B97013.
The `msvcrt.dll` of the linker does not change the groups: 4.20.6164,
4.20.6201, 5.00.7022, 5.00.7128 and 5.00.7303 give the same map. Thus
the difference is in link 5.10.7287 itself, or in objects of the 2.4
build that we do not hold. No held linker gives the retail groups.

### The import tables of the engine binaries

LINK puts the DLLs of the import directory in the order of their import
libraries on the link line. The order of the libraries also changes the
order of the imports in each DLL (the `qsort` of the linker). A search
of library orders (scratch links of the same objects; the score is the
number of IAT slots that are not retail's) gave these link lines. The
position of the objects on the line has no effect.

| Binary | Libraries, in order | Slots not retail's |
|---|---|--:|
| `Client.exe` | `mss32old`, `mss32dec`, `mss32` (descriptor), `winmm`, `dplayx`, `dinput`, `kernel32`, `user32`, `gdi32`, `ole32`, `wsock32`, `dxguid`, `StdLith`, `libcmt`, `Lith`, `RezMgr` | 214 -> 125 (of 221) |
| `server.dll` | `winmm`, `dplayx`, `kernel32`, `user32`, `ole32`, `wsock32`, `dxguid`, `StdLith`, `libcmt`, `Lith`, `RezMgr`, `mss32dec` | 49 -> 2 (of 113) |

* The import directory of `Client.exe` is now in the retail order
  (`MSS32` first). WINMM, DPLAYX, DINPUT and OLE32 have the retail
  order. MSS32 (34 slots), KERNEL32 (56), USER32 (15), GDI32 (12) and
  WSOCK32 (8) do not. (The order without `libcmt.lib`, with the engine
  libraries first, gives WSOCK32 in the retail order, but 138 slots in
  all.)
* The two slots of `server.dll` that are not retail's are in KERNEL32.
* `libcmt.lib` named after `StdLith.lib` is necessary: in other
  positions, or as a default library only, KERNEL32 of `server.dll` has
  49 to 85 slots that are not retail's.
* `Lith.lib` before `RezMgr.lib` gives the same imports as the other
  order. With it, the linker keeps the copy of `vis_DefaultFilter` in
  `visit_pvs.obj` in server.dll, not the copy in `smoveabstract.obj`.
  Retail does not keep the `visit_pvs.obj` copy: server 0x1002b936 and
  Client 0x464b10 are the import thunks of `dplayx.lib` (not in `app`
  now), and retail server.dll keeps the copy of `smoveabstract.obj`
  (`SMoveAbstract::IsServer`, 0x10028b14).
* `d3d.ren` (4 slots), `soft.ren` (3) and `ima.dll` (0): no library
  order is better than the current one. The remaining slots are probably
  from the order of the symbols in our objects.
* `SoftSnd.dll`: 67 slots of KERNEL32; the best order found gives 65.
  Not used: the gain is small, and that order is not a probable
  project file.
* `cdaudio.dll`: `user32.lib` first gives the retail directory order
  (`USER32` first), but the code layout becomes worse (bindiff 98.13% ->
  97.46%: other folded copies). Not used.

The order of the imports in each DLL also comes from the order of the
symbols in each object. Thus a source change can change it too.

## Gaps

* **Intel C/C++ 2.4 P97176 or P97241** (`d3d.ren`): not held (above,
  "The Intel compiler of d3d.ren"). B97013 (a beta, not in
  `ext/toolchains/`) shows the code marks, but it is too old for the build.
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

  The bytes: `.rdata` 157, `.data` 191, and the time stamp in the header.
  All of `.text` and `.rsrc` is retail's. Our link puts the RTTI COMDATs
  (`??_R0` to `??_R4`) of each object in the order of its sections, and
  skips the ones that an earlier object gave. The retail order of the
  type descriptors (`??_R0`, `.data` 0x43f1f8 to 0x43f2e8 and 0x43f500 to
  0x43f550) is:

  | Object | Retail | VC5 SP3 (ours) |
  |---|---|---|
  | `occsite.obj` | `XOleControlSite`, `COleControlSite`, `IOleInPlaceSite`, `XOleIPSite`, `IOleClientSite`, `XOleClientSite` | `XOleControlSite`, `IOleInPlaceSite`, `XOleIPSite`, `IOleClientSite`, `XOleClientSite`, `COleControlSite` |
  | `olemsgf.obj` | `IMessageFilter`, `XMessageFilter`, `COleMessageFilter` | `COleMessageFilter`, `IMessageFilter`, `XMessageFilter` |

  The `??_R1` to `??_R4` records follow the same order. No `nafxcw.lib`
  that we hold (VC 4.0, 4.1, 4.2, VC5 RTM, SP2, SP3, VC6 RTM) has these
  section orders: VC5 SP2's `occsite.obj` has `COleControlSite` after
  `XPropertyNotifySink`, the others at the end; every one has
  `COleMessageFilter` before `IMessageFilter`. Thus the retail
  `occsite.obj` and `olemsgf.obj` are probably of an MFC 4.2 build that
  we do not hold. No application function names these records, and the
  scoreboard compares `ShogoSrv.exe` with `linked_oracle="same-address"`.

## Third-party binaries (not scored)

| Binary | What | Evidence |
|---|---|---|
| `Smackw32.dll` | RAD Game Tools' Smacker (the movies) | no Rich header; link 2.18, 1997-05-15 |
| `mss32.dll`, `mss16.dll`, `mssb16.tsk`, `*.m3d` | RAD's Miles Sound System and its 3D providers (the 2.2 patch) | `mss32.dll`: cl 12.00.8168, link 6.00.8168, 1999-02-28 |
| `IMUSIC25.DLL`, `IMRT25.DLL`, `IMRT3225.DLL`, `IMRT1625.DLL`, `MSynth25.dll`, `AM18.dll` | Microsoft's Interactive Music Architecture 2.5 (`ima.dll` plays the music with it) | no Rich header; link 4.20, 1997-05-08 (`IMRT1625.DLL` is a 16-bit NE image) |
