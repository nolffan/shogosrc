# The retail game's layout, for ext/tools/retailextract.py (it reads this file
# from build/; see its header): Shogo: Mobile Armor Division (Europe) with
# Monolith's 2.2 patch, as build/discs.py installs it from your disc image
# and the patch (out/retail/shogo-eu-2.2, build/retail.sh).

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
RETAIL_COPIES = [("autoexec.cfg", "autoexec.cfg.retail")]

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
