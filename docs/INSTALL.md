# Installing and playing

This guide is for players. It tells you how to go from the archive of a
build to a game that runs. To build the game from source, see
[`BUILDING.md`](BUILDING.md).

## What to download

CI publishes the modern build (`.github/workflows/ci.yml`):

| Release | What it is |
|---|---|
| `shogosrc-nightly-<commit>.tar.gz` | the "nightly" pre-release: the latest `master`, built at each change. It had no other testing. |
| `shogosrc-<tag>.tar.gz` | a tagged release, for example `v0.1.0-alpha`. |
| `shogosrc-debug-...tar.gz` | the same build with debug information. Use it to report bugs. |

Each is *Shogo: Mobile Armor Division* 2.2, built from source, without
the data of the disc, with an installer for each platform. It is the
public archive of the modern build, renamed.

A build of your own also makes two archives of each game directory
(`build/package.sh`; `make package` makes them again):

| Archive | What it is |
|---|---|
| `out/shogo-modern-release-public.tar.gz` | **This is the one to give to other people.** The game, built from source, without the data of the disc. It has an installer for each platform. |
| `out/shogo-modern-release-private.tar.gz` | The full game directory, with the data of your disc. Use it only on your own machines. |

The other variants (`make debug`, `make modern-debug`) make the same two
archives, with their names (for example
`out/shogo-legacy-debug-public.tar.gz`). The legacy release build (`make`)
makes only the private archive: it still uses the retail engine of the
2.2 patch, which an installer cannot take from the disc.

The legacy build is the game as it was in 1999, with its bugs. The modern
build fixes bugs and adds new features ([`MODERN.md`](MODERN.md)).

**The public archive contains no game data from the disc.** The installer
copies the data of the game from your own disc image, and it checks each
file that it writes. The installer reads the image. It does not run a
program from it. If you do not have the image that the installer expects,
you can copy the files from an installed game (see
[Manual install](#manual-install)).

**Each archive is the full game, not a patch.** For a first installation,
unpack the archive into a new, empty directory. Then run the installer.

**To upgrade, unpack the new archive over your installed game.** Use the
same build (legacy or modern) as the installed game. Each archive holds
one directory with the name of its build. Put the files that are in that
directory into the directory of the installed game. On Linux, do this
command:

```sh
tar xzf shogosrc-nightly-1234567.tar.gz --strip-components=1 -C /path/to/installed/game
```

On Windows or a Mac, unpack the archive. Then copy the files in its
directory into the folder of the installed game, and replace the files
that are there. Do not run the installer with your disc image again. The
archive replaces all of our files, and the files from your disc stay.
Your saved games (`Save/`) and your settings (`autoexec.cfg`,
`launcher.ini`) also stay. Then check the files from your disc with the
`--verify` option of the installer (see
[Checking the installation](#checking-the-installation)):

```sh
./linux-install.sh --verify          # Linux
./mac-install.command --verify       # Mac, in Terminal
windows-install.bat --verify         # Windows, in a command prompt
```

## What you need

- **Your image of the disc**: *Shogo: Mobile Armor Division*, from the
  European release or from the USA release. These are the images that the
  installer expects (the redump dumps of the discs):

  | Disc | Region | redump ID | Sectors | Mode |
  |---|---|---|---|---|
  | `Shogo - Mobile Armor Division (Europe)` | Europe | [32031](http://redump.org/disc/32031/) | 348,591 | MODE1/2352 |
  | `Shogo - Mobile Armor Division (USA)` | USA, Brazil | [9471](http://redump.org/disc/9471/) | 323,734 | MODE1/2352 |

  The hashes of the redump `.bin` and `.cue` of each disc:

  | Disc | File | Size (bytes) | CRC-32 | MD5 | SHA-1 |
  |---|---|---|---|---|---|
  | Europe | `.bin` | 819,886,032 | `782f5e73` | `dc3181f3adabedc83a1a7dcfa8a086f3` | `74907feada538a72bbf1b0e62caad4507c775409` |
  | Europe | `.cue` | 127 | `b7c12986` | `513d6c785373a87ef38240871dd2a60e` | `fc51827c85e8060c27398f0239c3ce33de4de27b` |
  | USA | `.bin` | 761,422,368 | `f5b0bef0` | `2f25ddf27f2ddcdffc62ca7e3e20b525` | `94a53343c8e90c1a50c2dd55f8be4212655dfb8c` |
  | USA | `.cue` | 101 | `05ae388a` | `861ac4964a0ed9387dddc9a41a1a62d0` | `1818ed88b0537ee23150843a51cf4106e980232d` |

  redump lists the USA disc for the USA and for Brazil (the Brazilian
  disc is the same disc, given with a magazine). The name of the files in
  the redump `.zip` is `Shogo - Mobile Armor Division (USA)`.

  [`isos/SHA256SUMS`](../isos/SHA256SUMS) gives the SHA-256 of each form
  of each image: the redump `.zip`, `.bin` and `.cue`, and the `.iso` (the
  2048 bytes of user data of each sector of the `.bin`). The installer
  identifies the image by these values.

  An image can be:

  - a plain `.iso` (2048-byte sectors);
  - a raw `.bin` (2352-byte sectors), or its `.cue`;
  - a `.zip` that holds the `.bin` (for example the redump `.zip`).

  The installer first converts a `.bin` or a `.zip` to a temporary `.iso`
  in the game directory. This needs 0.7 GB of free space. The installer
  removes the temporary file at the end.

  The installer accepts only these two images. Other dumps of the same
  discs give the same `.iso` if they are good dumps. For other editions
  (for example the USA OEM disc, or a translated edition), see
  [Manual install](#manual-install).

  The two discs install the same files, but for two files:

  | File | What is different on the USA disc |
  |---|---|
  | `SHOGO.REZ` | One picture in the archive, the splash screen of the game (`INTERFACE/SPLASH.pcx`). Thus, the positions of the files in the archive are also different. The four game DLLs in it (1.0) are the same. |
  | `logo.smk` | A different logo movie (4,916,360 bytes, not 10,807,732). |

  The installer copies these two files from your disc. `RETAIL.sha256`
  does not list them. `RETAIL-Europe.sha256` and `RETAIL-USA.sha256` list
  them, as each disc gives them (see
  [Checking the installation](#checking-the-installation)). The legacy
  builds do not copy the movies: their lists hold `SHOGO.REZ` only. If you
  give the installer both images, it uses the European image.

- **No patch.** The archive holds the files of Monolith's 2.2 patch that
  the game needs (see [The versions](#the-versions)).
- **On Linux:** Wine with 32-bit support. The installer needs `bash`,
  `python3`, `sha256sum`, `stat` and `sed`. (`--prepare` needs
  `python3`, and `--verify` needs `sha256sum`.) A dedicated server with
  no display needs `xvfb-run`.
- **On Windows:** nothing more. The game is a 32-bit Windows program. The
  installer uses the PowerShell that each Windows 10 and 11 has.
- **On a Mac:** CrossOver, or a different Wine for macOS, to run the
  game. The installer needs nothing more. It is a Perl script, and each
  Mac has Perl.

### The versions

The archive is *Shogo: Mobile Armor Division* 2.2. The two discs have
version 1.0. Monolith's last patch, 2.2 (build 2.2.14, 9 March 1999),
takes any earlier version to 2.2:

| Patch | File | Size (bytes) | SHA-256 |
|---|---|---|---|
| 2.2 | `shogo_2214_full.zip` | 9,588,227 | `d5a131c00b4ff69f5fac7e0684fdedee22797ea4949adf119300cffde02b1b8d` |

The patch was released free to the public. The archive holds the files of
the patch that the game needs and that we do not build: the archives
`ShogoP.rez` to `SHOGOP4.REZ` (with the retail game DLLs inside them as
zeros), the joystick configurations, `DE_Msg.dll` and `console.pcx`
([`assets/README.md`](../assets/README.md)), and for the legacy builds
the Miles Sound System. The engine, the launcher, the dedicated server and
the game DLLs of the patch are built from source. The modern builds use
open replacements of Miles and Smacker, which we build: OpenMiles
(`mss32.dll`), our Smacker player (`smackw32.dll`) and `dslite.dll` for
the music. Thus, you need only the disc.

## Linux

1. Unpack the archive:

   ```sh
   tar xzf shogosrc-nightly-1234567.tar.gz
   cd shogosrc-nightly-1234567
   ```

2. Install the data of the game from your disc image:

   ```sh
   ./linux-install.sh "/path/to/Shogo - Mobile Armor Division (Europe).zip"
   ```

   If you do not give the image, the installer looks for it in the game
   directory and in the directory above it. You can run it again. It
   checks the files that are already in place and keeps them. At the end,
   it prepares the files (`--prepare`) and checks them (`--verify`). It
   shows each file as `OK`, and then "all the retail files are correct".

3. Play:

   ```sh
   ./linux-run.sh
   ```

   In the modern build, the script starts `Shogo.exe`, which starts the
   game immediately with the saved settings. In the legacy build, it
   starts the engine, `Client.exe`, with the command line that the
   launcher gives it. The script uses its own Wine prefix, `~/.wine-shogo`.
   It makes the prefix on the first start. Thus, your own prefix does not
   change. To use a different prefix, set `WINEPREFIX`. `--help` shows the
   options. On the first start, the game is in a 640x480 window.
   `--fullscreen`, `--windowed` and `--res WxH` change this, and the game
   keeps the change.

`./linux-run.sh --launcher` starts the launcher. In the modern build it
is `ShogoLauncher.exe`. It keeps its settings in `launcher.ini` in the
game directory, and it does not stop before the game stops. In the legacy
build it is `Shogo.exe`, the retail launcher, rebuilt. It reads the
registry value that the retail setup wrote (`WorkingDirectory`), which
the script writes into its Wine prefix, and it looks for the disc in a
CD-ROM drive. Thus, in the legacy build the script starts the engine
itself.

## Windows

1. Unpack the archive into a new, empty folder (7-Zip and the Explorer of
   Windows 11 both open `.tar.gz`). To upgrade, copy the files of its
   folder over the installed game, and do not do step 2 (see
   [What to download](#what-to-download)).
2. Drop the disc image onto `windows-install.bat`. Or put it into the
   game folder (or the folder above it) and double-click it.
3. Start `Shogo.exe` (the modern build): it starts the game immediately.
   The launcher is `ShogoLauncher.exe`. `windows-run.bat` also starts the
   game. In the legacy build, start `windows-run.bat`.

For the legacy build, the installer also writes the registry value of the
retail setup (`HKLM\SOFTWARE\Monolith Productions\Shogo\1.0`:
`WorkingDirectory`). The legacy launcher, `Shogo.exe`, needs it. If you
run the installer as an administrator, it writes it for all users. If
not, it writes it for your user only. The modern build does not need it,
and the installer does not write it for it.

We did not test the game on Windows yet. The programs are not signed.
Thus, SmartScreen can show a warning before the first start. If you find
a problem, please report it.

## Mac (CrossOver)

The game is a Windows program. On a Mac, it runs in CrossOver (or in a
different Wine). You install its data in macOS, with
`mac-install.command`.

1. Unpack the archive into a folder of its own: double-click it in
   Finder.
2. Put the disc image into the game folder. Then double-click
   `mac-install.command`. It runs in a Terminal window, and it tells you
   when it is done.

   macOS can refuse to open the script, because you downloaded it and it
   is not signed. If this occurs, allow it in System Settings > Privacy &
   Security ("Open Anyway"). Or run it in Terminal. In Terminal, it can
   also take the image from a different folder:

   ```sh
   cd ~/Downloads/shogosrc-nightly-1234567    # the game folder
   ./mac-install.command /path/to/shogo.zip
   ```

3. In CrossOver, make a new bottle (Windows 10). Use Run Command in the
   bottle, go to the game folder, and run `Shogo.exe` (or
   `windows-run.bat`).

We did not test the game in CrossOver yet. Please report how it works.

## Manual install

Use the manual install if you cannot use the installer with the disc
image. For example:

- You have a different edition of the game (not the European or the USA
  disc above), for example the USA OEM disc. Its image is different. The
  installer does not identify it.
- You have the game installed already, from the disc or from a different
  source, but you do not have the disc image.
- You have a different dump of the disc, which the installer does not
  identify.

In the manual install, you copy the retail files from an installed game
into the game directory yourself. Then the installer prepares them
(`--prepare`) and checks them (`--verify`). The result is the same as the
result of the installer with the disc image.

The installed game can be *Shogo* 1.0 from the European disc or from the
USA disc, or the same game with the 2.2 patch. The files below are the
same with and without the patch. (The patch does not change them. The
archive holds the files that the patch changes.) The European and the USA
disc have different versions of `SHOGO.REZ` and `logo.smk` (see
[What you need](#what-you-need)). `--verify` accepts the files of either
disc, but all from the same disc.

1. Unpack the archive into a new, empty directory, as for the usual
   installation.
2. Copy each file of the tables below from your installed game into the
   game directory. The first column gives the path in the directory of the
   installed game. The second column gives the path in the game directory.
   You can copy the files or make hard links to them. `--prepare` does
   not change the files of your installed game: it writes a new copy of
   each archive that it changes. Do not copy other files from the
   installed game: the archive holds its own `ShogoP.rez` to
   `SHOGOP4.REZ` and its own programs.

   The game writes `autoexec.cfg` again when it stops. If you played the
   installed game, its `autoexec.cfg` is not the shipped file, and
   `--verify` shows `autoexec.cfg.retail` as `DIFFERENT`. Copy
   `autoexec.cfg` from the disc (`Game\autoexec.cfg`), or from an
   installation that did not start the game.
3. Prepare the files. This writes zeros over the retail game DLLs inside
   `SHOGO.REZ` (the game uses the DLLs built from source, in
   `ShogoL.rez`), and it makes `autoexec.cfg` from the shipped settings.
   It finds the DLLs by name in the directory of the archive. A file that
   is prepared already does not change. Thus, you can do this step again.

   ```sh
   ./linux-install.sh --prepare          # Linux
   ./mac-install.command --prepare       # Mac, in Terminal
   windows-install.bat --prepare         # Windows, in a command prompt
   ```

4. Check the files:

   ```sh
   ./linux-install.sh --verify           # Linux
   ./mac-install.command --verify        # Mac, in Terminal
   windows-install.bat --verify          # Windows, in a command prompt
   ```

   `--verify` shows each file as `OK`, `MISSING` or `DIFFERENT`, and then
   a summary. If each file is `OK`, the installation is complete. Play as
   in the sections above.

If `--verify` shows `MISSING`, copy that file (step 2), and do steps 3 and
4 again. If `--verify` shows `DIFFERENT` after `--prepare`, the file is
not the file that this build expects. (If you copied `SHOGO.REZ` and
`logo.smk` from different discs, copy both from one disc.) Your edition is not supported (for
example, a translated edition). Use the installer with the redump image
([What you need](#what-you-need)).

The files of the game, from the directory of the installed game:

<!-- retail-files game -->
| Retail file (in the installed game) | Copy it to | Note |
|---|---|---|
| `autoexec.cfg` | `autoexec.cfg.retail` | `--prepare` makes `autoexec.cfg` from it |
| `Custom/custom.txt` | `Custom/custom.txt` |  |
| `defaults.cfg` | `defaults.cfg` |  |
| `defkeybd.cfg` | `defkeybd.cfg` |  |
| `DetailHi.cfg` | `DetailHi.cfg` |  |
| `DetailLo.cfg` | `DetailLo.cfg` |  |
| `DetailMd.cfg` | `DetailMd.cfg` |  |
| `Music/Akuma/a1.sec` | `Music/Akuma/a1.sec` |  |
| `Music/Akuma/a2.sec` | `Music/Akuma/a2.sec` |  |
| `Music/Akuma/a3.sec` | `Music/Akuma/a3.sec` |  |
| `Music/Akuma/Akuma.dls` | `Music/Akuma/Akuma.dls` |  |
| `Music/Akuma/akuma1.sty` | `Music/Akuma/akuma1.sty` |  |
| `Music/Akuma/akuma2.sty` | `Music/Akuma/akuma2.sty` |  |
| `Music/Akuma/akuma3.sty` | `Music/Akuma/akuma3.sty` |  |
| `Music/Akuma/akuma4.sty` | `Music/Akuma/akuma4.sty` |  |
| `Music/Akuma/akuma5.sty` | `Music/Akuma/akuma5.sty` |  |
| `Music/Akuma/akuma6.sty` | `Music/Akuma/akuma6.sty` |  |
| `Music/Akuma/akuminit.sty` | `Music/Akuma/akuminit.sty` |  |
| `Music/Akuma/atc.sec` | `Music/Akuma/atc.sec` |  |
| `Music/Akuma/ath.sec` | `Music/Akuma/ath.sec` |  |
| `Music/Akuma/ats.sec` | `Music/Akuma/ats.sec` |  |
| `Music/Akuma/c1.sec` | `Music/Akuma/c1.sec` |  |
| `Music/Akuma/c2.sec` | `Music/Akuma/c2.sec` |  |
| `Music/Akuma/c3.sec` | `Music/Akuma/c3.sec` |  |
| `Music/Akuma/c4.sec` | `Music/Akuma/c4.sec` |  |
| `Music/Akuma/cta.sec` | `Music/Akuma/cta.sec` |  |
| `Music/Akuma/cth.sec` | `Music/Akuma/cth.sec` |  |
| `Music/Akuma/cts.sec` | `Music/Akuma/cts.sec` |  |
| `Music/Akuma/h1.sec` | `Music/Akuma/h1.sec` |  |
| `Music/Akuma/h10.sec` | `Music/Akuma/h10.sec` |  |
| `Music/Akuma/h11.sec` | `Music/Akuma/h11.sec` |  |
| `Music/Akuma/h12.sec` | `Music/Akuma/h12.sec` |  |
| `Music/Akuma/h2.sec` | `Music/Akuma/h2.sec` |  |
| `Music/Akuma/h3.sec` | `Music/Akuma/h3.sec` |  |
| `Music/Akuma/h4.sec` | `Music/Akuma/h4.sec` |  |
| `Music/Akuma/h5.sec` | `Music/Akuma/h5.sec` |  |
| `Music/Akuma/h6.sec` | `Music/Akuma/h6.sec` |  |
| `Music/Akuma/h7.sec` | `Music/Akuma/h7.sec` |  |
| `Music/Akuma/h8.sec` | `Music/Akuma/h8.sec` |  |
| `Music/Akuma/h9.sec` | `Music/Akuma/h9.sec` |  |
| `Music/Akuma/hta.sec` | `Music/Akuma/hta.sec` |  |
| `Music/Akuma/htc.sec` | `Music/Akuma/htc.sec` |  |
| `Music/Akuma/hts.sec` | `Music/Akuma/hts.sec` |  |
| `Music/Akuma/s.sec` | `Music/Akuma/s.sec` |  |
| `Music/Akuma/SILENCE.PER` | `Music/Akuma/SILENCE.PER` |  |
| `Music/Akuma/sta.sec` | `Music/Akuma/sta.sec` |  |
| `Music/Akuma/stc.sec` | `Music/Akuma/stc.sec` |  |
| `Music/Akuma/sth.sec` | `Music/Akuma/sth.sec` |  |
| `Music/Inform/a1.sec` | `Music/Inform/a1.sec` |  |
| `Music/Inform/a2.sec` | `Music/Inform/a2.sec` |  |
| `Music/Inform/a3.sec` | `Music/Inform/a3.sec` |  |
| `Music/Inform/atc.sec` | `Music/Inform/atc.sec` |  |
| `Music/Inform/ath.sec` | `Music/Inform/ath.sec` |  |
| `Music/Inform/ats.sec` | `Music/Inform/ats.sec` |  |
| `Music/Inform/c2.sec` | `Music/Inform/c2.sec` |  |
| `Music/Inform/c3.sec` | `Music/Inform/c3.sec` |  |
| `Music/Inform/c4.sec` | `Music/Inform/c4.sec` |  |
| `Music/Inform/c5.sec` | `Music/Inform/c5.sec` |  |
| `Music/Inform/c6.sec` | `Music/Inform/c6.sec` |  |
| `Music/Inform/c7.sec` | `Music/Inform/c7.sec` |  |
| `Music/Inform/c8.sec` | `Music/Inform/c8.sec` |  |
| `Music/Inform/c9.sec` | `Music/Inform/c9.sec` |  |
| `Music/Inform/cta.sec` | `Music/Inform/cta.sec` |  |
| `Music/Inform/cth.sec` | `Music/Inform/cth.sec` |  |
| `Music/Inform/cts.sec` | `Music/Inform/cts.sec` |  |
| `Music/Inform/end.sec` | `Music/Inform/end.sec` |  |
| `Music/Inform/h2.sec` | `Music/Inform/h2.sec` |  |
| `Music/Inform/h3.sec` | `Music/Inform/h3.sec` |  |
| `Music/Inform/h4.sec` | `Music/Inform/h4.sec` |  |
| `Music/Inform/h5.sec` | `Music/Inform/h5.sec` |  |
| `Music/Inform/h6.sec` | `Music/Inform/h6.sec` |  |
| `Music/Inform/hta.sec` | `Music/Inform/hta.sec` |  |
| `Music/Inform/htc.sec` | `Music/Inform/htc.sec` |  |
| `Music/Inform/hts.sec` | `Music/Inform/hts.sec` |  |
| `Music/Inform/infinit.sty` | `Music/Inform/infinit.sty` |  |
| `Music/Inform/InForm.dls` | `Music/Inform/InForm.dls` |  |
| `Music/Inform/Inform1.sty` | `Music/Inform/Inform1.sty` |  |
| `Music/Inform/inform2.sty` | `Music/Inform/inform2.sty` |  |
| `Music/Inform/inform3.sty` | `Music/Inform/inform3.sty` |  |
| `Music/Inform/Inform4.sty` | `Music/Inform/Inform4.sty` |  |
| `Music/Inform/inform5.sty` | `Music/Inform/inform5.sty` |  |
| `Music/Inform/intro.sec` | `Music/Inform/intro.sec` |  |
| `Music/Inform/s.sec` | `Music/Inform/s.sec` |  |
| `Music/Inform/SILENCE.PER` | `Music/Inform/SILENCE.PER` |  |
| `Music/Inform/sta.sec` | `Music/Inform/sta.sec` |  |
| `Music/Inform/stc.sec` | `Music/Inform/stc.sec` |  |
| `Music/Inform/sth.sec` | `Music/Inform/sth.sec` |  |
| `Music/KumoB/a1.sec` | `Music/KumoB/a1.sec` |  |
| `Music/KumoB/a10.sec` | `Music/KumoB/a10.sec` |  |
| `Music/KumoB/a2.sec` | `Music/KumoB/a2.sec` |  |
| `Music/KumoB/a3.sec` | `Music/KumoB/a3.sec` |  |
| `Music/KumoB/a4.sec` | `Music/KumoB/a4.sec` |  |
| `Music/KumoB/a5.sec` | `Music/KumoB/a5.sec` |  |
| `Music/KumoB/a6.sec` | `Music/KumoB/a6.sec` |  |
| `Music/KumoB/a7.sec` | `Music/KumoB/a7.sec` |  |
| `Music/KumoB/a8.sec` | `Music/KumoB/a8.sec` |  |
| `Music/KumoB/a9.sec` | `Music/KumoB/a9.sec` |  |
| `Music/KumoB/atc.sec` | `Music/KumoB/atc.sec` |  |
| `Music/KumoB/ath.sec` | `Music/KumoB/ath.sec` |  |
| `Music/KumoB/ats.sec` | `Music/KumoB/ats.sec` |  |
| `Music/KumoB/c1.sec` | `Music/KumoB/c1.sec` |  |
| `Music/KumoB/c10.sec` | `Music/KumoB/c10.sec` |  |
| `Music/KumoB/c11.sec` | `Music/KumoB/c11.sec` |  |
| `Music/KumoB/c2.sec` | `Music/KumoB/c2.sec` |  |
| `Music/KumoB/c3.sec` | `Music/KumoB/c3.sec` |  |
| `Music/KumoB/c4.sec` | `Music/KumoB/c4.sec` |  |
| `Music/KumoB/c5.sec` | `Music/KumoB/c5.sec` |  |
| `Music/KumoB/c6.sec` | `Music/KumoB/c6.sec` |  |
| `Music/KumoB/c7.sec` | `Music/KumoB/c7.sec` |  |
| `Music/KumoB/c8.sec` | `Music/KumoB/c8.sec` |  |
| `Music/KumoB/c9.sec` | `Music/KumoB/c9.sec` |  |
| `Music/KumoB/cta.sec` | `Music/KumoB/cta.sec` |  |
| `Music/KumoB/cth.sec` | `Music/KumoB/cth.sec` |  |
| `Music/KumoB/cts.sec` | `Music/KumoB/cts.sec` |  |
| `Music/KumoB/h1.sec` | `Music/KumoB/h1.sec` |  |
| `Music/KumoB/h10.sec` | `Music/KumoB/h10.sec` |  |
| `Music/KumoB/h2.sec` | `Music/KumoB/h2.sec` |  |
| `Music/KumoB/h3.sec` | `Music/KumoB/h3.sec` |  |
| `Music/KumoB/h4.sec` | `Music/KumoB/h4.sec` |  |
| `Music/KumoB/h5.sec` | `Music/KumoB/h5.sec` |  |
| `Music/KumoB/h6.sec` | `Music/KumoB/h6.sec` |  |
| `Music/KumoB/h7.sec` | `Music/KumoB/h7.sec` |  |
| `Music/KumoB/h8.sec` | `Music/KumoB/h8.sec` |  |
| `Music/KumoB/h9.sec` | `Music/KumoB/h9.sec` |  |
| `Music/KumoB/hta.sec` | `Music/KumoB/hta.sec` |  |
| `Music/KumoB/htc.sec` | `Music/KumoB/htc.sec` |  |
| `Music/KumoB/hts.sec` | `Music/KumoB/hts.sec` |  |
| `Music/KumoB/KBinit.sty` | `Music/KumoB/KBinit.sty` |  |
| `Music/KumoB/kblade1.sty` | `Music/KumoB/kblade1.sty` |  |
| `Music/KumoB/kblade10.sty` | `Music/KumoB/kblade10.sty` |  |
| `Music/KumoB/kblade11.sty` | `Music/KumoB/kblade11.sty` |  |
| `Music/KumoB/kblade12.sty` | `Music/KumoB/kblade12.sty` |  |
| `Music/KumoB/kblade2.sty` | `Music/KumoB/kblade2.sty` |  |
| `Music/KumoB/kblade3.sty` | `Music/KumoB/kblade3.sty` |  |
| `Music/KumoB/kblade4.sty` | `Music/KumoB/kblade4.sty` |  |
| `Music/KumoB/kblade5.sty` | `Music/KumoB/kblade5.sty` |  |
| `Music/KumoB/kblade6.sty` | `Music/KumoB/kblade6.sty` |  |
| `Music/KumoB/kblade7.sty` | `Music/KumoB/kblade7.sty` |  |
| `Music/KumoB/kblade8.sty` | `Music/KumoB/kblade8.sty` |  |
| `Music/KumoB/kblade9.sty` | `Music/KumoB/kblade9.sty` |  |
| `Music/KumoB/KumoB.dls` | `Music/KumoB/KumoB.dls` |  |
| `Music/KumoB/s.sec` | `Music/KumoB/s.sec` |  |
| `Music/KumoB/SILENCE.PER` | `Music/KumoB/SILENCE.PER` |  |
| `Music/KumoB/sta.sec` | `Music/KumoB/sta.sec` |  |
| `Music/KumoB/stc.sec` | `Music/KumoB/stc.sec` |  |
| `Music/KumoB/sth.sec` | `Music/KumoB/sth.sec` |  |
| `Music/Maritrop/a1.sec` | `Music/Maritrop/a1.sec` |  |
| `Music/Maritrop/a2.sec` | `Music/Maritrop/a2.sec` |  |
| `Music/Maritrop/a3.sec` | `Music/Maritrop/a3.sec` |  |
| `Music/Maritrop/a4.sec` | `Music/Maritrop/a4.sec` |  |
| `Music/Maritrop/a5.sec` | `Music/Maritrop/a5.sec` |  |
| `Music/Maritrop/a6.sec` | `Music/Maritrop/a6.sec` |  |
| `Music/Maritrop/a7.sec` | `Music/Maritrop/a7.sec` |  |
| `Music/Maritrop/a8.sec` | `Music/Maritrop/a8.sec` |  |
| `Music/Maritrop/atc.sec` | `Music/Maritrop/atc.sec` |  |
| `Music/Maritrop/ath.sec` | `Music/Maritrop/ath.sec` |  |
| `Music/Maritrop/ats.sec` | `Music/Maritrop/ats.sec` |  |
| `Music/Maritrop/c1.sec` | `Music/Maritrop/c1.sec` |  |
| `Music/Maritrop/c10.sec` | `Music/Maritrop/c10.sec` |  |
| `Music/Maritrop/c11.sec` | `Music/Maritrop/c11.sec` |  |
| `Music/Maritrop/c12.sec` | `Music/Maritrop/c12.sec` |  |
| `Music/Maritrop/c13.sec` | `Music/Maritrop/c13.sec` |  |
| `Music/Maritrop/c14.sec` | `Music/Maritrop/c14.sec` |  |
| `Music/Maritrop/c15.sec` | `Music/Maritrop/c15.sec` |  |
| `Music/Maritrop/c2.sec` | `Music/Maritrop/c2.sec` |  |
| `Music/Maritrop/c3.sec` | `Music/Maritrop/c3.sec` |  |
| `Music/Maritrop/c4.sec` | `Music/Maritrop/c4.sec` |  |
| `Music/Maritrop/c5.sec` | `Music/Maritrop/c5.sec` |  |
| `Music/Maritrop/c6.sec` | `Music/Maritrop/c6.sec` |  |
| `Music/Maritrop/c7.sec` | `Music/Maritrop/c7.sec` |  |
| `Music/Maritrop/c8.sec` | `Music/Maritrop/c8.sec` |  |
| `Music/Maritrop/c9.sec` | `Music/Maritrop/c9.sec` |  |
| `Music/Maritrop/cta.sec` | `Music/Maritrop/cta.sec` |  |
| `Music/Maritrop/cth.sec` | `Music/Maritrop/cth.sec` |  |
| `Music/Maritrop/cts.sec` | `Music/Maritrop/cts.sec` |  |
| `Music/Maritrop/h1.sec` | `Music/Maritrop/h1.sec` |  |
| `Music/Maritrop/h2.sec` | `Music/Maritrop/h2.sec` |  |
| `Music/Maritrop/h3.sec` | `Music/Maritrop/h3.sec` |  |
| `Music/Maritrop/h4.sec` | `Music/Maritrop/h4.sec` |  |
| `Music/Maritrop/hta.sec` | `Music/Maritrop/hta.sec` |  |
| `Music/Maritrop/htc.sec` | `Music/Maritrop/htc.sec` |  |
| `Music/Maritrop/hts.sec` | `Music/Maritrop/hts.sec` |  |
| `Music/Maritrop/mari1.sty` | `Music/Maritrop/mari1.sty` |  |
| `Music/Maritrop/mari2.sjm` | `Music/Maritrop/mari2.sjm` |  |
| `Music/Maritrop/mari2.sty` | `Music/Maritrop/mari2.sty` |  |
| `Music/Maritrop/mari3.sty` | `Music/Maritrop/mari3.sty` |  |
| `Music/Maritrop/mari4.sty` | `Music/Maritrop/mari4.sty` |  |
| `Music/Maritrop/mari5.sty` | `Music/Maritrop/mari5.sty` |  |
| `Music/Maritrop/mari6.sty` | `Music/Maritrop/mari6.sty` |  |
| `Music/Maritrop/mari7.sty` | `Music/Maritrop/mari7.sty` |  |
| `Music/Maritrop/mari8.sty` | `Music/Maritrop/mari8.sty` |  |
| `Music/Maritrop/marinit.sty` | `Music/Maritrop/marinit.sty` |  |
| `Music/Maritrop/maritrop.dls` | `Music/Maritrop/maritrop.dls` |  |
| `Music/Maritrop/s.sec` | `Music/Maritrop/s.sec` |  |
| `Music/Maritrop/SILENCE.PER` | `Music/Maritrop/SILENCE.PER` |  |
| `Music/Maritrop/sta.sec` | `Music/Maritrop/sta.sec` |  |
| `Music/Maritrop/stc.sec` | `Music/Maritrop/stc.sec` |  |
| `Music/Maritrop/sth.sec` | `Music/Maritrop/sth.sec` |  |
| `Music/RedRiot/a1.sec` | `Music/RedRiot/a1.sec` |  |
| `Music/RedRiot/a2.sec` | `Music/RedRiot/a2.sec` |  |
| `Music/RedRiot/a3.sec` | `Music/RedRiot/a3.sec` |  |
| `Music/RedRiot/a4.sec` | `Music/RedRiot/a4.sec` |  |
| `Music/RedRiot/a5.sec` | `Music/RedRiot/a5.sec` |  |
| `Music/RedRiot/a6.sec` | `Music/RedRiot/a6.sec` |  |
| `Music/RedRiot/atc.sec` | `Music/RedRiot/atc.sec` |  |
| `Music/RedRiot/ath.sec` | `Music/RedRiot/ath.sec` |  |
| `Music/RedRiot/ats.sec` | `Music/RedRiot/ats.sec` |  |
| `Music/RedRiot/c1.sec` | `Music/RedRiot/c1.sec` |  |
| `Music/RedRiot/c10.sec` | `Music/RedRiot/c10.sec` |  |
| `Music/RedRiot/c11.sec` | `Music/RedRiot/c11.sec` |  |
| `Music/RedRiot/c12.sec` | `Music/RedRiot/c12.sec` |  |
| `Music/RedRiot/c2.sec` | `Music/RedRiot/c2.sec` |  |
| `Music/RedRiot/c3.sec` | `Music/RedRiot/c3.sec` |  |
| `Music/RedRiot/c4.sec` | `Music/RedRiot/c4.sec` |  |
| `Music/RedRiot/c5.sec` | `Music/RedRiot/c5.sec` |  |
| `Music/RedRiot/c6.sec` | `Music/RedRiot/c6.sec` |  |
| `Music/RedRiot/c7.sec` | `Music/RedRiot/c7.sec` |  |
| `Music/RedRiot/c8.sec` | `Music/RedRiot/c8.sec` |  |
| `Music/RedRiot/c9.sec` | `Music/RedRiot/c9.sec` |  |
| `Music/RedRiot/cta.sec` | `Music/RedRiot/cta.sec` |  |
| `Music/RedRiot/cth.sec` | `Music/RedRiot/cth.sec` |  |
| `Music/RedRiot/cts.sec` | `Music/RedRiot/cts.sec` |  |
| `Music/RedRiot/h1.sec` | `Music/RedRiot/h1.sec` |  |
| `Music/RedRiot/hta.sec` | `Music/RedRiot/hta.sec` |  |
| `Music/RedRiot/htc.sec` | `Music/RedRiot/htc.sec` |  |
| `Music/RedRiot/hts.sec` | `Music/RedRiot/hts.sec` |  |
| `Music/RedRiot/redinit.sty` | `Music/RedRiot/redinit.sty` |  |
| `Music/RedRiot/RedRiot.dls` | `Music/RedRiot/RedRiot.dls` |  |
| `Music/RedRiot/redriot1.sty` | `Music/RedRiot/redriot1.sty` |  |
| `Music/RedRiot/redriot2.sty` | `Music/RedRiot/redriot2.sty` |  |
| `Music/RedRiot/redriot3.sjm` | `Music/RedRiot/redriot3.sjm` |  |
| `Music/RedRiot/redriot3.sty` | `Music/RedRiot/redriot3.sty` |  |
| `Music/RedRiot/redriot4.sty` | `Music/RedRiot/redriot4.sty` |  |
| `Music/RedRiot/redriot5.sty` | `Music/RedRiot/redriot5.sty` |  |
| `Music/RedRiot/redriot6.sty` | `Music/RedRiot/redriot6.sty` |  |
| `Music/RedRiot/redriot7.sty` | `Music/RedRiot/redriot7.sty` |  |
| `Music/RedRiot/s.sec` | `Music/RedRiot/s.sec` |  |
| `Music/RedRiot/SILENCE.PER` | `Music/RedRiot/SILENCE.PER` |  |
| `Music/RedRiot/sta.sec` | `Music/RedRiot/sta.sec` |  |
| `Music/RedRiot/stc.sec` | `Music/RedRiot/stc.sec` |  |
| `Music/RedRiot/sth.sec` | `Music/RedRiot/sth.sec` |  |
| `Music/Shogo/a1.sec` | `Music/Shogo/a1.sec` |  |
| `Music/Shogo/a10.sec` | `Music/Shogo/a10.sec` |  |
| `Music/Shogo/a13.sec` | `Music/Shogo/a13.sec` |  |
| `Music/Shogo/a14.sec` | `Music/Shogo/a14.sec` |  |
| `Music/Shogo/a2.sec` | `Music/Shogo/a2.sec` |  |
| `Music/Shogo/a3.sec` | `Music/Shogo/a3.sec` |  |
| `Music/Shogo/a4.sec` | `Music/Shogo/a4.sec` |  |
| `Music/Shogo/a5.sec` | `Music/Shogo/a5.sec` |  |
| `Music/Shogo/a6.sec` | `Music/Shogo/a6.sec` |  |
| `Music/Shogo/a7.sec` | `Music/Shogo/a7.sec` |  |
| `Music/Shogo/a8.sec` | `Music/Shogo/a8.sec` |  |
| `Music/Shogo/a9.sec` | `Music/Shogo/a9.sec` |  |
| `Music/Shogo/atc.sec` | `Music/Shogo/atc.sec` |  |
| `Music/Shogo/ath.sec` | `Music/Shogo/ath.sec` |  |
| `Music/Shogo/ats.sec` | `Music/Shogo/ats.sec` |  |
| `Music/Shogo/c1.sec` | `Music/Shogo/c1.sec` |  |
| `Music/Shogo/c2.sec` | `Music/Shogo/c2.sec` |  |
| `Music/Shogo/cta.sec` | `Music/Shogo/cta.sec` |  |
| `Music/Shogo/cth.sec` | `Music/Shogo/cth.sec` |  |
| `Music/Shogo/cts.sec` | `Music/Shogo/cts.sec` |  |
| `Music/Shogo/h1.sec` | `Music/Shogo/h1.sec` |  |
| `Music/Shogo/h10.sec` | `Music/Shogo/h10.sec` |  |
| `Music/Shogo/h11.sec` | `Music/Shogo/h11.sec` |  |
| `Music/Shogo/h12.sec` | `Music/Shogo/h12.sec` |  |
| `Music/Shogo/h13.sec` | `Music/Shogo/h13.sec` |  |
| `Music/Shogo/h14.sec` | `Music/Shogo/h14.sec` |  |
| `Music/Shogo/h15.sec` | `Music/Shogo/h15.sec` |  |
| `Music/Shogo/h2.sec` | `Music/Shogo/h2.sec` |  |
| `Music/Shogo/h3.sec` | `Music/Shogo/h3.sec` |  |
| `Music/Shogo/h4.sec` | `Music/Shogo/h4.sec` |  |
| `Music/Shogo/h5.sec` | `Music/Shogo/h5.sec` |  |
| `Music/Shogo/h6.sec` | `Music/Shogo/h6.sec` |  |
| `Music/Shogo/h7.sec` | `Music/Shogo/h7.sec` |  |
| `Music/Shogo/h8.sec` | `Music/Shogo/h8.sec` |  |
| `Music/Shogo/h9.sec` | `Music/Shogo/h9.sec` |  |
| `Music/Shogo/hta.sec` | `Music/Shogo/hta.sec` |  |
| `Music/Shogo/htc.sec` | `Music/Shogo/htc.sec` |  |
| `Music/Shogo/hts.sec` | `Music/Shogo/hts.sec` |  |
| `Music/Shogo/iMusic.ini` | `Music/Shogo/iMusic.ini` |  |
| `Music/Shogo/s.sec` | `Music/Shogo/s.sec` |  |
| `Music/Shogo/shopop.dls` | `Music/Shogo/shopop.dls` |  |
| `Music/Shogo/shopop1.sty` | `Music/Shogo/shopop1.sty` |  |
| `Music/Shogo/shopop2.sty` | `Music/Shogo/shopop2.sty` |  |
| `Music/Shogo/shopop3.sty` | `Music/Shogo/shopop3.sty` |  |
| `Music/Shogo/shopop4.sty` | `Music/Shogo/shopop4.sty` |  |
| `Music/Shogo/shopop5.sty` | `Music/Shogo/shopop5.sty` |  |
| `Music/Shogo/shopop6.sty` | `Music/Shogo/shopop6.sty` |  |
| `Music/Shogo/shopop7.sty` | `Music/Shogo/shopop7.sty` |  |
| `Music/Shogo/shopop8.sty` | `Music/Shogo/shopop8.sty` |  |
| `Music/Shogo/SILENCE.PER` | `Music/Shogo/SILENCE.PER` |  |
| `Music/Shogo/spopinit.sty` | `Music/Shogo/spopinit.sty` |  |
| `Music/Shogo/sta.sec` | `Music/Shogo/sta.sec` |  |
| `Music/Shogo/stc.sec` | `Music/Shogo/stc.sec` |  |
| `Music/Shogo/sth.sec` | `Music/Shogo/sth.sec` |  |
| `Save/SaveGame.ini` | `Save/SaveGame.ini` |  |
| `SHOGO.REZ` | `SHOGO.REZ` | `--prepare` zeroes `CRES.dll`, `CSHELL.dll`, `OBJECT.lto`, `SRES.dll`; the USA disc has a different version |
| `SOUND.REZ` | `SOUND.REZ` |  |
<!-- end retail-files game -->

The third-party runtime (the Interactive Music Architecture runtime),
from the same directory:

<!-- retail-files runtime -->
| Retail file (in the installed game) | Copy it to | Note |
|---|---|---|
| `AM18.dll` | `AM18.dll` |  |
| `IMRT1625.DLL` | `IMRT1625.DLL` |  |
| `IMRT25.DLL` | `IMRT25.DLL` |  |
| `IMRT3225.DLL` | `IMRT3225.DLL` |  |
| `IMUSIC25.DLL` | `IMUSIC25.DLL` |  |
| `MSynth25.dll` | `MSynth25.dll` |  |
<!-- end retail-files runtime -->

The legacy builds only (`shogo-legacy-*`) also need Smacker, from the same
directory. The modern builds have our Smacker player in its place:

<!-- retail-files legacy -->
| Retail file (in the installed game) | Copy it to | Note |
|---|---|---|
| `Smackw32.dll` | `Smackw32.dll` |  |
<!-- end retail-files legacy -->

The modern builds only (`shogo-modern-*`, and the nightly and versioned
releases) also need the two movies, from the root of the disc. The game
plays them from its directory. The legacy builds play them from the disc:

<!-- retail-files movies -->
| Retail file (in the installed game) | Copy it to | Note |
|---|---|---|
| `intro.smk` | `intro.smk` |  |
| `logo.smk` | `logo.smk` | the USA disc has a different version |
<!-- end retail-files movies -->

`build/mkinstall.py` makes these tables from the same data as
`RETAIL.sha256`. Each build of the public archive compares them with this
file, and stops if they are different. To write them again, do
`python3 build/mkinstall.py <game directory> <output directory>
--write-doc`.

## Checking the installation

In the game directory, run the installer with `--verify` (see
[Manual install](#manual-install), step 4). It checks each retail file
against `RETAIL.sha256`. It checks `SHOGO.REZ` and `logo.smk` against
`RETAIL-Europe.sha256` and `RETAIL-USA.sha256`: the files must agree with
one of the two lists. It shows the list that agrees.

You can also do the check with the usual tools. These files have the
standard `sha256sum` format:

```sh
sha256sum -c SHA256SUMS            # our files: the files of the archive
sha256sum -c RETAIL.sha256         # the files from your disc
sha256sum -c RETAIL-Europe.sha256  # SHOGO.REZ and logo.smk, from the European disc
sha256sum -c RETAIL-USA.sha256     # or from the USA disc
```

On a Mac, use `shasum -a 256 -c` in place of `sha256sum -c`.

- `SHA256SUMS` lists each file of the archive (our files, and the files
  of the 2.2 patch). It passes immediately after you unpack the archive.
- `RETAIL.sha256` lists the files from your disc that the game needs,
  after `--prepare`, but `SHOGO.REZ` and `logo.smk`.
- `RETAIL-Europe.sha256` and `RETAIL-USA.sha256` list `SHOGO.REZ` (after
  `--prepare`) and `logo.smk`, as the European disc and the USA disc give
  them. One of the two lists passes.
- The lists do not include the settings that the game writes again
  (`autoexec.cfg`).

## Where things are

All files are in the game directory.

| File | What it holds |
|---|---|
| `autoexec.cfg` | the console variables and the key bindings that are saved (the engine writes it again when the game stops) |
| `autoexec.cfg.retail` | the `autoexec.cfg` of the retail game, as it was installed |
| `launcher.ini` | the settings of the modern launcher (`ShogoLauncher.exe`, `Shogo.exe`) |
| `Save/` | the saved games |
| `Custom/` | the custom rez directory, which the launcher gives to the engine |
| `ShogoSrv.cfg` | the settings of the dedicated server |
| `MANIFEST.txt` | the origin of each file in the game directory |
| `RETAIL.sha256`, `RETAIL-Europe.sha256`, `RETAIL-USA.sha256`, `SHA256SUMS` | the checksums ([Checking the installation](#checking-the-installation)) |

The modern build writes nothing to the registry and nothing to the user's
folders ([`MODERN.md`](MODERN.md), M-3). The legacy launcher, as the
retail one, writes its settings to the registry
(`HKLM\Software\Monolith Productions\Shogo\1.0`).

## Console and cheats

[`CONSOLE.md`](CONSOLE.md) tells how to open the console, and lists its
commands and the cheat codes. [`VARIABLES.md`](VARIABLES.md) lists the
console variables.

## Controller

The retail game uses DirectInput joysticks; the 2.2 patch's
configurations are in `Joystick/`. The modern build is to use XInput
([`MODERN.md`](MODERN.md)).

## Multiplayer

Internet games used the GameSpy master server, which no longer exists.
The legacy build is the retail game: join a server by its address (the
TCP/IP dialog's "Add" button, or `+Connect <address>` on the command
line). In the modern build, the TCP/IP join dialog also lists the
Internet servers of a master server that is still in service
(`master.333networks.com`; the `MasterServer` variable changes it), and
the dedicated server sends its heartbeat to it
([`MODERN.md`](MODERN.md), M-18). A modern dedicated server and a modern
client were tested together on one computer (`make mptest`).

## A dedicated server

`linux-server.sh` starts the dedicated server, `ShogoSrv.exe`.

```sh
./linux-server.sh                       # ShogoSrv.cfg
./linux-server.sh --config myserver     # myserver.cfg
./linux-server.sh --wizard              # the setup wizard of the server
```

If the configuration file is not there, the script writes it with default
settings: TCP/IP, deathmatch, a frag limit of 25, 8 players, the level
`Worlds\Multi\MCA_Spires` and UDP port 27888. Edit the file with a text
editor, or use `--wizard`. With no display, the script uses `xvfb-run`.
`--help` shows the options. Open UDP port 27888 in your firewall for
players on other machines (and, for players on the Internet, forward it
on your router). The modern server tells the master server
`master.333networks.com` about the game (`UseGameSpy 1` and
`MasterServer` in the configuration file; `MasterServer none` stops it).

On Windows, start the server in the game folder with `ShogoSrv.exe -GO
-CONFIG ShogoSrv.cfg`, or without arguments for its setup wizard.

## Reporting problems

The game is a 32-bit Windows program. We test it on Linux with Wine.
Windows and the Mac had less testing. Please report problems on the
issues page of the project. Tell us the build and the platform.
