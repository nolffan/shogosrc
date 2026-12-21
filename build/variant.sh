#!/usr/bin/env bash
# The game built from the same source with project defines that the
# release build never has. It is never for measuring: progress is scored
# only on the release build (`make`, `make progress`).
#
#   build/variant.sh debug         make debug          -> out/shogo-legacy-debug/
#   build/variant.sh modern        make modern         -> out/shogo-modern-release/
#   build/variant.sh modern-debug  make modern-debug   -> out/shogo-modern-debug/
#
# (on the host the make targets run this in the build container; in
# `make shell` run it directly). The result is a game directory like
# out/shogo-legacy-release/ (build/all.sh), packaged as
# out/<name>-private.tar.gz and out/<name>-public.tar.gz (build/package.sh).
#
# Each variant sets two pairs of defines. The game code (src/Shogo/) tests
# SHOGOSRC_DEBUG and SHOGOSRC_MODERN. The engine and Monolith's libraries
# (src/engine/, src/lithshared/), which blood2src shares, test
# LITHTECH_DEBUG and LITHTECH_MODERN. A variant always sets the two
# defines of a pair together.
#
#   debug    SHOGOSRC_DEBUG, LITHTECH_DEBUG and symbols, to find out why
#            something goes wrong. Compile + /Z7 /Oy- /D SHOGOSRC_DEBUG
#            /D LITHTECH_DEBUG (debug information, and frame pointers, so
#            that a backtrace can walk the stack; every other flag, the
#            optimisation too, is the release one); resource scripts + /d
#            SHOGOSRC_DEBUG /d LITHTECH_DEBUG; link + /DEBUG /OPT:REF
#            /INCREMENTAL:NO. The .pdb and .map of each built binary go
#            beside it in the game directory.
#   modern   SHOGOSRC_MODERN and LITHTECH_MODERN: the modern build's fixes
#            and features (docs/MODERN.md). Compile + /D SHOGOSRC_MODERN
#            /D LITHTECH_MODERN, resource scripts + /d SHOGOSRC_MODERN
#            /d LITHTECH_MODERN. In place of RAD's Miles and Smacker, the
#            open ones (build/ext.sh, into out/ext/): OpenMiles for Miles,
#            our Smacker player on FFmpeg for Smacker.
#   modern-debug   both.
#
# The flags reach every compile and link through build/env.sh's
# SHOGOSRC_CFLAGS / SHOGOSRC_LDFLAGS / SHOGOSRC_RCFLAGS. These are empty
# for every release command, and build/env.sh refuses them outside the
# trees this script makes, so they cannot reach the release build by
# accident.
#
# It never touches the release build. The source is copied (without build
# outputs) into out/build-<variant>/ and built there by the same
# build/all.sh, so src/ -- what `make progress` scores -- and
# out/shogo-legacy-release/ stay as they were. The copy keeps its build
# outputs from one run to the next, and only changed sources are written
# again, so a rebuild does only what changed.
set -e
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO"

VARIANT="${1:-}"
case "$VARIANT" in
    debug)        CFLAGS="/Z7 /Oy- /D SHOGOSRC_DEBUG /D LITHTECH_DEBUG"
                  LDFLAGS="/DEBUG /OPT:REF /INCREMENTAL:NO"
                  RCFLAGS="/d SHOGOSRC_DEBUG /d LITHTECH_DEBUG" ;;
    modern)       CFLAGS="/D SHOGOSRC_MODERN /D LITHTECH_MODERN"
                  LDFLAGS=""
                  RCFLAGS="/d SHOGOSRC_MODERN /d LITHTECH_MODERN" ;;
    modern-debug) CFLAGS="/Z7 /Oy- /D SHOGOSRC_DEBUG /D LITHTECH_DEBUG /D SHOGOSRC_MODERN /D LITHTECH_MODERN"
                  LDFLAGS="/DEBUG /OPT:REF /INCREMENTAL:NO"
                  RCFLAGS="/d SHOGOSRC_DEBUG /d LITHTECH_DEBUG /d SHOGOSRC_MODERN /d LITHTECH_MODERN" ;;
    *) echo "usage: build/variant.sh debug|modern|modern-debug" >&2; exit 2 ;;
esac
# the game directory it builds: out/shogo-<legacy|modern>-<release|debug>/
case "$VARIANT" in
    debug)        NAME=shogo-legacy-debug ;;
    modern)       NAME=shogo-modern-release ;;
    modern-debug) NAME=shogo-modern-debug ;;
esac

if ! command -v wine >/dev/null 2>&1; then
    echo "error: no wine here -- run \`make $VARIANT\` from the repository root, or" >&2
    echo "       run this inside \`make shell\`." >&2
    exit 1
fi

TREE="$REPO/out/build-$VARIANT"
echo "== $VARIANT tree: src/ build/ ext/tools/ -> out/build-$VARIANT/ (sources only; its outputs kept)"
mkdir -p "$TREE/ext"
source build/env.sh   # RELEASESRC_* for releasesrc.py
python3 ext/tools/releasesrc.py mirror "$REPO/src" "$TREE/src"
rm -rf "$TREE/build" "$TREE/ext/tools"
tar -C "$REPO" -cf - --exclude='__pycache__' --exclude=.git build ext/tools | tar -C "$TREE" -xf -
# the compilers, the scoreboard's files (build/build.mk reads none of them,
# but the tree is the checkout's shape), and assets/: the retail art the
# launcher is compiled with, and the 2.2 patch's data (assets/README.md)
[ -L "$TREE/ext/toolchains" ] || ln -s ../../../ext/toolchains "$TREE/ext/toolchains"
[ -L "$TREE/progress" ] || ln -s ../../progress "$TREE/progress"
[ -L "$TREE/assets" ] || ln -s ../../assets "$TREE/assets"
# and the modern build's open-source middleware (build/ext.sh), built once
# into out/ext/ for both modern variants
case "$VARIANT" in modern*)
    for d in openmiles ffmpeg; do
        [ -L "$TREE/ext/$d" ] || ln -s "../../../ext/$d" "$TREE/ext/$d"
    done
    rm -rf "$TREE/ext/patches"
    [ ! -d ext/patches ] || tar -C "$REPO" -cf - ext/patches | tar -C "$TREE" -xf -
    export SHOGOSRC_EXT_OUT="$REPO/out/ext" ;;
esac

# the retail game is the checkout's (build/retail.sh)
source build/retail.sh
export SHOGOSRC_RETAIL="$(retail_root)"
export SHOGOSRC_CFLAGS="$CFLAGS"
export SHOGOSRC_LDFLAGS="$LDFLAGS"
export SHOGOSRC_RCFLAGS="$RCFLAGS"
export SHOGOSRC_VARIANT="$VARIANT"
# (SHOGOSRC_NODISCS=1, make NODISCS=1: without the retail game, into
# out/<name>-nodiscs/, which does not play: build/all.sh)
GAMEDIR="out/$NAME"
[ "${SHOGOSRC_NODISCS:-0}" != 1 ] || GAMEDIR="out/$NAME-nodiscs"
export SHOGOSRC_GAME_OUT="$REPO/$GAMEDIR"
SHOGOSRC_PACKAGE=0 bash "$TREE/build/all.sh"

case "$VARIANT" in *debug)
    echo
    echo "== symbols: each built binary's .pdb (and .map) beside it in $GAMEDIR/"
    # MANIFEST.txt has `built (<variant>) <source>\t<installed path>` for
    # each binary of ours that is not in an archive; its .pdb is the link
    # output's name with .pdb, and the debugger looks for it by that name
    # in the binary's own directory.
    grep '^built ([a-z-]*) src/[^:]*\.\(exe\|dll\|ren\)	' "$SHOGOSRC_GAME_OUT/MANIFEST.txt" | sort -u |
    while IFS=$'\t' read -r src dest; do
        src="${src#built (*) }"
        for x in pdb map; do
            f="$TREE/${src%.*}.$x"
            if [ -f "$f" ]; then
                cp "$f" "$SHOGOSRC_GAME_OUT/${dest%.*}.$x"
                echo "   ${dest%.*}.$x"
            fi
        done
    done ;;
esac
# Last, the game directory as out/<name>-private.tar.gz and
# -public.tar.gz (build/package.sh), with the symbols
echo
echo "== package: $GAMEDIR/ -> out/$NAME-private.tar.gz, -public.tar.gz"
bash "$REPO/build/package.sh" "$SHOGOSRC_GAME_OUT" "$NAME"
echo "== done: $GAMEDIR/"
