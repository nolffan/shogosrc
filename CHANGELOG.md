# Changelog

What the modern build changes from the retail game: _Shogo: Mobile Armor
Division_ 2.2 (build 2.2.14).

The legacy build is the retail game, built again from source, with no
change and with its bugs. Nothing below applies to it.
[`docs/MODERN.md`](docs/MODERN.md) gives each change in detail, under its
id (M-1 and so on). [`docs/RETAIL_BUGS.md`](docs/RETAIL_BUGS.md) gives
the retail bugs.

## Unreleased

There is no numbered release yet. CI publishes the modern build as the
pre-release "nightly" at each change of `master`
([`docs/INSTALL.md`](docs/INSTALL.md)).

### Packaging

- The release archive installs the game from the disc image alone: the
  files of the 2.2 patch that the game needs are in the archive
  ([`assets/README.md`](assets/README.md)). Install scripts for Linux,
  Windows and a Mac copy the game's data out of the image, prepare it and
  check it (`--prepare`, `--verify`).
- Run scripts: `linux-run.sh`, `linux-server.sh` (the dedicated server)
  and `windows-run.bat`.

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

### Fixes

- `RangeScale` (console) needs the six arguments that it reads (M-B01).
- The settings stay for a user without administrator rights (M-3).
