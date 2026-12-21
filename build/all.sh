#!/usr/bin/env bash
# THE build: Shogo: Mobile Armor Division in out/shogo-legacy-release/, with
# every binary that has source compiled here and the data taken from the
# retail game.
#
#   make                    (on the host: runs this in the build container)
#   build/all.sh            (inside the build container, e.g. `make shell`)
#   build/variant.sh debug|modern|modern-debug
#                           the same from a build/variant.sh tree, into
#                           out/shogo-legacy-debug/, out/shogo-modern-release/
#                           or out/shogo-modern-debug/ (`make debug`, ...).
#                           build/variant.sh runs this script in its tree,
#                           with SHOGOSRC_VARIANT set.
#
# Needs: the toolchains (ext/toolchains/), Wine (the build container has
# it), and the retail game as build/discs.py installs it from your own disc
# image and the 2.2 patch (`make retail`, build/retail.sh):
# out/retail/shogo-eu-2.2/. It only reads it.
#
# The steps, in order:
#   1. resources  the game's data from the retail game
#                 (ext/tools/retailextract.py resources, with build/retail.py's
#                 layout): the .rez archives with every binary inside them
#                 zeroed (the 1.0, 2.0 and 2.2 game DLLs in SHOGO.REZ,
#                 ShogoP.rez and SHOGOP3.REZ), the music, the joystick
#                 configurations, the Custom/ and Save/ directories, and the
#                 shipped autoexec.cfg as autoexec.cfg.retail. No binary.
#   1b. update    the files of Monolith's 2.2 patch, committed in
#                 assets/update/ (assets/README.md; build/assets.py): its
#                 archives ShogoP.rez to SHOGOP4.REZ (game DLLs inside
#                 zeroed), the joystick configurations, Miles, DE_Msg.dll
#                 and console.pcx. They replace the copies that steps 1 and
#                 2 took from the retail game, which are the same bytes:
#                 with the retail game, assets/update/ is first checked
#                 against it.
#   2. third-party runtime  Smacker, Miles and the Interactive Music
#                 Architecture runtime, from the retail game: licensed
#                 middleware with no source. (Miles comes from the 2.2
#                 patch: step 1b.)
#   3. compile    every binary that has source, by build/build.mk
#                 (build/compile.sh, or build/variant.sh for a variant):
#                 CShell.dll, Object.lto, CRes.dll, SRes.dll, ShogoSrv.exe.
#   4. assemble   the game DLLs into ShogoL.rez (ext/tools/rezpack.py). The
#                 launcher gives the engine the archives in this order:
#                 SHOGO.REZ, SOUND.REZ, the Custom directory, ShogoP.rez to
#                 ShogoP9.rez, then ShogoL.rez -- each of those only if it
#                 is there (Shogo.exe, 0x406180). A file in a later archive
#                 replaces one in an earlier archive, and the retail game has
#                 no ShogoL.rez, so the engine loads our game DLLs from it.
#                 ShogoSrv.exe goes into the root.
#                 The legacy release build: the engine (Client.exe,
#                 server.dll, the renderers, the sound and music drivers,
#                 DE_Msg.dll, Launch.dll) and the launcher (Shogo.exe) are
#                 the retail ones (INTERIM in MANIFEST.txt), until ours are
#                 byte-identical (docs/PLAN.md, packages 5 and 6).
#                 The variants (build/variant.sh) use our engine and
#                 launcher, built in their tree; only DE_Msg.dll (resources,
#                 no project yet) is the retail one. The modern build has
#                 two programs from the launcher's objects: Shogo.exe (the
#                 game directly) and ShogoLauncher.exe (docs/MODERN.md, M-1).
#                 autoexec.cfg starts as the retail one (the game rewrites
#                 it); an existing one is kept.
#                 The run scripts (build/game-scripts/): linux-run.sh,
#                 linux-server.sh and windows-run.bat.
#   5. audit      every PE file in the game directory, with its origin
#                 (retailextract.py audit); the build fails if one is
#                 unaccounted for, or if a retail archive still holds one.
#   6. package    out/<name>-private.tar.gz: the game directory as one
#                 file; out/<name>-public.tar.gz: the same without the
#                 retail game's files, with install scripts that copy
#                 them out of the player's disc image (build/package.sh,
#                 build/mkinstall.py). SHOGOSRC_PACKAGE=0 skips it.
#
# SHOGOSRC_NODISCS=1 (make NODISCS=1): without the retail game. Every
# binary is compiled as always (the launcher's art is assets/art/'s), but
# steps 1 and 2 copy no data: they write only its MANIFEST.txt rows
# (build/nodiscs.py, from build/retail-files.txt), and step 1b copies
# assets/update/ as always. The game directory is out/<name>-nodiscs/, with
# NOT-PLAYABLE.txt in it; it does not play. Its public archive,
# out/<name>-public.tar.gz, is the same as a build with the retail game
# makes. The legacy release build uses retail engine binaries of the 2.2
# patch (INTERIM), which no install script can give: it has no public
# archive.
set -e
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO"

if ! command -v wine >/dev/null 2>&1; then
    echo "error: no wine here -- run \`make\` from the repository root (it runs this" >&2
    echo "       script in the build container), or run it inside \`make shell\`." >&2
    exit 1
fi
export WINEDEBUG=-all

source build/retail.sh
NODISCS=
[ "${SHOGOSRC_NODISCS:-0}" = 1 ] && NODISCS=1
if [ -n "$NODISCS" ]; then
    RETAIL=
    RELEASE="$RETAIL_RELEASE"
else
    RETAIL="$(retail_dir)"
    retail_verify
    RELEASE="$(basename "$RETAIL")"
    # build/retail-ranges.txt (what the install scripts zero), the retail
    # art the launcher is compiled with (assets/art/) and the 2.2 patch's
    # files (assets/update/): still what the retail game gives
    echo "== build/retail-ranges.txt, assets/art/ and assets/update/ against the retail game"
    python3 build/discs.py ranges check "$RETAIL"
    python3 build/art.py check "$RETAIL"
    python3 build/assets.py check "$RETAIL"
fi

VARIANT="${SHOGOSRC_VARIANT:-}"
case "$VARIANT" in
    "")           OUT="${SHOGOSRC_GAME_OUT:-out/shogo-legacy-release}" ;;
    debug)        OUT="${SHOGOSRC_GAME_OUT:-out/shogo-legacy-debug}" ;;
    modern)       OUT="${SHOGOSRC_GAME_OUT:-out/shogo-modern-release}" ;;
    modern-debug) OUT="${SHOGOSRC_GAME_OUT:-out/shogo-modern-debug}" ;;
    *) echo "error: SHOGOSRC_VARIANT=$VARIANT: not debug, modern or modern-debug" >&2; exit 2 ;;
esac
# the archives' name: the game directory's, without -nodiscs
NAME="$(basename "$OUT")"
if [ -n "$NODISCS" ] && [ -z "${SHOGOSRC_GAME_OUT:-}" ]; then OUT="$OUT-nodiscs"; fi
NAME="${NAME%-nodiscs}"
# a variant is built only in its build/variant.sh tree (build/env.sh)
if [ -n "$VARIANT" ]; then
    case "$REPO" in
        */out/build-"$VARIANT") ;;
        *) echo "error: SHOGOSRC_VARIANT=$VARIANT: run build/variant.sh $VARIANT (make $VARIANT)" >&2; exit 2 ;;
    esac
fi
TREE="$REPO"
T0=$(date +%s)
step() { echo; echo "######## $* ($(( $(date +%s) - T0 ))s)"; }

if [ -n "$NODISCS" ]; then
    step "1. resources -> $OUT: no game data (NODISCS=1), only its MANIFEST.txt rows"
    python3 build/nodiscs.py resources "$OUT"
    step "2. third-party runtime: none (NODISCS=1), only its MANIFEST.txt rows"
    python3 build/nodiscs.py thirdparty "$OUT"
    cat > "$OUT/NOT-PLAYABLE.txt" <<'TXT'
This game directory was built without the retail game (make NODISCS=1).
Its binaries are complete, but it has no game data from the disc, and no
Smacker or Interactive Music Architecture runtime: it does not play. Its
public archive (<name>-public.tar.gz) is the one to play: unpack it, and
its install scripts copy the game's data out of your own disc image.
TXT
else
    step "1. resources -> $OUT"
    python3 ext/tools/retailextract.py resources "$RETAIL" "$OUT"
    step "2. third-party runtime"
    python3 ext/tools/retailextract.py thirdparty "$RETAIL" "$OUT"
    rm -f "$OUT/NOT-PLAYABLE.txt"
fi

step "1b. update: the 2.2 patch's files (assets/update/) -> $OUT"
python3 build/assets.py install "$OUT"

step "3. compile${VARIANT:+ ($VARIANT)}"
bash build/compile.sh all

step "4. assemble"
G="$TREE/src/Shogo/Shogo"
# The game DLLs, under the names the retail archives give them, in
# ShogoL.rez. All times are 0, so the same DLLs give the same archive.
python3 ext/tools/rezpack.py "$OUT/ShogoL.rez" \
    "$G/CRes.dll=CRES.dll" "$G/CShell.dll=CSHELL.dll" \
    "$G/Object.lto=OBJECT.lto" "$G/SRes.dll=SRES.dll"
cp "$TREE/src/Shogo/ShogoServ/Release/ShogoSrv.exe" "$OUT/ShogoSrv.exe.part"
mv "$OUT/ShogoSrv.exe.part" "$OUT/ShogoSrv.exe"
# The engine and the launcher: in the legacy release build the retail ones
# (INTERIM); in a variant ours, <built output>=<name in the game directory>.
if [ -z "$VARIANT" ]; then
    INTERIM=(Client.exe server.dll d3d.ren soft.ren SoftSnd.dll cdaudio.dll ima.dll
             Launch.dll Shogo.exe)
    BUILT=()
else
    # (DE_Msg.dll, which has no project yet, is the 2.2 patch's: step 1b)
    INTERIM=()
    BUILT=(src/engine/client/Release/Client.exe=Client.exe
           src/engine/server/Release/server.dll=server.dll
           src/engine/d3d/Release/d3d.ren=d3d.ren
           src/engine/soft/Release/soft.ren=soft.ren
           src/engine/softsnd/Release/SoftSnd.dll=SoftSnd.dll
           src/engine/cdaudio/Release/cdaudio.dll=cdaudio.dll
           src/engine/ima/Release/ima.dll=ima.dll
           src/engine/launch/Release/Launch.dll=Launch.dll
           src/Shogo/Launcher/Release/Shogo.exe=Shogo.exe)
    case "$VARIANT" in modern*)
        BUILT+=(src/Shogo/Launcher/Release/ShogoLauncher.exe=ShogoLauncher.exe) ;;
    esac
fi
for b in "${BUILT[@]}"; do
    src="${b%%=*}"; f="${b#*=}"
    if [ ! -f "$OUT/$f" ] || ! cmp -s "$TREE/$src" "$OUT/$f"; then
        cp "$TREE/$src" "$OUT/$f.part" && mv "$OUT/$f.part" "$OUT/$f"
    fi
done
# (without the retail game: only their MANIFEST.txt rows)
for f in "${INTERIM[@]}"; do
    [ -z "$NODISCS" ] || continue
    if [ ! -f "$OUT/$f" ] || ! cmp -s "$RETAIL/$f" "$OUT/$f"; then
        cp "$RETAIL/$f" "$OUT/$f.part" && mv "$OUT/$f.part" "$OUT/$f"
    fi
done
[ -n "$NODISCS" ] || [ -f "$OUT/autoexec.cfg" ] || cp "$OUT/autoexec.cfg.retail" "$OUT/autoexec.cfg"
mkdir -p "$OUT/Custom" "$OUT/Save"
# linux-run.sh: start the game with the host's Wine; linux-server.sh: the
# dedicated server, ShogoSrv.exe; windows-run.bat: the game on Windows, as
# the launcher starts it (usage in their headers; build/game-scripts/). The
# legacy launcher reads the retail setup's registry values, which the
# Linux script writes; the modern build's programs need none, so its
# copies are marked modern.
MODERN=0
case "$VARIANT" in modern*) MODERN=1 ;; esac
for sc in linux-run.sh linux-server.sh; do
    sed -e "s|@MODERN@|$MODERN|g" "build/game-scripts/$sc" > "$OUT/$sc.part"
    chmod +x "$OUT/$sc.part" && mv "$OUT/$sc.part" "$OUT/$sc"
done
sed -e "s|@MODERN@|$MODERN|g" -e 's/$/\r/' build/game-scripts/windows-run.bat > "$OUT/windows-run.bat"   # (CRLF)
python3 - "$OUT" "$RELEASE" "${VARIANT:-legacy}" "${#INTERIM[@]}" "${INTERIM[@]}" "${BUILT[@]}" <<'PY'
import sys
sys.path.insert(0, "ext/tools")
from retailextract import Manifest
out, release, variant, n = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
interim, built = sys.argv[5:5 + n], sys.argv[5 + n:]
man = Manifest(out)
for f in ("linux-run.sh", "linux-server.sh", "windows-run.bat"):
    man.add(f, f"ours build/game-scripts/{f}")
man.add("ShogoL.rez", f"built ({variant}) src/Shogo/Shogo/: CShell.dll, Object.lto, CRes.dll, SRes.dll")
man.add("ShogoSrv.exe", f"built ({variant}) src/Shogo/ShogoServ/Release/ShogoSrv.exe")
for b in built:
    src, f = b.split("=", 1)
    man.add(f, f"built ({variant}) {src}")
for f in interim:
    man.add(f, f"INTERIM {release}:{f} (no source yet)")
man.add("autoexec.cfg", f"data {release}:autoexec.cfg (the game rewrites it)")
man.save()
PY

step "5. audit"
python3 ext/tools/retailextract.py audit "$OUT"

# (SHOGOSRC_PACKAGE=0 skips it: build/variant.sh packages its game
# directory itself, once the symbols are in)
if [ "${SHOGOSRC_PACKAGE:-1}" = 1 ]; then
    step "6. package: $OUT -> $(dirname "$OUT")/$NAME-private.tar.gz, -public.tar.gz"
    bash "$REPO/build/package.sh" "$OUT" "$NAME"
fi

if [ -n "$NODISCS" ]; then
    step "done: $OUT -- built without the retail game: it does not play (its public archive, if it has one, does)"
else
    step "done: $OUT"
    echo "Start the game with $OUT/linux-run.sh (Wine), or windows-run.bat on Windows."
fi
