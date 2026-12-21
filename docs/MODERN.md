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

* up to 8x antialiasing (a modern renderer: nolfsrc's Direct3D 9
  renderer shows the way; M-8 tells why `d3d.ren` cannot do it);
* raw mouse input;
* controllers through XInput, in place of DirectInput joysticks;
* multiplayer again, through services such as OpenSpy, in place of the
  closed GameSpy master servers;
* the music under Wine and Proton: the Interactive Music Architecture
  (`ima.dll`) is silent there, in the legacy and the modern build (M-X1);
* the fixes of the other entries of `RETAIL_BUGS.md`.

## What the later steps start from

Found in the first step (M-1..M-4), for the items above:

* **Smacker** (the movies; done, M-13): `src/engine/client/de_smacker.cpp`
  (`Client.exe` 0x41c500..0x41caf5). The engine loads `smackw32.dll` at
  run time (`LoadLibrary`, then `GetProcAddress` of `SmackOpen`,
  `SmackDoFrame`, `SmackToBuffer`, `SmackSoundUseMSS` and the others) and
  copies each frame into the renderer's back buffer with DirectDraw, as
  555 or 565 pixels. A replacement `smackw32.dll` on FFmpeg (as
  nolfsrc's `binkw32` is for Bink) needs no engine change.
* **Miles** (the sound; done, M-14): `Client.exe` and the launcher import
  `mss32.dll` by decorated names (`build/build.mk`: `mss32dec.lib`,
  `mss32old.lib`; `server.dll` links `mss32dec.lib` but imports nothing
  from it);
  the calls are in `src/engine/client/soundmgr.cpp` and
  `soundinstance.cpp`. The launcher's sound dialog
  (`src/Shogo/Launcher/dlgsound.cpp`) lists the Miles 3D providers. The
  game DLLs call Miles only through the engine. OpenMiles
  (`ext/openmiles`) as in nolfsrc and avp2src.
* **Music** (examined, M-X1..M-X3): `ima.dll` (`src/engine/ima/`, `src/engine/lib/IMAMgr/`) plays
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
| M-5 | Modern display modes, 32 bits first: `d3d.ren` lists the 32-bit modes of each card (and a 16-bit mode only where there is no 32-bit mode of that size), from 640x480 up, sorted. The engine asks for the bit depth of `ScreenDepth` (32 if it is not 16), and the game's display menu for the bit depth of the mode. The game's menu holds 64 modes, not 12 | `src/engine/d3d/d3d_modern.cpp`, `common_init.cpp`; `src/engine/client/clientmgr.cpp`, `render.cpp`; `src/Shogo/ClientShellDLL/DisplayModeMenu.cpp`, `.h` | `make test` (32-bit) and widescreen runs (below) |
| M-6 | Window modes: full screen, a window (now in the middle of the desktop) and a borderless window on all of the desktop (`windowed 1` and `WindowMode 2`); the picture keeps its shape in a window of a different size. The modern options page changes the mode at once | `src/engine/d3d/d3d_modern.cpp`, `common_init.cpp`, `d3d_surface.cpp`; `src/modern/cshell/m9_displaymenu*.h` | runs in each mode and a change in the menu (below) |
| M-7 | 32-bit colour in `d3d.ren`: a 32-bit back buffer; the engine's 2D (surfaces, `LockScreen`, the movies) stays 5-6-5 and the renderer changes it to 32 bits | `src/engine/d3d/d3d_modern.cpp`, `d3d_state.h`, `d3d_surface.cpp`, `common_init.cpp`, `d3d_init.cpp` | a level screenshot has 60788 colours (2012 when cut to 5-6-5) |
| M-8 | Texture filters: `Anisotropic` 0, 2, 4, 8 or 16 and `Trilinear` 0 or 1 (with `Bilinear` on) | `src/engine/d3d/d3d_modern.cpp`, `d3d_init.cpp`, `d3d_optimizedsurface.cpp` | a run with `+Anisotropic 16 +Trilinear 1` |
| M-9 | Widescreen: the view is wider on a wide screen, not cut at the top and bottom (Hor+; the engine's `HorPlus`); the menus and the HUD are not stretched; the splash screen and the movies keep their shape; the modern options page | `src/engine/client/m9_horplus.h`, `clientmgr.cpp`, `clientde_impl.cpp`; `src/engine/d3d/d3d_modern.cpp`; `src/modern/cshell/`; `src/Shogo/ClientShellDLL/RiotClientShell.cpp`, `OptionsMenu.cpp`, `.h` | 1280x720 runs (below) |
| M-10 | Unlocked frame rate: `FramerateLimit` (60, 120, 144, 240 by default, or 0 for no limit), a precise frame limiter, and no change of the game speed, the physics or the animations at any frame rate, multiplayer included | `src/engine/client/clientmgr.cpp`, `c_util.cpp`; `src/engine/shared/servermgr.cpp`, `s_object.cpp`, `timemgr.cpp`, `engine_vars.cpp`; `src/engine/inc/engine_vars.h`, `lt_frametime.h`; `src/modern/cshell/m10_frametime.h`; `RiotClientShell.cpp`, `CMoveMgr.cpp`, `BulletTrailFX.cpp`/`.h`, `MissionObjectives.cpp` | partial, see below |
| M-11 | Field of view: `FieldOfView` 75..120 (90 is retail), the player's view at 4:3 | `src/modern/cshell/m9_widescreen.h`; `RiotClientShell.cpp` | the options page; a level at 110 (1280x720) |
| M-12 | 4:3 cinematics: with `RestrictCinematicsTo4x3 1`, black bars fill the screen beside the 4:3 area while a cinematic camera is active | `src/modern/cshell/m9_widescreen.h`; `RiotClientShell.cpp` | compiled; see M-12 |
| M-B01 | `RangeScale` needs the six arguments that it reads (`RETAIL_BUGS.md`) | `src/engine/client/consolecommands.cpp` | compiled; the legacy function stays identical |
| M-13 | The movies play with our `smackw32.dll`, a Smacker player on FFmpeg, in place of RAD's Smacker. The movies (`intro.smk`, `logo.smk`) are in the game directory | `src/modern/smackw32/`, `build/ext.sh`, `build/all.sh`, `build/retail.py`, `ext/ffmpeg` | the movies play in the game (below) |
| M-14 | The sound plays with OpenMiles (`mss32.dll`, the Miles 5.0f export table) in place of RAD's Miles 5.0h. No Miles 3D provider (`.m3d`) and no 16-bit Miles in the game directory | `ext/openmiles` (fork commits 6b811e9, aba37a4), `build/ext.sh`, `build/all.sh`, `build/retail.py` | `make test`; the sound of a level, with and without the OpenMiles 3D provider (below) |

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

M-5 and M-7 do the rest: `d3d.ren` now lists and sets 32-bit modes, and
the engine and the game ask for them.

### M-13, M-14: the open middleware

The modern build has no RAD binary. `build/ext.sh` builds the open
replacements from the `ext/` submodules into `out/ext/` with Zig (the
build image has it, `docker/Dockerfile`), as the reference projects do
(avp2src, tron20src). `build/all.sh` runs it first in a modern build.
Then step 2 copies only the Interactive Music Architecture runtime from
the retail game (`build/retail.py`, `SHOGOSRC_MIDDLEWARE=open`), removes
the Miles and Smacker files of an earlier build, and
`retailextract.py openruntime` installs `mss32.dll` and `smackw32.dll`
(`EXT` in `MANIFEST.txt`). The engine does not change: no file of
`src/engine/` or `src/lithshared/` is changed by M-13 or M-14.

**M-13, Smacker.** `Client.exe` loads `smackw32.dll` at run time and gets
seven functions by their decorated names (`de_smacker.cpp`,
`smk_StartVideo`). No other binary uses Smacker.
`src/modern/smackw32/m13_smackw32.c` has these seven functions and no
others (`m13_smackw32.def`):

* `SmackOpen` opens the file with FFmpeg's Smacker demuxer and video
  decoder (`ext/ffmpeg`, n8.1.3, the commit of the references; static,
  configured with only the Smacker demuxer, the Smacker video and audio
  decoders and two PCM decoders: LGPL-2.1-or-later). The `Smack` that it
  returns has the four fields that the engine reads at RAD's offsets
  (`Width`, `Height`, `Frames`, `FrameNum` at 0x374).
* `SmackToBuffer` keeps the engine's buffer; `SmackDoFrame` decodes the
  frame and writes it there as 555 or 565 pixels (the engine's
  `SMACKBUFFER555` / `SMACKBUFFER565`), from the palette of the frame.
* `SmackWait` and `SmackNextFrame` time the frames with the performance
  counter from the first frame. A late frame is skipped, so the picture
  stays with the sound. `FrameNum` stops at `Frames - 1`, where the
  engine stops the movie.
* The sound: the first audio track is decoded at open and plays through
  `waveOut` from the first frame. `SmackSoundUseMSS` (the engine's Miles
  driver) is not used.
* `intro.smk` is 640x240 with the Y-interlace flag: it is for a display
  of 480 lines. Ours gives the engine a height of 480 and writes each line
  two times.
* `SmackOpen` writes one line with `OutputDebugString`: the file, its
  size, frames, frame time and sound.

The game plays `logo.smk` and `intro.smk` from its own directory when
`intro.smk` is there (`CWinUtil::GetMoviesPath`); else it looks for the
CD. The retail install has them, but the legacy build does not copy them
(retail's own install puts them there only in a "Custom" install). The
modern build hard-links them into the game directory (`build/all.sh`
step 2; `data` in `MANIFEST.txt`), so that the movies play with no CD.

Checked: a test program under Wine decodes `logo.smk` (511 frames in 34
s, 15 frames a second) and `intro.smk` (640x480); the frames are
correct. In the game (`build/playtest.sh` with `+DisableMovies 0`), the
Microids logo and then the intro play; `wine.log` has
`smackw32 (FFmpeg): ...Logo.smk: 320x240, 511 frames, 67 ms a frame,
sound 22050 Hz 2 ch` and the same for `Intro.smk` (640x480, 1665 frames),
and `+loaddll` shows our `smackw32.dll`.

**M-14, Miles.** `Client.exe` imports 59 Miles functions by decorated name,
and the launcher (`Shogo.exe`, `ShogoLauncher.exe`; `dlgsound.cpp`, the
3D provider list) nine of them. `server.dll` and `SoftSnd.dll` import
none. Blood II's engine and launcher (Miles 5.0f) import the same 59.
Shogo's `mss32.dll` is Miles 5.0h. OpenMiles' `-Dmss-version=5` table is
that of 5.0m, which has no `AIL_set_sample_reverb`: 5.0m dropped the
reverb group that 5.0f..5.0h export. Thus, in `~/src/openmiles` (the fork,
branch `miles6-fixes`), this step added:

* `-Dmss-version=5.0f` (commit 6b811e9): the 5.0 table with the reverb
  group and `AIL_primary_digital_driver`. Against Blood II's 5.0f
  `mss32.dll`, the export table is the same (only the linker's
  `_DllMainCRTStartup@12` is extra). All the imports of the two games
  resolve. `build/ext.sh` builds it.
* A fix of the Miles 5/6 3D provider path (commit aba37a4).
  `AIL_allocate_3D_sample_handle` gets the provider handle, not a driver,
  in Miles 5 and 6; `AIL_open_3D_listener` gave the provider handle back
  as the listener, and the 3D setters wrote it as a sample. With the 3D
  provider "OpenMiles Software 3D" (the launcher's sound dialog, or
  `3DSoundProviderName`), the game crashed in `mss32.dll` when it loaded
  a level. Now the provider is its digital driver.

The game's default is no 3D provider: the engine then makes its 3D
sounds itself over 2D samples, as with retail Miles and no provider. The
retail Miles 3D providers (`MSS*.M3D`: DirectSound3D, A3D, EAX, RSX) are
not in the modern game directory; OpenMiles has its own.

Checked: `make test` (menu and level ALIVE, quick save and load). With
`OPENMILES_DEBUG=1`, `openmiles.log` shows `mss_version 51` (5.0f),
`AIL_waveOutOpen` and, in the first level, 107 samples started
(`AIL_set_sample_address`, `AIL_resume_sample`). With
`"3DSoundProviderName" "OpenMiles Software 3D"` the level runs (ALIVE),
with 16 3D samples (`AIL_allocate_3D_sample_handle`). OpenMiles' own
tests pass for 5.0f and 6.0 (557 pass, 2 skipped), with a new test for the
provider handle and the listener.

### Examined and not changed (M-X1..M-X3)

| Id | What | Why not changed |
|---|---|---|
| M-X1 | Microsoft's Interactive Music Architecture 2.5 (`IMUSIC25.DLL`, `IMRT25.DLL`, `IMRT3225.DLL`, `IMRT1625.DLL`, `MSynth25.dll`, `AM18.dll`), which `ima.dll` plays the music with (the default, `musictype ima`) | It is Microsoft's runtime, which the game redistributes (as the references keep Microsoft's DirectMusic, nolfsrc M-P4-12, avp2src M-X4). There is no open implementation of IMA, and Wine has none of its own: the game's DLLs load (`+loaddll`). But under Wine 9.0 the music is silent, in the legacy build (retail binaries) and in the modern build the same: with `+soundenable 0`, the ALSA stream of the first level is all zeros, and IMA calls no `waveOut` or `midiOut` function (`+winmm`) and does not load DirectSound. IMA reads `Software\Microsoft\InteractiveMusic` (`IMUSIC25.DLL`, `MSynth25.dll`). The cause is not found yet. Possible next steps: find why IMA does not play under Wine; or replace `ima.dll`'s back end (an `IMAMgr` that plays the `.sec`/`.sty`/`.dls` music with an open synthesizer) |
| M-X2 | `cdaudio.dll`, the CD music driver (MCI) | The Shogo disc has one data track and no audio track (the redump `.cue`: `TRACK 01 MODE1/2352` only). So there is no CD music to extract, and `musictype cdaudio` plays nothing in retail either. MCI is part of Windows, not a third-party library |
| M-X3 | MP3 | No MP3 is in the game or the engine: no MP3 decoder is imported or loaded, and the music is IMA's |

### M-5: display modes and the 32-bit default

`d3dm_EnumModesCallback` (`src/engine/d3d/d3d_modern.cpp`, in place of
`d3d_EnumModesCallback`) keeps the 32-bit and the 16-bit modes of
640x480 and larger. `d3dm_EndDeviceModes` removes a 16-bit mode when a
32-bit mode of the same size is there, and sorts the list by width,
height and bit depth. Thus each size shows one time, in the launcher and
in the game's menu, and wide modes (1280x720, 1920x1080, 2560x1080 and
the others that the card has) are in the list.

The bit depth goes through as follows:

* The launcher writes `ScreenDepth` (M-4). `_GetRModeFromConsoleVariables`
  (`clientmgr.cpp`) asks for 16 bits only if `ScreenDepth` is 16; retail
  always asks for 16. `r_InitRender` (`render.cpp`) writes the depth of
  the mode that it set back to `ScreenDepth`, as it does for the width and
  height.
* `d3d_Init` sets the depth of the mode (`d3dm_GetBitDepth`), not 16.
* The game's display menu (`DisplayModeMenu.cpp`) keeps the depth of
  each mode and asks for it; retail asks for 16. Its list now holds 64
  modes and 4 renderers with limit tests: retail writes past the end of
  its 12-mode list when a card has more modes (`// RETAIL BUG:`).

### M-6: window modes

`WindowMode` (with `windowed 1`): 1 a window, 2 a borderless window.
`d3dm_PlaceWindow` sets the window for the three modes:

* full screen: a popup window of the mode's size;
* window: a window with a title bar, in the middle of the desktop. Retail
  calculates its top from the width of the desktop
  (`RETAIL_BUGS.md`, "Direct3D: the window rectangle uses the desktop
  width for its top"); here the title bar stays on the desktop;
* borderless window: a popup window on all of the desktop. The picture
  has the size of the mode; `d3dm_Present` scales it to the window and
  keeps its shape (black bars). Select a mode of the size of the desktop
  for a sharp picture.

`d3dm_Present` also cuts the part of a window that is off the desktop:
Wine's DirectDraw does not draw a window larger than the desktop.

The modern options page (M-9) sets `windowed` and `WindowMode` and
starts the renderer again in the same mode, as the game's display menu
does for a new mode.

### M-7: 32-bit colour in d3d.ren

The engine's 2D code is 16-bit: `GetScreenFormat` gives 5-6-5 or 5-5-5,
the 2D surfaces and `LockScreen` are 16-bit, and the movies
(`de_smacker.cpp`) write 16-bit pixels into the back buffer. To keep all
of it without change, `d3d.ren` makes a 32-bit back buffer and gives the
engine the 5-6-5 format:

* `d3dm_InitScreen`: the back buffer is 8-8-8; the engine gets format 0
  (5-6-5). A table changes a 5-6-5 pixel to 32 bits.
* 2D surfaces stay 5-6-5 (`d3dm_SurfaceDesc`). Each has a 32-bit copy in
  the back buffer's format (`m_pMirror`), made again after the engine
  changes the surface (`UnlockSurface` sets `m_bMirrorDirty`).
  `d3dm_BlitNormal` blits the copy, with the colour key changed to 32 bits.
  The optimized 2D surfaces (textures) were already independent of the
  screen format.
* `LockScreen` gives a 5-6-5 copy of the rectangle; `UnlockScreen` writes
  back only the pixels that changed, so the 3D picture under the console
  and the 2D text keeps its 32-bit colours.
* Movies: `GetHook("LPDIRECTDRAW")` and `GetHook("BACKBUFFER")` give
  stand-ins (`CModernDirectDraw`, `CModernBackBuffer`). A movie surface is
  made 5-6-5, and a `Blt` or `BltFast` of it to the back buffer changes it
  to 32 bits first. `de_smacker.cpp` does not change.
* Screenshots are 24-bit BMP files.
* The Z buffer: the deepest that the card has (`d3dm_ZFormat`).

A 16-bit mode (`ScreenDepth 16`) uses the retail code.

### M-8: texture filters; antialiasing

`d3dm_SetFilters` sets the filters of texture stage 0 when the renderer
starts, at `Start3D` when a value changed, and after the optimized 2D
(which sets point filters):

* `Trilinear 1`: linear filtering between the mipmaps
  (`D3DTFP_LINEAR`), in place of the nearest mipmap.
* `Anisotropic N` (2, 4, 8, 16): `D3DTFN_ANISOTROPIC` and
  `D3DTSS_MAXANISOTROPY` N, held to the card's `dwMaxAnisotropy`.

Both need `Bilinear 1` (the retail default). Direct3D 6 has these states
(DirectX 6.0 SDK); Wine gives them to the card.

Antialiasing is not done. Direct3D 6 has only `D3DRENDERSTATE_ANTIALIAS`
(edge antialiasing, `D3DANTIALIAS_SORTINDEPENDENT`); Wine does not do it
(it writes a FIXME), and cards since about 2002 do not do it. There is no
multisample back buffer in DirectDraw 6. nolfsrc and avp2src get
antialiasing from a new Direct3D 9 renderer (nolfsrc `src/modern/render`).
For Shogo that is a port of that renderer to LithTech 1.0's
`RenderStruct`: a separate step.

### M-9: widescreen

**The view (Hor+).** The engine's `HorPlus` (`src/engine/client/m9_horplus.h`)
changes the field of view of each camera for the shape of the screen,
with F = (width / height) / (4 / 3):

* 0: retail: the camera's own values;
* 1: x' = 2 atan(tan(x / 2) F); y stays;
* 2: x' as 1, and y' = y F.

`cm_Render` uses it for the picture, and `ci_Get3DCameraPt` (the
screen-to-world point) uses the same values. Shogo makes y from x and the
camera's rectangle (y = x height / width), thus the game sets mode 2
(`M9_Init`): the vertical view is then that of 4:3, and the view gets
wider. On a 4:3 screen F is 1 and nothing changes. blood2src can use
mode 1 or 2 for its own cameras.

When the player changes mode (on foot, the mech), the server sends a 4:3
pair (y = x 3/4, `CPlayerMode`). On a screen that is not 4:3 that
stretches the picture (`// RETAIL BUG:`, also at 1280x1024 in retail).
The client now makes y from the camera's rectangle
(`MID_PLAYER_MODECHANGE`, `MID_CAMERA_FOV`).

**Menus and HUD.** The menus are in the middle of the screen, at their
640x480 size; the menu background (a poly grid) now shows all of its
height, with black at the sides on a wide screen. The HUD is at the
corners of the screen. Neither is stretched. The splash screen, which
retail stretches to the screen, keeps its shape (`M9_FitRect`). A movie
that `de_smacker.cpp` scales to all of the screen keeps its shape in
`d3d.ren` (`d3dm_FitMovie`, black bars).

**The options page.** OPTIONS has a new line, "modern"
(`src/modern/cshell/m9_displaymenu.h`, `m9_displaymenu_impl.h`): window
mode, field of view, cinematics, anisotropic filter, trilinear filter,
frame rate limit (`FramerateLimit`, M-10). Left and Right change a value. The values are console variables saved
in `autoexec.cfg`.

Checked with `PLAYTEST_RES=1280x720` (`build/playtest.sh`): the menus,
the options page, a level (the view is wider; the weapon and the HUD keep
their size), a change of window mode in the menu.

### M-10: the frame rate

The settings (console variables, kept in `autoexec.cfg` when they are
set):

| Variable | Type | Default | What |
|---|---|---|---|
| `FramerateLimit` | long | 240 | new: the most frames a second that the client draws; 0 is no limit. The display options of the game give 60, 120, 144, 240 and no limit |
| `MaxFPS` | float | 0 | retail: also a limit (10 to 200, 0 is none). When both are set, the lower limit applies. The host options of a multiplayer game (`NetStart.cpp`) set it |

**The limiter** (`cm_HandleMaxFPS`, `clientmgr.cpp`). Retail measured
only the time in `CClientMgr::Update` and slept in steps of a scheduler
tick. Now the limiter measures the time from the end of the previous
frame with the performance counter. It sleeps in steps of 1 ms
(`timeBeginPeriod(1)`) while more than 2 ms remain, and then waits in a
loop. A frame that is a little late does not make the next frame late
(the cadence stays). After a long frame, the count starts again.

What changed the speed of the game with the frame rate, and the fix
(`LITHTECH_MODERN` in the engine, `SHOGOSRC_MODERN` in the game):

* **The server tick** (`CServerMgr::Update`, `servermgr.cpp`). The
  client calls the server once each frame, and each tick takes at least
  10 ms of game time. Thus, above 100 frames a second the world (the AI,
  the doors, the projectiles, all the server objects) went faster than
  real time: 2.4 times at 240 frames a second. Now a tick runs only when
  10 ms have passed since the previous tick, and it takes all that time.
  The packets and the network go at each call. Thus the server ticks 30
  to 100 times a second, as on a retail computer at 30 to 100 frames a
  second. A pause or a new world works as in retail. (nolfsrc, M-P1-23,
  found the same in NOLF.)
* **The animations** (`c_util.cpp`: `cm_UpdateAnimations`,
  `cm_UpdateParticleSystems`, `cm_UpdateSurfaceSprites`,
  `cm_UpdatePolyGrids`; `s_object.cpp`: `sm_UpdateModel`). The trackers
  get the frame time in whole milliseconds, and the fraction was lost
  each frame: on average 0.5 ms, thus one eighth slower at 240 frames a
  second. The weapon animations also set the rate of fire. Now the
  fraction stays for the next frame (`lt_frametime.h`).
* **The clock** (`time_GetTime`, `timemgr.cpp`). It was `timeGetTime`, in
  whole milliseconds: at 240 frames a second a frame was 4 or 5 ms. Now it
  is the performance counter. It is still a float of seconds (the
  interfaces use it): its step is less than 0.5 ms for the first 2 hours
  16 minutes of a run, and less than 1 ms for 4 hours 33 minutes, as in
  retail.
* **Amounts for each frame in the client shell.** Each is now an amount
  for each frame of a reference rate of 30 frames a second (the engine's
  `ServerFPS`; `m10_frametime.h`), scaled by the frame time:
  * the look up and look down keys and the look spring (0.075 radians a
    frame), `CalculateCameraRotation`;
  * the head tilt while the player strafes, `UpdateHeadCant`;
  * the rise after a duck: retail adds the speed times all the time since
    the start of the rise, each frame, so the rise was faster with more
    frames (a retail bug), `UpdateDuck`;
  * the pushes of explosions, added each frame while they last,
    `CMoveMgr::UpdatePushers`;
  * the speed of a spectator: the velocity starts at zero each frame, so
    the speed was proportional to the frame time,
    `CMoveMgr::UpdateMotion`;
  * the smallest move of the player: retail does not move 0.1 or less in
    a frame, thus all speeds below 24 units a second at 240 frames a
    second; now 3 units a second at all rates,
    `CMoveMgr::MoveLocalSolidObject`.
* **Fractions lost each frame in the client shell.** The bubble trail of
  a bullet under water makes `(int)` particles each frame: at a high
  frame rate, less than one, and the trail had no particles
  (`CBulletTrailFX::Update`). The objectives screen opens and closes by
  `(int)` pixels each frame: above 1000 frames a second it did not move
  and did not stop (`CMissionObjectives::Draw`). Both now keep the
  fraction.

Multiplayer: the client sends its position at `CSendRate` (time, not
frames); the server sends updates to each client at its update rate; a
client that hosts a game has the server tick above. The weapons fire at
the rate of their animations, which the fractions above keep. Thus no
part of multiplayer depends on the frame rate after these fixes.

Examined and not changed: the engine's physics (`CalcMotion`,
`moveobject.cpp`: the friction is exact for any time step); the effects
of the client shell (they use the frame time or the game time); the
particle systems (`ParticleSystemFX.cpp`: at most one update each 10 ms,
as in retail); the server objects (`ObjectDLL`: they use the frame time,
and the server ticks as on a retail computer); the random jitter of the
camera shake, which comes each frame (its size decays with time, so only
its frequency is higher); the menus (they use the frame time).

Checked: the legacy build stays byte-identical (`make progress`). The
modern build under Xvfb and Wine (`build/playtest.sh`, 01_Ambush, the
console written to `error.log` with `ShowFrameRate`, `ShowGameTime` and
`ShowRunningTime`): with `FramerateLimit 20` the game draws 20.0 frames
a second; the game time against the real time is 1.000 to 1.004 at all
limits. The container draws only 25 to 35 frames a second in the level
(47 in the main menu), and the 16-bit back buffer of `d3d.ren` does not start
in a window there. Thus the high frame rates (above 100) were not
measured: the fixes above for them come from the code.

Vertical sync: in full screen `d3d.ren` flips with `DDFLIP_WAIT`, and
the card can hold the frame rate to the refresh rate of the display. The
window and the borderless window (M-6) copy the picture with `Blt` and
do not wait. A `VSync` setting (`DDFLIP_NOVSYNC`, DirectDraw 7) is not
done yet.

### M-11: field of view

`FieldOfView` (75..120, 90 by default) is the player's horizontal view at
4:3. The game's own values (90 on foot, 108 in a mech, the zoom) change
by the same factor: tan(x' / 2) = tan(x / 2) tan(FieldOfView / 2). The
cinematic cameras and the menu background keep their values. A change in
the options page applies when the menu closes (not while zoomed).

### M-12: 4:3 cinematics

`RestrictCinematicsTo4x3 1`: while a cinematic camera
(`m_bUsingExternalCamera`) is active on a screen wider than 4:3,
`CRiotClientShell::RenderCamera` fills the screen beside the 4:3 area in
the middle with black. With Hor+ that area shows the 4:3 view of the
camera. Not checked in a cinematic yet: the test scripts do not start
one.

### soft.ren

`soft.ren` lists all the 16-bit modes of the card, the wide modes too,
and draws in 16 bits. It needs no change for widescreen: Hor+ and the
game's changes are in the engine and the game, not in the renderer. It
stays a 16-bit renderer (the engine asks for 32 bits, `soft.ren` sets 16).
Its window has the retail top bug. No texture filters or 32-bit colour.
Checked: a level at 1280x720 with `soft.ren` (Hor+ view, HUD at the
corners).

### Retail-bug fixes (M-B01..)

| Id | Bug (`RETAIL_BUGS.md`) | Files |
|---|---|---|
| M-B01 | RangeScale reads an argument that it did not check | `src/engine/client/consolecommands.cpp` (`LITHTECH_MODERN`) |

M-3 also fixes "The settings are lost for a user without administrator
rights" and "CRegMgr::Init leaks registry keys when it fails partway".
