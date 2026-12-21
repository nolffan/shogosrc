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
#   2. third-party runtime  Smacker, Miles and the Interactive Music
#                 Architecture runtime, from the retail game: licensed
#                 middleware with no source.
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
#   5. audit      every PE file in the game directory, with its origin
#                 (retailextract.py audit); the build fails if one is
#                 unaccounted for, or if a retail archive still holds one.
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
RETAIL="$(retail_dir)"
retail_verify
RELEASE="$(basename "$RETAIL")"

VARIANT="${SHOGOSRC_VARIANT:-}"
case "$VARIANT" in
    "")           OUT="${SHOGOSRC_GAME_OUT:-out/shogo-legacy-release}" ;;
    debug)        OUT="${SHOGOSRC_GAME_OUT:-out/shogo-legacy-debug}" ;;
    modern)       OUT="${SHOGOSRC_GAME_OUT:-out/shogo-modern-release}" ;;
    modern-debug) OUT="${SHOGOSRC_GAME_OUT:-out/shogo-modern-debug}" ;;
    *) echo "error: SHOGOSRC_VARIANT=$VARIANT: not debug, modern or modern-debug" >&2; exit 2 ;;
esac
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

step "1. resources -> $OUT"
python3 ext/tools/retailextract.py resources "$RETAIL" "$OUT"

step "2. third-party runtime"
python3 ext/tools/retailextract.py thirdparty "$RETAIL" "$OUT"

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
             DE_Msg.dll Launch.dll Shogo.exe)
    BUILT=()
else
    INTERIM=(DE_Msg.dll)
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
for f in "${INTERIM[@]}"; do
    if [ ! -f "$OUT/$f" ] || ! cmp -s "$RETAIL/$f" "$OUT/$f"; then
        cp "$RETAIL/$f" "$OUT/$f.part" && mv "$OUT/$f.part" "$OUT/$f"
    fi
done
[ -f "$OUT/autoexec.cfg" ] || cp "$OUT/autoexec.cfg.retail" "$OUT/autoexec.cfg"
python3 - "$OUT" "$RELEASE" "${VARIANT:-legacy}" "${#INTERIM[@]}" "${INTERIM[@]}" "${BUILT[@]}" <<'PY'
import sys
sys.path.insert(0, "ext/tools")
from retailextract import Manifest
out, release, variant, n = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4])
interim, built = sys.argv[5:5 + n], sys.argv[5 + n:]
man = Manifest(out)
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

step "done: $OUT"
echo "Start the game with Shogo.exe (under Wine: cd $OUT && wine Shogo.exe)."
