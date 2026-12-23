# The retail game's layout, for ext/tools/retailextract.py (it reads this file
# from build/; see its header): Shogo: Mobile Armor Division (Europe; or
# USA, if there is no Europe disc) with Monolith's 2.2 patch, as
# build/discs.py installs it from your disc image and the patch
# (out/retail/shogo-eu-2.2, build/retail.sh).

# The archives of the retail install, under their installed names, in the
# order the launcher (Shogo.exe) adds them to the engine's command line:
# SHOGO.REZ and SOUND.REZ from the disc, then the patch's archives in
# number order (ShogoP.rez takes the disc's name; the launcher's strings
# name ShogoP.rez to ShogoP9.rez). The game DLLs are in SHOGO.REZ (1.0,
# September 1998), ShogoP.rez (2.0, November 1998) and SHOGOP3.REZ (2.2,
# March 1999): the last one in the stack wins.
REZ = ["SHOGO.REZ", "SOUND.REZ", "ShogoP.rez", "SHOGOP2.REZ", "SHOGOP3.REZ", "SHOGOP4.REZ"]

# Data outside the archives: the music (Interactive Music Architecture
# styles, which ima.dll plays), the joystick configurations of the 2.2 patch, and the two
# intro movies (intro.smk, logo.smk), which the game plays from its own
# directory when they are there. The files the game rewrites are kept as
# the retail copies (<name>.retail). Package 3 (the build) settles these.
DATA_DIRS = ["Music", "Joystick", "Custom", "Save"]
# The other .cfg files keep their names: the game only reads them. The three
# Detail files are the values of the low, medium and high detail levels
# (without them the three levels are the same); defaults.cfg is the
# launcher's "restore defaults", and defkeybd.cfg the default keys.
RETAIL_COPIES = [("autoexec.cfg", "autoexec.cfg.retail"),
                 ("DetailHi.cfg", "DetailHi.cfg"),
                 ("DetailMd.cfg", "DetailMd.cfg"),
                 ("DetailLo.cfg", "DetailLo.cfg"),
                 ("defaults.cfg", "defaults.cfg"),
                 ("defkeybd.cfg", "defkeybd.cfg")]

# THIRD-PARTY RUNTIME: RAD's Smacker (the movies), Miles (the 2.2 engine's
# 3D sound: mss32.dll, mss16.dll, mssb16.tsk and the *.m3d providers), and
# Microsoft's Interactive Music Architecture, which ima.dll plays the music
# with (IMUSIC25.DLL, IMRT25.DLL, IMRT3225.DLL, IMRT1625.DLL, MSynth25.dll,
# AM18.dll). Every binary of Monolith's links the C runtime statically.
THIRD_PARTY_SMACKER = {"smackw32.dll"}
THIRD_PARTY_MILES = {"mss32.dll", "mss16.dll", "mssb16.tsk",
                     "mssa3d.m3d", "mssds3dh.m3d", "mssds3ds.m3d", "msseax.m3d",
                     "mssfast.m3d", "mssrsx.m3d"}
THIRD_PARTY_IMA = {"imusic25.dll", "imrt25.dll", "imrt3225.dll", "imrt1625.dll",
                   "msynth25.dll", "am18.dll"}
THIRD_PARTY_NAMES = THIRD_PARTY_SMACKER | THIRD_PARTY_MILES | THIRD_PARTY_IMA
# The modern build (build/all.sh sets SHOGOSRC_MIDDLEWARE=open) takes only
# the IMA runtime from the retail game: OpenMiles and our Smacker player
# (OPEN_RUNTIME, build/ext.sh) take the place of Miles and Smacker, and
# OpenMiles has its own 3D provider (docs/MODERN.md, M-13, M-14, M-X1).
# The IMA runtime gets our dslite.dll (OPEN_RUNTIME, M-15), without which
# it is silent on Windows NT and later and under Wine.
import os as _os
if _os.environ.get("SHOGOSRC_MIDDLEWARE") == "open":
    THIRD_PARTY_NAMES = THIRD_PARTY_IMA

# The engine's binaries, ours to build: the engine, its server, the two
# renderers, the sound driver, the two music drivers, the message strings,
# and the engine's command-line helper.
BUILT_ENGINE = ["Client.exe", "server.dll", "d3d.ren", "soft.ren", "SoftSnd.dll",
                "cdaudio.dll", "ima.dll", "DE_Msg.dll", "Launch.dll"]

# The retail images the checks compare against: the engine, the launcher,
# the dedicated server, and the 2.2 game DLLs out of SHOGOP3.REZ.
REFERENCE = BUILT_ENGINE + ["Shogo.exe", "ShogoSrv.exe"]
REFERENCE_GAME = [("CSHELL.dll", "CShell.dll", "SHOGOP3.REZ"),
                  ("OBJECT.lto", "Object.lto", "SHOGOP3.REZ"),
                  ("CRES.dll", "CRes.dll", "SHOGOP3.REZ"),
                  ("SRES.dll", "SRes.dll", "SHOGOP3.REZ")]

# The modern build's replacements (build/ext.sh, into out/ext/), and where
# each comes from (`retailextract.py openruntime`).
OPEN_RUNTIME = [
    ("smackw32.dll", "src/modern/smackw32 + ext/ffmpeg: our Smacker player"),
    ("mss32.dll", "ext/openmiles: OpenMiles (Miles 5.0f exports)"),
    ("dslite.dll", "src/modern/dslite: DirectSoundCreate for the IMA runtime (M-15)"),
]

# --- the 2.2 patch's files in assets/update/ (build/assets.py) --------------
# Monolith's 2.2 patch is public. The files that the game directory takes
# from it, other than the binaries that we build, are committed in
# assets/update/ (assets/README.md), so that the public archive's install
# scripts need only the disc. They are: each file of build/retail-files.txt
# that the patch gives ("W patch") and that the game directory takes (the
# archives of REZ, the files in DATA_DIRS, THIRD_PARTY_NAMES), and the
# files below. The archives are stored as the game directory has them: the
# retail game DLLs inside them are zeros (ext/tools/retailextract.py
# resources).
#   DE_Msg.dll    the engine's message strings (resources only), which has
#                 no project yet: every build uses the patch's
#   console.pcx   the console's background, which Client.exe reads from
#                 its directory (src/engine/client/console.cpp)
UPDATE_EXTRA = ["DE_Msg.dll", "console.pcx"]
# the patch, as Monolith released it (its name, size and SHA-256)
UPDATE_SOURCE = ("shogo_2214_full.zip", 9588227,
                 "d5a131c00b4ff69f5fac7e0684fdedee22797ea4949adf119300cffde02b1b8d")

# --- the public archive's install scripts (build/mkinstall.py) ------------
# The game's data is copied out of the player's own image of the disc,
# Shogo: Mobile Armor Division (Europe) (redump ID 32031) or (USA) (redump
# ID 9471, "USA, Brazil"), by
# build/game-scripts/linux-install.sh, windows-install.ps1 and
# mac-install.command, with the list that build/mkinstall.py writes from
# build/retail-files.txt (each file is on the disc in one piece: "W
# copy"). The files of the 2.2 patch are in the archive (assets/update/),
# thus the scripts ask for the disc only. Each script also has the modes
# --prepare and --verify (docs/INSTALL.md, "Manual install").
#
# INSTALL_SETS: the sets of discs that the scripts install from, with the
# ids of build/retail-files.txt's D lines, in its order (the Europe disc
# first: the scripts write the Europe variant of a file if they find both
# discs). INSTALL_SECTORS: the number of
# sectors of each disc's redump dump (redump's "Sectors": the .bin's size
# divided by 2352). The scripts find an image by the size and the SHA-256
# of its .iso (2048 bytes a sector): the size is this number of sectors,
# the SHA-256 is the .iso's line in isos/SHA256SUMS. (A D line of
# build/retail-files.txt gives the ISO 9660 volume only, which is shorter
# than the dump.)
INSTALL_SETS = [("Europe", ["eu"]), ("USA", ["us"])]
INSTALL_SECTORS = {"eu": 348591, "us": 323734}
# INSTALL_TAG is the word in the scripts' data markers
# (__SHOGO_INSTALL_DATA__, #__SHOGO_PS__, SHOGOINSTALL);
# INSTALL_BAT_HEADER is the .bat's header. The .bat gives the mode to the
# PowerShell in SHOGOSRC_MODE, not as an argument: `powershell -File` reads
# `--prepare` as the name of a parameter.
INSTALL_TAG = "SHOGO"
INSTALL_BAT_HEADER = r"""@echo off
rem windows-install.bat -- install the game data from your Shogo disc.
rem
rem   Drop the image of the disc -- Shogo: Mobile Armor Division, the
rem   Europe disc or the USA disc -- onto this file, or put it in this
rem   folder or the one above it and double-click it. The files of the 2.2
rem   patch are in this archive: you need no patch. An image is a plain
rem   .iso, a raw .bin (or its .cue), or a .zip that holds the .bin; a .bin
rem   or .zip is first converted to a temporary .iso in this folder (0.7 GB,
rem   removed at the end).
rem
rem   windows-install.bat --prepare   prepares the retail files that you
rem                                   copied here yourself: zeros over the
rem                                   retail game DLLs in the .rez archives
rem   windows-install.bat --verify    checks the retail files here against
rem                                   RETAIL.sha256 and RETAIL-<disc>.sha256
rem
rem It checks the image's SHA-256, copies the game's data out of it into
rem this folder and checks every file it writes. Then it does what
rem --prepare and --verify do. Nothing is installed or run from the disc.
rem The modern build writes nothing to the registry: its programs need
rem nothing there.
setlocal
set "SHOGOSRC_SELF=%~f0"
set "SHOGOSRC_PS1=%TEMP%\shogo-install-%RANDOM%%RANDOM%.ps1"
set "SHOGOSRC_MODE=install"
if /i "%~1"=="--prepare" set "SHOGOSRC_MODE=prepare"
if /i "%~1"=="--verify" set "SHOGOSRC_MODE=verify"
powershell -NoProfile -ExecutionPolicy Bypass -Command "$t=[IO.File]::ReadAllText($env:SHOGOSRC_SELF); $m='#'+'__SHOGO_PS__'; $a=$t.IndexOf($m); $b=$t.IndexOf($m,$a+1); [IO.File]::WriteAllText($env:SHOGOSRC_PS1,$t.Substring($a,$b-$a))"
if errorlevel 1 goto failed
if not "%SHOGOSRC_MODE%"=="install" goto mode
powershell -NoProfile -ExecutionPolicy Bypass -File "%SHOGOSRC_PS1%" "%~f0" %*
goto ran
:mode
powershell -NoProfile -ExecutionPolicy Bypass -File "%SHOGOSRC_PS1%" "%~f0"
:ran
set "SHOGOSRC_RC=%errorlevel%"
del "%SHOGOSRC_PS1%" 2>nul
pause
exit /b %SHOGOSRC_RC%
:failed
echo Could not start PowerShell.
pause
exit /b 1"""
