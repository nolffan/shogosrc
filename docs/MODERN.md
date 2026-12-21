# The modern build

`SHOGOSRC_MODERN` is the project's define for everything that departs
from the retail game: bug fixes (`RETAIL_BUGS.md`), new features, and
open-source libraries in place of the proprietary ones. It is set only in
the modern build, never in the legacy build. The legacy build stays the
retail game as far as it can be rebuilt, and it is the only build that
`make progress` scores. Every change goes behind `#ifdef SHOGOSRC_MODERN`,
with the retail code kept, unchanged, in the `#else`. (`SHOGOSRC_DEBUG` is
the debug builds' logging and checks, independent of it.)

The engine and Monolith's libraries (`src/engine/`, `src/lithshared/`)
are shared with blood2src (Blood II has the same engine generation). Their
changes test `LITHTECH_MODERN` and `LITHTECH_DEBUG`, not the `SHOGOSRC_*`
defines: each project's `build/variant.sh` sets the `LITHTECH_*` define
together with its own one. The game code (`src/Shogo/`) and
`src/modern/` test `SHOGOSRC_*`. An engine change is made one time, here;
blood2src takes it when it synchronises the engine.

| Build | `make` | Game directory | Defines |
|---|---|---|---|
| legacy release | `make` | `out/shogo-legacy-release/` | none |
| legacy debug | `make debug` | `out/shogo-legacy-debug/` | `SHOGOSRC_DEBUG`, `LITHTECH_DEBUG` |
| modern release | `make modern` | `out/shogo-modern-release/` | `SHOGOSRC_MODERN`, `LITHTECH_MODERN` |
| modern debug | `make modern-debug` | `out/shogo-modern-debug/` | all four |

The variants (`build/variant.sh`) use our engine and launcher, built in
their tree. The legacy release build still uses the retail engine and
launcher (`INTERIM`) until ours are byte-identical.

This file is the inventory: what the modern build changes, what it can
change next, and what was examined and not changed, and why. Its rules
are those of the other projects' `docs/MODERN.md` (nolfsrc, nolf2src,
avp2src); the items are Shogo's own.

## Rules for this work

* **Reimplement, never copy.** Fan fixes and patches are a good source for
  *what* is wrong and *why*; their code is not copied here. The same is
  true for the other projects' fixes: the idea can carry over, but each
  change is made and checked here.
* **The 1998 compiler.** The modern build uses the legacy build's
  toolchain (Visual C++ 5.0, `msvc-5.00-7303`), unless a feature cannot be
  made with it.
* **No disc check.** The modern build does not need the CD-ROM: the
  movies and the music are found in the game directory.

## Planned

To bring in next (each checked against Shogo's code first;
`docs/PLAN.md`, package 9):

* widescreen support with modern resolutions: menus, HUD and field of
  view at any aspect ratio, with an option to keep the cinematics at 4:3;
* a borderless window fullscreen mode;
* unlocked frame rates (more than 60 frames per second), with limits at
  60, 120, 144, 240 and none, and no effect on physics or animation,
  multiplayer included;
* a field-of-view setting;
* up to 16x anisotropic filtering and up to 8x antialiasing (a modern
  renderer: nolfsrc's Direct3D 9 renderer shows the way);
* raw mouse input;
* controllers through XInput, in place of DirectInput joysticks;
* 32-bit colour in place of the 16-bit defaults (the launcher's part is
  done, M-4; the renderers draw only in 16 bits, see M-4);
* multiplayer again, through services such as OpenSpy, in place of the
  closed GameSpy master servers;
* open-source replacements for the proprietary libraries: for Smacker
  (`Smackw32.dll`, the movies), for Miles (`mss32.dll`, the 2.2 engine's
  3D sound), and for Microsoft's Interactive Music Architecture
  (`IMUSIC25.DLL` and the others, which `ima.dll` plays the music with);
* the fixes of the other entries of `RETAIL_BUGS.md`.

## What the later steps start from

Found in the first step (M-1..M-4), for the items above:

* **Smacker** (the movies): `src/engine/client/de_smacker.cpp`
  (`Client.exe` 0x41c500..0x41caf5). The engine loads `smackw32.dll` at
  run time (`LoadLibrary`, then `GetProcAddress` of `SmackOpen`,
  `SmackDoFrame`, `SmackToBuffer`, `SmackSoundUseMSS` and the others) and
  copies each frame into the renderer's back buffer with DirectDraw, as
  555 or 565 pixels. A replacement `smackw32.dll` on FFmpeg (as
  nolfsrc's `binkw32` is for Bink) needs no engine change.
* **Miles** (the sound): `Client.exe` and `server.dll` import `mss32.dll`
  by decorated names (`build/build.mk`: `mss32dec.lib`, `mss32old.lib`);
  the calls are in `src/engine/client/soundmgr.cpp` and
  `soundinstance.cpp`. The launcher's sound dialog
  (`src/Shogo/Launcher/dlgsound.cpp`) lists the Miles 3D providers. The
  game DLLs call Miles only through the engine. OpenMiles
  (`ext/openmiles`) as in nolfsrc and avp2src. The disc has no Miles:
  the release archive now carries the 2.2 patch's Miles in
  `assets/update/` (`assets/README.md`). When OpenMiles replaces it,
  remove those files from `assets/update/` (and from the rule in
  `build/retail.py`, which takes the patch's third-party files).
* **Music**: `ima.dll` (`src/engine/ima/`, `src/engine/lib/IMAMgr/`) plays
  the music with Microsoft's Interactive Music Architecture
  (`IMUSIC25.DLL` and the others); `cdaudio.dll` plays CD audio through
  MCI. No MP3 code is in the game or the engine.
* **DirectInput** (keyboard, mouse, joysticks):
  `src/engine/client/input.cpp` (the devices, the triggers and their
  scales, which `RangeScale` sets).
* **The frame loop**: `RunClientApp` in `src/engine/client/client.cpp`
  calls `CClientMgr::Update` (`src/engine/client/clientmgr.cpp`, 0x40e790)
  once for each frame. `cm_HandleMaxFPS` (0x40e6a0) is the retail
  limit, `MaxFPS`, from 10 to 200.
* **The resolution list**: `d3d.ren` lists only the 16-bit modes of
  DirectDraw (`d3d_EnumModesCallback`, `src/engine/d3d/common_init.cpp`)
  and always sets a 16-bit mode (`g_ScreenBitDepth`). The launcher's
  DISPLAY dialog (`src/Shogo/Launcher/dlgdisplay.cpp`) shows the modes of
  each renderer. The game's display menu is
  `src/Shogo/ClientShellDLL/DisplayModeMenu.cpp`.

## Done

| Id | What | Files | Checked |
|---|---|---|---|
| M-1 | `Shogo.exe` starts the game directly, as if Launch had been clicked, and waits for it (its exit code is the game's). `ShogoLauncher.exe` is the launcher; it also waits for the game that it starts, and does not stop before the game stops. Both make the game directory the current directory | `src/modern/launcher/` (`m1_entry.cpp`, `m1_launch.h`); `src/Shogo/Launcher/launcher.cpp`; `build/build.mk`, `build/all.sh` | `make test TEST_GAME=out/shogo-modern-release` starts the game through `Shogo.exe` (below) |
| M-2 | No disc check: the launcher and `Launch.dll` do not look for the CD | `src/Shogo/Launcher/launcher.cpp`; `src/engine/launch/launch.cpp` | the test runs without a disc |
| M-3 | No registry, nothing in the user's folders: the settings of the launcher and `Launch.dll` are in `launcher.ini` beside the program; `Client.exe` and `ShogoSrv.exe` make their own directory the current directory, so `autoexec.cfg`, `Save/` and the logs are beside them; the launcher hides the Uninstall button (no uninstall record) | `src/lithshared/RegMgr/regmgr.cpp`, `regmgrfile.cpp`; `src/engine/client/client.cpp`; `src/Shogo/ShogoServ/CoolServ.cpp`; `src/Shogo/Launcher/launcher.cpp` | the test (below) |
| M-4 | 32-bit colour first: the launcher's default mode of each card is the 32-bit mode of the same size, when the renderer lists one, else the 16-bit mode as in retail; with no `ScreenDepth` in `autoexec.cfg` the launcher takes 32 | `src/Shogo/Launcher/dlgdisplay.cpp` | partial, see below |
| M-B01 | `RangeScale` needs the six arguments that it reads (`RETAIL_BUGS.md`) | `src/engine/client/consolecommands.cpp` | compiled; the legacy function stays identical |

### M-1: the launchers

nolfsrc (`NOLFLauncher.exe`, `NOLF.exe`) and avp2src (`AVP2Launcher.exe`,
`AVP2.exe`) did the same. The Shogo launcher is an MFC program with its
own `WinMain`. In the modern build that body is
`ModernLauncherMain(..., bDirectLaunch)`, and
`src/modern/launcher/m1_entry.cpp`, compiled two times (`M1_DIRECT` 1 and
0), gives the `WinMain` of each program. `Shogo.exe` is the project's own
output with the direct-start object; `ShogoLauncher.exe` is a second link
of the same objects with the launcher object (`build/build.mk`).

* The direct start goes to the retail "Launch" case at once (as the
  retail `-GOGAME` argument does). It does not show the DETAIL dialog of
  the first run: the settings of `autoexec.cfg` stay. If the start fails,
  it shows the error and stops; it does not open the launcher.
* Both programs start `Client.exe` by its full path beside them, from a
  clean `STARTUPINFO`. Then they wait for the game, and handle their
  messages meanwhile. Steam's overlay and Remote Play think that the game
  stopped when the program that Steam started stops. The launcher's
  sound stops when the game starts (in retail, the launcher stopped).
* The test of "already running" uses the name of the program
  (`ShogoLauncher.exe` or `Shogo.exe`), not `SHOGO.EXE`.
* Arguments given to `Shogo.exe` go to the end of the engine's command
  line, as in retail. `make test` uses this.

### M-3: settings, saved games and logs beside the program

What uses the registry in retail, and what the modern build does:

| Where | Retail | Modern |
|---|---|---|
| The launcher (`Shogo.exe`) | `CRegMgr` (`src/lithshared/RegMgr`), `HKLM\Software\Monolith Productions\Shogo\1.0`: the options, the sound provider, the custom archives, the saved commands, the CD-ROM drive | `CRegMgr` keeps them in `launcher.ini`, section `[Shogo\1.0]` |
| The launcher's Uninstall button | `CRegMgr32` (`src/lithshared/RegMgr32`) reads `HKLM\...\Uninstall\Shogo` | the button is hidden; `RunUninstall` reads nothing |
| `Launch.dll` (`Client.exe -launch`) | `CRegMgr`: the launcher's options and saved commands | `launcher.ini` (the same class; `Launch.dll` runs in `Client.exe`, beside the launcher) |
| `Client.exe`, `server.dll`, the renderers, the sound and music drivers | no registry | -- |
| The game DLLs | no registry; `Save\Save21.ini` through `WritePrivateProfileString`, a path relative to the current directory | the current directory is the directory of `Client.exe` |
| `ShogoSrv.exe` | no registry of its own (MFC's library code only) | the current directory is its own directory |
| `cdaudio.dll` | MFC's library code only | -- |

Nothing in the game uses `APPDATA` or another user folder. The engine and
the game write `autoexec.cfg`, `Save/` and their logs with paths relative
to the current directory. In retail that is the directory that the
launcher started in. In the modern build the launchers, `Client.exe`
and `ShogoSrv.exe` make it their own directory (`-workingdir` can still
change it).

`launcher.ini`: the same form as nolfsrc's and avp2src's. Strings are in
quotes, numbers are decimal, binary values are `hex:` and their bytes.
The class does not read the registry: an existing retail install does
not give its settings to the modern build.

### M-4: 32-bit colour

Shogo's 16-bit default is in the renderers, not in a setting. `d3d.ren`
lists only the 16-bit modes and always sets a 16-bit display mode
(`g_ScreenBitDepth`, `src/engine/d3d/common_init.cpp`); its 2D drawing and
the movies (`de_smacker.cpp`) write 555 or 565 pixels. The engine asks
for 16 bits (`_GetRModeFromConsoleVariables`, `clientmgr.cpp`), and so
does the game (`RiotClientShell.cpp`, `DisplayModeMenu.cpp`).
`ScreenDepth` is read only by the launcher.

Thus this step changes the launcher only: it takes a 32-bit mode first
when a renderer lists one. With the retail renderers it has no effect.
The 32-bit display comes with the renderer work of a later step (the
modern renderer of the AF and AA items, as nolfsrc's Direct3D 9
renderer), together with the engine's and the game's 16s.

### Retail-bug fixes (M-B01..)

| Id | Bug (`RETAIL_BUGS.md`) | Files |
|---|---|---|
| M-B01 | RangeScale reads an argument that it did not check | `src/engine/client/consolecommands.cpp` (`LITHTECH_MODERN`) |

M-3 also fixes "The settings are lost for a user without administrator
rights" and "CRegMgr::Init leaks registry keys when it fails partway".
