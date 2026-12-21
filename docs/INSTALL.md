# Installing and playing

This file tells how to install and play the game that this project
builds. To build the game yourself, see [`BUILDING.md`](BUILDING.md).

This file is not complete. There is no release yet, thus the install
process is not written. The sections below tell what there is now.

## What to download

Nothing yet. There is no release, no archive and no install script
(`docs/PLAN.md`, package 10). The only way to play is to build the game
yourself.

**This repository contains no game data from the disc.** The build takes
the game's data, and the third-party runtime (Smacker, Miles and the
Interactive Music Architecture runtime), from your own copy of the disc
and of Monolith's 2.2 patch.

## What you need

- Your own image of the disc, redump's *Shogo: Mobile Armor Division
  (Europe)*, and Monolith's 2.2 patch, `shogo_2214_full.zip`
  ([`BUILDING.md`](BUILDING.md), "What you need").
- Linux with Docker, for the build.
- Wine, to play on Linux.

## Linux

1. Build the game: `make` ([`BUILDING.md`](BUILDING.md)). The first
   build installs the retail game from your disc image and the patch into
   `out/retail/`, and checks each file.
2. The game directory is `out/shogo-legacy-release/`. `MANIFEST.txt` in
   it gives the origin of each binary.
3. Start the launcher in the game directory:

   ```sh
   cd out/shogo-legacy-release && wine Shogo.exe
   ```

To keep the game, copy the whole directory to a location of your choice.

## Steam Deck and Proton

Not tested yet.

## Windows

Copy the game directory to Windows, and start `Shogo.exe`. Windows has
had no tests yet.

## Mac (CrossOver)

Not tested yet.

## First start

The launcher, `Shogo.exe`, is now the retail launcher (`INTERIM` in
`MANIFEST.txt`). It writes its settings to the registry
(`HKLM\Software\Monolith Productions\Shogo\1.0`). Click **Launch Shogo** to
start the engine.

## Controller

The retail game uses DirectInput joysticks. The modern build is to use
XInput ([`MODERN.md`](MODERN.md)). There is no modern build yet.

## Console and cheats

[`CONSOLE.md`](CONSOLE.md) tells how to open the console, and lists its
commands and the cheat codes. [`VARIABLES.md`](VARIABLES.md) lists the
console variables.

## Where things are

The legacy build is the retail game: it keeps its files where retail
keeps them.

| File | What it holds |
|---|---|
| `autoexec.cfg` | the console variables and the key bindings that are saved (the engine writes it again when the game stops) |
| `autoexec.cfg.retail` | the `autoexec.cfg` of the retail game, as it was installed |
| `Custom/` | the custom rez directory, which the launcher gives to the engine |
| `Save/` | the saved games |
| `MANIFEST.txt` | the origin of each binary in the game directory |

The modern build is to keep all settings and saved games in the game
directory, and never in the registry ([`MODERN.md`](MODERN.md)).

## Multiplayer

Not tested yet. Internet games used the GameSpy master server, which no
longer exists. The modern build is to use a service such as OpenSpy
([`MODERN.md`](MODERN.md)).

## A dedicated server

`ShogoSrv.exe`, in the game directory, is the dedicated server. It is
built from Monolith's source release. It has had no tests yet.
