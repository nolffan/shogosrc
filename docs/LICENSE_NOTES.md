# What is whose

This repository contains code from different origins under different terms.
This file tells which is which. It is not legal advice, and it grants
nothing.

## In this repository

| Path | Origin | Terms |
|---|---|---|
| `src/Shogo/` | **Monolith Productions**: *Shogo Source Code v 2.2* (March 1999). It contains the game code (`ClientShellDLL`, `ObjectDLL`, `ClientRes`, `ServerRes`, `Shared`), the dedicated server (`ShogoServ`), the SDK headers of the engine (`AppHeaders`) and `Misc` (Monolith's prebuilt `GameSpyMgr.lib` with its header, and the engine's `server_interface.h`). It is unmodified, except for these changes. The line endings are LF. (The five `.txt` files of `ClientRes` keep their CRLF, because `CRes.dll` embeds them byte for byte.) This project also makes these changes in place: what the retail 2.2 binaries do differently (`RETAIL:` comments), and the changes inside `#ifdef SHOGOSRC_MODERN` blocks. These blocks are the fixes and features of the modern build, and they were written for this project. The legacy build compiles none of them | Monolith's end-user licence for the release, in `src/MONOLITH-EULA.txt`. Read it. Among other things, it restricts redistribution of the source. It requires that variations are free, that they work only with the full game, and that they say Monolith does not make or support them |
| `src/MONOLITH-README.txt`, `src/MONOLITH-EULA.txt` | The readme of the release (`Readme.txt`) and its end-user licence (`EULA.txt`). They are unmodified, except for line endings | The same as `src/Shogo/` |
| `progress/reference/softdib.ren` | **Monolith Productions**: the debug renderer of the same release. It is unmodified. It is never built into anything (`progress/reference/README.md`) | The same as `src/Shogo/` |
| `src/modern/smackw32/` | The `smackw32.dll` of the modern build, a Smacker player on FFmpeg (M-13). It follows the Bink player of the reference projects (avp2src, tron20src) | Written for this project. No licence is declared |
| `src/modern/dslite/` | The `dslite.dll` of the modern build (M-15): one export, `DirectSoundCreate`, which the loader forwards to the system's `dsound.dll`, for Microsoft's Interactive Music Architecture runtime | Written for this project. No licence is declared |
| `build/`, `docker/`, `progress/` (except the path above), `Makefile`, the documentation | Written for this project | No licence is declared |
| `ext/openmiles` (submodule) | **OpenMiles**, a clean-room reimplementation of the Miles Sound System. Upstream is at github.com/maci0/openmiles. The submodule is the fork of these projects, github.com/nolffan/openmiles (branch `miles6-fixes`). That branch is upstream's `main` with fixes on top; this project added the `-Dmss-version=5.0f` export table and the Miles 5/6 3D provider fix to it. The fixes are GPL-2.0-or-later, the same as the code that they change. OpenMiles vendors miniaudio and TinySoundFont | GPL-2.0-or-later (its vendored libraries: MIT, MIT-0, zlib). See its `LICENSE` and `deps/README.md` |
| `ext/ffmpeg` (submodule) | **FFmpeg**. Upstream is at github.com/FFmpeg/FFmpeg | LGPL-2.1-or-later, as the modern build configures it (it enables no GPL or non-free parts). See its `LICENSE.md` |
| `ext/tools`, `ext/toolchains` (submodules) | The reconstruction tools of these projects, and the compilers | See their own `README.md` files. The compilers are under their own licences |

## Where the release comes from

Monolith published the release as `shogsrc22.zip` (1,835,217 bytes, SHA-256
`04d2fe73223a829670ea9395468c0bb8097e084ae5c9c10233a693f603f3dacd`) on its
FTP site, `ftp.lith.com`, in `pub/shogo/`. Archive.org's item
`ftp.lith.com` keeps a copy of that site. The zip holds an InstallShield 3
setup. Its `data.z` holds 550 files, dated 1999-03-11 (`softdib.ren`: 1999-03-01). This
project unpacked `data.z` and compared each file with the tree it imports:
all 550 files are byte-identical. `src/` holds 549 of them, and
`progress/reference/` holds `softdib.ren`.

## The retail data in this repository

This repository holds this retail data, and no other:

- The resources in `src/Shogo/ClientRes/` (the texts and the bitmap that
  `CRes.dll` embeds) and in `src/Shogo/ShogoServ/` (the icon and the bitmap
  of `ShogoSrv.exe`), as the release has them.

All other game data comes from the player's own disc and Monolith's 2.2
patch. The build names them only by their names and checksums
(`isos/SHA256SUMS`). It does not fetch them.

## Not in this repository, taken from the retail game at build time

`make retail` installs the retail game into `out/retail/` from your own
image of the disc and the patch (`build/discs.py`, with the list
`build/retail-files.txt`, which holds no game data). `make reference`
extracts the retail binaries into `out/reference/`. We compare our build
against them. They never run, and they never go into a game directory.

| What | Origin | Where it goes |
|---|---|---|
| The game data: the `.rez` archives, the configs, the text and the movies | Monolith Productions | The game directories in `out/` |
| `Smackw32.dll` | Smacker, RAD Game Tools | The legacy game directories |
| `mss32.dll`, `mss16.dll` and the `.m3d` providers | Miles Sound System, RAD Game Tools | The legacy game directories |
| `IMUSIC25.DLL`, `IMRT*.DLL`, `MSynth25.dll`, `AM18.dll` | Microsoft's Interactive Music Architecture | The legacy and the modern game directories |

## The open middleware of the modern build

The modern game directories (`out/shogo-modern-release/`,
`out/shogo-modern-debug/`) have no RAD binaries. In their place, they
have these files:

- `mss32.dll`, built from OpenMiles (GPL-2.0-or-later).
- `smackw32.dll`, our player (`src/modern/smackw32/`), statically linked
  with FFmpeg (LGPL-2.1-or-later).
- `dslite.dll`, our forwarder of `DirectSoundCreate` to `dsound.dll`
  (`src/modern/dslite/`). It contains no third-party code.

`build/ext.sh` builds them, the first two from the `ext/` submodules
(`docs/MODERN.md`, M-13, M-14, M-15).

This repository only points at those projects. The terms are important
when someone passes on a built game directory. The GPL in particular can
conflict with a directory whose other binaries are built from Monolith's
source under its end-user licence. Find the answer to this before you
distribute a modern build. The LGPL asks that a person who receives
`smackw32.dll` can rebuild it against a modified FFmpeg. `build/ext.sh`
and the source here let a person do this.

The modern game directories keep Microsoft's Interactive Music
Architecture runtime from the retail game (`docs/MODERN.md`, M-X1), with
our `dslite.dll` beside it (M-15).

## Not in this repository, provided by you

The compilers in `ext/toolchains/` (Microsoft Visual C++ 5.0 and 6.0; see
`ext/toolchains/README.md`) are under their own licences. The DirectX 6
SDK, whose `dplobby.h` the client shell needs (the release's readme), is
Microsoft's.
