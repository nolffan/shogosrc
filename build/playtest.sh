#!/usr/bin/env bash
# The runtime test: does the game start, load a level and keep running --
# and, with an input script, does it play?
#
#   build/playtest.sh [gamedir] [world] [seconds]       (in the build container;
#                                                        `make test` runs it)
#   PLAYTEST_SCRIPT=build/playtest-level.txt build/playtest.sh [gamedir] [world]
#
# gamedir   a game directory as build/all.sh makes it (default
#           out/shogo-legacy-release). It runs as it is: every binary in it
#           runs, nothing is put in its place.
# world     a world in the rez stack, e.g. Worlds\01_Ambush (the default);
#           "-" starts on the main menu (after the intro movies, which this
#           test turns off: +DisableMovies 1)
# seconds   how long to let it run before the verdict (default 60; with a
#           script: idle seconds after the script, default 0)
#
# The engine is started as the launcher (Shogo.exe, 0x406180) starts it:
# Client.exe -windowtitle Shogo, then -rez for SHOGO.REZ, SOUND.REZ, the
# Custom directory, ShogoP.rez to ShogoP9.rez, ShogoT.rez and ShogoL.rez, each that is
# there, in that order; then the renderer (d3d.ren) and the screen
# mode. In a modern game directory (it has ShogoLauncher.exe) the test
# starts Shogo.exe instead, which starts the game directly (docs/MODERN.md,
# M-1) and makes the same command line; it gets only the renderer, the
# screen mode and the test's own arguments, which it adds to that line.
# The test then is ALIVE only while Shogo.exe waits for the game. It runs under Xvfb in its own directory out/play/<name>/ (<name>:
# $PLAYTEST_NAME, or the game directory's name). The binaries and small
# files are copied there, the archives and directories linked, so the game
# directory itself is never changed; autoexec.cfg (the engine rewrites it)
# and Save/ are private copies. The container has no sound card: ALSA's
# null device takes the game's sound (asound.conf), so the sound driver
# starts. The Wine prefix is out/play/prefix (made the first time).
#
# Written in out/play/<name>/:
#   wine.log    what Wine and the game printed
#   shot.png    the screen at the end; shots/<n>.png the script's shots
#   result.txt  ALIVE / EXITED / CRASHED, and why
# and result.txt is printed. The exit status is 0 only for ALIVE.
#
# A script (PLAYTEST_SCRIPT=<file>) drives the game with xdotool, one
# command a line ('#' starts a comment). With a script the run starts from
# the shipped autoexec.cfg (autoexec.cfg.retail) and an empty Save/.
#   window [timeout]   wait (default 120 s) for the game's window, and focus
#                      it; put it first
#   wait <secs>        sleep (fractions allowed)
#   key <keysym>...    tap keys (X keysyms: Up Down Left Right Return Escape
#                      Control_L space F6 F7 ...)
#   hold <keysym> <secs>  hold a key down
#   down <keysym>      push a key and keep it down (a shot while it is
#                      down); up <keysym> releases it
#   shot <name>        a screenshot, shots/<name>.png
#   expect <file>      fail (EXITED) unless the game wrote <file> (a path
#                      in the run directory, e.g. Save/Quick.sav)
#   turn <dx> <dy> [steps]  move the mouse by dx, dy counts, in steps
#                      (default 10) 0.03 s apart (xdotool mousemove_relative)
#   pad [<control>...] the test controller (docs/MODERN.md, M-17): its
#                      state is now the controls given, all others released;
#                      `pad` alone releases all. Controls: a b x y lb rb back
#                      start ls rs up down left right (buttons; up..right the
#                      d-pad), lx=<n> ly=<n> rx=<n> ry=<n> (sticks, -100..100
#                      percent, y up positive), lt=<n> rt=<n> (triggers,
#                      0..100). The game reads it from the file that
#                      LITHTECH_PADTEST names (the run directory's pad.txt);
#                      before the first `pad` there is no pad
#   tap <control>...   push and release each control in turn
#   click <button>...  click mouse buttons (xdotool: 1 left, 2 middle,
#                      3 right, 4 wheel up, 5 wheel down)
#   quit [timeout]     the end of the script: wait (default 30 s) for the
#                      game to stop (after the script quit it in the
#                      menu); then the result is QUIT, not EXITED, and the
#                      run directory keeps the autoexec.cfg that the game
#                      saved
# The default keys (defkeybd.cfg): arrows move and turn, Left Ctrl fires,
# Space jumps, F6 quick save, F7 quick load, Escape the menu. The modern
# build (docs/MODERN.md, M-19) moves with W, S, A, D: the arrow Left and
# Right still turn, Up and Down do nothing ("hold Up+w" moves in both).
#
# Settings: PLAYTEST_ARGS="..." more engine arguments;
# PLAYTEST_CONFIG=<file>: with a script, start from this autoexec.cfg (e.g.
# the one that an earlier run saved), not from autoexec.cfg.retail;
# PLAYTEST_RENDERER=soft.ren the software renderer;
# PLAYTEST_RES=1280x720 the screen mode's size (and the Xvfb screen's;
# default 640x480); PLAYTEST_SCREEN=WxH the Xvfb screen's size, if it is
# not the mode's (for a window); PLAYTEST_DEPTH=16 or 32 its bit depth (default 32 in a
# modern game directory, else 16);
# PLAYTEST_AUDIO=1: the sound output goes to audio.raw (ALSA's file
# plugin; 32-bit float samples) and audio.txt gives its number of samples
# that are not zero (docs/MODERN.md, M-15);
# PLAYTEST_EXE=Client.exe or Shogo.exe: the program to start (default:
# Shogo.exe in a modern game directory, else Client.exe).
set -u
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
for t in wine xvfb-run xdotool import; do
    command -v $t >/dev/null 2>&1 || { echo "playtest.sh: no $t here -- run it in the build container (make test / make shell)"; exit 2; }
done
GAMEDIR="${1:-out/shogo-legacy-release}"
WORLD="${2:-Worlds\\01_Ambush}"
SCRIPT="${PLAYTEST_SCRIPT:-}"
if [ -n "$SCRIPT" ]; then SECS="${3:-0}"; else SECS="${3:-60}"; fi
abs() { case "$1" in /*) echo "$1" ;; *) echo "$REPO/$1" ;; esac; }
GAME="$(abs "$GAMEDIR")"
for f in Client.exe SHOGO.REZ ShogoL.rez autoexec.cfg.retail; do
    [ -f "$GAME/$f" ] || { echo "$GAME/$f missing -- not a game directory (build/all.sh makes one)"; exit 2; }
done
NAME="${PLAYTEST_NAME:-$(basename "$GAME")}"
RUN="$REPO/out/play/$NAME"
rm -rf "$RUN"; mkdir -p "$RUN/shots"

# binaries and small files copied, archives and directories linked (relative)
REL="$(python3 -c 'import os,sys; print(os.path.relpath(sys.argv[1], sys.argv[2]))' "$GAME" "$RUN")"
for f in "$GAME"/*; do
    b=$(basename "$f")
    case "$b" in autoexec.cfg|Save) continue ;; esac
    # Music/: the Interactive Music Architecture writes iMusic.ini in the
    # music directory that it plays (IMUSIC25.DLL, its style cache). The
    # run gets its own directories, with its own copies of iMusic.ini and
    # links to the other files, so that the game directory (and the
    # retail files that it hard-links) never change.
    if [ "$b" = Music ] && [ -d "$f" ]; then
        for d in "$f"/*/; do
            sub="$(basename "$d")"
            mkdir -p "$RUN/Music/$sub"
            for m in "$d"*; do
                mb="$(basename "$m")"
                case "$(echo "$mb" | tr '[:upper:]' '[:lower:]')" in
                    imusic.ini) cp "$m" "$RUN/Music/$sub/$mb" ;;
                    *) ln -s "../../$REL/Music/$sub/$mb" "$RUN/Music/$sub/$mb" ;;
                esac
            done
        done
        continue
    fi
    if [ -f "$f" ] && { [ "$(head -c 2 "$f" | tr -d '\0')" = MZ ] || [ "$(stat -c %s "$f")" -lt 1048576 ]; }; then
        cp "$f" "$RUN/$b"
    else
        ln -s "$REL/$b" "$RUN/$b"
    fi
done
if [ -n "$SCRIPT" ]; then
    cp "$(abs "$SCRIPT")" "$RUN/script.txt" || exit 2
    cp "$(abs "${PLAYTEST_CONFIG:-$GAME/autoexec.cfg.retail}")" "$RUN/autoexec.cfg" || exit 2
    mkdir "$RUN/Save"
else
    cp "$GAME/autoexec.cfg" "$RUN/autoexec.cfg" 2>/dev/null || cp "$GAME/autoexec.cfg.retail" "$RUN/autoexec.cfg"
    if [ -d "$GAME/Save" ]; then cp -r "$GAME/Save" "$RUN/Save"; else mkdir "$RUN/Save"; fi
fi

EXE="${PLAYTEST_EXE:-}"
if [ -z "$EXE" ]; then
    if [ -f "$GAME/ShogoLauncher.exe" ]; then EXE=Shogo.exe; else EXE=Client.exe; fi
fi
[ -f "$RUN/$EXE" ] || { echo "$GAME/$EXE missing"; exit 2; }
# The screen mode: PLAYTEST_RES (default 640x480) and PLAYTEST_DEPTH
# (default 32 in a modern game directory, else 16; docs/MODERN.md, M-5).
# The Xvfb screen has the size of the mode.
RES="${PLAYTEST_RES:-640x480}"
RES_W="${RES%x*}"; RES_H="${RES#*x}"
case "$RES_W$RES_H" in *[!0-9]*|"") echo "PLAYTEST_RES=$RES: not <width>x<height>"; exit 2 ;; esac
if [ -f "$GAME/ShogoLauncher.exe" ]; then DEPTH="${PLAYTEST_DEPTH:-32}"; else DEPTH="${PLAYTEST_DEPTH:-16}"; fi
ARGV=()
if [ "$EXE" = Client.exe ]; then
    # the launcher's command line (Shogo.exe, 0x406180)
    ARGV=(-windowtitle Shogo)
    have() { [ -e "$RUN/$1" ]; }
    for r in SHOGO.REZ SOUND.REZ; do have $r && ARGV+=(-rez $r); done
    ARGV+=(-rez Custom)
    for r in ShogoP.rez ShogoP2.rez ShogoP3.rez ShogoP4.rez ShogoP5.rez ShogoP6.rez \
             ShogoP7.rez ShogoP8.rez ShogoP9.rez ShogoT.rez ShogoL.rez; do
        # the archives are on a case-sensitive file system here: find each by name
        f="$(cd "$RUN" && ls -d -- * 2>/dev/null | grep -ix -- "$r" | head -1)"
        [ -n "$f" ] && ARGV+=(-rez "$f")
    done
fi
ARGV+=(++RenderDll "${PLAYTEST_RENDERER:-d3d.ren}" ++screenwidth "$RES_W" ++screenheight "$RES_H"
       ++screendepth "$DEPTH" +DisableMovies 1)
[ "$WORLD" != - ] && ARGV+=(+runworld "$WORLD")
# shellcheck disable=SC2206
[ -n "${PLAYTEST_ARGS:-}" ] && ARGV+=($PLAYTEST_ARGS)
printf '%s\n' "${ARGV[@]}" > "$RUN/argv.txt"
echo "$EXE" > "$RUN/exe.txt"

cat > "$RUN/runner.sh" <<'RUNNER'
#!/bin/bash
SECS=$1
mapfile -t ARGV < argv.txt
wine "$(cat exe.txt)" "${ARGV[@]}" > wine.log 2>&1 &
PID=$!
alive() { kill -0 $PID 2>/dev/null; }
# the test controller's state -> $LITHTECH_PADTEST (see `pad`), written
# whole and renamed, so the game never reads half a line
padset() {
    local b=0 lx=0 ly=0 rx=0 ry=0 lt=0 rt=0 a v
    for a in "$@"; do
        case "$a" in
            up) b=$((b|0x1)) ;; down) b=$((b|0x2)) ;; left) b=$((b|0x4)) ;; right) b=$((b|0x8)) ;;
            start) b=$((b|0x10)) ;; back) b=$((b|0x20)) ;; ls) b=$((b|0x40)) ;; rs) b=$((b|0x80)) ;;
            lb) b=$((b|0x100)) ;; rb) b=$((b|0x200)) ;;
            a) b=$((b|0x1000)) ;; b) b=$((b|0x2000)) ;; x) b=$((b|0x4000)) ;; y) b=$((b|0x8000)) ;;
            l[xy]=*|r[xy]=*) v=$(( ${a#*=} * 32767 / 100 )); eval "${a%%=*}=$v" ;;
            l[t]=*|r[t]=*) v=$(( ${a#*=} * 255 / 100 )); eval "${a%%=*}=$v" ;;
            *) echo "pad: unknown $a" >&2 ;;
        esac
    done
    echo "$b $lx $ly $rx $ry $lt $rt" > "$LITHTECH_PADTEST.part" && mv -f "$LITHTECH_PADTEST.part" "$LITHTECH_PADTEST"
}
WIN=""
STOPPED=""; QUIT=""
if [ -f script.txt ]; then
    while IFS= read -r line || [ -n "$line" ]; do
        line="${line%%#*}"; set -- $line
        [ $# -eq 0 ] && continue
        if [ "$1" = quit ] && ! alive; then QUIT=1; break; fi
        alive || { STOPPED="the game stopped during the script, before: $line"; break; }
        cmd=$1; shift
        case "$cmd" in
            window)
                t=${1:-120}; WIN=""
                for _ in $(seq "$t"); do
                    WIN=$(xdotool search --name '^Shogo$' 2>/dev/null | head -1)
                    [ -n "$WIN" ] && break; sleep 1
                done
                [ -z "$WIN" ] && { STOPPED="no game window after ${t}s"; break; }
                xdotool windowactivate "$WIN" 2>/dev/null; xdotool windowfocus "$WIN" 2>/dev/null
                xdotool mousemove 320 240 ;;
            wait) sleep "$1" ;;
            key)  for k in "$@"; do xdotool key --delay 100 "$k"; sleep 0.2; done ;;
            hold) xdotool keydown "$1"; sleep "$2"; xdotool keyup "$1" ;;
            down) xdotool keydown "$1" ;;
            up)   xdotool keyup "$1" ;;
            shot) import -window root "shots/$1.png" ;;
            expect) [ -s "$1" ] || { STOPPED="script: $1 was not written"; break; } ;;
            turn) st=${3:-10}; dx=$(( $1 / st )); dy=$(( $2 / st ))
                  for _ in $(seq "$st"); do xdotool mousemove_relative -- $dx $dy; sleep 0.03; done ;;
            pad)  padset "$@" ;;
            tap)  for k in "$@"; do padset "$k"; sleep 0.1; padset; sleep 0.25; done ;;
            click) for b in "$@"; do xdotool click "$b"; sleep 0.3; done ;;
            quit) for _ in $(seq "${1:-30}"); do alive || break; sleep 1; done
                  if alive; then STOPPED="script: the game did not stop after ${1:-30}s"; else QUIT=1; fi
                  break ;;
            *) STOPPED="script: unknown command $cmd"; break ;;
        esac
    done < script.txt
fi
[ -z "$STOPPED" ] && sleep "$SECS"
import -window root shot.png 2>/dev/null
if grep -q -E 'Unhandled (page fault|exception)|wine: .*(crash|exception)|stack overflow|code=c0000005' wine.log; then
    echo "CRASHED: $(grep -m1 -E 'Unhandled' wine.log)" > result.txt
elif [ -n "$QUIT" ]; then
    echo "QUIT: the game stopped when the script quit it" > result.txt
elif ! alive; then
    echo "EXITED${STOPPED:+: $STOPPED}" > result.txt
elif [ -n "$STOPPED" ]; then
    echo "EXITED: $STOPPED" > result.txt
else
    echo "ALIVE" > result.txt
fi
wineserver -k 2>/dev/null
RUNNER

export WINEPREFIX="$REPO/out/play/prefix"
# The test controller of the modern build (M-17), only for a script that
# uses it: the file is made by the script's first `pad`; Wine passes the
# variable on to the game. Else the game uses XInput (no pad here).
if [ -n "$SCRIPT" ] && grep -qE '^[[:space:]]*(pad|tap)([[:space:]]|$)' "$RUN/script.txt"; then
    export LITHTECH_PADTEST="$RUN/pad.txt"
fi
export WINEDEBUG="${PLAYTEST_WINEDEBUG:--all,+seh}"
export WINEDLLOVERRIDES="mscoree,mshtml=;winedbg.exe=d"
if [ ! -d "$WINEPREFIX" ]; then
    wineboot -i >/dev/null 2>&1; wineserver -w
fi
cd "$RUN"
if [ -n "${PLAYTEST_AUDIO:-}" ]; then
    # the game's sound output, written to audio.raw as ALSA gets it
    printf '</usr/share/alsa/alsa.conf>\npcm.!default { type file slave.pcm "null" file "%s" format "raw" }\n' \
        "$RUN/audio.raw" > asound.conf
else
    printf '</usr/share/alsa/alsa.conf>\npcm.!default { type null }\n' > asound.conf
fi
export ALSA_CONFIG_PATH="$RUN/asound.conf"
echo "== $NAME: $EXE $(tr '\n' ' ' < argv.txt)"
xvfb-run -a -s "-screen 0 ${PLAYTEST_SCREEN:-${RES_W}x${RES_H}}x24" bash runner.sh "$SECS"
cat result.txt
if [ -n "${PLAYTEST_AUDIO:-}" ]; then
    # Wine's ALSA driver writes 32-bit float samples here
    python3 - "$RUN/audio.raw" <<'PY' | tee audio.txt
import array, sys
a = array.array("f")
try:
    with open(sys.argv[1], "rb") as f:
        d = f.read()
except FileNotFoundError:
    d = b""
a.frombytes(d[:len(d) // 4 * 4])
nz = sum(1 for x in a if x != 0.0)
peak = max((abs(x) for x in a), default=0.0)
print(f"audio: {len(a)} samples, {nz} not zero, peak {peak:.3f}")
PY
fi
grep -q -E '^(ALIVE|QUIT)' result.txt
