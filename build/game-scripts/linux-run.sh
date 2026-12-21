#!/bin/sh
# linux-run.sh -- start Shogo: Mobile Armor Division (built from source)
# with Wine.
#
#   ./linux-run.sh [window options] [engine args...]   the game, straight away
#   ./linux-run.sh --launcher           the launcher instead
#   ./linux-run.sh --help               this text
#
# The game starts as the launcher would start it. In the modern build that
# is Shogo.exe, which starts the game directly, as if Launch had been
# clicked (docs/MODERN.md, M-1), and gives your arguments to the engine. In
# the legacy build the script starts the engine, Client.exe, itself, with
# the launcher's command line (the window title, then the rez stack:
# SHOGO.REZ, SOUND.REZ, Custom/, ShogoP.rez to ShogoP9.rez, ShogoT.rez and ShogoL.rez
# -- the game DLLs built from source), plus your arguments, e.g.
#   ./linux-run.sh +DisableSound 1       no sound
#   ./linux-run.sh +DisableMovies 1      no intro movies
#
# The window. The game starts as it was last left: the window mode and the
# resolution are its settings (autoexec.cfg), which the options below set
# for this run and every later one:
#   --fullscreen     full screen: the display changes to the resolution
#   --windowed       a window with a title bar, the resolution's size
#   --res WxH        the resolution, e.g. --res 1024x768
# A first run (autoexec.cfg has no window mode yet) starts in a 640x480
# window: the renderer's full screen changes the display's own mode, which
# X servers without that mode refuse. (The modern build is to add a
# borderless window at the desktop's resolution, docs/MODERN.md.)
#
# --launcher starts the launcher, whose Display and Advanced dialogs set the
# renderer, the resolution and the engine's options: ShogoLauncher.exe in
# the modern build (it keeps its settings in launcher.ini, here), Shogo.exe
# in the legacy build. The legacy launcher is the retail one: it wants the
# disc in a CD-ROM drive, which this script does not give it. Thus in the
# legacy build the script starts the engine itself.
#
# Environment:
#   WINEPREFIX   the Wine prefix to use (default: $HOME/.wine-shogo, created
#                on first run, so your own prefix is left alone)
#   WINE         the wine binary (default: wine)
#   WINEDEBUG    Wine's log channels (default: fixme-all)
#
# The legacy build's launcher expects what the retail setup left behind,
# and this script writes it into its Wine prefix: the registry value
# WorkingDirectory (this directory) under
# HKLM\Software\Monolith Productions\Shogo\1.0. The engine needs none of
# it. The modern build needs none, and this script writes nothing to the
# registry for it. On the first run autoexec.cfg -- the game's settings,
# rewritten on every exit -- starts as the shipped one.
#
# Sound: the game uses the Miles Sound System (mss32.dll) through
# DirectSound, so it needs Wine's audio working on this machine (winecfg >
# Audio). The music is Microsoft's Interactive Music Architecture
# (ima.dll, IMUSIC25.DLL), which Wine only partly implements.
set -e
cd "$(dirname "$0")"
HERE="$(pwd)"
[ ! -f NOT-PLAYABLE.txt ] || { echo "linux-run.sh: this directory was built without the retail game and does not play (NOT-PLAYABLE.txt): use its public archive" >&2; exit 1; }
LAUNCHER=
case "${1:-}" in
--help|-h) sed -n '2,/^set -e$/{/^set -e$/d;p}' "./${0##*/}" | sed 's/^# \{0,1\}//'; exit 0 ;;
--launcher) LAUNCHER=1; shift ;;
esac
MODERN=@MODERN@
[ -f SHOGO.REZ ] && [ -f SOUND.REZ ] || { echo "linux-run.sh: the game's data is not here yet -- run ./linux-install.sh first" >&2; exit 1; }
# The window options (the header): engine arguments, ++ so that the engine
# saves them in autoexec.cfg
MODE=
while [ $# -gt 0 ]; do
    case "$1" in
    --fullscreen) MODE="$MODE ++windowed 0" ;;
    --windowed)   MODE="$MODE ++windowed 1" ;;
    --res)
        case "${2:-}" in
        [1-9]*x[1-9]*) ;;
        *) echo "linux-run.sh: --res takes WIDTHxHEIGHT, e.g. --res 1024x768" >&2; exit 2 ;;
        esac
        W=${2%x*}; H=${2#*x}
        MODE="$MODE ++screenwidth $W ++screenheight $H"
        shift ;;
    *) break ;;
    esac
    shift
done
[ -f autoexec.cfg ] || cp autoexec.cfg.retail autoexec.cfg
mkdir -p Custom Save
# A first run: a 640x480 window (the header)
if ! grep -qi '^"*windowed"*[[:space:]]' autoexec.cfg; then
    case "$MODE" in *++windowed*) ;; *) MODE=" ++windowed 1$MODE" ;; esac
    case "$MODE" in *++screenwidth*) ;; *) MODE="$MODE ++screenwidth 640 ++screenheight 480" ;; esac
fi
WINEPREFIX="${WINEPREFIX:-$HOME/.wine-shogo}"
WINEDEBUG="${WINEDEBUG:-fixme-all}"
export WINEPREFIX WINEDEBUG
WINE="${WINE:-wine}"
command -v "$WINE" >/dev/null 2>&1 || { echo "linux-run.sh: '$WINE' not found -- install Wine (32-bit support needed)" >&2; exit 1; }

[ -d "$WINEPREFIX/dosdevices" ] || "$WINE" wineboot -i >/dev/null 2>&1 || true
if [ "$MODERN" = 1 ]; then
    [ -z "$LAUNCHER" ] || exec "$WINE" ShogoLauncher.exe "$@"
    # shellcheck disable=SC2086 # (MODE is a list of arguments)
    exec "$WINE" Shogo.exe $MODE "$@"
fi
# Both registry views: in a 64-bit prefix `wine reg` writes the 64-bit one,
# while the launcher, a 32-bit program, reads HKLM\Software through the
# 32-bit one (Wow6432Node). (A 32-bit prefix has one view; the /reg:64 write
# then fails, harmlessly.) (The legacy build only: the header.)
reg() { "$WINE" reg add "$@" /reg:32 /f >/dev/null 2>&1
        "$WINE" reg add "$@" /reg:64 /f >/dev/null 2>&1 || true; }
KEY='HKLM\Software\Monolith Productions\Shogo\1.0'
reg "$KEY" /v WorkingDirectory /t REG_SZ /d "$("$WINE" winepath -w "$HERE" 2>/dev/null)"

[ -z "$LAUNCHER" ] || exec "$WINE" Shogo.exe "$@"
# The launcher's command line (Shogo.exe, 0x406180; build/playtest.sh):
# each archive that is here, in the launcher's order
REZ="-rez SHOGO.REZ -rez SOUND.REZ -rez Custom"
for r in ShogoP.rez ShogoP2.rez ShogoP3.rez ShogoP4.rez ShogoP5.rez ShogoP6.rez \
         ShogoP7.rez ShogoP8.rez ShogoP9.rez ShogoT.rez ShogoL.rez; do
    # (a case-sensitive file system: find each by name)
    f="$(ls -d -- * 2>/dev/null | grep -ix -- "$r" | head -1)" || true
    [ -z "$f" ] || REZ="$REZ -rez $f"
done
# shellcheck disable=SC2086 # (REZ and MODE are lists of arguments)
exec "$WINE" Client.exe -windowtitle Shogo $REZ $MODE "$@"
