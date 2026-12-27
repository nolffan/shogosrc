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
  check it (`--prepare`, `--verify`). The modern archive has OpenMiles,
  our Smacker player and `dslite.dll`, and no RAD binary; its install
  scripts also copy the two movies from the disc.
- Run scripts: `linux-run.sh`, `linux-server.sh` (the dedicated server)
  and `windows-run.bat`.
- The install scripts accept the USA disc too (redump ID 9471), as well as
  the European disc (redump ID 32031). The two discs install the same
  game; `SHOGO.REZ` (its splash screen) and `logo.smk` are different on
  the USA disc. `--verify` checks these two files against
  `RETAIL-Europe.sha256` or `RETAIL-USA.sha256`. The build (`make
  retail`) also takes the USA disc when there is no European disc.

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
  one (M-4).
- Modern display modes: the Direct3D renderer lists the 32-bit modes of
  the card, wide modes too, and the game uses 32-bit colour by default
  (M-5, M-7). The game's display menu holds 64 modes.
- Window modes: full screen, a window, or a borderless window on all of
  the desktop (M-6).
- Anisotropic filtering up to 16x and trilinear filtering (M-8).
- Widescreen: the view gets wider on a wide screen (Hor+); the menus,
  the HUD, the splash screen and the movies are not stretched (M-9).
- A field-of-view setting, 75 to 120 degrees (M-11).
- The HUD and the menus are scaled to the screen: at any resolution the
  HUD is the same part of the height as at 480 lines, the menus fill the
  height and stay centred. `HUDScale` and `MenuScale` (0 automatic, 1 the
  retail size, or a factor) are on the modern options page (M-22).
- High detail by default. The game started with low detail, because it no
  longer goes through the launcher, which asked for the level. A saved low
  level changes to high one time; set it to low again in OPTIONS, display,
  if you want it (M-24).
- The detail setting works: the game directory now has the files with the
  values of low, medium and high (`DetailLo.cfg`, `DetailMd.cfg`,
  `DetailHi.cfg`). It also has `defaults.cfg`, for the launcher's "restore
  defaults", and `defkeybd.cfg` (M-24).
- An option to show the cinematics at 4:3 (M-12).
- `d3d9.ren`, a Direct3D 9 renderer, is the default. It has antialiasing
  up to 8x (`Antialiasing`, on the modern options page) (M-21).
- Gamma works in this renderer, in full screen and in both window modes:
  "gamma" on the modern options page (M-26).
- On a display with a scale of more than 100 percent, Windows does not
  make the game small or blurred (M-28).
- OPTIONS has a new "modern" page for these settings (M-9).

### Frame rate

- The frame rate is no longer limited by the game: `FramerateLimit`
  holds it at 60, 120, 144 or 240 frames a second (240 by default), or
  gives no limit. The limiter is precise (M-10).
- The speed of the game does not change with the frame rate: the world,
  the animations and the rate of fire stay the same above 100 frames a
  second, and the look keys, the head tilt, the duck, the pushes of
  explosions, the spectator speed and the bullet trails under water do
  not depend on the frame rate. Multiplayer too (M-10).
- Faster 2D at 32 bits: the HUD, the menus and the movies are blitted by
  the card from video memory, and the weapon list, the game messages
  and the other 2D drawn into the screen lock only their own rectangle.
  At 1280x720 a level went from 45-65 to 100-112 frames a second, the
  main menu from 104 to the limit (M-20).
- `VSync` (0 by default; the modern options page): in full screen the
  frame rate is no longer held to the refresh rate of the display, and
  does not drop to half of it when a frame is a little too long. `VSync 1`
  waits for the vertical blank as retail (M-20).
- `LITHTECH_PERFLOG=1` (an environment variable) writes a frame-time
  log, `perf-client.log` and `perf-d3d.log` (M-20).

### Input

- Raw mouse input: the mouse's motion comes from raw input (`WM_INPUT`),
  not from DirectInput, and all of it is used in the frame that it comes
  in. `OldMouseLook 1` gives the retail mouse (M-16).
- XInput controllers in place of DirectInput joysticks. The pad has
  default bindings: the left stick moves, the right stick looks, the
  right trigger fires, A jumps, the bumpers change the weapon, and Start
  opens the menu. The Joystick menu changes them and shows all 16
  buttons. The d-pad or the left stick, A and B operate the menus. No
  real pad was used to check it (M-17).
- The left stick moves you slowly or quickly, in proportion to how far you
  push it (M-25).
- New page OPTIONS, CONTROLLER: look speed, look curve, dead zones, invert
  look and restore defaults (M-27).
- Space, or A on a pad, skips a cutscene and each intro movie. Escape
  still stops a movie, and opens the menu in a cutscene (M-23).
- Modern default controls: W, S, A and D move (the arrow keys Left and
  Right still turn), the mouse looks and aims, Space jumps, C ducks, Left
  Shift runs, E is the tractor beam (it was S), and the mouse wheel and Q
  change the weapon. The right mouse button is the double jump (it moved
  forward). The game sets these keys one time, at the first start, and
  keeps the changes of the player after that; the Keyboard menu's
  "restore defaults" gives them. The mouse wheel comes from raw input
  (M-19).

### Multiplayer

- Internet play through a master server again. GameSpy closed its
  master servers, and OpenSpy is gone too. The dedicated server
  (`ShogoSrv.exe`) sends its heartbeat to `master.333networks.com` and
  answers its challenge. The multiplayer TCP/IP join dialog of the game
  gets the list of Internet servers from the same master, and shows the
  servers that answer, with the local network and the typed addresses.
  The `MasterServer` setting changes the master (one or more hosts, or
  `none`): a console variable of the game (`autoexec.cfg`), and of the
  server (its configuration file, or `-MasterServer <hosts>` on its
  command line). `+Connect <address>` still joins a server directly.
  Games that a player hosts from the game are not listed (as in retail)
  (M-18).
- The dedicated server does not register with the Shogo web site, which
  is gone. The registration stopped the server's update while it waited
  for the site (M-18).

- The dedicated server accepts damaged network messages. In retail, one
  short message from a client could stop it (M-B35 to M-B40).
- A server cannot crash a player's game with a long music directory name,
  or with a damaged object update (M-B90, M-B91).
- A '%' in a server message does not crash the server (M-B42).
- The server sends files to a player while a level runs. In retail no data
  went out (M-B38).

### Movies, sound and music

- The movies play with an open Smacker player on FFmpeg
  (`smackw32.dll`), in place of RAD's Smacker. The intro movie shows
  without lines. The movies are in the game directory, so they play
  without the CD (M-13).
- The sound plays with OpenMiles (`mss32.dll`), in place of RAD's Miles
  Sound System. OpenMiles has its own 3D provider, "OpenMiles Software
  3D". It ignores the Miles plugins (`MSS*.M3D`) of a retail install
  (M-14).
- The music plays under Wine and Proton, and on Windows NT, 2000 and
  later: the game directory has our `dslite.dll`, which gives Microsoft's
  Interactive Music Architecture the DirectSound that it looks for on
  those systems. In retail, the music is silent there. The music itself
  is still played by Microsoft's runtime, as in retail (M-15, M-X1).

### Fixes

- `RangeScale` (console) needs the six arguments that it reads (M-B01).
- A long GameSpy "secure" challenge from the network no longer
  overflows the dedicated server's stack, and the frag limit goes to
  GameSpy as `fraglimit`, not as a second time limit (M-18).
- The settings stay for a user without administrator rights (M-3).
- The window is in the middle of the desktop (M-6).
- The display menu does not write past its list on a card with more
  than 12 modes (M-5).
- The view is not stretched after a change of player mode on a screen
  that is not 4:3 (M-9).
- `LeakFile` (console) with no file name shows its usage, and does not
  open a file at a pointer that is not set (M-B02).
- The sky shadows move along Z at the speed that the level gives
  (`PanSkyOffsetZ`), not at the X speed. This changes two levels:
  04_SHUTTLEBAY and 29_AIRSHIP (M-B03).
- The screen tint (the red flash when the player is hit, the flashes of
  explosions) fades out in its ramp-down time, not in 0.2 seconds (M-B04).
- A game hosted from the game uses the night colour of the host's
  options (M-B05).
- The "Double jump" option of a multiplayer game works: with it off, the
  double jump command makes a normal jump (M-B06).
- The software renderer's window is at the center of the desktop, and
  its bottom is not below the screen (M-B07).
- The screen tint rises in its ramp-up time and then holds, not the
  reverse (M-B08).
- The game does not stop at 3840x2160 (4K) when it warps a picture, for
  example on the loading screen (M-B09).
- The player cannot turn or fire in a cutscene (M-B11).
- The game starts with many custom archives selected. Before,
  approximately 60 or more stopped it at the start (M-B20, M-B23).
- A damaged picture, sprite or sound file does not crash the game, and
  sound files with extra data chunks load. This helps mods in `Custom`
  (M-B29, M-B32, M-B75 and later).
- Very long key bindings, and bindings that contain a '%', are saved
  correctly (M-B34).
- An analog axis cannot jump at a high frame rate (M-B31).
- In cutscenes, sounds come from the correct side, left or right (M-B88).
- The game does not crash or hang when it stops while the music system
  runs, or when the music changes (M-B92).
- A saved game loads the animations at the time at which they were saved
  (M-B49).
- The effects of a shot on a character or an object point away from the
  side that it hit. In retail they always used the X axis (M-B47).
- Renderer repairs: possible crashes with very large polygons and very
  many visible objects, memory leaks, and small errors in the shadows, the
  dynamic lights and the software renderer (M-B55 to M-B70).
