# The modern build

`SHOGOSRC_MODERN` is the project's define for everything that departs
from the retail game: bug fixes (`RETAIL_BUGS.md`), new features, and
open-source libraries in place of the proprietary ones. It is set only in
the modern build, never in the legacy build. The legacy build stays the
retail game as far as it can be rebuilt, and it is the only build that
`make progress` scores. Every change goes behind `#ifdef SHOGOSRC_MODERN`,
with the retail code kept, unchanged, in the `#else`. (`SHOGOSRC_DEBUG` is
the debug builds' logging and checks, independent of it.)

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

To bring in when the game runs (each checked against Shogo's code first;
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
* 32-bit colour in place of the 16-bit defaults;
* multiplayer again, through services such as OpenSpy, in place of the
  closed GameSpy master servers;
* open-source replacements for the proprietary libraries: for Smacker
  (`Smackw32.dll`, the movies), for Miles (`mss32.dll`, the 2.2 engine's
  3D sound), and for Microsoft's Interactive Music Architecture
  (`IMUSIC25.DLL` and the others, which `ima.dll` plays the music with);
* the launcher as `ShogoLauncher.exe`, and `Shogo.exe` starting the game
  directly, as if Launch had been clicked in the launcher. The launcher
  does not exit after it starts the game (for Steam's overlay and Remote
  Play);
* settings and saved games beside the executable, never in the registry
  or in `APPDATA` (the retail setup writes `WorkingDirectory` under
  `HKEY_LOCAL_MACHINE\Software\Monolith Productions\Shogo\1.0`; what
  the launcher and the engine keep in the registry is to be examined).

## Done

(nothing yet)
