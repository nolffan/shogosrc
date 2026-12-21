# Changelog

What the modern build changes from the retail game: _Shogo: Mobile Armor
Division_ 2.2 (build 2.2.14).

The legacy build is the retail game, built again from source, with no
change and with its bugs. Nothing below applies to it.
[`docs/MODERN.md`](docs/MODERN.md) gives each change in detail, under its
id (M-1 and so on). [`docs/RETAIL_BUGS.md`](docs/RETAIL_BUGS.md) gives
the retail bugs.

## Unreleased

There is no numbered release yet.

## The modern build, compared with retail

### Launchers

- `Shogo.exe` starts the game directly, as if Launch had been clicked in
  the launcher. `ShogoLauncher.exe` is the launcher (M-1).
- The launcher and `Shogo.exe` stay open until the game stops, for
  Steam's overlay and Remote Play (M-1).
- No disc check: the game does not need the CD (M-2).

### Settings and saved games

- No registry: the settings of the launcher are in `launcher.ini` beside
  the program (M-3).
- `autoexec.cfg`, the saved games and the logs are in the game directory,
  also when the game starts from another directory (M-3).

### Graphics and display

- The launcher takes a 32-bit display mode first, when the renderer lists
  one (M-4). The retail renderers list only 16-bit modes; the 32-bit
  display comes with a later renderer change.

### Movies, sound and music

- The movies play with an open Smacker player on FFmpeg
  (`smackw32.dll`), in place of RAD's Smacker. The intro movie shows
  without lines. The movies are in the game directory, so they play
  without the CD (M-5).
- The sound plays with OpenMiles (`mss32.dll`), in place of RAD's Miles
  Sound System. OpenMiles has its own 3D provider, "OpenMiles Software
  3D" (M-6).
- The music plays under Wine and Proton, and on Windows NT, 2000 and
  later: the game directory has our `dslite.dll`, which gives Microsoft's
  Interactive Music Architecture the DirectSound that it looks for on
  those systems. In retail, the music is silent there. The music itself
  is still played by Microsoft's runtime, as in retail (M-13, M-X1).

### Fixes

- `RangeScale` (console) needs the six arguments that it reads (M-B01).
- The settings stay for a user without administrator rights (M-3).
