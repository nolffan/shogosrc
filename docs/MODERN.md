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

* an open replacement for Microsoft's music runtime (M-X1).

The other entries of `RETAIL_BUGS.md` are done: each one is fixed, or its
entry gives the reason why it is not.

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
  (`ext/openmiles`) as in nolfsrc and avp2src. The disc has no Miles:
  the legacy builds take the 2.2 patch's Miles from `assets/update/`
  (`assets/README.md`); the modern builds get no file of it
  (`build/assets.py install` skips it when `SHOGOSRC_MIDDLEWARE=open`),
  and their public archives have OpenMiles in its place.
* **Music** (done, M-15; examined, M-X1..M-X3): `ima.dll` (`src/engine/ima/`, `src/engine/lib/IMAMgr/`) plays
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
| M-12 | 4:3 cinematics: with `RestrictCinematicsTo4x3 1`, black bars fill the screen beside the 4:3 area while a cinematic camera is active | `src/modern/cshell/m9_widescreen.h`; `RiotClientShell.cpp` | the first scene of the game (below) |
| M-13 | The movies play with our `smackw32.dll`, a Smacker player on FFmpeg, in place of RAD's Smacker. The movies (`intro.smk`, `logo.smk`) are in the game directory | `src/modern/smackw32/`, `build/ext.sh`, `build/all.sh`, `build/retail.py`, `ext/ffmpeg` | the movies play in the game (below) |
| M-14 | The sound plays with OpenMiles (`mss32.dll`, the Miles 5.0f export table) in place of RAD's Miles 5.0h. No Miles 3D provider (`.m3d`) and no 16-bit Miles in the game directory | `ext/openmiles` (fork commits ee86946, 508d9f3, a262c6b, 6b6aa38, 4145226), `build/ext.sh`, `build/all.sh`, `build/retail.py` | `make test`; the sound of a level, with and without the OpenMiles 3D provider (below) |
| M-15 | The music plays on Windows NT and later and under Wine and Proton: the game directory has our `dslite.dll`, which forwards `DirectSoundCreate` to `dsound.dll`. Microsoft's IMA runtime loads it on an NT system, where retail has no such file and the music is silent. No registry, no engine or `ima.dll` change | `src/modern/dslite/`, `build/ext.sh`, `build/retail.py`; `build/playtest.sh` (`PLAYTEST_AUDIO`) | the music of level 1, recorded with the sound effects off (below) |
| M-16 | Raw mouse input: the engine reads the mouse's motion from `WM_INPUT` (raw input), not from DirectInput, and gives all of the frame's motion to the mouse's axes in that frame. `OldMouseLook 1` gives the retail mouse | `src/engine/client/input.cpp`, `m16_rawmouse.h` | `make test` (the level script turns with the mouse); `build/playtest-mouse.txt` with raw input and with `OldMouseLook 1` (below) |
| M-17 | Controllers through XInput: the engine gives an XInput pad as the device `##gamepad`, in place of the DirectInput joysticks. Default bindings for movement, look, fire, jump, weapon change and the menu; the Joystick menu changes them (16 buttons). The pad also operates the menus | `src/engine/client/input.cpp`, `m17_gamepad.h`, `m17_padread.h`; `src/modern/cshell/m17_pad.h`; `RiotClientShell.cpp`, `RiotMenu.cpp`, `RiotSettings.cpp`, `JoystickMenu.cpp`/`.h`, `BaseMenu.h`; `build/playtest.sh` | the test pad (`LITHTECH_PADTEST`): `build/playtest-pad.txt`, `build/playtest-pad-menus.txt` (below); no real pad |
| M-18 | Internet play through a master server again: the dedicated server sends its GameSpy heartbeat to `MasterServer` (default `master.333networks.com`; OpenSpy is gone) and answers its challenge; the game's TCP/IP join dialog gets the list of Internet servers from the same master. Our own `CGameSpyMgr` in place of the prebuilt `GameSpyMgr.lib`, with its two retail bugs fixed. No registration with the Shogo web site (it is gone) | `src/modern/gamespy/`; `src/Shogo/Misc/GameSpyMgr.h`; `src/Shogo/ShogoServ/MyGameSpyMgr.cpp`, `GameServDlg.cpp`, `NetStart.cpp`; `src/Shogo/ClientShellDLL/NetStart.cpp`; `build/gamespy.py`, `build/mptest.sh`, `build/game-scripts/linux-server.sh` | `make mptest`: a local master, `ShogoSrv.exe` and a client that joins (below) |
| M-19 | Modern default controls: W, S, A and D move, the mouse wheel and Q change the weapon, E is the tractor beam; the mouse's right button is the double jump. The game sets them one time (`KeyLayout`), and the Keyboard menu's "restore defaults" gives them. The retail `.cfg` files do not change. The wheel comes from raw input (M-16) | `src/modern/cshell/m19_keys.h`; `RiotMenu.cpp`, `RiotSettings.cpp`, `KeyboardMenu.cpp`; `src/engine/client/input.cpp`, `m16_rawmouse.h`; `build/playtest.sh` | `build/playtest-keys.txt`, `build/playtest-keys2.txt` (below) |
| M-20 | Frame rate: the 32-bit 2D of `d3d.ren` (M-7) uses video memory, a 2D function locks only the part of the screen that it draws to, and `VSync` (0 by default) lets the full screen flip at once. The frame-time log (`LITHTECH_PERFLOG`) | `src/engine/d3d/d3d_modern.cpp`, `d3d_modern.h`, `d3d_surface.cpp`, `common_init.cpp`; `src/engine/client/m20_screenlock.h`, `clientde_impl.cpp`, `text_mgr.cpp`, `interface_helpers.cpp`, `clientmgr.cpp`; `src/engine/inc/m20_perf.h`; `src/modern/cshell/m9_displaymenu_impl.h` | frame times before and after (below) |
| M-21 | `d3d9.ren`: a Direct3D 9 renderer, the default. It is `d3d.ren`'s drawing code on Direct3D 9: the same source, compiled again with `LITHTECH_D3D9`, over our own DirectDraw 6 and Direct3D 6 objects. Multisample antialiasing (`Antialiasing` 0, 2, 4, 8, on the options page), the present through the Direct3D 9 swap chain (the Steam overlay under Proton), `VSync`, all the M-5..M-9, M-20 and M-22 features. `d3d.ren` ships as `d3d6.ren`; the name `d3d.ren` is read as `d3d9.ren` | `src/engine/d3d9/` (`ddemu.cpp`, `ddemu.h`, `d9_device.cpp`, `d9.h`, `d3d9.rc`, `d3d9.def`); `src/engine/d3d/d3d_state.h`, `gdenum.cpp`, `d3d_modern.cpp` (`LITHTECH_D3D9`); `src/engine/client/render.cpp`; `src/Shogo/Launcher/dlgdisplay.cpp`; `src/modern/cshell/m9_displaymenu_impl.h`; `build/build.mk`, `build/mkd3d9.py`, `build/all.sh`, `build/test-renderers.sh`, `Makefile` | `make test-renderers` (menu, movie, four levels, 640x480 to 3840x2160, against `d3d6.ren`), `make test`, a 4x antialiasing run, frame times (below); on a real computer through Steam (Proton): the Steam overlay shows, about 240 frames a second |
| M-22 | The HUD and the menus are scaled to the screen. The game draws them on a smaller "space" that the engine scales up onto the screen. `HUDScale` and `MenuScale`: 0 (default) is automatic, the height of the screen / 480 (2.25 at 1080 lines, 4.5 at 2160); 1 is the retail size; another value is the factor. Never less than 1, never a space smaller than 640x480. The HUD keeps its corners and edges; the menus stay centred, not stretched. The modern options page has "HUD scale" and "menu scale" | `src/engine/client/m22_uiscale.h` (`LITHTECH_MODERN`, game-side; no engine binary change); `src/Shogo/ClientShellDLL/RiotClientShell.cpp`, `RiotMenu.cpp`; `src/modern/cshell/m9_displaymenu.h`, `m9_displaymenu_impl.h`; `build/playtest.sh` (`down`, `up`), `build/playtest-hud.txt` | screenshots at 640x480, 1280x720, 1920x1080 and 3840x2160 (below) |
| M-23 | Space (or A on a pad) skips a cutscene and each intro movie. The scene is not cut: the local server runs it fast behind a black screen until its last camera goes off, so all its events occur. Single player only | `RiotClientShell.cpp`, `PlayerObj.cpp`, `BaseCharacter.cpp`, `RiotServerShell.cpp`, `RiotMsgIDs.h`, `src/modern/cshell/m17_pad.h`; `clientshell.cpp`, `servermgr.cpp`, `engine_vars.cpp` (`LITHTECH_MODERN`) | played under Wine (below); the legacy build stays identical |
| M-24 | High detail by default. In retail the launcher asks for the detail level at the first start; the modern `Shogo.exe` does not (M-1), and the game then took "low". The game directory now also has the retail `Detail*.cfg` files, without which the three levels were the same | `src/Shogo/ClientShellDLL/RiotSettings.cpp`, `src/Shogo/Launcher/launcher.cpp`, `build/retail.py` | played under Wine (below) |
| M-25 | Analog movement: the left stick moves the player with the speed of the keys times the travel of the stick (radial dead zone `PadMoveDeadZone`, default 0.2), in the mech, in vehicle mode and on foot. | `src/modern/cshell/m25_move.h`, `m17_pad.h`, `CMoveMgr.cpp/.h`, `RiotClientShell.cpp`, `RiotSettings.cpp`, `src/engine/client/input.cpp`, `clientde_impl.cpp`, `demomgr.cpp` | Measured with the test pad (`build/playtest-pad-move.txt`, `build/playtest-pad-bind.txt`, `build/movelog.py`), and against the retail 2.2 `ShogoSrv.exe`. Not tested with a real controller. |
| M-26 | Gamma in `d3d9.ren`: `Gamma` (default 100, no change) sets the brightness in each window mode. A larger value is brighter, a smaller one is darker (40 to 250); the retail value 1.0 is 100. The options page "modern" has a "gamma" line. A pixel shader does it in the present; the gamma ramp of the desktop does not change | `src/engine/d3d9/d9_device.cpp`, `d9.h`, `ddemu.cpp`; `src/modern/cshell/m9_displaymenu.h`, `m9_displaymenu_impl.h` | screenshots at 60, 100 and 160; with 4x antialiasing in a window and in a borderless window; the intro movie; the options line. 100 and 1.0 give the same mean color as the build before. Not tested with the Steam overlay |
| M-27 | A controller page in OPTIONS: look speed, look curve, look and move dead zones, invert look, restore defaults. | `src/modern/cshell/m27_padmenu.h`, `m27_padmenu_impl.h`, `m9_displaymenu.h`, `m9_displaymenu_impl.h`, `OptionsMenu.cpp/.h`, `JoystickMenu.cpp/.h` | Used with the test pad and the keyboard at 640x480 and 1280x720 (`build/playtest-pad-options.txt`); the values were in `autoexec.cfg` after the game stopped. |
| M-28 | `Client.exe` and `Shogo.exe` tell Windows that they are aware of the DPI. `ShogoLauncher.exe` does not. | `src/engine/inc/m28_dpi.h`, `src/engine/client/client.cpp`, `src/modern/launcher/m1_entry.cpp`, `src/engine/d3d/d3d_modern.cpp` | `Client.exe` tested in Wine with a scale of 200 percent, against the build before the change. Not tested on Windows. |
| M-B01 | `RangeScale` needs the six arguments that it reads (`RETAIL_BUGS.md`) | `src/engine/client/consolecommands.cpp` | compiled; the legacy function stays identical |
| M-B02 | `LeakFile` needs a file name: retail tests `argc < 0` (`RETAIL_BUGS.md`) | `src/Shogo/ClientShellDLL/RiotClientShell.cpp` | compiled; the legacy function stays identical |
| M-B03 | The client reads `PanSkyOffsetZ` for the Z speed of the sky shadows, not `PanSkyOffsetX` (`RETAIL_BUGS.md`). It changes 04_SHUTTLEBAY (Z 10, retail 100) and 29_AIRSHIP (Z 128, retail 0) | `src/Shogo/ClientShellDLL/RiotClientShell.cpp` | compiled; the legacy function stays identical |
| M-B04 | The screen tint fades out in its ramp-down time: the ramp-down divides by `m_fTintRampDown`, not `m_fTintRampUp` (`RETAIL_BUGS.md`) | `src/Shogo/ClientShellDLL/RiotClientShell.cpp` | compiled; the legacy function stays identical |
| M-B05 | A game hosted from the game sends `serv WorldColorNight "<colour>"`, the name that the server reads, in quotes (`RETAIL_BUGS.md`) | `src/Shogo/ClientShellDLL/NetStart.cpp` | compiled; the legacy function stays identical |
| M-B06 | The server variable `DoubleJump` (the host's "Double jump" option) works: with `DoubleJump 0` in a multiplayer game, the double jump command makes a normal jump, on the server and in the client's movement. No variable gives the retail behaviour (`RETAIL_BUGS.md`) | `src/Shogo/ObjectDLL/PlayerObj.cpp`; `src/Shogo/ClientShellDLL/CMoveMgr.cpp` | compiled; the legacy functions stay identical |
| M-B07 | `soft.ren`: the top of the window uses the heights of the desktop and the mode, not the widths (`RETAIL_BUGS.md`; `d3d.ren` has the fix in M-6) | `src/engine/soft/common_init.cpp` (`LITHTECH_MODERN`) | compiled; `soft_Init` is not identical in legacy, and its legacy code does not change |
| M-B08 | The screen tint rises in its ramp-up time and holds for its hold time: the four callers of `CRiotClientShell::TintScreen` give the times in the order of its parameters (`RETAIL_BUGS.md`) | `src/Shogo/ClientShellDLL/CriticalHitFX.cpp`, `RiotClientShell.cpp`, `WeaponFX.cpp` | compiled; not seen in play |
| M-B09 | A warp (`WarpSurfaceToSurface`) on a screen higher than 1000 lines does not write past its edge tables: the tables have room for 8192 lines, and the warp is clipped to them (`RETAIL_BUGS.md`; found by blood2src) | `src/engine/client/clientde_impl.cpp` (`LITHTECH_MODERN`) | a level at 3840x2160 is ALIVE (`PLAYTEST_RES=3840x2160`, with the `code=c0000005` crash check); blood2src: the same in Blood II |
| M-B10 | `d3d6.ren` and `d3d9.ren` skip a polygon of more than 64 vertices, and the clippers' arrays have room for one: retail does not test the vertex count against `inside[50]`, `verts[64]`, `clipBuffer[512]` and the clip scratch buffer of the frame (`g_pClipScratch`, 300 vertices) (`RETAIL_BUGS.md`) | `src/engine/d3d/common_draw.h`, `lmclip.cpp`, `drawmodel_tri.cpp`, `lmworld.cpp`, `drawlightmaps.cpp`, `d3d_draw.cpp` (`LITHTECH_MODERN`) | `make test-renderers`: 36 runs ALIVE; the legacy functions stay identical |
| M-B11 | The player cannot turn or fire in a cutscene: the end of a pause does not turn the input on while a camera locks it (`RETAIL_BUGS.md`) | `src/Shogo/ClientShellDLL/RiotClientShell.cpp` | played: `build/playtest-cutscene.txt` in the modern build, the same steps in the legacy build (M-23, below); the legacy functions stay identical |
| M-B20 | Long values in `autoexec.cfg` (`CardDesc`, `NumRuns` and others), long lists of custom archives and long command lines do not write past the stack buffers of the launcher. | `src/Shogo/Launcher/Utils.h`, `dlgdisplay.cpp`, `dlgcustom.cpp`, `launcher.cpp` (`SHOGOSRC_MODERN`) | Under Wine: `Shogo.exe` with 100 custom archives stops with access violations before the fix, and comes to the main menu after it (this needs M-B23 also). The launcher opens with values of 450 to 900 characters, but it also opens without the fix: these overflows did not show. |
| M-B21 | The launcher closes its snapshot handle on all paths. | `src/Shogo/Launcher/Utils.cpp` (`SHOGOSRC_MODERN`) | Compiled; the launcher starts. The leak is not measured. |
| M-B22 | `Launch.dll` gives `+DisableFog`, not `+DisableFox`, and terminates each argument. | `src/engine/launch/launch.cpp` (`LITHTECH_MODERN`) | A test program under Wine, old and new DLL: `+DisableFox` and 1 to 3 arguments with no terminator before, `+DisableFog` and none after. |
| M-B23 | More than 150 arguments, or a long `+name value` pair, do not write past the stack buffers of `Client.exe`. | `src/engine/client/client.cpp`, `clientmgr.cpp` (`LITHTECH_MODERN`) | Under Wine: more than 400 arguments stop the old `Client.exe` with access violations; the new one comes to the main menu. A value of 300 characters stops a build without the `clientmgr.cpp` part; the new one comes to the main menu. |
| M-B24 | The client compares the correct list of commands before it sends an update. | `src/engine/client/c_net.cpp` (`LITHTECH_MODERN`) | Compiled; a level runs. The late command itself is not tested. The packet does not change. |
| M-B25 | Client: NULL tests of the shared texture and of the font memory, no disconnect bit in `OnEvent`, a name on all paths of `cfm_GetFileIdentifier`, the file ID information goes back to its struct bank, a font that fails releases its GDI object. | `src/engine/client/c_util.cpp`, `client_filemgr.cpp`, `clientshell.cpp`, `text_mgr.cpp` (`LITHTECH_MODERN`) | Compiled; the menu and a level run. The failures are not tested. |
| M-B26 | ClientDE: a zero offset from `UpdateMovement` without physics, `GetObjectColor` in 0..1, NULL and clip tests, correct names in the error messages. | `src/engine/client/clientde_impl.cpp` (`LITHTECH_MODERN`) | Compiled; the menu and a level run. The color: arithmetic only, all 256 values come back as the same byte. The other parts are not tested. |
| M-B27 | Smacker: a bad `smackw32.dll` is not freed twice, a video that does not open frees the library, a video larger than the screen has the correct offset. | `src/engine/client/de_smacker.cpp` (`LITHTECH_MODERN`) | Compiled, not tested. |
| M-B28 | Demo playback: a failed read does not release the stream twice. | `src/engine/client/demomgr.cpp` (`LITHTECH_MODERN`) | Compiled, not tested. |
| M-B29 | A sprite with a frame rate of 0, a short sprite file, or an impossible number of frames does not stop the game. | `src/engine/client/sprite.cpp`, `setupobject.cpp` (`LITHTECH_MODERN`) | Test program under Wine with the real `sprite.cpp`: the retail code crashes in the three cases, the modern code does not, and leaks nothing. `setupobject.cpp`: compiled, not tested. |
| M-B30 | Input: NULL tests, and no leak of DirectInput interfaces, bindings and object lists. | `src/engine/client/input.cpp` (`LITHTECH_MODERN`) | Compiled; the menu answers to the keyboard and a level runs. The leaks and the failures are not measured. |
| M-B31 | An input axis does not jump at a high frame rate: the time that the code divides by is always 1 ms or more. | `src/engine/client/input.cpp` (`LITHTECH_MODERN`) | The division is confirmed in the retail machine code. Compiled; not tested with a pad or a mouse. |
| M-B32 | A bad PCX file does not write past its bitmap. | `src/engine/client/load_pcx.cpp` (`LITHTECH_MODERN`) | Test program under Wine with the real `load_pcx.cpp`: the retail code writes 197 bytes (long line) and 37 bytes (bad size) past the end, the modern code 0. |
| M-B33 | The palette count decreases when a palette goes. | `src/engine/shared/parse_world_info.cpp` (`LITHTECH_MODERN`) | Compiled. No code reads the count. |
| M-B34 | A long key binding, or a '%' in one, does not crash the game or damage `autoexec.cfg` when the game saves it. | `src/engine/client/input.cpp` (`LITHTECH_MODERN`) | Under Wine, a binding with `%d`, `%%` and `%s`, then quit: the old build saves other memory in its place, the new build saves the binding with no change. A `bind` line that is 1031 characters when saved: the old build crashes when it saves, the new build saves it. |
| M-B35 | A short or damaged network packet gives zeros and stops at its end: `ReadType`, `ReadRaw`, the strings and the messages in a message. Retail gives random values, and a loop that reads up to the end can run without end: one message of a client stops the server (`RETAIL_BUGS.md`) | `src/engine/inc/packet.h`; `src/engine/shared/packet.cpp`, `lmessage.cpp`, `netmgr.cpp`, `tcpdriver.cpp` (`LITHTECH_MODERN`) | bad messages to `ShogoSrv.exe` (below): the legacy server hangs, the modern server answers |
| M-B36 | The net manager and the Huffman decoder refuse damaged messages, and do not use a connection that a message in a packet group deleted (`RETAIL_BUGS.md`) | `src/engine/shared/netmgr.cpp`, `packet.cpp`, `huffman.cpp` (`LITHTECH_MODERN`) | bad messages (below); the Huffman tests are compiled only |
| M-B37 | TCP/IP driver: the host accepts a disconnect message, a bad datagram does not stop the reads after it, the socket closes after a time-out, a host name has a length limit (`RETAIL_BUGS.md`) | `src/engine/shared/tcpdriver.cpp` (`LITHTECH_MODERN`) | bad messages (below): empty and too large datagrams, disconnect; the rest is compiled only |
| M-B38 | File transfer: files of more than 984 bytes finish, and the clock of the transfers moves while a level runs (`RETAIL_BUGS.md`) | `src/engine/shared/ftserv.cpp`, `servermgr.cpp` (`LITHTECH_MODERN`) | a script asked `ShogoSrv.exe` for three files of 5036 to 5105 bytes: all the bytes (15245) came in 0.34 s; the legacy server sent none (below). The client of the engine says that it has each file, thus the game itself does not start a transfer |
| M-B39 | A server message that is too large for a packet group goes with its own id (`RETAIL_BUGS.md`) | `src/engine/shared/s_net.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B40 | The server tests what a client sends: the command 255, messages before the hello, the length in the hello (`RETAIL_BUGS.md`) | `src/engine/shared/s_net.cpp` (`LITHTECH_MODERN`) | bad messages (below) |
| M-B41 | `DetachClient` with an object does not crash; the file info goes back to its struct bank (`RETAIL_BUGS.md`) | `src/engine/shared/s_client.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B42 | A message of `BPrint` and `CPrint` is not a format string, and the print functions do not write past their buffers (`RETAIL_BUGS.md`) | `src/engine/shared/serverde_impl.cpp`, `servermgr.cpp`, `dsys_interface.cpp`, `concommand.cpp`, `debugging.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B43 | DirectPlay driver: the receive size, a message that is too large, the results of the join functions (`RETAIL_BUGS.md`) | `src/engine/shared/dplaydriver.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B44 | Limits for loops and arrays: the clip of a polygon, the standing objects, the object lists of a visit, the push loop of a world model, `RemoveAllObjectsFromWorld` (`RETAIL_BUGS.md`) | `src/engine/shared/collision.cpp`, `moveobject.cpp`, `visit_pvs.cpp`, `servermgr.cpp`, `s_client.cpp`; `src/engine/inc/visit_pvs.h` (`LITHTECH_MODERN`) | compiled; a level plays (`make test`) |
| M-B45 | NULL tests in ServerDE and in the server interface; `GetModelCommandString` ends its string (`RETAIL_BUGS.md`) | `src/engine/shared/serverde_impl.cpp`; `src/engine/server/server_interface.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B46 | A changed console variable calls `VarChange` (`RETAIL_BUGS.md`) | `src/engine/shared/concommand.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B47 | The box intersection gives the plane of the face that the line hits; `GetForceIgnoreLimit`, the cone search and `SetupRotationAroundPoint` give correct results (`RETAIL_BUGS.md`) | `src/engine/shared/fullintersectline.cpp`, `serverde_impl.cpp` (`LITHTECH_MODERN`) | compiled; a level plays (`make test`) |
| M-B48 | Common interface: the name of model node 0, the scale of the compressed vectors, positions on the side of the world box, error names (`RETAIL_BUGS.md`) | `src/engine/shared/impl_common.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B49 | A saved game gives the animations of the models their time again; the file format does not change (`RETAIL_BUGS.md`) | `src/engine/shared/game_serialize.cpp` (`LITHTECH_MODERN`) | a quick save and a quick load in a level (`make test`); not looked at the time of one animation |
| M-B50 | World and model memory statistics, the alpha of the light table, the light maps of the world models, a light property that is too long (`RETAIL_BUGS.md`) | `src/engine/shared/de_mainworld.cpp`, `model.cpp`, `parse_world_info.cpp` (`LITHTECH_MODERN`) | compiled; a level plays (`make test`) |
| M-B51 | Small errors: wrong names in error messages, leaks of a file handle, a find handle and a Huffman tree, a failed allocation (`RETAIL_BUGS.md`) | `src/engine/shared/classmgr.cpp`, `bindmgr.cpp`, `csbase.cpp`, `de_file.cpp`, `dsys_interface.cpp`, `streamsim.cpp`, `huffman.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B52 | LASM: leaks, the state after a bad opcode, `printf` with a '%' in a value, tokens that are too long (`RETAIL_BUGS.md`) | `src/engine/shared/lasm.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B53 | The free list of the net manager stays in order (`RETAIL_BUGS.md`) | `src/engine/shared/netmgr.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B54 | A demo file can not make the server use a pointer from the file (`RETAIL_BUGS.md`) | `src/engine/shared/server_demo.cpp` (`LITHTECH_MODERN`) | compiled |
| M-B55 | A debug message longer than 255 characters is cut; retail writes past a stack buffer (`RETAIL_BUGS.md`) | `src/engine/d3d/common_stuff.cpp`, `src/engine/soft/common_stuff.cpp` | compiled |
| M-B56 | The projection of the sky view uses its own far Z | `src/engine/d3d/common_draw.cpp`, `src/engine/soft/common_draw.cpp` | screenshots of four levels: no difference seen |
| M-B57 | The warble table uses one clamped scale | `src/engine/d3d/drawmodel.cpp`, `src/engine/soft/soft_model.cpp` | compiled; the default scale gives the same table |
| M-B58 | With `FixTJunc`, dynamic lights light all the vertices of a polygon | `src/engine/d3d/drawgouraud.cpp`, `drawoverlays.cpp`, `d3d_skyobjects.cpp`, `drawworldmodel.cpp` | played with `FixTJunc 1` in 16_SLUMS: no fault; the repaired vertices were not singled out |
| M-B59 | Model shadows use the light that they belong to, and blend between two animations as the model does | `src/engine/d3d/drawmodelshadows.cpp` | 04_SHUTTLEBAY with `MaxModelShadows 3`: shadows are drawn; the difference itself was not seen |
| M-B60 | Poly grids: the old index buffer is freed, and a grid in the sky is clipped and projected with the sky view | `src/engine/d3d/drawpolygrid.cpp` | compiled |
| M-B61 | `GetTileSize` gives a tile of the same size, not the next larger one | `src/engine/d3d/d3d_optimizedsurface.cpp` | compiled; menus and HUD drawn |
| M-B62 | Textures: the palette count, the light map system textures that leaked, the size table that wrote past its end, and the tiling of 8-bit textures | `src/engine/d3d/d3d_texture.cpp` | the object code of the size table sets its destination on each pass; levels drawn |
| M-B63 | The screen tint polygon has a Z and an RHW; the debug polygon functions and the deferred polygon test their limits | `src/engine/d3d/d3d_draw.cpp` | compiled |
| M-B64 | A dynamic light does not make the light map one step darker | `src/engine/d3d/lightmap.cpp` | screenshots of gunfire in 16_SLUMS before and after: the same look |
| M-B65 | A light map can use the free space of each page | `src/engine/d3d/lmpaging.cpp` | 16_SLUMS drawn |
| M-B66 | The polygon functions test the vertex count (64) and the result of `sb_Allocate` | `src/engine/d3d/drawgouraud.cpp`, `drawlightmaps.cpp`, `drawoverlays.cpp`, `drawsky.cpp`, `drawworldmodel.cpp`, `d3d_skyobjects.cpp`, `lmsurfaces.cpp`, `lmworld.cpp` | levels drawn; the limits themselves were not reached |
| M-B67 | The visible object list stops at its 5000 entries | `src/engine/d3d/worldtree.cpp`, `tagnodes.cpp`; `src/engine/soft/worldtree.cpp`, `soft_display.cpp` | levels drawn; the limit itself was not reached |
| M-B68 | `soft.ren`: the dither of particles uses the screen X; no NULL surface | `src/engine/soft/drawparticles.cpp`, `tagnodes.cpp` | screenshots of gunfire in 16_SLUMS |
| M-B69 | `soft.ren`: `BrightRamps` green, small mipmaps, a NULL test, the vertex count of world models, the clip scratch pointer, the poly grid index buffer and the planes of the sky box | `src/engine/soft/soft_texture.cpp`, `drawworldmodel.cpp`, `tagnodes.cpp`, `drawpolygrid.cpp`, `drawskyobjects.cpp` | 01_Ambush, 03_MCA_DOCK and 16_SLUMS drawn before and after |
| M-B70 | Device names end with a zero, the message of `soft.ren` has its name, and node frame codes are reset one time | `src/engine/soft/common_stuff.cpp`, `common_draw.cpp`, `common_init.cpp`, `gdenum.cpp`; `src/engine/d3d/common_draw.cpp`, `common_init.cpp`, `gdenum.cpp` | compiled; both renderers start |
| M-B75 | `RemoveList` of the play list that plays also clears the current list. Retail reads the deleted list at the end of the song. | `src/engine/cdaudio/cdaudio.cpp`, `src/engine/ima/ima.cpp` | `ima.dll` in a test program under Wine: the list is removed while it plays, then 25 s with no crash. `cdaudio.dll`: compiled, not tested. |
| M-B76 | `GetSongFromList` gives the song. In retail it is always NULL. Nothing in the game calls it. | the same two files | `ima.dll` in the test program: retail NULL, modern the correct song. `cdaudio.dll`: compiled, not tested. |
| M-B77 | CD audio: a "superseded" or "aborted" MCI notification does not count as the end of the track. | `src/engine/cdaudio/cdaudio.cpp` | Compiled, not tested (the disc of Shogo has no audio tracks). |
| M-B78 | IMA music: `Init` fails if it gets no memory for the notify sink. | `src/engine/lib/IMAMgr/imamgr.cpp` | Compiled; the failure itself is not tested. |
| M-B79 | IMA music: a style with eight or more personalities does not write over the song-end callback. | the same | Compiled; music plays in `01_Ambush` (`PLAYTEST_AUDIO=1`). A style with eight personalities is not tested. |
| M-B80 | IMA music: `GetMotif` gives NULL when it finds no motif. | the same | Test program: `PlayMotif` and `StopMotif` with an unknown name return 0 and do not crash. Retail is not compared: the test of the retail code crashes before this step. |
| M-B81 | The WAVE parsers skip each unused chunk ("fact", "LIST") and stay in the file. A streaming sound that cannot be read does not release its file twice (a crash in retail). | `src/engine/client/soundbuffer.cpp`, `src/engine/shared/sounddata.cpp`, `src/engine/softsnd/softsnd.cpp` | In the game, `01_Ambush`, all sounds of `SOUND.REZ` in `Custom` with a "fact" chunk: retail code crashes, modern plays them. The same with no "data" chunk: crash without the fix, alive with it. `SoftSnd.dll`: nine chunk orders in the test program. |
| M-B82 | SoftSnd: `sd_LoadSound` checks its three allocations. | `src/engine/softsnd/softsnd.cpp` | Compiled; the failures are not tested. The game does not load `SoftSnd.dll`. |
| M-B83 | SoftSnd: the typed-channel search takes the farthest channel. | the same | Compiled, not tested. |
| M-B84 | DSndMgr: `hr` gets the DirectSound error code. | `src/lithshared/DSndMgr/dsndmgr.cpp` | Compiled; `SoftSnd.dll` starts and loads sounds in the test program. No DirectSound error is tested. |
| M-B85 | DSndMgr: no leak in `CreateDuplicate`, the correct second part in `Fill`, no old primary buffer after `Term`, no endless loop in `RemoveNotifies`. | the same | `Term` and `Init` four times in the test program: the retail code crashes, modern does not. The other three: compiled, not tested. |
| M-B86 | DSndMgr: the errors of the stream thread; SoftSnd does not keep a buffer that a failed `Init` destroyed. | the same, `src/engine/softsnd/softsnd.cpp` | Compiled, not tested. |
| M-B87 | `CSoundMgr::Term` cannot loop without end on an empty entry. | `src/engine/client/soundmgr.cpp` | Compiled; the game runs. No empty entry is tested (the engine makes none). |
| M-B88 | When a camera is the listener, sounds pan to their side. Retail pans them by their height. | `src/engine/client/clientde_impl.cpp`, `src/engine/client/soundmgr.cpp` | Sound of the first scene of `01_Ambush` captured twice with each build, before the player gets control: retail balance at most 0.08 from the centre, modern moves from 0.2 left to 0.25 right. Not tested with a 3D provider. |
| M-B89 | `GetReverbProperties` gives the damping for the damping flag. | `src/engine/client/soundmgr.cpp` | Compiled. Nothing in the game asks for the damping: no change in the sound. |
| M-B90 | A server cannot overflow the music buffers of a player with a long directory or file name (`MusicDirectory`, `InstrumentFiles`, the play lists), and a long motif name has an end. | `src/engine/lib/IMAMgr/imamgr.cpp`, `src/Shogo/ClientShellDLL/Music.cpp` | Music plays in `01_Ambush`; the long names themselves: compiled, not tested. |
| M-B91 | The client stops at the end of a damaged object update from a server, and does not use a length or a file name that is too long. | `src/engine/client/shellnet.cpp` | Multiplayer and level runs; the damaged messages themselves: compiled, not tested. |
| M-B92 | The game does not crash or hang when the music system stops, or when it changes the music: `ima.dll` and the music runtime stay in memory, the engine object of the runtime stays for the next start, and `Play`, `Stop` and `Release` keep the scheduler thread of the runtime out of its lists (`RETAIL_BUGS.md`) | `src/engine/lib/IMAMgr/imamgr.cpp`, `imamgr.h`, `imasong.cpp` | A test program started and stopped the music with a limited CPU, 20 times in each run. Only the DLLs in memory: 3 of 165 runs failed (60 times in each run). With the engine object also kept: 11 of 1284 runs. With the lock also: 0 of 5197 runs (more than 100000 starts). |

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
branch `miles6-fixes`, upstream's `main` (0.15.0) and our
commits on top), this step added:

* `-Dmss-version=5.0f` (commit ee86946): the 5.0 table with the reverb
  group and `AIL_primary_digital_driver`. Against Blood II's 5.0f
  `mss32.dll`, the export table is the same (only the linker's
  `_DllMainCRTStartup@12` is extra). All the imports of the two games
  resolve. `build/ext.sh` builds it.
* A fix of the Miles 5/6 3D provider path (commit 508d9f3).
  `AIL_allocate_3D_sample_handle` gets the provider handle, not a driver,
  in Miles 5 and 6; `AIL_open_3D_listener` gave the provider handle back
  as the listener, and the 3D setters wrote it as a sample. With the 3D
  provider "OpenMiles Software 3D" (the launcher's sound dialog, or
  `3DSoundProviderName`), the game crashed in `mss32.dll` when it loaded
  a level. Now the provider is its digital driver.
* A fix of a stack overflow (commit a262c6b). At the start, OpenMiles loads
  the Miles plugins (`.asi`, `.m3d`, `.flt`) that are in the game
  directory. Its path buffers used 1053 KB of stack for this, and the main
  thread has 1 MB. Thus the game stopped at the start on Windows when the
  directory had the retail `MSS*.M3D` files. Now it uses 465 KB. Our own
  game directories have no such file, so the tests did not show the fault.
* An option to ignore the plugins (`-Dplugin-scan=false`, commit 6b6aa38).
  `build/ext.sh` sets it. Users install the game over a retail game or a
  changed one, and its files stay in the directory. Our `mss32.dll` does
  not open the `.asi`, `.m3d` and `.flt` files there. The game does not
  need them.
* Support for the filter plugins of Miles 5 and 6 (commit 4145226), for
  NOLF. Shogo has no filters. The same commit corrects the calling
  convention of the `RIB_*` functions that the plugins call.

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

### M-15: the music

**What plays the music.** `ima.dll` (`src/engine/ima/`,
`src/engine/lib/IMAMgr/`) gives the engine's music interface to
Microsoft's Interactive Music Architecture 2.5. The runtime is a chain of
DLLs: `IMUSIC25.DLL` composes the music from the section (`.sec`), style
(`.sty`) and personality (`.per`) files of `Music/<theme>/`, with
`IMRT25.DLL` as its clock; `MSynth25.dll` is a software synthesizer that
plays the theme's DLS collection (`.dls`); `AM18.dll` ("AudioMan") mixes
the synthesizer's output and sends it to DirectSound. IMA does not use
`midiOut` or the MIDI mapper of Windows, so the MIDI configuration of
Wine (builtin or native `winmm`, `midimap`) has no effect on it.

**Why the music was silent.** A test program loaded the retail
`ima.dll` as the engine does (`MusicDLLSetup`, `Init`,
`SetDataDirectory("Music\\Shogo")`, `InitInstruments("shopop.dls",
"spopinit.sty")`, a play list of sections). All the calls were
successful, but there was no sound. Wine's `+relay` showed the cause in
`AM18.dll`, when the synthesizer makes its output sink:

1. AM18 calls `GetVersionExA` (`AM18.dll` 0x353e466d).
2. When `dwPlatformId` is not `VER_PLATFORM_WIN32_NT` (Windows 95/98), it
   loads `dsound.dll`, and `dslite.dll` only if that fails (0x353e4010,
   0x353e4040 with the argument 1).
3. When `dwPlatformId` is `VER_PLATFORM_WIN32_NT`, it loads only
   `dslite.dll` (0x353e40c0, 0x353e4040 with the argument 0), then gets
   `DirectSoundCreate` from it.

The game does not include a `dslite.dll`, and Windows NT and Wine do not
have one. Thus, on an NT system, `LoadLibraryA("dslite.dll")` fails, the
sink is not made, `MSynth25.dll` releases the synthesizer, and IMA plays
to no output. Nothing reports the error. Wine reports an NT system (by
default, Windows 10), so the music is silent under Wine and Proton, in
the legacy and the modern build. Windows 2000, XP and later are also NT
systems: the same cause applies there.

The registry is not the cause. `IMUSIC25.DLL` and `MSynth25.dll` open
`HKLM\Software\Microsoft\InteractiveMusic` (`InteractiveMusicPath`;
not HKCU). Without the key, they use their defaults
(`%WINDIR%\iMusic\`), which the game does not need: the music plays with
no value in the registry.

**What was examined.**

| Route | Result |
|---|---|
| Wine's Windows version "win98" for the program (`HKCU\Software\Wine\AppDefaults\<program>`, `Version`) | AM18 loads Wine's `dsound.dll` and the music plays. But it is a registry value, only for Wine, and it changes what the whole program sees. Not used |
| A `dslite.dll` that gives `DirectSoundCreate` of the system's `dsound.dll` | The music plays, under Wine and (by the same code path) on Windows NT and later. One small file in the game directory; no registry; no change of `ima.dll`, the engine or Microsoft's DLLs. **Chosen** |
| A new back end in `ima.dll` (an open composer for sections, styles and personalities, and a DLS synthesizer, for example TinySoundFont after a DLS conversion) | Not necessary. IMA composes the music at run time from the styles and the chords of each section; a new composer must do the same to give the same music. Much more work and risk |

The references keep Microsoft's music runtimes too: nolfsrc puts
Microsoft's DirectMusic in the game directory (M-P4-12), and avp2src
documents Wine's silent DirectMusic (M-X4). Blood II uses the same IMA
runtime and the same `ima.dll` (shared engine code): the same
`dslite.dll` applies to it.

**The fix.** `src/modern/dslite/` is `dslite.dll`. It has one export,
`DirectSoundCreate`, which the loader forwards to `dsound.dll`
(`m15_dslite.def`), and no code except an empty entry point.
`build/ext.sh` builds it with Zig, without the C runtime (2,560 bytes),
and `retailextract.py openruntime` installs it in the modern game
directory (`build/retail.py`, `OPEN_RUNTIME`). The legacy game directory
does not get it: it stays the retail game. For the music of the legacy
build under Wine, copy `dslite.dll` from a modern game directory into it,
or set the Windows version of `Client.exe` to "win98" (`winecfg`).

**iMusic.ini.** `IMUSIC25.DLL` writes `iMusic.ini` (its list of the
styles and personalities, with a checksum, `Magic`) in the music directory
that it plays. When the test program first ran, it rewrote
`Music/Shogo/iMusic.ini` (the `[Personalities]` section was removed and
`Magic` changed). The game directories had the retail file as a hard
link, so the write changed the retail install and every game directory.
Now each game directory has its own copy (`ext/tools` 3ea5c78,
`retailextract.py resources`), and `build/playtest.sh` gives each run its
own `Music/` directories, with copies of `iMusic.ini` and links to the
other files. The file is not related to the silence: the music plays with
the retail file and with the rewritten one.

Checked (Wine 9.0, `build/playtest.sh` with `PLAYTEST_AUDIO=1`, which
captures the sound output with ALSA's file plugin): the modern build in
`Worlds\01_Ambush` for 60 seconds, with `+soundenable 0` (no sound
effects). `+loaddll` shows `dslite.dll` and then Wine's `dsound.dll`
loaded by the IMA runtime. The output has 12,334,848 samples that are not
zero, of 19,983,552 (peak 0.73), and its level changes from one second to
the next, as music does. The same game directory without `dslite.dll`:
7,664,580 samples, all zero. `make test` (menu and level) is ALIVE.
The legacy game directory (the retail engine and Miles), the same test:
all zero as it is; with a copy of `dslite.dll` added, 17,292,086 samples
of 20,097,216 are not zero.

### Examined and not changed (M-X1..M-X3)

| Id | What | Why not changed |
|---|---|---|
| M-X1 | Microsoft's Interactive Music Architecture 2.5 (`IMUSIC25.DLL`, `IMRT25.DLL`, `IMRT3225.DLL`, `IMRT1625.DLL`, `MSynth25.dll`, `AM18.dll`), which `ima.dll` plays the music with (the default, `musictype ima`) | It is Microsoft's runtime, which the game redistributes (as the references keep Microsoft's DirectMusic: nolfsrc M-P4-12, avp2src M-X4). There is no open implementation of IMA. The silence under Wine had one cause, which M-15 removes; with it, the retail runtime plays the music. A replacement (an open composer for the `.sec`/`.sty`/`.per` music and a DLS synthesizer) is much more work and risk, for no gain that we know of. See M-15 |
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

`d3d6.ren` has no antialiasing. Direct3D 6 has only `D3DRENDERSTATE_ANTIALIAS`
(edge antialiasing, `D3DANTIALIAS_SORTINDEPENDENT`); Wine does not do it
(it writes a FIXME), and cards since about 2002 do not do it. There is no
multisample back buffer in DirectDraw 6. nolfsrc and avp2src get
antialiasing from a new Direct3D 9 renderer (nolfsrc `src/modern/render`).
M-21 gives Shogo antialiasing: `d3d9.ren`, `Antialiasing` 2, 4 or 8.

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
corners of the screen. Neither is stretched. M-22 scales both to the
size of the screen, with the same layout. The splash screen, which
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
limits. At that time the container drew only 25 to 35 frames a second in
the level; M-20 found the cause in the 32-bit 2D code, not in the
container. Now the main menu reaches the limit (240) and goes above 300
with `FramerateLimit 0` (M-20).

Vertical sync: M-20 (`VSync`).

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
camera.

Checked with `build/playtest-cinematic.txt` in the scene at the start of
the first level (`d3d9.ren`, 1280x720): with 1, the picture is 960 pixels
wide between two bars of 160, at the same scale as with 0; after the
scene, the level has no bars.

### M-16: raw mouse input

The retail engine reads the mouse through DirectInput, one buffered event
at a time. It spreads each event over the time to the next read
(`InputRate`), thus a part of the motion comes in the next frames.

The design is that of avp2src M-6 and nolfsrc M-P1-03 (raw input with
flags 0, the functions found with `GetProcAddress`), but here it is in the
engine, not in the client shell. Thus blood2src gets it with the engine.

In the modern build, `input_Init` registers the mouse for raw input
(`RegisterRawInputDevices`, usage page 1, usage 2, flags 0) and subclasses
the main window (`SetWindowLong`, `GWL_WNDPROC`) to get `WM_INPUT`. The
new window procedure adds the counts of each `WM_INPUT` and then calls the
procedure of the engine. Thus `client.cpp` and its window procedure do not
change. `input_ReadInput` then:

* ignores the DirectInput X and Y events of the system mouse (the buttons
  stay on DirectInput; the wheel too, until raw input gives it: M-19);
* puts all of the raw counts of the frame into the triggers of the mouse's
  X and Y axes, with no interpolation;
* keeps the counts for the next frame if DirectInput did not read the
  mouse in this frame.

The scale and the bindings do not change (`Axis1`, `Axis2` and the mouse
sensitivity of the game), thus one count turns the view as in retail.

* `OldMouseLook 1` (console or `autoexec.cfg`) gives the retail
  DirectInput mouse.
* Raw input is not used if `RegisterRawInputDevices` is not in
  `user32.dll` (Windows 95, 98 and NT 4). Then the mouse is as in retail.
* Raw input gives relative motion. If a device gives absolute positions (a
  tablet, or a remote desktop), the change from the last position is used.
* The engine still puts the cursor in the middle of the window each
  frame (retail, `client.cpp`). Raw input does not see that move.

Checked (Wine 9.0, Xvfb, `xdotool mousemove_relative`):
`build/playtest-mouse.txt` turns the view by 200 counts and back, in 10
and in 50 steps, and down by 100 counts and back. With raw input, all of
the counts come to the game (a temporary log of the counts in
`input_ReadInput`: 200 and -200 in 10 steps, 200 and -196 in 50 steps,
100 and -100). One event of 4 counts did not come to the game. The cause
is not known: in that run the log shows no reset of the counts and no
frame without a read of the mouse. The view comes back to the start after each turn and
the turn back. The view is the same for 10 steps and 50 steps. With
`OldMouseLook 1` the shots are the same. `make test` (the level script
has `turn 300 0`) is ALIVE and the view turns.

### M-17: controllers through XInput

The retail engine finds DirectInput joysticks with `EnumDevices`. The game
binds them in its Joystick menu (OPTIONS, JOYSTICK), and the bindings stay
in `autoexec.cfg`.

**The engine** (`m17_gamepad.h`, `m17_padread.h`; from avp2src M-7 and
nolfsrc M-P7-01). In the modern build, `input_Init` adds the system
keyboard, the system mouse and the XInput pad. It does not call
`EnumDevices` (it can stop the game on Windows 11 with some devices, and
DirectInput joysticks are not used). The pad is a DirectInput device of
our own, `##gamepad` ("XInput Gamepad"), that reads `XInputGetState`
(`xinput1_4.dll`, `xinput1_3.dll` or `xinput9_1_0.dll`, found with
`LoadLibrary`). It has 6 axes (the two sticks; the triggers) and 16
buttons (A, B, X, Y, the bumpers, Back, Start, the stick clicks, the
d-pad, and the triggers as buttons). The pad is the first connected
XInput pad (slots 0 to 3); while no pad is connected, the slots are
examined a maximum of one time each second. If there is no
XInput DLL, there is no `##gamepad` and the game has no joystick, as in
retail with no joystick.

**The default bindings** (`m17_pad.h`). At the first start (when
`PadLayout` is not 1), the game binds the pad:

| Control | Command |
|---|---|
| left stick | move: forward, backward, step left, step right |
| right stick | look (below) |
| right trigger | fire |
| left trigger | double jump |
| A | jump |
| B | duck |
| X | tractor beam (special move) |
| Y | vehicle mode |
| left bumper, right bumper | previous weapon, next weapon |
| Back | inventory (`ShowOrdinance`) |
| Start | the menu (Escape) |
| left stick click | always run (`RunLock`) |
| right stick click | center view |
| d-pad up, down, left | chase view, turn around, frag count |

Then the game sets `PadLayout 1`, which `autoexec.cfg` keeps. The Joystick
menu shows and changes these bindings, as for a retail joystick. In the
modern build it shows all 16 buttons with their names ("a button", "left
trigger"). `PadLayout 0` gives the defaults again at the next start.

**The look with the right stick.** The engine's bindings give a position,
not a rate, thus the game reads the right stick itself
(`M17Pad_AddLook`, in `CalculateCameraRotation`). The stick gives a turn
rate. It is multiplied by the frame time, thus the turn does not change
with the frame rate (M-10).

* `PadLookSpeed` (default 1): 3 radians a second across and 2 up and down
  at full travel.
* `PadLookDeadZone` (default 0.2, 0 to 0.9): a radial dead zone.
* `PadLookCurve` (default 2, 1 to 4): the exponent of the response.
* "invert y axis" in the Joystick menu (`JoyInvertY`) inverts it.

**The menus with the pad** (`M17Pad_Update`, in `CRiotClientShell::Update`).
The game reads the pad and sends keys to its own `OnKeyDown` and
`OnKeyUp`. Out of play: the d-pad or the left stick gives the arrow keys
(they repeat after 0.4 s, then each 0.12 s), A gives Enter, B and Start
give Escape. In a yes/no box, A is yes and B is no. In play, Start gives
Escape. Thus the bindings do not operate the menus.

**The test pad.** There is no real pad here. When the environment
variable `LITHTECH_PADTEST` names a file, the engine and the game read
the pad from that file in place of XInput: one line `<buttons> <lx> <ly>
<rx> <ry> <lt> <rt>`, as `XINPUT_GAMEPAD` (the `wButtons` bits, in
decimal or `0x` hexadecimal; the sticks -32768..32767, Y up positive; the
triggers 0..255). They read it again each 15 ms. No file, or a line that
does not read, is "no pad connected". The test script commands `pad` and `tap` write the file
(`build/playtest.sh`), as in nolf2src and avp2src.

Checked with the test pad (Wine 9.0, Xvfb):

* `build/playtest-pad.txt`: in the first level, the right stick turns the
  view across and up; the right stick click centers it; the left stick
  moves forward; the right trigger fires (the ammunition goes from 50 to
  46); A jumps; Start opens the menu and B goes back to the game. ALIVE.
* `build/playtest-pad-menus.txt`: the d-pad moves in the main menu, A
  opens SINGLE PLAYER, B goes back, A opens OPTIONS and JOYSTICK. The
  Joystick menu shows the 16 buttons with their default commands. ALIVE.
* With the menu's QUIT and A (yes), the game stops and `autoexec.cfg`
  has the `##gamepad` bindings.

Not done:

* No check with a real XInput pad (no hardware here).
* No rumble.
* Only one pad (the first connected one).
* No look with a DirectInput joystick: the modern build has no
  DirectInput joysticks.

### M-18: Internet play through a master server

**Why.** The retail dedicated server (`ShogoSrv.exe`) sends a GameSpy
heartbeat to `master0.gamespy.com`, and players found Internet servers
with GameSpy 3D. GameSpy closed its master servers in 2014. OpenSpy
(`master.openspy.net`), which the references use (nolfsrc M-P6-02,
avp2src M-17, nolf2src M-E6, tron20src GS-1), is gone too: blood2src
found (2026-12-21) that no OpenSpy master host name resolves and that
`www.openspy.net` shows a shutdown page. **333networks**
(`master.333networks.com`) is a master server for the GameSpy "version
1" protocol that Shogo uses. blood2src (B-10) uses it for Blood II,
whose dedicated servers link the same `GameSpyMgr.lib` (the two files
are byte-identical). Thus Shogo uses the same master and the same code.

**What retail has.**

| Part | Retail | Our source |
|---|---|---|
| Heartbeat and queries | `GameSpyMgr.lib` (prebuilt, `src/Shogo/Misc/`), `CGameSpyMgr` (`ShogoSrv.exe` 0x41b1c0..0x41c190). `Init` names the master `master<location>.gamespy.com` and opens a UDP query port (game port + 149). `Update` sends `\heartbeat\<game port>\gamename\shogo` to UDP 27900 each minute, through the game's sender | `src/Shogo/Misc/GameSpyMgr.h` (header only); the legacy build links the prebuilt library |
| The server's answers | `CMyGameSpyMgr` (`\info\`, `\rules\`, `\players\`) | `src/Shogo/ShogoServ/MyGameSpyMgr.cpp` |
| Its use | `CGameServDlg::StartServer` (`Init` with `shogo`, `shogo 2.2`, the key `MQMhRK`), `OnProcessNetPacket` (packets that start with `\`), `UpdateGameSpyMgr`; the wizard's "Communicate with GameSpy" (`UseGameSpy`, on by default) | `GameServDlg.cpp`, `NetStart.cpp`, `CoolServ.rc` (`IDS_SPYGAMENAME`, `IDS_SPYGAMEVER`, `IDS_SPYGAMEKEY`) |
| Web site registration | "Register server with Shogo web site" (`ServerReg`, on by default): each 400 s (`WebRegUpdate`), an HTTP GET to `http://www.shogo-mad.com/servers/server.asp` with the name, the address and the number of players. `InternetOpenUrl` is synchronous and runs in the server's update | `GameServDlg.cpp` (`UpdateServerRegistration`, `UnregisterServer`), `ServerUtils.cpp` (`SendWebInfo2`) |
| The engine | `ServerInterface::SendTo` (a UDP packet from the game port) and `ServerAppHandler::ProcessPacket` (each packet that the engine does not know) | `src/engine/server/server_interface.cpp`, `src/engine/shared/s_net.cpp`, `tcpdriver.cpp` |
| The client | No GameSpy code. The TCP/IP join dialog queries the typed addresses ("Add") and the local network (`*`) with the engine's own query. `+Connect <address>` on the command line, or `Connect <address>` in the console, joins a server directly | `src/Shogo/ClientShellDLL/NetStart.cpp` (`NetDlg_SessionsTcpIp`, `NetStart_StartSessionQuery`, `NetStart_DoConsoleConnect`), `IpMgr.cpp`, `RiotClientShell.cpp` (`ConnectFn`) |
| Game-hosted games | Not listed: the game DLLs (`Object.lto`, `CShell.dll`) have no GameSpy code, and the engine gives the client no hook for the unknown packets of its local server | -- |

Thus retail has a usable "join by address" path. The modern build keeps
it and adds the list.

**What the modern build does.**

* **The dedicated server** links our own `CGameSpyMgr`
  (`src/modern/gamespy/m18_gamespymgr.cpp`, compiled in
  `MyGameSpyMgr.cpp`) in place of `GameSpyMgr.lib` (`GameSpyMgr.h`
  names the library only in the legacy build). It has the same interface
  and does the same work, with these differences: the heartbeat goes to
  the master servers of the `MasterServer` setting (up to four, resolved
  once and again each 30 minutes); `\secure\` gets its `\validate\` first
  in the reply, and the challenge cannot overflow a buffer (RETAIL_BUGS.md);
  each reply leaves through the port that the query came in on, in
  packets of 1400 bytes or less; a key or a value cannot hold a
  backslash; when the server stops, each master gets
  `\statechanged\2`. The server writes `Master server: <hosts> (game name
  shogo, UDP port <port>)` to its console when the game starts.
* **The setting** of the dedicated server: `-MasterServer <hosts>` on
  the command line, then the console variable `MasterServer` in the
  configuration file (`ShogoSrv.cfg`, or the `-CONFIG` file), then the
  default `master.333networks.com`. `<hosts>` is one host or more
  (`host` or `host:port`, separated by spaces or commas). `none` sends no
  heartbeat; the server still answers queries. The server saves the value
  in its configuration file. "Communicate with GameSpy" in the wizard
  must be on (it is on by default). The modern `linux-server.sh` writes
  `UseGameSpy 1` in a new configuration (the legacy one writes 0).
* **The client's TCP/IP join dialog** asks the master servers of the
  client's console variable `MasterServer` (empty: the default; `none`:
  no request) for the `shogo` servers, in a thread, when the dialog
  opens (`src/modern/gamespy/m18_masterlist.cpp`, compiled in
  `NetStart.cpp`). When the list comes, the dialog starts its query again
  with the typed addresses, the local network and the listed servers (256
  at most). The engine queries each server as it queries a typed
  address, and the dialog shows the servers that answer. The dialog
  waits for the thread when it closes.
* **The rules** of a server name the frag limit `fraglimit` (retail sent
  it as a second `timelimit`: RETAIL_BUGS.md).
* **No web site registration.** The server does not register with the
  Shogo web site: the "Register server" box of the wizard is off and
  disabled, and `ServerReg` in a configuration file has no effect. The
  server list of the site was a service of 1998; we did not send a
  request to the site to check it. The request sends the server's name
  and address to the owner of that domain, whoever that is now. And the
  synchronous HTTP request stops the server's update (the game's tick and
  the network) until it ends: with a host name that does not resolve or
  a server that does not answer, that can be seconds.
* **The tools**: `build/gamespy.py` (from blood2src, for `shogo`):
  `list [master] [game] [key]` asks a master for its list as the client
  does; `status <host:port>` sends `\status\` to a server; `stub` is a
  local master (heartbeat, challenge, validate, `\status\`, list).
  `make mptest` (`build/mptest.sh`, `build/mptest.txt`) runs the local
  master, the dedicated server and a client in a container with no
  network.

**The engine.** Nothing to change: the engine already sends the
heartbeat from the game port (`ServerInterface::SendTo`), gives the
master's queries to the server (`ProcessPacket`), and queries any address
that the client gives it (`StartQuery`). To list a game that a player
hosts from the game (not a dedicated server), an engine change behind
`LITHTECH_MODERN` is necessary: give the server shell (`ServerShellDE`)
the packets of the game port that the engine does not know (as
`CServerMgr::HandleUnknownPacket` gives them to the `ServerAppHandler` of
a dedicated server), and a `SendTo` to an address on the same socket
(`ServerDE`). This is not done (open point).

**The network tick.** The dedicated server's update runs in its own
thread (`CGameServDlg::OnUpdate`); M-10's server tick (at most one tick
each 10 ms) applies to it as to a game that a client hosts. The heartbeat
(each minute) and the queries are small and do not block. Retail's web
site registration was the only thing in the update that could block it
(above).

**Tested** (2026-12-21, in the build container, under Wine; `make
mptest`, a container with `--network none`):

* The heartbeat, at the local master (`build/gamespy.py stub`), from the
  server's game port (27999 in the test):
  `\heartbeat\27999\gamename\shogo`; after the master's
  `\secure\<challenge>`: `\validate\<8 characters>\final\\queryid\2.1`,
  which the master checks with the key `MQMhRK` (correct); then the
  answer to the master's `\status\` (`gamename` `shogo`, `gamever`
  `shogo 2.2`, the host name, `hostport` 27999, the level, the players,
  `timelimit` 0, `fraglimit` 25 and the three game options).
  The next heartbeat came one minute later. When the server stopped
  (Escape, then Yes), the master got
  `\heartbeat\27999\gamename\shogo\statechanged\2`.
* The server's console showed `Master server: 127.0.0.1 (game name
  shogo, UDP port 27999)`. It answered `\status\` on the game port and on
  the query port (27999 + 149).
* The master's list, asked as the game asks for it (`build/gamespy.py
  list 127.0.0.1 shogo`, with the key): one server, `127.0.0.1:27999`.
* The direct join: a modern client with `+Connect 127.0.0.1:27999` took
  the player set-up dialog's defaults and played in the server's level
  (`MCA_Spires`): it moved and fired, the server showed the player and
  its frags, and `\status\` listed `player_0\mptester`.
* The join dialog: a second modern client with `+Multiplayer 1` went
  through the wizard (TCP/IP, the player) to the TCP/IP join dialog. The
  dialog listed `[49] mptest (127.0.0.1:27999)` with an empty address
  list. The server is not on the default port, so the dialog's broadcast
  could not find it: it came from the master's list. "Finished" joined
  it, and `\status\` listed `mplister`.
* `make test TEST_GAME=out/shogo-modern-release`: ALIVE (the menus and
  the level). `make progress` (the legacy build): PASS, every function recorded as
  byte-identical still is (`ShogoSrv.exe` 191 of 191, `CShell.dll` 1232
  of 1232).

The public master (`master.333networks.com`, 2026-12-27, with
`build/gamespy.py list`, which only reads the list): it knows the game name
`shogo` and checks the key `MQMhRK`. With them it gives an empty list and
`\final\`; with a different key it closes the connection.

The heartbeat to the public master (2026-12-27): `ShogoSrv.exe` ran for
four minutes in the build container, behind a router (NAT), with
`-MasterServer master.333networks.com`. The master listed it, with its game
port 27888, at the first check (30 seconds), and at each check after that.
The server sends `\heartbeat\27888\gamename\shogo\statechanged\2` when it
stops, but the master continued to list it for more than 20 minutes. Thus a
player can see a server that stopped a short time ago.

Not tested: a client that joins such a server through the Internet. What the client would send (TCP, port 28900):
`\gamename\shogo\gamever\2.2\location\0\validate\<answer>\final\\queryid\1.1\`
and `\list\cmp\gamename\shogo\final\`.
Also not tested:
two computers (all the tests ran on one). The master lists the address that
the heartbeat comes from: behind a router, players can join only if the
router sends the game port to the server.

### M-19: the default keys (W, A, S, D)

**Why.** The retail game moves with the arrow keys and turns with Left
and Right; it steps to the side with "," and "." (or Alt and an arrow).
The players of today expect W, S, A and D, with the mouse to look and
aim. The mouse look is on in retail too (`MouseLook 1`).

**Where retail gets its keys.** Three files of the game directory, from
the disc: `autoexec.cfg` (the settings at the first start), `defaults.cfg`
(the same bindings; the launcher's "restore defaults" starts the game
with `-config defaults.cfg`) and `defkeybd.cfg`
(the Keyboard menu's "restore defaults", `CKeyboardMenu::Return`). Also,
`CRiotMenu::InitControls` binds the keys 1 to 0 to the weapons and the
mouse axes to the look at each start. The modern build does not change
these files: the install copies them from the disc and checks them
(`RETAIL.sha256`). The client shell sets the modern keys itself.

**The design.** It is the design of M-17 (`PadLayout`) and of nolfsrc
M-P1-12 (a one-time change of the bindings of an old configuration):

* At a start, when the console variable `KeyLayout` is not 1
  (`M19Keys_DefaultBindings`, called at the end of
  `CRiotMenu::InitControls`), the game removes all of the bindings of the
  keyboard, binds the keys below, and binds the mouse buttons and the
  wheel. Then it sets `KeyLayout 1`, which `autoexec.cfg` keeps. Thus the
  changes of the player stay at the next start.
* `KeyLayout 0` in the console gives the modern keys again at the next
  start. The launcher's "restore defaults" does the same, because
  `defaults.cfg` has no `KeyLayout`.
* The Keyboard menu's "restore defaults" binds the modern keys
  (`M19Keys_BindKeyboard`), not the keys of `defkeybd.cfg`. As in retail,
  it changes only the keyboard.
* The keys are DirectInput scan codes (`"##17"`), as in the retail files.
  Thus they are positions on the keyboard, not letters: on an AZERTY
  keyboard, Z, Q, S and D move.
* Each action of the Keyboard menu has one key. The menu shows only one
  key for an action, and the engine saves the keys in the opposite order
  to the order in which it reads them. With two keys, the menu would show
  a different key after each start. Thus the arrow keys Up and Down move
  no more; Left and Right still turn.
* The bindings are the same in a mech, in vehicle mode and on foot: the
  game reads the same commands in all of its modes.

**The keyboard.** Retail is `defkeybd.cfg`.

| Action (Keyboard menu) | Modern | Retail |
|---|---|---|
| forward | W | Up arrow |
| backward | S | Down arrow |
| step left, step right | A, D | `,` and `.` |
| turn left, turn right | Left arrow, Right arrow | the same |
| sidestep (`Strafe`) | Left Alt | the same |
| run (`Speed`) | Left Shift | the same |
| always run (`RunLock`) | Caps Lock | the same |
| jump | Space | the same |
| double jump | Z | the same |
| duck | C | the same |
| fire | Left Ctrl (and the left mouse button) | the same |
| tractor beam (`TractorBeam`, the special move) | E | S |
| next weapon | Q (and the mouse wheel down) | `]` |
| prev weapon | `[` (and the mouse wheel up) | the same |
| turn around | Backspace | the same |
| look up, look down, center view | Page Up, Page Down, End | the same |
| chase view, vehicle mode | B, V | the same |
| inventory (`ShowOrdinance`), frag count, say | I, Tab, T | the same |
| mouse look (`MouseAim`), crosshair (`CursorTog`) | `/`, X | the same |

Not in the menu, as in retail: the weapons on 1 to 0, quick save F6,
quick load F7, the interface (`InterfaceToggle`) O, the screen size `-`
and `=`, and the screen shot on F8 (`defkeybd.cfg`) and on Print Screen
(`defaults.cfg`; the modern keys have both).

The keys that the new keys take from retail: **S** (it was the tractor
beam; now E). **W, A, D, E, Q** had no action in retail. **Space, C,
Left Shift, Left Ctrl** keep their retail actions (jump, duck, run,
fire). No action is lost. Keys that have no action now: Up and Down
(forward, backward: now W and S), `,` and `.` (step left and right: now
A and D) and `]` (next weapon: now Q). R and F have no action: Shogo has
no reload and no "use" command (`COMMAND_ID_ACTIVATE` is not in the
retail command list).

**The mouse.**

| Control | Modern | Retail |
|---|---|---|
| left button | fire | the same |
| right button | double jump | forward |
| middle button | tractor beam | sidestep (`Strafe`) |
| wheel down, wheel up | next weapon, previous weapon | (none) |
| the axes | look (`Axis1`, `Axis2`) | the same |

The right button moved forward in retail, for a player who moves with
the mouse; W does that now. The tractor beam works only in multiplayer
(`CPlayerObj::UpdateSpecialMove`); the double jump works in all modes.

**The wheel and raw input (engine).** The binding of the wheel is
`rangebind "##mouse" "##z-axis" -1000000 -1 "NextWeapon" 1 1000000
"PrevWeapon"`: each step of the wheel (120 counts) turns on a command for
one frame. Under Wine 9.0, DirectInput gives the position of the wheel
(the total of all the steps), not the change: after one step up and one
step down, the value is 0 and the command does not come, and after some
steps down a step up gives a negative value. Thus in the modern build,
the engine reads the wheel from raw input (M-16), as the X and Y axes:
`M16OnRawInput` adds the step of each `WM_INPUT` that has
`RI_MOUSE_WHEEL`, and `input_ReadInput` gives all of the steps of the
frame to the wheel's trigger in one step, with no spread over
`InputRate`. The engine uses the DirectInput wheel, as in retail, until
raw input gives the first step of the wheel, and with `OldMouseLook 1`.
This is a `LITHTECH_MODERN` change of `src/engine/client/input.cpp` and
`m16_rawmouse.h`: blood2src gets it with the engine.

**Checked** (Wine 9.0, Xvfb; the scripts use the new `click` and `quit`
commands and `PLAYTEST_CONFIG` of `build/playtest.sh`):

* `build/playtest-keys.txt`, from the retail `autoexec.cfg`, in
  01_AMBUSH: W moves forward, S back, A steps left and D steps right (the
  road moves across the view); the wheel down, the wheel up and Q change
  the weapon (the pulse rifle and the energy blade, each time); on foot
  (the cheat `mponfoot`), W and D move. The Keyboard menu shows the
  modern keys. Forward gets U in the menu. QUIT in the main menu stops
  the game: `autoexec.cfg` has `"KeyLayout" "1"`, the modern bindings,
  the wheel and the mouse buttons, and `"U"` for Forward.
* `build/playtest-keys2.txt`, from that `autoexec.cfg`: W does not move,
  U moves forward, the Keyboard menu shows U. Its "restore defaults"
  shows W again, and the saved `autoexec.cfg` has `##17` for Forward.
* Five steps of the wheel, down and up, with `[` between them: each step
  changes the weapon. Before the raw wheel, a step that put the
  DirectInput value back to 0 did nothing.
* `make test` (the level script holds `Up+w`, thus it moves in the legacy
  and in the modern build) is ALIVE.

Not done: a check on Windows (all of the checks ran under Wine); a check
with a keyboard that is not a US keyboard.

### M-20: the frame rate, measured

A player reported about 37 frames a second on a real computer. The
causes were found with a frame-time log, and were in our 32-bit code
(M-7) and in the retail 2D code, not in the frame limiter.

**The frame-time log.** With the environment variable
`LITHTECH_PERFLOG` set (any value), `Client.exe` writes
`perf-client.log` and `d3d.ren` writes `perf-d3d.log` in the game
directory: one line each second, with the frames a second, the time of a
frame, and for each part the milliseconds in each frame and the calls in
each frame (`src/engine/inc/m20_perf.h`). The client gives `input`,
`shell` (the client shell's update: the game and the drawing), `sound`
and `limiter` (the wait of the frame limiter). The renderer gives its
RenderStruct functions (`d3dm_SetupPerf`): `RenderScene`, `LockScreen`,
`UnlockScreen`, `Blit1st` and `BlitRest` (the first blit of a 2D
surface in a frame, and the others), `Mirror` (a 2D surface changed to
32 bits again), `SwapBuffers`. Without the variable, nothing changes.
The legacy build has no log; there `+ShowFrameRate 1 +ErrorLog 1`
writes the frame rate to `error.log`.

**What was measured.** Under Wine 9.0 with llvmpipe (software OpenGL),
Xvfb, 01_Ambush, full screen unless told:

| Case | Legacy (retail engine, 16-bit) | Modern before | Modern after |
|---|---|---|---|
| level, 640x480 | 158 | 130 | 166 |
| level, 1280x720 | 85 | 45 to 65 | 100 to 112 |
| level, 1280x720, weapon list shown (2 weapons) | | 39 to 40 | 69 |
| main menu, 1280x720 | | 104 | 240 (the limit); 344 with `FramerateLimit 0` |
| level, 1280x720, window / borderless window on 1920x1080 | | | 79 / 88 |

The limiter took 0.00 ms a frame in all of them: the frame rate was
below the limit. Thus the limiter, `MaxFPS` (0 by default) and the 30
frames a second of M-10 are not the cause.

**Cause 1: the 2D blits.** The 32-bit copy of each 2D surface (M-7,
`m_pMirror`) was in system memory. A blit from system memory to the back
buffer (video memory) is not done by the card: Wine copies all of the
back buffer to system memory, blits there, and copies it back (each
frame, `wined3d_texture_load_location` "Operation requires 0x2 access").
The program waits for the card each time, and the time grows with the
size of the screen: 17 to 19 ms for each frame at 1280x720, with the HUD
(1 to 9 blits). On a real card each wait also stops the card. Now the
copy is made in video memory (`d3dm_Create32`; system memory only if
that fails); the card does the blit (0.5 to 3 ms, mostly the wait for
the 3D picture). A copy is made again only after the engine changes the
surface, with `DDLOCK_DISCARDCONTENTS` when all of it changes. A lost
copy (a mode change) is made again. The movie copy (M-7) is the same.
The 16-bit screen (`ScreenDepth 16`) keeps the retail code.

**Cause 2: the locks of all of the screen.** A 2D function that draws to
the screen and that the renderer does not blit (`FillRect`,
`DrawSurfaceSolidColor` and the other `DrawSurfaceToSurface` forms, the
text of `DrawStringToSurface`, the warps) locks all of the screen, each
time (retail). The lock copies the back buffer from the card, and on the
32-bit screen `d3d.ren` also changes each pixel of it to 5-6-5 and back.
The weapon list (`CPlayerInventory::Draw`, two `DrawSurfaceSolidColor`
calls for each weapon) and the game messages (`m_hGameMessage`) draw
like this each frame. Now these functions lock only the rectangle that
they draw to (`m20_LockScreenArea`, `src/engine/client/m20_screenlock.h`):
the pointer that the function gets is where the pixel (0, 0) of the
screen would be, so the function's own code does not change. This also
helps `soft.ren` and the 16-bit screen: their lock of a rectangle is a
DirectDraw lock of the rectangle. With 2 weapons at 1280x720: 4 locks
took 10.7 ms + 2.6 ms for each frame, now 6.0 ms + 0.01 ms.

**Cause 3, on a real display: the vertical sync.** In full screen
`d3d.ren` flips with `DDFLIP_WAIT` only. Wine (and Windows) then waits
for the vertical blank (Wine: swap interval 1). With two buffers, a
frame that is a little longer than one refresh waits for the next one:
on a 60 Hz display the rate goes between 60 and 30, for example 37 on
average. Also, the frame rate can never go above the refresh rate, so
`FramerateLimit` above it had no effect. Now `VSync` (console variable,
saved in `autoexec.cfg`; the modern options page: "vertical sync") is 0
by default: the flip has `DDFLIP_NOVSYNC` (DirectDraw 7; Wine reads it
through the DirectDraw 4 interface too: swap interval 0), and the frame
limiter sets the rate. `VSync 1` gives the retail flip. The window and
the borderless window present with `Blt` and do not wait for the
vertical blank (as before). Xvfb has no vertical blank, so this part was
not measured here.

**Not changed.** `RenderScene` took about 1 ms; the rest of the frame
in the container is llvmpipe drawing the 3D picture (in other threads)
and the wait for it, which grows with the size of the screen: on a real
card it is much shorter. The other 2D lock (`LockScreen` from the
console's text, `console.cpp`) already locks only its line. The engine
sleeps 0 ms each frame (`ClientSleepMS` 0), and the server tick (M-10)
does not wait.

### M-21: d3d9.ren, the Direct3D 9 renderer

`d3d.ren` uses DirectDraw 6 and Direct3D 6. Under Proton the Steam
overlay does not show with it, and Direct3D 6 has no multisample
antialiasing (M-8). avp2src (M-29) fixed the same with a Direct3D 9
renderer. `d3d9.ren` is the modern build's default renderer.

**The decision.** Three ways were examined:

* (a) Port nolfsrc's renderer core (`src/modern/render`, about 10000
  lines over a small device layer with a Direct3D 9 back end), as avp2src
  did in many steps. That core draws LithTech 2.x worlds and models.
  LithTech 1.0 has other world, light-map, model, sky, poly-grid and
  particle data, and its own `RenderStruct`. The port would be a new
  renderer, with a new chance of error in each feature.
* (b) Keep `d3d.ren`'s drawing code and give it Direct3D 9 under it.
  All of `d3d.ren` draws pre-transformed vertices (`D3DTLVERTEX`, FVF
  0x1c4; light maps 0x244) with `DrawPrimitive`, with its own clipping
  on the CPU. Direct3D 9 draws such vertices the same way.
* (c) A Direct3D 9 back end for each drawing file (`#ifdef` in each
  call). Many edits in files that the legacy build must keep identical.

We chose (b): the least risk. The same source files draw the same
things in the same order with the same states; only the objects under
them change. The legacy build does not change: the new code is in new
files and in `LITHTECH_D3D9` blocks, which only `d3d9.ren` compiles.

**How it works.** `d3d9.ren` is `d3d.ren`'s source compiled again with
`/D LITHTECH_D3D9` (`build/mkd3d9.py` copies the compile rules of
`d3d.ren`: the same compiler, Intel C/C++ 2.4, and the same flags), and
linked with `src/engine/d3d9/`:

* `ddemu.cpp`, `ddemu.h`: our objects for `IDirectDraw`,
  `IDirectDraw4`, `IDirectDrawSurface4`, `IDirect3D3`,
  `IDirect3DDevice3`, `IDirect3DTexture2`, `IDirect3DViewport3` and
  `IDirect3DMaterial3`. `d3d_state.h` includes `ddemu.h`, which makes
  `DirectDrawCreate` and `DirectDrawEnumerate` ours. `d3d9.ren` does
  not import `ddraw.dll`. This file has the DirectX 6 headers.
* `d9_device.cpp`, `d9.h`: the Direct3D 9 device. It is the only file
  with the DirectX 9 headers (`ext/toolchains/dxsdk-9.0`; the two sets
  of headers use the same names). It loads `d3d9.dll` with
  `LoadLibrary` when the renderer starts. Intel C/C++ 2.4 compiles the
  DirectX 9 headers when `DECLSPEC_UUID` and `DECLSPEC_NOVTABLE` are
  empty.

The objects:

* The device: windowed on the engine's window, always (the options
  page sets `Antialiasing` and starts the renderer again). In full screen,
  `SetDisplayMode` changes the display mode (`ChangeDisplaySettings`)
  and the window covers the display (M-6). The screen is a render
  target of the mode's size, with its own depth buffer (24 bits), and
  multisampled with `Antialiasing` 2, 4 or 8 (what the card has, else
  less). The swap chain's back buffer has the size of the window's
  client area: the present copies the screen into it with its shape
  kept (black bars), then `Present`. The present interval is from
  `VSync` (0: at once, the default; 1: the vertical blank); a change in
  the options page has effect at the next frame.
* The states: the Direct3D 6 render states and texture stage states
  go to Direct3D 9 (the numbers are mostly the same; the texture
  address and filter states go to the sampler states). `GetRenderState`
  and `GetTextureStageState` give the values that were set (Blood II's
  light-map code reads them). `D3DRENDERSTATE_TEXTUREMAPBLEND` sets
  texture stage 0 as Wine's DirectDraw does.
* Linear table fog: d3d.ren's fog start and end are distances from the
  eye (fog in w = 1/rhw: d3d.ren gives the device its projection matrix
  for this). Direct3D 9 table fog on pre-transformed vertices is not the
  same on each implementation. Wine's wined3d (Wine 9.0,
  `wined3d_ffp_get_vs_settings`) uses the z of the vertices (0 to 1) as
  the fog distance. With a start and an end in world units, the fog is
  then almost the same on all pixels: no fog when the start is more
  than 1 (05_LZ_MINOTAUR: 700 to 15000), about 9% on all pixels for
  01_Ambush (-1000 to 10000). Wine's DirectDraw uses the same wined3d
  code, thus `d3d6.ren` under Wine has the same wrong fog: it is not a
  reference for the fog. A test build of `d3d9.ren` with Direct3D 9
  table fog gave the same picture as `d3d6.ren` (RMSE 0.7% in
  05_LZ_MINOTAUR, 1.1% in 01_Ambush), not black.
  `d3d9.ren` does the fog in w for each pixel with a texture stage (the
  fog stage, `d9_device.cpp`). A copy of the vertices gets one more
  texture coordinate set, u = 0.25 + 0.5 * (w - start) / (end - start),
  with no clamp. The interpolation with perspective correction gives the
  correct value on each pixel. The fog texture has two texels (the fog
  colour with alpha 0 and 255); with linear filtering and the clamp
  address mode its alpha is the fog amount, clamped to 0 to 1. The
  stage after the last stage of the drawing code blends the fog colour
  over the colour (`D3DTOP_BLENDTEXTUREALPHA`) and keeps the alpha.
  Before this, `d3d9.ren` put a fog factor for each vertex, clamped to
  0 to 1, in the specular alpha, and Direct3D 9 did vertex fog. On a
  polygon with a vertex out of the fog range this is wrong: the clamp
  comes before the interpolation. With a vertex in front of the fog
  start, the pixels between get too much fog; with a vertex behind the
  fog end, they get too little fog. In Shogo, the sky polygons show it
  (sky fog 1 to 600 in 05_LZ_MINOTAUR: near the horizon the sky had
  too little fog, mean colour 148, 134, 88 before and 189, 169, 110
  after, fog colour 225, 191, 121). The world polygons of the shots
  did not change (05_LZ_MINOTAUR, 01_Ambush, 07_AVERNUS1, 15_DEPOT,
  19_RENDEZVOUS, 21_MARITROPA2, 29_AIRSHIP). Blood II's 06_Airship1
  found it (a building with too much fog). When the device has no free
  stage, `d3d9.ren` uses this vertex fog.
* Textures: managed Direct3D 9 textures in the same 16-bit formats
  (5-6-5, 5-5-5, 1-5-5-5, 4-4-4-4; also 32-bit), a surface object for
  each mipmap. `Lock`, `BltFast` and `IDirect3DTexture2::Load` (the
  dynamic light maps) copy on the CPU. No palettized format.
* The 2D: a surface in system memory. A blit to the screen draws it as
  a texture (A8R8G8B8, the colour key as alpha 0, alpha test). A blit
  of the same size takes the nearest texel (exact). A blit to a
  rectangle of another size (the HUD and the menus of M-22) is filtered
  linearly. A colour fill of the screen is a `Clear`.
* A lock of the screen reads the locked rectangle from the device (once,
  until the next draw). At the unlock, the pixels that changed are drawn
  on the screen before the next draw. The 32-bit 2D of M-7 and M-20
  works on it without a change.

The device list has one device, "display", as Wine's DirectDraw gives;
a `CardDesc` of `display` is good for both renderers. The launcher shows
the name in `d3d9.rc` (string 5, "Direct3D 9").

**Names.** The modern game directory has `d3d9.ren`, `d3d6.ren` (our
`d3d.ren`, DirectX 6, unchanged) and `soft.ren`. The engine
(`r_InitRender`, `LITHTECH_MODERN`) and the launcher
(`ReadDisplayConfig`, `SHOGOSRC_MODERN`) read the name `d3d.ren` (the
default, and the retail `autoexec.cfg`) as `d3d9.ren`. The frame-time log
of `d3d9.ren` is `perf-d3d9.log` (M-20).

**The trace.** With `LITHTECH_D3D9TRACE=<file>` set, `d3d9.ren` writes
its device calls to the file (the first 200000 lines): the states, the
textures, each draw with its first vertex, the screen locks and blits.
It found the fog problem above.

**Unchecked arrays.** The clippers keep a flag for each vertex in
`inside[50]`; `d3d_DrawLMPoly`, `d3d_DrawPanLMPoly` and
`d3d_DrawLMOnlyPoly` copy the polygon to `verts[64]`;
`d3d_DrawMultiPassPolies` gives the clippers `clipBuffer[512]`. The
clippers `ClipNear` to `ClipFar` put their output in the clip scratch
buffer of the frame (`g_pClipScratch`, 300 vertices on the stack of
`d3d_RenderScene`). No function tests the vertex count
(`RETAIL_BUGS.md`). The modern build skips a polygon of more than 64
vertices, and its arrays have room for such a polygon (`common_draw.h`).
The clippers `ClipNear` to `ClipFar` skip a polygon of more than
`CLIP_INSIDE` (70) vertices, and the clip scratch buffer has room for
`CLIP_SCRATCH` (852) vertices. This is in `d3d6.ren` and `d3d9.ren`.

**For blood2src.** Blood II's renderer is the same LithTech 1.0
`d3d.ren`, with its own light-map files. Copy `src/engine/d3d9/` (it is
engine-generic), the `LITHTECH_D3D9` blocks of `d3d_state.h`,
`gdenum.cpp` and `d3d_modern.cpp`, and the build rules
(`build/mkd3d9.py`, `build/build.mk`). Then compile your light-map files
with `/D LITHTECH_D3D9` too, as all the other files: they need no
change. `g_pD3DDevice` is our `IDirect3DDevice3`, which is the seam: it
does FVF 0x1c4 and 0x244, `D3DPT_TRIANGLEFAN`, the two-pass light maps
(`D3DBLEND_ZERO` / `D3DBLEND_SRCCOLOR`, z-equal redraw at
`D3DCMP_LESSEQUAL`), the one-pass `D3DTOP_MODULATE` stages, the 16-bit
5-6-5 pages and the 4, 8 and 16 dynamic light maps (`BltFast`, `Lock`,
`IDirect3DTexture2::Load`), `D3DRENDERSTATE_FLUSHBATCH` (no
operation), table fog, and real values from `GetRenderState` and
`GetTextureStageState`.

**Gamma.** See M-26.

**Not tested.** Device loss in full screen is handled with a `Reset`
(managed textures stay); it was not tested on Windows.

**Checked** under Xvfb and Wine 9.0 (the container's Wine: Direct3D
9 through wined3d on OpenGL, llvmpipe; no DXVK):

* `make test-renderers` (`build/test-renderers.sh`): the main menu, the
  logo movie, 01_Ambush (sky, fog, snow), 03_MCA_DOCK (water),
  04_SHUTTLEBAY and 16_SLUMS, at 640x480, 1280x720 and 3840x2160, with
  `d3d9.ren` and `d3d6.ren`: all 36 runs ALIVE. The shots of the two
  renderers look the same: the light maps, the sky, the models, the HUD
  and the transmissions. The fog is not the same: `d3d6.ren` under Wine
  has the wrong fog of wined3d (see "Linear table fog" above), and
  `d3d9.ren` has the fog in w. Thus 01_Ambush differs by 9% to 10% RMSE
  and 04_SHUTTLEBAY by 8% to 9% (a run with the fog stage). The menu and 03_MCA_DOCK differ by
  less than 1.5% RMSE. The other differences are the time of the shot
  (the movie frame, the enemies and the effects move), not the drawing.
  At 3840x2160 the menu text (M-22, 4.5 times) is filtered smoothly in
  `d3d9.ren`; `d3d6.ren` repeats pixels.
* `make test TEST_GAME=out/shogo-modern-release` (`d3d9.ren` by the
  name `d3d.ren`): ALIVE.
* `Antialiasing 4` and `8` at 1280x720 in 01_Ambush: ALIVE; the edges
  of the weapon are smooth, without antialiasing they have steps.
* The frame-time log (M-20), 01_Ambush, full screen, frames a second
  (the host had other work at the same time: take these as "about the
  same"):

| Case | `d3d6.ren` | `d3d9.ren` |
|---|---|---|
| 640x480 | 99 to 112 | 81 to 92 |
| 1280x720 | 80 to 96 | 85 to 96 |
| 1920x1080 | 58 to 62 | 54 to 58 |
| 1280x720, `Antialiasing 4` | | 68 to 76 |
| 1280x720, `Antialiasing 8` | | 60 to 66 |

  `RenderScene` takes about 0.5 ms more in `d3d9.ren` (the fog copy of
  the vertices and the state changes). With llvmpipe the time is mostly
  in the software OpenGL; on a real card both are much faster.

### M-22: the HUD and the menus scaled to the screen

Retail draws its 2D interface in screen pixels at the size of its art,
which is for 640x480. At 1440 lines the HUD is a third of its size at 480
lines, and at 2160 lines less than a quarter.

We read avp2src M-15 and M-16 (and nolfsrc M-P3-12) and used the same
method: the "space". `src/engine/client/m22_uiscale.h` puts wrappers into
the `ClientDE` table of the engine one time (`M22_Install`, in
`OnEngineInitialized`; `M22_Uninstall` in `OnEngineTerm`). While the game
is in a space (`CM22Space`, a scope):

* `GetSurfaceDims` of the screen surface gives the size of the space;
* `DrawSurfaceToSurface`, `DrawSurfaceToSurfaceTransparent` and
  `DrawSurfaceSolidColor` onto the screen become the `Scale` form of the
  same draw; the `Scale`, `Warp` and `Transform` forms and `FillRect` get
  a scaled destination.

Thus the layout code of the game does not change: an item that the game
puts against the bottom-right corner goes into that corner, larger. The
text of the game is surfaces made from bitmap fonts, so it scales too.
Outside a space, for a destination that is not the screen, and when the
factor is 1, each call goes to the engine with no change. At 640x480 the
factor is always 1, and the draws are those of retail.

The spaces:

* The HUD space, `HUDScale`: all of `CRiotClientShell::DrawInterface`:
  the energy, armour and ammunition boxes, the crosshair (also the zoom
  crosshair), the air meter, the message box with its portrait (the
  transmission), the weapon list ("Ordnance") and the pickup messages,
  the objectives (Mission Log) and the new-objective notice, the frag
  counts, the chat line, the game messages, the in-game dialog (its
  layout too, `CreateIngameDialog`) and the information display. A camera
  rectangle that is not the full screen is changed into the space
  (`M22_ScreenToSpaceRect`).
* The menu space, `MenuScale`: the menus (`CRiotMenu::Init`,
  `ScreenDimsChanged` and `Draw`; when the size of the space changes, the
  menus are laid out again), the message box of the menus, the loading
  and bumper screens, the pause notice, and the "reinitializing renderer"
  screen. The menus keep their own centred layout in a space of 640x480
  or wider; at 1920x1080 the space is 853x480. They are not stretched.
* Not scaled: the 3D menu background (the poly grid), the splash screen
  (M-9 fits it to the screen), the M-12 bars, the movies, the credits
  (they draw with `DrawStringToSurface` onto the screen, which has no
  scaled form) and the engine's console (nolfsrc and avp2src do not
  scale their console text either). The keys of the menus do not go
  through a space: a menu command that sets a camera rectangle from the
  screen gets the real screen.

The value of `HUDScale` and of `MenuScale`:

| Value | Factor |
|---|---|
| 0 (default), or no value | automatic: the height of the screen / 480; the HUD is then the same part of the height as at 480 lines |
| 1 | the retail size |
| more than 1 | that factor, for example 1.5, 2, 3 |

The factor is never less than 1 and never more than width / 640 or
height / 480 (the space is never smaller than 640x480, the size that the
game's layout needs). At 1280x720 it is 1.5, at 1920x1080 2.25, at
2560x1440 3, at 3840x2160 4.5. The modern options page has "HUD scale"
and "menu scale": auto, 1 (retail), 1.5, 2, 2.5, 3, 4. Each entry into a
space reads the variables and the screen again, so a change applies at
once.

**The scale is smooth**, as avp2src's: the size of the space is a whole
number of pixels and the two factors are calculated from it, so the
edges of the space are the edges of the screen. A whole factor gives
sharper pixels: choose 2, 3 or 4 in the menu.

**The filter.** The scaled draws use only existing engine paths, above
the renderer. A normal or transparent draw goes to
`RenderStruct::BlitToScreen` with a source and a destination rectangle
of different sizes (retail already does this for `ScaleSurfaceToSurface`).
`d3d.ren` and `soft.ren` stretch it with a DirectDraw `Blt`, which does
not let the program select a filter; under Wine it is nearest-pixel. A
solid-colour draw (the text of the weapon list, the shadow of the game
messages) goes through the engine's warp, also nearest-pixel. No renderer
was changed. A renderer that draws the `BlitToScreen` request as a
textured quad (for example a Direct3D 9 renderer) can filter it
linearly with no change here. Blood II can use the same header: it has
the same `ClientDE` table.

**Checked** (`build/playtest-hud.txt`, `PLAYTEST_RES`, under Xvfb and
Wine with `d3d.ren`): the HUD, the transmission with its portrait, the
weapon list, the Mission Log, the chat line, the main menu, OPTIONS and
the modern page at 640x480 (no change), 1280x720, 1920x1080 and
3840x2160; all ALIVE. Also with `soft.ren` at 1280x720 (ALIVE; the
HUD and the Mission Log scaled the same). `make test` with the modern build is ALIVE.
The frame-time log (`LITHTECH_PERFLOG`, M-20) at 1920x1080 in
01_Ambush, before and after, frames a second: the level with the HUD 40
to 67 before, 62 to 68 after; with the weapon list shown 25 to 27
before, 41 to 44 after; the main menu 115 to 166 before, 182 to 217
after. The scaled draws are not slower. The host had other work at the
same time, so take the numbers as "not worse", not as a gain.

### M-23: skip the cutscenes and the movies

**The keys.** Space skips, as in No One Lives Forever and Aliens vs.
Predator 2. On a pad, A skips. Escape did stop an intro movie in retail,
and still does. In a cutscene Escape opens the menu, as in retail. One
push skips one movie or one scene: a held key does nothing more.

**The scene is not cut.** The levels start their scenes with triggers and
timers. The same triggers open doors, move and remove characters, and
start the next level. If only the camera went off, these events would
occur later, around the player. Thus the skip runs the scene fast:

- In each frame of the skip, the client shell sets the engine variable
  `FastForward` to 10. `CClientShell::Update` then calls
  `CServerMgr::Update` 10 more times, with `UPDATEFLAG_FASTFORWARD`. Each
  of these ticks is 0.03 seconds of game time. The engine sets the
  variable back to 0 for each frame.
- The screen is black, and the sound volume is 0.
- The client sends `MID_SKIPCINEMATIC` in each frame. The server then
  stops the dialogue of the characters and empties the queue of the
  transmissions. (An exit trigger waits for this queue.)
- The skip stops when no camera is live. One scene can have many cameras,
  each started by a timer, with a small gap between two of them. Thus the
  skip goes on for 3 more frames of 2 ticks after a camera goes off.
- The skip also stops when the menu opens, when the game pauses, when the
  level ends, and after 30 seconds of real time.

A camera counts as a cutscene when it does not allow the player to move.
All the cameras of the retail levels are of this type. The skip does not
operate in a multiplayer game or in the credits.

The engine part is shared with blood2src. Its game must set `FastForward`
to use it.

**Checked** (`build/playtest-cutscene.txt`): under Xvfb and Wine with `d3d9.ren`.

- 01_Ambush: the menu opens and closes in the scene, then a turn and a
  shot. In the legacy build the player looks at a wall after the scene
  and has 47 rounds. In the modern build the view is straight ahead, with
  50 rounds (M-B11). Space then skips the scene. A on the test pad skips
  it too.
- 04_Shuttlebay: the scene has 8 cameras in 48 seconds and ends the level.
  One push of Space goes to the loading screen of 05_LZ_Minotaur.
- 05_LZ_Minotaur (a camera with no end time) and 13_New_MCA: the skip
  goes to the player's view.
- The intro movies: each push of Space stops one movie, then the main menu
  shows.

Not checked: all the other scenes, and a real pad.

### M-24: high detail by default

The game reads the detail level from `GlobalDetail`: 0 low, 1 medium,
2 high, 3 the values of the Advanced Display menu. The shipped
`autoexec.cfg` does not have it, and a variable that does not exist reads
as 0. In retail the launcher shows its Detail Settings dialog at the first
start and gives the level. The modern `Shogo.exe` starts the game
directly, with no dialog. Thus each new game directory had low detail.

`CRiotSettings::SetDefaultDetail` now sets `GlobalDetail 2` when the
variable does not exist or is 0. It does this one time, and saves
`DetailLayout 1`. After that, the level that the player sets stays, also
low. Medium, high and the Advanced values do not change.

Earlier modern builds saved the value 0. The game cannot know if the
player selected it, so it changes to high one time. A player who wants low
detail must set it again.

The launcher's dialog still operates. The launcher gives `DetailLayout 1`
with the selected level, so the game keeps it.

**The files of the levels.** The values of a level are in `DetailLo.cfg`,
`DetailMd.cfg` and `DetailHi.cfg`. The game reads them from its directory
when it starts. The build did not copy them, thus all the levels had the
same values, and the detail setting did nothing. `build/retail.py`
(`RETAIL_COPIES`) now names them, with `defaults.cfg` (the launcher's
"restore defaults") and `defkeybd.cfg` (the retail keys). The legacy game
directory gets them too, and so do the install scripts.

**Checked** (01_Ambush, Xvfb and Wine, `d3d9.ren`; the saved
`autoexec.cfg` and a screenshot): a new game directory, and one with a
saved `GlobalDetail 0`, get all the values of `DetailHi.cfg`. With
`DetailLayout 1` and `GlobalDetail 0` the values are low. The launcher's
arguments for low also stay low. The frame rate with high detail was not
measured on real hardware.

### M-25: analog movement

Speeds in units a second, `Worlds\01_Ambush`, always run on, forward. The
stick is the travel after the dead zone.

| | keys | full | half | quarter |
|---|---|---|---|---|
| mech, 60 fps | 383 | 383 | 188 | 91 |
| mech, limit 240 | 381 | 381 | 189 | 93 |
| vehicle mode, 60 fps | 485 | 484 | 243 | - |
| vehicle mode, limit 240 | 470 | 464 | 230 | - |
| on foot, 60 fps | 401 | 402 | 196 | 93 |
| on foot, limit 240 | 399 | 399 | 197 | 95 |
| mech, always run off, 60 fps | 145 | 145 | 73 | - |

With the limit of 240, the test machine gave only 117 to 191 frames a second.

- The commands of the axes continue to go to the server. The bindings say
  which side of an axis is which movement command. A side with a different
  command (Joystick menu, joylook) is not analog and operates as before.
- The game sets the start of the range of each movement side in the binding
  to the dead zone (retail's menu: 32 percent). It does not do this if
  `JoystickMenuDisabled` is 1.
- With always run on, a travel below 50 percent gives the walk animation, and
  above 60 percent the run animation. The client sends the retail message
  `MID_PLAYER_INITVARS` for this, not more than 4 times a second.
- A movement key together with the stick gives the full speed of the key.
- `LITHTECH_MOVELOG` (environment) writes `move.log`.
- `IsCommandOn` gives TRUE or FALSE, as in retail. With 0x10000 added to the
  command, the modern engine tells if only an axis of the pad has it on.
- Limits: a binding that is changed in the console applies after the next
  menu. If the stick goes across the walk/run limit at the moment of a click
  for always run, that click can have no effect. The playback of a demo was
  not tested.

### M-26: gamma

The only gamma control of retail is the console variable `Gamma`. The
menus of the game have none. `d3d.ren` gives the value (40 to 100) to
`IDirectDrawColorControl`; a driver without it shows no gamma, and
`ddemu.cpp` has none.

`ddemu_Present` reads `Gamma` at each present, so a change has an effect
at once. The color of the picture is `color ^ (100 / Gamma)`. A value
below 10 is a factor (1.0 is 100): the retail `autoexec.cfg` has 1.0.

`d9_Present` copies the screen to a texture (this also resolves a
multisampled screen) and draws it to the back buffer with a `ps_2_0`
shader, in the rectangle that the copy uses. The black bars stay black.
The present still goes through the swap chain. At 100 the pass does not
run: the present is the same as before. If the device has no `ps_2_0`,
gamma has no effect. A read of the screen gives colors without gamma.

Frame time in 03_MCA_DOCK at 1280x720 with no frame rate limit, in the
build container (a software Direct3D, with other work on the machine):
before 12.8 to 17.4 ms, after 10.4 to 15.2 ms, with gamma 160 8.7 to
12.7 ms. The spread is the load of the machine: no cost can be seen. It
was not measured on a graphics card.

### M-27: the controller page

- The menus of the game take no mouse input, thus this page does not.
- "invert look" is the same setting as "invert y axis" of the Joystick menu.
- "restore defaults" sets only the lines of this page, not the buttons.
- The console variables are saved as for M-9. "invert look" is written when
  the game stops, as for the Joystick menu.

### M-28: DPI awareness

- The order is: per-monitor version 2, per-monitor, system. The functions are
  looked up at run time.
- `ShogoLauncher.exe` stays unaware. Its dialogs are bitmaps of a fixed size
  in pixels. If it were aware, it would be very small on a display with a high
  DPI, or its controls would not be on the bitmaps. Windows makes it the right
  size, but blurred. Its mode list is not changed by this:
  `EnumDisplaySettings` gave the real modes to an unaware program (Wine).
- Windowed mode: the size of the frame can be different on each monitor. The
  game corrects the window so that its inner part has the size of the mode.

### soft.ren

`soft.ren` lists all the 16-bit modes of the card, the wide modes too,
and draws in 16 bits. It needs no change for widescreen: Hor+ and the
game's changes are in the engine and the game, not in the renderer. It
stays a 16-bit renderer (the engine asks for 32 bits, `soft.ren` sets 16).
Its window is at the center of the desktop (M-B07). No texture filters or 32-bit colour.
Checked: a level at 1280x720 with `soft.ren` (Hor+ view, HUD at the
corners).

### Retail-bug fixes (M-B01..)

| Id | Bug (`RETAIL_BUGS.md`) | Files |
|---|---|---|
| M-B01 | RangeScale reads an argument that it did not check | `src/engine/client/consolecommands.cpp` (`LITHTECH_MODERN`) |
| M-B02 | LeakFile with no file name uses a pointer that is not set | `src/Shogo/ClientShellDLL/RiotClientShell.cpp` |
| M-B03 | The Z speed of the sky shadows is the X speed | `src/Shogo/ClientShellDLL/RiotClientShell.cpp` |
| M-B04 | The screen tint fades out in the ramp-up time | `src/Shogo/ClientShellDLL/RiotClientShell.cpp` |
| M-B05 | The night colour of a game hosted from the game has no effect | `src/Shogo/ClientShellDLL/NetStart.cpp` |
| M-B06 | The "Double jump" option of a multiplayer game has no effect | `src/Shogo/ObjectDLL/PlayerObj.cpp`, `src/Shogo/ClientShellDLL/CMoveMgr.cpp` |
| M-B07 | Direct3D: the window rectangle uses the desktop width for its top (the `soft.ren` part; M-6 fixes `d3d.ren`) | `src/engine/soft/common_init.cpp` (`LITHTECH_MODERN`) |
| M-B08 | The screen tint uses the ramp-up time as its hold time and the hold time as its ramp-up time | `src/Shogo/ClientShellDLL/CriticalHitFX.cpp`, `RiotClientShell.cpp`, `WeaponFX.cpp` |
| M-B09 | A warp on a screen higher than 1000 lines writes past its edge tables; at 2160 lines (4K) the game stops | `src/engine/client/clientde_impl.cpp` (`LITHTECH_MODERN`) |
| M-B10 | The light-map clippers do not test the vertex count; a polygon of more than 50 vertices writes past their arrays. The clip scratch buffer of the frame (300 vertices) has no test either: a polygon of 22 vertices can write past it | `src/engine/d3d/common_draw.h`, `lmclip.cpp`, `drawmodel_tri.cpp`, `lmworld.cpp`, `drawlightmaps.cpp`, `d3d_draw.cpp` (`LITHTECH_MODERN`) |
| M-B11 | The player can turn and fire in a cutscene | `src/Shogo/ClientShellDLL/RiotClientShell.cpp` |

M-3 also fixes "The settings are lost for a user without administrator
rights" and "CRegMgr::Init leaks registry keys when it fails partway".

The table above ("Done") has the rows of M-B20 to M-B92. "Before the fix",
"old" and "retail" in their last column are the modern build before the fix,
or the `#else` code, not the original 1998 programs.

#### M-B35 to M-B40: bad network messages

The wire format does not change. The test: `ShogoSrv.exe` runs a level in
the build container without a network. A script on the same computer sends
24 kinds of bad messages to it: datagrams that are empty, short or too
large, messages with a wrong length, a disconnect in a packet group, and
3000 random messages. After each kind, the script asks the server for its
session.

- Modern build: the server answers after all of them.
- Legacy build: the server hangs after a `CMSG_SOUNDUPDATE` of an odd
  length, after a `CTS_FILESTATUS` of an odd length, and in the random
  messages. (After the first hang the script stops; not all the other
  kinds were run against the legacy build.)

The wire format: the legacy client joined the modern server with
`+Connect` and played (it moved, took a weapon and fell to its death, the
same as with the modern server before these changes). A modern client
with a legacy server was not tested.

#### M-B38: file transfer

The clock of the transfers was a second retail bug, which the test found:
the server sets the frame time to 0 at each step, before the transfers
use it. The legacy server sent no block in 25 seconds.

#### Not fixed

- The flags of the file transfer server (`fts_Init`): `FTSFLAG_LOCAL`
  would tell the local client about each file two times.
- `m_RadiusSqr` in `ChangeObjectDimensions`: it is the exact square of the
  radius of the box. A change makes explosions larger.
- The `break` in the tree searches of ServerDE is correct: the server
  objects are first in each list.
- The record of demos: no code starts a record.
- dprintf (`dslist.cpp`): its output function is empty.

#### M-B88: the listener

OpenMiles, like Miles, is left-handed: +Z is forward, +Y is up, and
right = up x forward. `AIL_set_3D_orientation` must get the true up vector.
`CSoundMgr::SetListener` made up = right x forward, which points down with
the correct right vector. Thus the correct right vector alone would turn the
3D sound upside down; the modern build also changes the product to
forward x right.

#### Other notes (M-B26, M-B34)

- "Cancel in the DETAIL dialog" is not fixed: the retail dialog has no
  Cancel button and no close box, and it ignores Escape. RETAIL_BUGS.md
  gives the reason.
- M-B26: `clientde_impl.cpp` is LithTech 1 code. If a different game uses
  this file, examine how that game uses `GetObjectColor`.
- M-B34: the engine reads a maximum of 499 characters of a line of
  `autoexec.cfg`. A binding that is longer in the file is cut into two
  lines at the next start. This is not changed.
