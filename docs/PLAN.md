# The plan

*Shogo: Mobile Armor Division* from source, split into packages. Each
package can be picked up again after an interruption. The first aim is
**a game that runs** with every binary built here. The second aim is
**byte-identity** with the retail game at 2.2 (the legacy build), held by
`make progress`. The modern build (`SHOGOSRC_MODERN`) comes after.

Shogo (Monolith, 1998) is the first LithTech game: LithTech 1.0, two
years before *No One Lives Forever*'s engine. Monolith released Shogo's
game code (2.2) in 1999, but never the engine. No source of a LithTech 1.x
engine is known.

## What there is

| Source | What it is | For |
|---|---|---|
| The Shogo source release (`src/Shogo`, "SHOGO SOURCE CODE v 2.2", with its EULA; Monolith's `shogsrc22.zip` of 1999-03-11, an InstallShield 3 setup, is on archive.org's mirror of Monolith's FTP site, `ftp.lith.com`, `pub/shogo/`) | Monolith's game code at 2.2: `ClientShellDLL` (88 `.cpp`), `ObjectDLL` (125 `.cpp`), `ClientRes`, `ServerRes`, `Shared` (4 `.cpp`), `ShogoServ` (the dedicated server, MFC, 9 `.cpp`), `AppHeaders` (the engine's SDK headers), `Misc` (Monolith's prebuilt `GameSpyMgr.lib`, `server_interface.h`) and `softdib.ren` (a debug renderer). VC5 `.dsp` projects, and VC6 ones for the two game DLLs (`object_60.dsp`, `RiotClientShell_60.dsp`) | `CShell.dll`, `Object.lto`, `CRes.dll`, `SRes.dll` and `ShogoSrv.exe`, as Monolith built them. Imported as it is in package 2: byte-identical to the files of `shogsrc22.zip` (`docs/LICENSE_NOTES.md`) |
| The LithTech 1.x SDK and dev setup (`rez`'s `lithtech-ftp-dump`: `ltsdk242`, `os_ltdev`; with `New3DMax/ShogoObjects.doc`) | `ltsdk242`: the engine as licensees had it in December 1998 (`data/core`: `Client.exe`, `server.dll`, `d3d.ren`, `soft.ren`, `softdib.ren`, `SoftSnd.dll`, `cdaudio.dll`, `ima.dll`, `DE_Msg.dll`), the SDK headers (`data/api`), samples with source, DEdit, the help file `LITHTECH.HLP`. `os_ltdev`: a dev setup of May 1998 (an older `Client.exe`, `d3dRender.dll`, the tools, `appheaders`, sample code). No engine source, no symbols | the engine's interfaces; witnesses for the engine between 1.0 and 2.2: `ltsdk242`'s `cdaudio.dll`, `ima.dll` and `SoftSnd.dll` are byte-identical to 2.2's, and its `Client.exe`, `server.dll` and renderers are of December 1998, between 2.1 and 2.2 |
| The Shogo tool releases (Monolith's `stools22.zip`, 1999-03-11, on the `ftp.lith.com` mirror; ModDB's `shogo_tools22.zip` is the same file, MD5 `1fcd398f0ff07709f6e2d9e56735e863`; archive.org `shogo-mad-dev-tools`, `shogo_tools.zip`) | DEdit, ModelEdit, the processors, the help file | the engine's file formats; `../lithtools` (our LithTech tools) |
| `../lithtools` | our reconstruction of the LithTech tools of the later engines | the world, model and texture formats, where they are the same |
| *Blood II: The Chosen* (Monolith, 1998; `../blood2src`) | the next LithTech 1.x game, two months after Shogo | the sibling project: the same engine generation, a second witness for every engine function |
| nolfsrc's engine (`../nolfsrc/src/engine`) | NOLF's engine (LithTech "Talon", 2000) reconstructed to compile to NOLF's retail bytes | the nearest engine source there is. It is two years later and much changed (new renderer interface, new sound and networking), so it helps with names, structures and the parts that stayed, not as a base to bring back |
| The other Shogo releases (`rez`'s `shogo-*`) | the 1.0 discs (Europe, France, Germany, Italy, Japan, USA), the USA OEM build, and the two USA rereleases | witnesses for 1.0, for what 2.0 to 2.2 changed, and for 2.2 itself (below) |

There is no Shogo or LithTech 1.x PDB or map anywhere that could be found
(2026-12).

## The retail game

`out/retail/shogo-eu-2.2` (`build/retail.sh`, `build/discs.py`): the
European disc, with Monolith's last patch, 2.2 (build 2.2.14, 9 March
1999), over it. Shogo had no GOTY edition. The European release is the
one we prefer, and with the patch it is complete: every binary is 2.2.

* **The disc.** The redump dump of *Shogo - Mobile Armor Division
  (Europe)*. Its setup (InstallShield 5) copies whole folders of the disc.
  The install takes the `Game` and `Data` folders ("Normal Install") and
  the `Movies` folder (a "Custom" install's "Shogo Movies" component), all
  into the game directory.
* **The patch.** Monolith's `shogo_2214_full.zip` (9,588,227 bytes,
  1999-03-09), the "full" 2.2 patch, which updates any version (1.0, 1.1,
  2.0, 2.1) to 2.2. It is a plain zip that you unzip into the game
  directory (its notes call it `shogo_22_full.zip`). It is on
  archive.org's mirror of Monolith's FTP site (item `ftp.lith.com`,
  `pub/shogo/`), and the same file is on the cover disc *CD Gaming 16*
  (item `cd-gaming-16`, `Patches/shogomad/`). There was also
  `shogo_2214_upgrade.zip`, for 2.1 only. It holds the new engine, launcher and
  dedicated server, Miles (3D sound), the joystick configurations, and
  four archives: `SHOGOP.REZ` (2.0, November 1998: game DLLs, models,
  textures, a level), `SHOGOP2.REZ` (2.0: the fixed multiplayer levels),
  `SHOGOP3.REZ` (the 2.2 game DLLs) and `SHOGOP4.REZ` (2.2: sounds). The
  launcher adds the `ShogoP*.rez` archives after `SHOGO.REZ` and
  `SOUND.REZ` (its strings name `ShogoP.rez` to `ShogoP9.rez`), so the
  2.2 game DLLs in `SHOGOP3.REZ` are the ones that run (to be confirmed
  in package 6). A 7-Zip repack of the same 55 files
  (`Shogo-MAD_v2.2-FULL.7z`, soggi.org) is accepted too.

**The USA Rerelease discs are 2.2.** Their engine, renderers, sound and
music drivers, `DE_Msg.dll`, launcher, dedicated server, Miles, and the
four game DLLs (in their own `SHOGO.REZ`, which has the patch's archives
merged into it) are byte-identical to the patch's. They differ from the
European disc with the patch only in `Launch.dll` (a larger build of the
same day, 1998-09-13), the `EReg` registration folder, their own merged
archives, and a few small files (no patch notes, the Saitek joystick
files as a zip, `Custom/custom.txt`). We choose the European disc with the
patch: it is the European release, the patch is Monolith's own file, and
the binaries are the same. The rereleases stay a second witness (and the
source of the second `Launch.dll`).

| Binary | What | Size | Functions (own code, enumerated) |
|---|---|--:|--:|
| `Client.exe` | the engine; DirectInput, DirectPlay, Miles | 582,144 | 2,240 |
| `server.dll` | the engine's server | 329,216 | 1,415 |
| `d3d.ren` | the Direct3D renderer (DirectDraw/Direct3D, DirectX 6) | 305,152 | 337 |
| `soft.ren` | the software renderer | 258,048 | 304 |
| `SoftSnd.dll` | the sound driver (DirectSound) | 102,912 | 71 |
| `cdaudio.dll` | the CD-audio music driver (MFC, static) | 124,416 | 57 |
| `ima.dll` | the music driver for Microsoft's Interactive Music Architecture | 63,488 | 88 |
| `Launch.dll` | the engine's command-line helper (the disc's, 1998-09-13) | 60,928 | 19 |
| `DE_Msg.dll` | the engine's message strings | 32,768 | resources (8) |
| `Shogo.exe` | the launcher (MFC, static) | 830,464, nearly all resources | 164 |
| `ShogoSrv.exe` | the dedicated server (MFC, static) | 292,352 | 230 |
| `CShell.dll` | the game: client (in `SHOGOP3.REZ`) | 525,824 | 1,299 |
| `Object.lto` | the game: server objects (in `SHOGOP3.REZ`) | 1,016,832 | 3,397 |
| `CRes.dll`, `SRes.dll` | the game's resources (in `SHOGOP3.REZ`) | 179,200, 38,912 | resources (149, 21) |

9,621 functions in all. Every binary is Visual C++ 5.0's, with two
linkers, and the 2.2 game code has objects of a VC6 RTM compiler: see
`progress/COMPILERS.md`. Nothing is protected or encrypted. Third-party,
and not built here: Smacker (`Smackw32.dll`), Miles (`mss32.dll`,
`mss16.dll`, the `.m3d` providers), and Microsoft's Interactive Music
Architecture (`IMUSIC25.DLL`, `IMRT*.DLL`, `MSynth25.dll`, `AM18.dll`).

## Ground rules (every package)

- **Source.** Game code is the source release, kept as Monolith wrote it.
  What the retail binaries do differently is changed in place and marked
  `RETAIL:` with the retail address (`0x...`). Engine code is written from
  the retail disassembly, citing the address, with the SDK headers
  (`AppHeaders`) as its interface and nolfsrc's engine for names and
  structures where the code is the same.
- **Compiler.** The toolchain each binary's Rich header names
  (`progress/COMPILERS.md`): Visual C++ 5.0 (`msvc-5.00-7303`) for the
  1998 objects; for the 2.2 objects (the game DLLs, and the 8168 objects
  of the engine) the hybrid of VC6 RTM's back end and VC5's front end;
  `msvc-5.00-7303`'s linker in place of link 5.10.7287, with Microsoft's
  `msvcrt.dll`, not Wine's (its `qsort` decides which copy of a folded
  function the linker keeps). Prove the flags per binary.
- **Project files.** The release's VC5 `.dsp` files (`ext/tools/dsp2mk.py`).
- **Legacy vs modern.** `SHOGOSRC_MODERN` gates every fix and feature, and
  `SHOGOSRC_DEBUG` the debug build's logging; the legacy build must keep
  compiling to the retail bytes.
- **Retail bugs.** Every bug found goes into `docs/RETAIL_BUGS.md`, fixed
  (if at all) only behind `SHOGOSRC_MODERN`.
- **Commits.** Small commits, each leaving the tree building.

## Packages

| # | Package | Depends on | Status |
|---|---|---|---|
| 1 | `scaffold`: submodules (`ext/tools`, `ext/toolchains`), `make retail` from the disc and the 2.2 patch, the build image, `make reference`/`progress`, `targets.py`, `COMPILERS.md` | -- | done (below) |
| 2 | `import`: the source release into `src/`, as it is, with its EULA, and `docs/LICENSE_NOTES.md`, as nolfsrc's | 1 | done (below) |
| 3 | `build`: `build/env.sh`, `build/build.mk` and `build/compile.sh` for `msvc-5.00-7303` under Wine, `build/all.sh` assembling a game directory, `build/variant.sh` (debug, modern); the hybrid compiler (`msvc-6.00-8168-c1xx7307`) for the 2.2 objects | 2 | done (below) |
| 4 | `game`: `CShell.dll`, `Object.lto`, `CRes.dll`, `SRes.dll` and `ShogoSrv.exe` from the release; the 2.2 objects' compiler (found: the hybrid); `GameSpyMgr.lib` placed | 3 | the four game DLLs done: all their sections are retail's; `ShogoSrv.exe` to do (below) |
| 5 | `engine`: `Client.exe`, `server.dll`, `d3d.ren`, `soft.ren`, `SoftSnd.dll`, `cdaudio.dll`, `ima.dll`, `DE_Msg.dll`, `Launch.dll` from the retail disassembly, with the SDK headers, `ltsdk242`'s and the 1.0 binaries as witnesses, Blood II's engine beside it, and nolfsrc's engine for what stayed the same | 3 | all functions written, all binaries link, the game plays on them; near functions in progress (below) |
| 6 | `launcher`: `Shogo.exe` (MFC) from the retail disassembly | 3 | in progress: the project and `RezFind.cpp` done (below) |
| 7 | `boot`: the built binaries in the game under Wine, to the menu, a level, saving and loading (`make test`, `build/playtest.sh`) | 4-6 | done with the retail engine and with ours (d3d.ren and soft.ren; `out/shogo-ours-engine`) |
| 8 | `match`: byte-matching, module by module, held by `make progress` | 4-6 | |
| 9 | `modern`: the modern build (`SHOGOSRC_MODERN`, `docs/MODERN.md`) | 7 | |
| 10 | `release`: `-private`/`-public` archives, install scripts from the player's own disc (`build/package.sh`, `build/mkinstall.py`, `build/game-scripts/`; the 2.2 patch's files in `assets/update/`), and the GitHub Actions workflow that builds the four variants without the retail game (`NODISCS=1`, `assets/art/`) with `make progress-ci` on the legacy release, and publishes the modern build (nightly, tags) | 7, 9 | done: `.github/workflows/ci.yml`, `docs/INSTALL.md`, `docs/BUILDING.md` (CI) |

## Notes per package

### 1. scaffold

Done.

- `make retail` installs `shogo-eu-2.2` from the European disc image (or,
  without it, the USA disc image) and the 2.2 patch (`build/discs.py`; `docs/BUILDING.md`): 366 files, each
  checked against `build/retail-files.txt`.
- `make reference` extracts the 15 retail binaries (the four game DLLs out
  of `SHOGOP3.REZ`, `build/retail.py`) and enumerates them; `make
  progress` scores 9,621 functions, all unwritten.
- `targets.py`'s `app` boundaries are provisional (the first runtime
  member `ext/tools/libscan.py` finds, with VC5's `libcmt.lib`, and VC6's
  `nafxcw.lib` standing in for VC5's MFC). Pin each from our own `.map`
  once the binary links, as nolfsrc did.

### 2. import

Done.

- `src/Shogo/` is the release as it came: `AppHeaders`, `ClientRes`,
  `ClientShellDLL`, `Misc`, `ObjectDLL`, `ServerRes`, `Shared`,
  `ShogoServ`. Its readme and licence are `src/MONOLITH-README.txt` and
  `src/MONOLITH-EULA.txt`. Every text file has LF line endings, except the
  five `.txt` files of `ClientRes` (`.gitattributes`): retail `CRes.dll`
  embeds them byte for byte with CRLF, as it embeds `bitmap1.bmp`.
- `softdib.ren`, the release's debug renderer, is in
  `progress/reference/` (`progress/reference/README.md`). It is not the
  build that `ltsdk242` has.
- The files are byte-identical to Monolith's `shogsrc22.zip` (the
  InstallShield 3 `data.z`, 550 files; `docs/LICENSE_NOTES.md`).
- Seen on the way, for package 3: the release has VC5 `.dsp` files for
  its five projects (and VC6 ones for the two game DLLs); `CoolServ.rc`
  names `res\CoolServ.ico`, which is `Res/coolserv.ico` in the release (the
  file names are not in one case).

### 3. build

Done.

- `build/Shogo.dsw` (ours: the release has no workspace) names the five
  projects. `build/build.mk` (avp2src's, reduced) builds their "Release"
  configurations through `ext/tools/dsp2mk.py` (`docs/BUILDING.md`).
  `make` runs it.
- The 2.2 game code compiles with the hybrid (`msvc-6.00-8168-c1xx7307`,
  `/D_MSC_VER=1100`), and the dedicated server with VC5 SP3 and its MFC.
  All the links use VC5 SP3's link 5.10.7303, with Microsoft's
  `msvcrt.dll` (package 4). The resource scripts use
  VC6 SP6's rc, because VC5 SP3 has none.
- The dedicated server's project names Monolith's own paths
  (`\proj\de\...`). `AppHeaders` and `Misc` take their place on
  `INCLUDE`, and `Misc` (`GameSpyMgr.lib`) on `LIB`.
- The first build, from the release with no change: all five images have
  the size of the retail images. `CRes.dll` and `SRes.dll` are identical,
  resource by resource. `CShell.dll` has 1,221 identical functions (99.7 %
  of its code), `Object.lto` 2,512 (96.6 %), `ShogoSrv.exe` 165 (97.8 %).
- `build/all.sh` (`make`) makes `out/shogo-legacy-release/`: the retail
  data with every retail binary in the archives zeroed, the third-party
  runtime, our game DLLs in `ShogoL.rez`, our `ShogoSrv.exe`, and, for now,
  the retail engine and launcher (`INTERIM` in `MANIFEST.txt`, until
  packages 5 and 6). The launcher gives the engine `ShogoL.rez` last in
  its rez stack, if the file is there (`Shogo.exe`, 0x406180), and the
  retail game has none. A smoke test under Xvfb (the retail engine with
  the launcher's rez stack): the engine loads `cshell.dll` and `cres.dll`
  from the stack, which can only be ours, and keeps running. The renderer
  does not start under Xvfb: a boot test is package 7's.
- `build/variant.sh` (`make debug`, `make modern`, `make modern-debug`)
  compiles a copy of `src/` in `out/build-<variant>/` with
  `SHOGOSRC_DEBUG` or `SHOGOSRC_MODERN`; `build/all.sh` makes a game
  directory of it (`SHOGOSRC_VARIANT`). `build/compile.sh` compiles in
  `out/release-tree/`, `src/` without those blocks
  (`ext/tools/releasesrc.py`), and copies the outputs back.

### 4. game

The four game DLLs and `ShogoSrv.exe` are done (`ShogoSrv.exe`: the
MFC data below aside).

- `CShell.dll` and `Object.lto`: every function is identical (1,232 and
  3,358, `linked_oracle="same-address"`), and all bytes of `.text`,
  `.rdata`, `.data` and `.reloc` are retail's. Only the PE header is
  different: the time stamp, and the Rich header of link 5.10.7303 in
  place of 7287 (`progress/COMPILERS.md`, "The linker").
- `CRes.dll` and `SRes.dll`: the same as retail except the time stamp.
- Two changes made this:
  - The linker runs with Microsoft's `msvcrt.dll` 5.00.7022, not Wine's.
    The linker sorts the functions that it folds (`/OPT:ICF`) with
    `qsort`, and keeps the first of each group. Wine's `qsort` orders
    equal elements differently, so under Wine the linker kept other
    copies, and all functions after them moved (`Object.lto`: 541,941
    bytes different; with Microsoft's `msvcrt.dll`: 195, all in the
    header).
  - `MainMenu.cpp`: `PATCH_VERSION` is "v 2.2.14" in retail (0x1000a450,
    `CMainMenu::LoadSurfaces`), "v 2.2.15" in the source release. Marked
    `RETAIL:`.
- `ShogoSrv.exe` (the dedicated server): every function is identical
  (191, `linked_oracle="same-address"`), and all bytes of `.text` and
  `.rsrc` are retail's. The 14 "todo" functions of the earlier score were
  MFC code (inline COMDATs of `nafxcw.lib` and `occmgr.obj`, 0x4084a0 to
  0x4085db) inside the `app` range of `progress/targets.py`; the range now
  ends at 0x4084a0. The 28 "small" functions (26 initialisers and thunks
  of the server, 2 of `occmgr.obj`) were the same bytes, but the masked
  compare could not prove them.
  All the bytes that differ in `.rdata` and `.data` are
  in two objects of MFC's `nafxcw.lib`: `occsite.obj` and `olemsgf.obj`
  (the order of their type descriptors, interface maps and vtables). Thus
  retail linked another build of MFC 4.2 than VC5 SP3's, or link 5.10.7287
  places that data in another order. VC5 RTM's MFC (`msvc-5.00-7022`) and
  SP2's (`msvc-5.00-7153`) are further from retail (`progress/COMPILERS.md`,
  "Gaps"). Open until one of the two is found.

### 5. engine

Shogo's engine and Blood II's are the same generation, built nine days
apart (Blood II 2.1: 24 February 1999; Shogo 2.2: 5 March 1999). The
functions whose bodies are the same (addresses masked): `soft.ren` all;
`SoftSnd.dll` about 85%; `server.dll` about 45%; `Client.exe` and
`d3d.ren` less (other structures, other features).

Agreed with blood2src and the scaffolding session:

- shogosrc writes the engine now, in `src/engine/`, one directory per
  binary.
- The engine source does not depend on the game. A difference between
  the games goes behind a define, or in a file that the game owns.
- blood2src takes the engine later in one import commit that names the
  shogosrc commit, and then adds Blood II's differences. A shared
  repository is the user's decision.

Compilers (Rich headers): `Client.exe` and `server.dll` have the game
DLLs' mix (C objects of cl 8168, C++ objects with no `@comp.id`).
`soft.ren`, `d3d.ren`, `SoftSnd.dll`, `cdaudio.dll`, `ima.dll` and
`Launch.dll` have no `@comp.id` objects. The renderers have `.data1` and
`CONST` sections (Intel C/C++ or MASM). The surveys are in
`docs/surveys/`; the compilers are in `progress/COMPILERS.md`.

The layout of `src/engine/`:

| Directory | Binary | Status |
|---|---|---|
| `launch/` | `Launch.dll` | all code bytes the same as retail |
| `softsnd/`, `cdaudio/`, `ima/` | the sound DLLs | written, link; SoftSnd 145 identical, cdaudio 50, ima 69 (near functions left) |
| `d3d/` | `d3d.ren` (Intel C 2.4) | written, links; about 232 identical, 89 near (most of them need an older 2.4 build that is not held: progress/COMPILERS.md) |
| `soft/` | `soft.ren` (Intel C 3.0) | written, links; about 214 identical, 62 near |
| `shared/`, `client/`, `server/`, `inc/` | `Client.exe`, `server.dll` | written, both link; Client 1899+ identical, server 1285+ (baseline a10b2b4); near functions in progress |
| `lib/` | StdLith, RezMgr, Lith | every function the same as retail |

Runtime: `make test GAME=out/shogo-ours-engine` (the retail game with our
eight engine binaries) gives ALIVE for the menu and the level, with
`d3d.ren` and with `soft.ren` (`PLAYTEST_RENDERER=soft.ren`); quick save
and quick load work, and the level draws as retail. The faults found on
the way were all ours (commits 7acb2e8, a708a54).

Near functions are worked in worktrees (`ext/tools/agentwt.sh`), one
agent for each group of files; the coordinator merges the branches. The
brief is `out/engine/BRIEF-wt.md`, with the source forms found so far.

### 6. launcher

`Shogo.exe` has no source. `src/Shogo/Launcher/Launcher.dsp` is our
project, in `build/Shogo.dsw`: VC5 SP3 and its MFC, the same as the
dedicated server. The launcher's `RezFind.cpp` functions are the same
bytes as the server's. This proves the compiler.

- The sources are in the order of the retail image (the link order).
  Each source gives its address range.
- The art is read out of the retail `Shogo.exe` (`rsrc2rc.py`); it is
  not in git. Miles' import libraries are made from `libs/mss32.def`.
- `build/one.sh <object>` compiles one object under a lock. Several
  sessions can use it at the same time. `ext/tools/fndiff.py` compares
  a function of the object with retail.
- The files are written in parallel by agents, one range each
  (`cdcheck` + `dlgcustom`, `dlgdisplay`, `dlghelp` + `preview`,
  `launcher`, `gamedlg`, `dlgconfig` + `dlgsound` + `Utils`), and a
  survey of the library region (MFC, CRT, `CRegMgr` at 0x4161f0).
- A static initialiser (`_$E`) is where the file defines its globals,
  usually at the top: the groups at 0x4013b0 and 0x404a10 start
  `dlgcustom.cpp` and `launcher.cpp`.
- Monolith's libraries are projects of their own in `src/lithshared/`
  (`RegMgr`, `RegMgr32`, `DibMgr`, `MusicMgr`). `RegMgr32` is VC 4.2
  code (progress/COMPILERS.md).
- Status: 125 of 137 application functions are the same at the retail
  address; the other 12 are the same code at other addresses. The
  library range is 48 of 49 functions (one `lea` in `CDib::InitBmp`).
  The images are not yet the same. Open: the MFC copies that our linker
  keeps (link 7303 for 7287), six funclets with other stack slots, the
  import thunk order inside each DLL, the string order in
  `cdcheck.obj`, and four resources from `rsrc2rc.py`.
- Until the images are the same, `progress/data-known.txt` accepts all
  text differences of `Shogo.exe`.

### 7. boot

`make test` (`build/playtest.sh`, `docs/BUILDING.md`) passes with our
four game DLLs and the retail engine and launcher (INTERIM):

- the main menu, the single player menu and back
  (`build/playtest-menu.txt`);
- the first level, `Worlds\01_Ambush`: the HUD, a radio message, movement,
  turning, firing (the ammunition goes down), a quick save
  (`Save/Quick.sav`) and a quick load to the saved place
  (`build/playtest-level.txt`).

Notes:

- `ext/tools/playtest.sh` is NOLF2's (`Lithtech.exe`, a command file).
  Shogo's engine takes its arguments on the command line, so
  `build/playtest.sh` is its own, smaller script with the same idea.
- `xvfb-run` uses a variable `ARGS` itself: the game's arguments go in a
  file (`argv.txt`).
- The container has no sound card. Without ALSA's null device, the game
  stops at "Could not initialize sound".
- `d3d.ren` runs on Wine's Direct3D (llvmpipe) under Xvfb.
- Still to do: the dedicated server (`ShogoSrv.exe`) and the launcher
  (`Shogo.exe`) under the test. They come with packages 5 and 6, when they
  are ours to test.

### 9. modern

What the modern build is to have, besides the fixes in `RETAIL_BUGS.md`
(`MODERN.md` keeps the inventory as items land):

- widescreen support with modern resolutions, and an option to keep 4:3
  in the cinematics;
- a borderless window fullscreen mode;
- unlocked frame rates, with limits of 60, 120, 144, 240 and none, with
  no effect on physics or animation (multiplayer too);
- field-of-view configuration;
- up to 16x anisotropic filtering and up to 8x antialiasing;
- raw mouse input;
- XInput for controllers, in place of DirectInput joysticks;
- 32-bit colour in place of the 16-bit defaults;
- multiplayer again, through services such as OpenSpy (GameSpy's master
  servers are gone);
- open-source replacements for the proprietary libraries: Smacker (the
  movies), Miles (3D sound), and Microsoft's Interactive Music
  Architecture (the music);
- the launcher as `ShogoLauncher.exe`, with `Shogo.exe` starting the game
  directly, as if Launch had been clicked; the launcher stays open after
  it starts the game (for Steam's overlay and Remote Play);
- settings and saved games beside the executable, never in the registry
  or `APPDATA`.

## The tree

* `src/Shogo/` -- Monolith's *Shogo Source Code v 2.2*, as it came, with
  the `RETAIL:` changes, and `src/MONOLITH-README.txt`,
  `src/MONOLITH-EULA.txt`, its readme and its licence
  (`docs/LICENSE_NOTES.md` tells what is whose).
* `src/engine/` -- the engine, one directory for each binary
  (`src/engine/SPLIT.md`; package 5). `src/lithshared/` -- Monolith's
  small libraries (StdLith, RezMgr, RegMgr, ...).
* `build/` -- the build scripts: `all.sh` (`make`), `build.mk`,
  `compile.sh` and `one.sh` (the compile), `variant.sh` (`make debug`,
  `make modern`), `discs.py`, `retail.py` and `retail.sh` (the retail
  install), `reference.sh` and `progress.sh` (the scoreboard),
  `playtest.sh` (`make test`).
* `progress/` -- the scoreboard's table, baseline and evidence
  (`progress/README.md`; `progress/targets.py`: what is scored;
  `progress/COMPILERS.md`: what built each binary).
* `docs/` -- `BUILDING.md`, `INSTALL.md`, `PLAN.md`, `MODERN.md`,
  `RETAIL_BUGS.md`, `CONSOLE.md`, `VARIABLES.md`, `LICENSE_NOTES.md`,
  and `surveys/` (the engine surveys).
* `ext/tools/`, `ext/toolchains/` -- the reconstruction tools and the
  compilers (submodules).
* `isos/` -- your disc image and the patch (not committed;
  `isos/SHA256SUMS` is).

## Open questions

- **link 5.10.7287.** Every image was probably linked with it: the
  "`Linker510` 7287" row of nine images is the `.exp` object of a DLL with
  exports, not the linker's own row (`progress/COMPILERS.md`). No VS97
  service pack or SDK that has been searched shipped it. Find it.
- **The hybrid compiler of the 2.2 objects** (found: VC6 RTM's `cl.exe` and
  `c2.dll` with VC5's `c1xx.dll`, `/D_MSC_VER=1100`;
  `progress/COMPILERS.md`). It gives every function of the game DLLs.
  Still open: do the engine's 8168 objects (`Client.exe`, `server.dll`,
  `d3d.ren`) use it too.
- **The stretch between the two runs of `libcmt.lib`** in `Client.exe`,
  `server.dll` and `SoftSnd.dll` (C++ code with unwind funclets): whose it
  is.
- **What the "Custom" install does with the movies.** `build/discs.py`
  puts `intro.smk` and `logo.smk` in the game directory, where the game
  looks first (`CWinUtil::GetMoviesPath`); check it against the setup
  script (`SETUP.INS`).
- **`shogo_22_server.zip`** (a later `SHOGOP2.REZ` with more start points
  in the multiplayer levels) and **`d3d3dnow.ren`** (the 3DNow! renderer),
  both announced in the 2.2 notes as separate downloads: neither has been
  found.
