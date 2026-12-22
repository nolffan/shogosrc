# Building

This file tells what the build needs, what `make` compiles, what `make
retail` does, and how CI builds without the retail game.

## What you need

* **Linux with Docker.** Each step runs in a container (`docker/Dockerfile`).
  The host needs nothing else.
* **The submodules**: `git submodule update --init`.
  * `ext/toolchains/`, the compilers (`progress/COMPILERS.md` tells which).
  * `ext/tools/`, the reconstruction tools.
  * `ext/openmiles/` (OpenMiles) and `ext/ffmpeg/` (FFmpeg), for the
    modern build only: its open middleware (`build/ext.sh`).
* **Your own image of the disc, and the 2.2 patch.** This repository does
  not supply them. Put them in `isos/` at the root of the checkout, or set
  `SHOGOSRC_ISOS=<directory>` (make mounts that directory read-only in the
  container). The directory must hold the files, not symbolic links to
  files outside it: the container cannot follow those. A hard link is
  good and uses no more disk: `ln <file> isos/`.

  The disc image must be the redump dump of
  `Shogo - Mobile Armor Division (Europe)` (redump ID 32031) or of
  `Shogo - Mobile Armor Division (USA)` (redump ID 9471). The European disc
  is preferred: if `isos/` has both, `make retail` uses the European disc.
  The USA disc gives the same binaries, thus the same reference images and
  the same byte checks (`make progress`). Only `SHOGO.REZ` (another splash
  screen in it) and `logo.smk` are different (`docs/INSTALL.md`, "What you
  need"). It can be:

  * the redump `.zip` (it is read in place; nothing is unpacked to the
    disk);
  * its `.bin` (2352-byte MODE1 sectors), with or without its `.cue`;
  * a `.iso` made from the `.bin` (2048-byte sectors).

  The patch is Monolith's `shogo_2214_full.zip` (9,588,227 bytes). Two
  copies are on archive.org: in the mirror of Monolith's FTP site (item
  `ftp.lith.com`, file `ftp.lith.com.zip`, `ftp.lith.com/pub/shogo/`) and
  on the cover disc *CD Gaming 16* (item `cd-gaming-16`, `CD Gaming
  16.iso`, `Patches/shogomad/`). `Shogo-MAD_v2.2-FULL.7z`, a 7-Zip repack
  of the same files (soggi.org), is accepted too.

  `isos/SHA256SUMS` gives the SHA-256 of each of these files. `make retail`
  hashes each file that it uses and stops if the file is not in that list.
  `SHOGOSRC_IMAGE_CHECK=0` accepts a different file; then the install is
  correct only if each installed file is correct, which is always checked.
  To check your files yourself:

  ```sh
  cd isos && sha256sum -c --ignore-missing SHA256SUMS
  ```

* **About 5.5 GB of disk**: 3.1 GB for the docker image (with Zig, for
  the modern build), 1.2 GB for the disc image in `isos/` (none if it is
  a hard link), 0.5 GB for the installed game in `out/retail/`, 0.6 GB
  for the Wine prefix (`out/wineprefix`, made by the first step that runs
  in the container), and 0.25 GB for the modern build's open middleware
  (`out/ext/`).

## What `make` does

`make` (`build/all.sh`) makes the game directory
`out/shogo-legacy-release/`:

1. **Resources.** The data of the retail game: the `.rez` archives, the
   music, the joystick configurations, `Custom/` and `Save/`. Each binary
   inside the archives (the game DLLs of 1.0, 2.0 and 2.2) is overwritten
   with zeros. The archive stays valid, but its binaries are gone.
   **1b. Update.** The files of the 2.2 patch that the game needs and
   that we do not build are in `assets/update/` (`assets/README.md`):
   `ShogoP.rez` to `SHOGOP4.REZ` (their game DLLs as zeros), the joystick
   configurations, Miles, `DE_Msg.dll` and `console.pcx`.
   `build/assets.py install` copies them into the game directory (into a
   modern build, all but Miles). They are the same bytes as the copies of
   step 1: a build with the retail game first checks `assets/update/`,
   `assets/art/` and `build/retail-ranges.txt` against it.
2. **Third-party runtime.** Smacker and the Interactive Music
   Architecture runtime, from the retail game. (Miles is the patch's:
   step 1b. The modern build takes only the Interactive Music
   Architecture runtime from the retail game; below.)
3. **Compile.** `make compile` (below).
4. **Assemble.** Our four game DLLs go into `ShogoL.rez`
   (`ext/tools/rezpack.py`), and `ShogoSrv.exe` into the root. The
   launcher gives the engine `ShogoL.rez` last, after `SHOGO.REZ`,
   `SOUND.REZ`, the `Custom` directory and `ShogoP.rez` to `ShogoP9.rez`,
   but only if the file is there (`Shogo.exe`, 0x406180). A file in a
   later archive replaces the same file in an earlier one. The retail game
   has no `ShogoL.rez`, so the engine loads our game DLLs.
   **Interim:** the legacy release build still copies the retail engine
   and launcher, with the origin `INTERIM` in `MANIFEST.txt`, until ours
   are byte-identical (`docs/PLAN.md`, packages 5 and 6). The variants
   use ours (below).
   The run scripts go into the root too: `linux-run.sh`,
   `linux-server.sh` and `windows-run.bat` (`build/game-scripts/`).
5. **Audit.** Each PE file in the directory, with its origin. The build
   fails if a file has no known origin, or if a retail archive still holds
   a binary.
6. **Package.** `build/package.sh` writes two archives of the game
   directory: `out/<name>-private.tar.gz`, the whole directory, for your
   own machines; and `out/<name>-public.tar.gz`, without the files of the
   disc, with the install scripts (`linux-install.sh`,
   `windows-install.bat`, `mac-install.command`), `RETAIL.sha256` and
   `SHA256SUMS` (`build/mkinstall.py`; `docs/INSTALL.md`). The legacy
   release build has no public archive: its engine is still the 2.2
   patch's (`INTERIM`), which no install script can take from the disc.
   `SHOGOSRC_ARCHIVES` selects the archives (default `private public`).
   `make package PACKAGE_GAME=<dir>` makes them again.

## Other targets

### `make compile`

`make compile` compiles and links what has source: the five
projects of the source release, through the workspace `build/Shogo.dsw`.
`build/compile.sh` runs `build/build.mk` in the container.
`ext/tools/dsp2mk.py` reads each project's "Release" configuration and
writes the rules. Each project builds as Developer Studio builds it: the
same flags, one source for each compile, the same outputs.

| Project | Output | Compiler |
|---|---|---|
| `RiotClientShell` | `src/Shogo/Shogo/CShell.dll` | the hybrid |
| `Object` | `src/Shogo/Shogo/Object.lto` | the hybrid |
| `ClientRes` | `src/Shogo/Shogo/CRes.dll` | the hybrid |
| `ServerRes` | `src/Shogo/Shogo/SRes.dll` | the hybrid |
| `CoolServ` | `src/Shogo/ShogoServ/Release/ShogoSrv.exe` | VC5 SP3, with its MFC |

"The hybrid" is `ext/toolchains/msvc-6.00-8168-c1xx7307`: the compiler of
VC6 RTM with the C++ front end of VC5. It runs with `/D_MSC_VER=1100`.
All the links use VC5 SP3's `link.exe`, with Microsoft's `msvcrt.dll`
(SP3's, beside it in the toolchain) in place of Wine's: Wine's `qsort`
makes the linker keep other copies of folded functions than retail, and
the layout of the image then is not retail's (`progress/COMPILERS.md`,
"The linker"). All the compiles use VC5 SP3's
headers and libraries, with the DirectX 6.0 SDK first
(`progress/COMPILERS.md`).

The compile does not read `src/` itself. It runs in `out/release-tree/`:
a copy of `src/` without the `SHOGOSRC_MODERN`, `SHOGOSRC_DEBUG`,
`LITHTECH_MODERN` and `LITHTECH_DEBUG` blocks (`ext/tools/releasesrc.py`). A block that the compiler skips still
moves the lines below it, and that can change where the compiler puts
some functions. The outputs are then copied back into `src/`.

The objects go into the `Release/` directory of each project. Beside each
output, there is a `.cmd` file (the command line) and, for each image, a
`.rsp` file (the link's response file) and a `.map` file. The scoreboard
reads these files. Only what changed is built again: a changed source, a
changed header, or a changed command line. `make TARGETS=Object` builds one
project. The jobs run in parallel (`SHOGOSRC_JOBS`, default: one for each
CPU).

To run a tool by hand (for example, to compile one object again), source
`build/env.sh` in `make shell`. It gives `run_cl`, `run_link`, `run_lib`
and `run_rc` in the same environment as the build.

### `make retail`

`make retail` installs the retail game into `out/retail/shogo-eu-2.2/`.
It does this one time; later runs only check the files. The directory is
the game directory.

`build/discs.py` does the install. It does not run the setup or anything
else from the disc or the patch. It reads the bytes of each file from the
disc image or the patch, as `build/retail-files.txt` gives them, and checks
the size and SHA-256 of each file. `build/retail-files.txt` holds no game
data. `make retail-list` (`build/discs.py scan`) writes it again from the
two discs and the patch (it needs both disc images): it reads the Joliet
file system of the European disc, the ISO 9660 file system of the USA disc
(which has no Joliet volume descriptor), and the patch's files. Each disc
is a set (`S` lines). A file that is different on the USA disc has a
variant (`A` lines) with its own size, SHA-256 and byte ranges. The
installed directory has the name `shogo-eu-2.2` also when it comes from
the USA disc. Its `MANIFEST.txt` names the set.

#### What the install is

| From | What | Files |
|---|---|---|
| The disc | the folders `Game\` and `Data\` (what the setup's "Normal Install" copies) and `Movies\` (`intro.smk`, `logo.smk`: the "Shogo Movies" component of a "Custom" install), subfolders and all, into the game directory | 311 |
| The 2.2 patch | every file of `shogo_2214_full.zip`, over the disc's files | 55 |

366 files in all. 14 files of the disc are replaced by the patch. A file
that the disc installed keeps the disc's name when the patch replaces it
(`ShogoP.rez`, not the zip's `SHOGOP.REZ`), as on Windows.

The setup copies whole folders of the disc. It writes one registry value,
`WorkingDirectory` under `HKEY_LOCAL_MACHINE\Software\Monolith
Productions\Shogo\1.0`; `make retail` writes no registry value.

The game plays the two movies from its working directory if `intro.smk`
is there, or else from the `Movies\` folder of a CD-ROM drive
(`CWinUtil::GetMoviesPath` in the source release).

### `make reference`

`build/reference.sh` copies the 15 scored binaries into `out/reference/`:
the engine, the launcher and the dedicated server from the game directory,
and the four game DLLs out of `SHOGOP3.REZ` (`ext/tools/retailextract.py`,
with `build/retail.py`). It writes the function table of each image
(`<stem>-functions.csv`) and the vtables of the C++ images
(`<stem>-vtables.csv`).

### The scoreboard

`make progress` scores our build against the retail binaries
(`progress/README.md`). It copies the binaries into `out/reference/` the
first time (`build/reference.sh`), and checks them against
`progress/reference.sha256` every time.
## Variant builds: debug and modern

`make debug`, `make modern` and `make modern-debug` make the same game
from a `build/variant.sh` tree. Each variant has its own tree,
`out/build-<variant>/`: a copy of `src/`, `build/` and `ext/tools/`,
compiled by the same `build/all.sh` with more flags. The scoreboard never
reads it, and `src/` and `out/shogo-legacy-release/` do not change.

| `make` | Game directory | Compile flags added | Link flags added |
|---|---|---|---|
| `make debug` | `out/shogo-legacy-debug/` | `/Z7 /Oy- /D SHOGOSRC_DEBUG /D LITHTECH_DEBUG` | `/DEBUG /OPT:REF /INCREMENTAL:NO` |
| `make modern` | `out/shogo-modern-release/` | `/D SHOGOSRC_MODERN /D LITHTECH_MODERN` | none |
| `make modern-debug` | `out/shogo-modern-debug/` | all of them | `/DEBUG /OPT:REF /INCREMENTAL:NO` |

The resource scripts get the same defines (`/d`). The game code
(`src/Shogo/`, `src/modern/`) tests `SHOGOSRC_MODERN` and
`SHOGOSRC_DEBUG`. The engine and Monolith's libraries (`src/engine/`,
`src/lithshared/`), which blood2src shares, test `LITHTECH_MODERN` and
`LITHTECH_DEBUG`. A variant always sets the two defines of a pair
together (`docs/MODERN.md`).

The modern builds have no RAD binary. `build/ext.sh` builds OpenMiles
(`ext/openmiles`, `-Dmss-version=5.0f`) and our Smacker player on FFmpeg
(`src/modern/smackw32/`, `ext/ffmpeg`) into `out/ext/` with Zig (in the
build image), the first time and when their inputs change. The build
installs them in place of Miles and Smacker, and it puts the two movies
in the game directory (`docs/MODERN.md`, M-13, M-14). It also builds and
installs `dslite.dll` (`src/modern/dslite/`), which the music runtime
needs on Windows NT and later and under Wine (M-15). `make modern` checks
that the two submodules are there (`make check-ext`).

The variants use our engine (`Client.exe`, `server.dll`, `d3d.ren`,
`soft.ren`, `SoftSnd.dll`, `cdaudio.dll`, `ima.dll`, `Launch.dll`) and our
launcher, built in their tree. Only `DE_Msg.dll` is still the retail one
(the 2.2 patch's, from `assets/update/`). Each variant is packaged as
`out/<name>-private.tar.gz` and `out/<name>-public.tar.gz`.
The modern build has two programs from the launcher: `Shogo.exe` starts
the game directly, and `ShogoLauncher.exe` is the launcher (M-1). The
debug builds put the `.pdb` and `.map` of each built program beside it.
`MANIFEST.txt` gives the origin of each file.

The flags come through `SHOGOSRC_CFLAGS`, `SHOGOSRC_LDFLAGS` and
`SHOGOSRC_RCFLAGS` (`build/env.sh`), which are empty for the legacy
build. `build/env.sh` refuses them outside an `out/build-*/` tree.

`make test TEST_GAME=out/shogo-modern-release` tests a variant (below).

## Playing your build

Start the game with `linux-run.sh` in the game directory (Wine), or
`windows-run.bat` on Windows. It starts the engine as the launcher does
(`docs/INSTALL.md`). The legacy launcher is `Shogo.exe`. Under Wine:
`cd out/shogo-legacy-release && wine Shogo.exe`.

The modern build starts the same way with its `Shogo.exe` (the game
directly) or `ShogoLauncher.exe` (the launcher). It keeps its settings
in `launcher.ini` beside them, not in the registry (`docs/MODERN.md`, M-1
and M-3).

### `make test`: play it

`make test` starts the game directory under Xvfb in the build container
(`build/playtest.sh`) and drives it with two input scripts:

* `build/playtest-menu.txt`: the main menu, the single player menu, back,
  and a move of the selection.
* `build/playtest-level.txt`: the first level (`Worlds\01_Ambush`): move,
  turn, fire, quick save (F6; the test fails if `Save/Quick.sav` is not
  written), move on, quick load (F7).

The engine starts with the command line of the launcher: the same
archives in the same order, then the renderer (`d3d.ren`) and a
640x480x16 screen mode. In a modern game directory (it has
`ShogoLauncher.exe`) the test starts `Shogo.exe` instead, which makes
that command line itself; the test gives it only the renderer, the
screen mode and its own arguments (`PLAYTEST_EXE` selects the program). The results go into `out/play/menu/` and
`out/play/level/`: `result.txt` (ALIVE, EXITED or CRASHED), `wine.log`,
and the screenshots in `shots/`. The test fails unless the game is still
running at the end. `TEST_GAME=<dir>` tests another game directory (for
example `out/shogo-modern-release`); the results then go into
`out/play/menu-<dir>/` and `out/play/level-<dir>/`. The game directory itself does not change:
each run has its own copies of `autoexec.cfg` and `Save/`.

### `make mptest`: play it in multiplayer

`make mptest` tests multiplayer in a modern game directory
(`MPTEST_GAME=<dir>`, default `out/shogo-modern-release`) with
`build/mptest.sh`. It runs a local GameSpy master
(`build/gamespy.py stub`), the dedicated server `ShogoSrv.exe`, and two
clients: one joins with `+Connect` (`build/mptest.txt`), and one finds
the server in the TCP/IP join dialog through the master's list
(`build/mptest-list.txt`). The container has no network (`--network
none`), so nothing goes to the Internet. The results go into
`out/play/mptest-server/` (`stub.log`, `queries.txt`, `result.txt`: PASS
or FAIL), `out/play/mptest-client/` and `out/play/mptest-list/`.
`docs/MODERN.md`, M-18, tells what it checks.

## Without the retail game: the CI build

`make NODISCS=1 <target>` builds any variant without the retail game
(`make NODISCS=1`, `make NODISCS=1 modern`, ...). It compiles every
binary as always: the only retail data that the compile reads is the
launcher's art, which is in `assets/art/` (`assets/README.md`;
`build/build.mk` copies it into `src/Shogo/Launcher/res/`). Steps 1 and 2
copy no data: `build/nodiscs.py` writes only their `MANIFEST.txt` rows,
from `build/retail-files.txt`; in a modern build, also the rows of the
two movies (`build/nodiscs.py movies`). The modern build installs its open
middleware (step 2) as always. Step 1b copies `assets/update/` as always.
The game directory is `out/<name>-nodiscs/`, with `NOT-PLAYABLE.txt` in
it; it does not play. Its public archive, `out/<name>-public.tar.gz`, is
the same as the public archive of a build with the retail game.

| File | What it is | Written by | Checked by |
|---|---|---|---|
| `assets/art/` | the retail art of the launcher | `make art` (`build/art.py write`) | `make art-check`; each build with the retail game |
| `assets/update/` | the 2.2 patch's files that the game needs | `build/assets.py write <retaildir>` | `make art-check`; each build with the retail game |
| `build/retail-ranges.txt` | the game DLLs inside the disc's `SHOGO.REZ` that the build zeroes, and the archive's SHA-256 after that, for each variant of the archive (the European and the USA disc) | `make retail-ranges` (`build/discs.py ranges write`: the rows of the installed variant; it keeps the others) | each build with the retail game (the rows of the installed variant) |

`make progress-ci` checks the build against `progress/hashes/`. It does
not need the retail game: it finds no new matches, but it fails when a
recorded function or resource changes. `make progress-update` records
these hashes from the full check.

`make ci` is what CI does for the legacy release build: `make NODISCS=1`,
then `make progress-ci`.

### CI

`.github/workflows/ci.yml` runs on each push and pull request. The job
`prepare` builds the docker image into the cache. Then four jobs build the
four variants at the same time, each with `make NODISCS=1 <target>` and
`SHOGOSRC_ARCHIVES=public`: `shogo-legacy-release` (`make`, then `make
progress-ci`: the byte check), `shogo-legacy-debug`,
`shogo-modern-release` and `shogo-modern-debug`. Each job but the legacy
release uploads its public archive as a workflow artifact. Each job needs
the submodules `ext/tools` and `ext/toolchains`; the modern jobs also need
`ext/openmiles` and `ext/ffmpeg` (one commit of each). The commit of
`ext/openmiles` that this repository records must be on the fork's branch
`miles6-fixes-rebased`, pushed, or the modern jobs fail.

The job `release` publishes the modern build:

* On each push to `master` whose builds pass, the pre-release `nightly`
  moves to the commit. Its archives are `shogosrc-nightly-<commit>.tar.gz`
  and `shogosrc-debug-nightly-<commit>.tar.gz`. Its text is
  `.github/nightly_notes.md` and `.github/release_notes.md`.
* On a tag `v*` (for example `v0.1.0-alpha`), a release of that tag, with
  `shogosrc-<tag>.tar.gz` and `shogosrc-debug-<tag>.tar.gz`. A tag with a
  hyphen is a pre-release. Its text is `.github/release_notes.md` and
  GitHub's list of changes.
