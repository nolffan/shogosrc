# shogosrc

*Shogo: Mobile Armor Division* (Monolith, 1998), rebuilt from source, for
preservation. Shogo is the first LithTech game (LithTech 1.0). The legacy
build is to compile to exactly the machine code of the retail game; the
modern build (`SHOGOSRC_MODERN`) is to make it playable on modern machines.

<p align="center">
  <img src="screenshots/00-main-menu.jpg" alt="The main menu" width="49%">
  <img src="screenshots/01-intro-cutscene.jpg" alt="The opening cut-scene: two mechs and a missile truck in the snow, and a message from Lt. Dussault" width="49%">
  <img src="screenshots/02-dual-guns.jpg" alt="On foot, with two pistols, in a control room: &quot;Hey, sweetie, you're wanted at MCA Dock S.&quot;" width="49%">
  <img src="screenshots/03-tanks.jpg" alt="In a mech: a battle with tanks and mechs in a desert canyon" width="49%">
  <img src="screenshots/04-blood.jpg" alt="In a mech: an explosion and blood in an industrial hall: &quot;I'm gonna kick your ass, scumbag.&quot;" width="49%">
  <img src="screenshots/05-tanks.jpg" alt="In a mech: two tanks in a city street, and an explosion" width="49%">
  <img src="screenshots/06-spider.jpg" alt="In a mech: a spider-like machine in a road tunnel" width="49%">
  <img src="screenshots/07-mecca.jpg" alt="On foot, with two pistols: an alley at night in front of The Mecca" width="49%">
</p>

<p align="center"><sub>The modern build at 3840x2160.</sub></p>

Monolith released Shogo's game code in 1999 -- the client and server
game DLLs, their resource DLLs and the dedicated server, at 2.2, the last
patch -- but never the engine. No LithTech 1.x engine source is known, so
the engine is reconstructed from the retail binaries, with the engine's
SDK headers and the 1998 LithTech SDK's binaries as witnesses, and
*Blood II* (the same engine generation) beside it. The nearest engine
source there is, [nolfsrc](https://github.com/nolffan/nolfsrc)'s
reconstruction of *No One Lives Forever*'s engine, is two years later.

The retail game is *Shogo* (Europe, or else USA) with Monolith's 2.2 patch
(`shogo_2214_full.zip`, March 1999) over it. This repository holds no part
of it: `make retail` installs it from your own image of the disc and the
patch (`docs/BUILDING.md`).

## Progress

How much of each binary compiles to exactly the bytes of the retail game,
function by function: the table, and how the scoring works and what it
leaves out, are in [`progress/README.md`](progress/README.md). Which
compiler built each binary, and the evidence, is `progress/COMPILERS.md`.

In short: the four game DLLs (`CShell.dll`, `Object.lto`, `CRes.dll`,
`SRes.dll`), the dedicated server (`ShogoSrv.exe`) and `Launch.dll` are
byte-identical in all their functions. The engine (`Client.exe`,
`server.dll`, the two renderers, the sound and music drivers) is written,
it links, and the game plays on it; most of its functions are identical.
Over all scored binaries, 80.0% of the code is byte-identical.
`docs/PLAN.md` gives the state of each package.

## Build

You need Linux with Docker, the submodules (`git submodule update
--init`), your own image of the *Shogo: Mobile Armor Division* disc (Europe
or USA) and Monolith's 2.2 patch (`shogo_2214_full.zip`), in `isos/`. See
[`docs/BUILDING.md`](docs/BUILDING.md).

```sh
git submodule update --init
ln <your disc image> <the patch> isos/   # the redump .zip and shogo_2214_full.zip (isos/SHA256SUMS)
make            # the game, from our binaries and the retail data, in out/shogo-legacy-release/
make test       # optional: the menus and the first level under Xvfb
make progress   # optional: how much of it matches the retail binaries
```

`make` puts our game DLLs and dedicated server in the game directory. The
engine and the launcher in it are still the retail ones (`INTERIM` in its
`MANIFEST.txt`). `make help` lists the other targets.
[`docs/BUILDING.md`](docs/BUILDING.md) explains the build in detail.

## Play

CI publishes the modern build as the pre-release "nightly" (and a
release for each tag). Unpack it, and its installer copies the game's
data out of your own image of the disc: you need no patch.
[`docs/INSTALL.md`](docs/INSTALL.md) gives the steps for Linux, the Steam
Deck, Windows and a Mac, and
[`docs/BUILDING.md`](docs/BUILDING.md) tells how to play a build of your
own. What
the modern build is to change is in [`docs/MODERN.md`](docs/MODERN.md).
The retail bugs that it is to fix are in
[`docs/RETAIL_BUGS.md`](docs/RETAIL_BUGS.md). The console and its
commands are in [`docs/CONSOLE.md`](docs/CONSOLE.md), and the console
variables in [`docs/VARIABLES.md`](docs/VARIABLES.md).

## Contributing

The remaining work is functions that are written but not yet
byte-identical, and the functions that are not written yet.
[`docs/PLAN.md`](docs/PLAN.md) gives the plan, package by package, and
the sources. `ext/tools/guides/` explains the method, from reading the
retail machine code to the compiler quirks that decide the last few
bytes. `make progress` (after `make`) shows where things stand, and it
fails when a change breaks a function that matched before. When a change
makes more functions identical, run `make progress-update` and commit
`progress/` with the subject `progress: N -> M identical`. CI
(`.github/workflows/ci.yml`) builds the four variants without the retail
game (`make NODISCS=1`) and runs `make progress-ci`: it checks the build
against the hashes that `make progress-update` records, and fails when a
recorded function stops matching, but it finds no new matches
(`progress/README.md`). `make ci` does the same locally.

## Credits

This project builds on the work of others:

- **Monolith Productions**, for *Shogo: Mobile Armor Division*, and for
  releasing the game's source code (version 2.2, 1999), which
  `src/Shogo/` is ([`docs/LICENSE_NOTES.md`](docs/LICENSE_NOTES.md)
  tells which code is whose).
- **OpenMiles** (<https://github.com/maci0/openmiles>), the open
  reimplementation of the Miles Sound System that the modern build uses in
  place of Miles, with the miniaudio and TinySoundFont libraries it vendors.
- **FFmpeg** (<https://ffmpeg.org>), on which the modern build's Smacker
  player is built; and **Capstone**, which the tools use to read the
  retail machine code.
- **Wine** and **Proton**, which run the compilers and the game on Linux,
  and **333networks** (<https://333networks.com>), whose master server
  replaces GameSpy's for the modern build's Internet games.
- **redump.org**, for the verified disc images that the install checks
  against.
