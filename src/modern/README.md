# src/modern/ -- the modern build's own code

Only the modern build (`make modern`, `make modern-debug`; `SHOGOSRC_MODERN`
and `LITHTECH_MODERN`; `docs/BUILDING.md`, "Variant builds") uses the
files here. The legacy build never uses them. The legacy build stays the
retail game. `docs/MODERN.md` is the plan and the record of the work.

| Directory | What | Used by |
|---|---|---|
| `cshell/` | the client shell's (`CShell.dll`) modern code, in headers that retail files include in `SHOGOSRC_MODERN` blocks: `m9_widescreen.h` (Hor+ for the game's cameras, the splash screen, M-9; the field of view, M-11; 4:3 cinematics, M-12), `m9_displaymenu.h` and `m9_displaymenu_impl.h` (the "modern" page of OPTIONS) | `src/Shogo/ClientShellDLL/RiotClientShell.cpp`, `OptionsMenu.cpp`, `OptionsMenu.h` |
| `launcher/` | the entry points of `ShogoLauncher.exe` (the launcher) and `Shogo.exe` (the game directly, as if Launch had been clicked): `m1_entry.cpp`, compiled two times; `m1_launch.h`, the start of the game and the wait for it (M-1) | `build/build.mk` |
| `smackw32/` | `smackw32.dll`, a Smacker player on FFmpeg in place of RAD's (M-13): `m13_smackw32.c`, `m13_smackw32.def` | `build/ext.sh` |
| `dslite/` | `dslite.dll`, which forwards `DirectSoundCreate` to the system's `dsound.dll` for Microsoft's IMA runtime on Windows NT and later and under Wine (M-15): `m15_dslite.c`, `m15_dslite.def` | `build/ext.sh` |
| `cshell/` | `m17_pad.h`: the controller in the client shell: the default bindings of `##gamepad`, the look with the right stick, the menus with the pad (M-17). The engine side (raw mouse M-16, the pad device M-17) is in `src/engine/client/` (`m16_rawmouse.h`, `m17_gamepad.h`, `m17_padread.h`) | `src/Shogo/ClientShellDLL/` (`RiotClientShell.cpp`, `RiotMenu.cpp`, `RiotSettings.cpp`) |
| `gamespy/` | the master server (M-18): `m18_gamespymgr.cpp`, the dedicated server's `CGameSpyMgr` in place of the prebuilt `GameSpyMgr.lib`; `m18_masterlist.cpp`, the Internet server list of the client's TCP/IP join dialog; `m18_master.h`, what the two share (the protocol, the game name and key, the challenge answer). From blood2src's B-10 | `src/Shogo/ShogoServ/MyGameSpyMgr.cpp`, `src/Shogo/ClientShellDLL/NetStart.cpp` |
| `cshell/` | `m10_frametime.h`: amounts that the client shell adds each frame, scaled by the frame time against a frame of 30 frames a second (M-10) | `src/Shogo/ClientShellDLL/` (`RiotClientShell.cpp`, `CMoveMgr.cpp`) |

## Rules

* One file for each item and topic, with the item's id in its name
  (`launcher/m1_entry.cpp`).
* Code for the engine and for Monolith's libraries (`src/engine/`,
  `src/lithshared/`) is shared with blood2src. It does not go here: it
  stays in the shared tree, behind `#ifdef LITHTECH_MODERN` (for example
  `src/lithshared/RegMgr/regmgrfile.cpp`, M-3).
* In a retail file, each change is an `#ifdef SHOGOSRC_MODERN` block (or
  `#ifdef LITHTECH_MODERN` in the shared tree), with a comment that gives
  the item id (`// M-1: ...`). Keep the retail code without change in the
  `#else`.
* Add nothing outside a block, not even an empty line. The legacy build
  compiles each retail file with its variant blocks removed
  (`ext/tools/releasesrc.py`; `build/env.sh`, `shogosrc_release_tree`).
  Thus a line outside a block is a change to the legacy build.
  `python3 ext/tools/releasesrc.py diff master` (with `RELEASESRC_VARIANTS`
  from `build/env.sh`) shows each such change.
* Test the variant defines only with `#ifdef` or `#ifndef`. Other forms
  (`#if defined(...)`, `#elif`) stop the legacy build with an error.
