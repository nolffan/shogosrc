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
* the music under Wine and Proton: the Interactive Music Architecture
  (`ima.dll`) is silent there, in the legacy and the modern build (M-X1);
* the fixes of the other entries of `RETAIL_BUGS.md`.

## What the later steps start from

Found in the first step (M-1..M-4), for the items above:

* **Smacker** (the movies; done, M-5): `src/engine/client/de_smacker.cpp`
  (`Client.exe` 0x41c500..0x41caf5). The engine loads `smackw32.dll` at
  run time (`LoadLibrary`, then `GetProcAddress` of `SmackOpen`,
  `SmackDoFrame`, `SmackToBuffer`, `SmackSoundUseMSS` and the others) and
  copies each frame into the renderer's back buffer with DirectDraw, as
  555 or 565 pixels. A replacement `smackw32.dll` on FFmpeg (as
  nolfsrc's `binkw32` is for Bink) needs no engine change.
* **Miles** (the sound; done, M-6): `Client.exe` and the launcher import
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
| M-B01 | `RangeScale` needs the six arguments that it reads (`RETAIL_BUGS.md`) | `src/engine/client/consolecommands.cpp` | compiled; the legacy function stays identical |
| M-5 | The movies play with our `smackw32.dll`, a Smacker player on FFmpeg, in place of RAD's Smacker. The movies (`intro.smk`, `logo.smk`) are in the game directory | `src/modern/smackw32/`, `build/ext.sh`, `build/all.sh`, `build/retail.py`, `ext/ffmpeg` | the movies play in the game (below) |
| M-6 | The sound plays with OpenMiles (`mss32.dll`, the Miles 5.0f export table) in place of RAD's Miles 5.0h. No Miles 3D provider (`.m3d`) and no 16-bit Miles in the game directory | `ext/openmiles` (fork commits 6b811e9, aba37a4), `build/ext.sh`, `build/all.sh`, `build/retail.py` | `make test`; the sound of a level, with and without the OpenMiles 3D provider (below) |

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

### M-5, M-6: the open middleware

The modern build has no RAD binary. `build/ext.sh` builds the open
replacements from the `ext/` submodules into `out/ext/` with Zig (the
build image has it, `docker/Dockerfile`), as the reference projects do
(avp2src, tron20src). `build/all.sh` runs it first in a modern build.
Then step 2 copies only the Interactive Music Architecture runtime from
the retail game (`build/retail.py`, `SHOGOSRC_MIDDLEWARE=open`), removes
the Miles and Smacker files of an earlier build, and
`retailextract.py openruntime` installs `mss32.dll` and `smackw32.dll`
(`EXT` in `MANIFEST.txt`). The engine does not change: no file of
`src/engine/` or `src/lithshared/` is changed by M-5 or M-6.

**M-5, Smacker.** `Client.exe` loads `smackw32.dll` at run time and gets
seven functions by their decorated names (`de_smacker.cpp`,
`smk_StartVideo`). No other binary uses Smacker.
`src/modern/smackw32/m5_smackw32.c` has these seven functions and no
others (`m5_smackw32.def`):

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

**M-6, Miles.** `Client.exe` imports 59 Miles functions by decorated name,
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

### Retail-bug fixes (M-B01..)

| Id | Bug (`RETAIL_BUGS.md`) | Files |
|---|---|---|
| M-B01 | RangeScale reads an argument that it did not check | `src/engine/client/consolecommands.cpp` (`LITHTECH_MODERN`) |

M-3 also fixes "The settings are lost for a user without administrator
rights" and "CRegMgr::Init leaks registry keys when it fails partway".
