#!/usr/bin/env bash
# The game directory as one file, to copy to the machine that plays it:
#
#   build/package.sh out/shogo-<legacy|modern>-<release|debug>[-nodiscs] [<name>]
#
# writes two archives, each unpacking to <name>/ (by default the game
# directory's own name):
#
#   out/<name>-private.tar.gz   the whole directory, the retail game's data
#                               included: for your own machines, and anyone
#                               developing on the build
#   out/<name>-public.tar.gz    the same without anything that came from the
#                               retail game (MANIFEST.txt's `data`, `INTERIM`
#                               and `THIRD-PARTY` files), which its
#                               linux-install.sh / windows-install.bat /
#                               mac-install.command copy
#                               out of the player's own disc images
#                               (build/mkinstall.py, from build/retail-files.txt
#                               and build/retail-ranges.txt: no disc image is
#                               needed to make it): the one to give to other
#                               people. Its SHA256SUMS lists every file of the
#                               archive (our files only), thus `sha256sum -c
#                               SHA256SUMS` passes right after unpacking. Its
#                               RETAIL.sha256 lists the retail files the
#                               player provides, as the scripts' --prepare
#                               leaves them, but those that are different
#                               on the Europe disc and on the USA disc:
#                               RETAIL-Europe.sha256 and RETAIL-USA.sha256
#                               list these. The scripts' --verify, or
#                               `sha256sum -c RETAIL.sha256
#                               RETAIL-<disc>.sha256`, checks them
#                               (docs/INSTALL.md).
#
# The input is any game directory that build/all.sh made (CI gives it the
# one it built). SHOGOSRC_ARCHIVES (default "private public") says which to
# write; with "public" alone the private one is not made.
#
# A game directory built without the retail game (it has NOT-PLAYABLE.txt)
# has no private archive: it is skipped, or an error if SHOGOSRC_ARCHIVES
# asks for it. Its public archive is the same as one built with the retail
# game (NOT-PLAYABLE.txt is left out of it).
#
# build/all.sh runs it for the release build (step 6) and build/variant.sh
# for each variant.
#
# The legacy release build still runs the retail engine binaries of the 2.2
# patch (`INTERIM <release>:` rows in MANIFEST.txt: build/all.sh), which no
# install script can take from the disc and the public archive must not
# hold: it has no public archive (skipped, with a message).
#
# Links are stored as the files they point to (-h). Each archive is a fresh
# install, whatever has been played in the directory: no saves (an empty
# Save/), no logs, no server configurations, no launcher.ini (the modern
# launcher's settings), autoexec.cfg as the shipped one
# (autoexec.cfg.retail), and none of the per-machine state the game's run
# scripts create; the public one has no autoexec.cfg, which its install
# scripts write. Each is written beside and renamed into place, so
# a failed run never leaves a truncated one.
set -e
OUT="${1:?usage: build/package.sh <game directory> [<name>]}"
OUT="${OUT%/}"
DIR="$(basename "$OUT")"
NAME="${2:-$DIR}"
PARENT="$(dirname "$OUT")"
PKG="$PARENT/$NAME-private.tar.gz"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ARCHIVES=" ${SHOGOSRC_ARCHIVES:-private public} "
NODISCS=
[ -f "$OUT/NOT-PLAYABLE.txt" ] && NODISCS=1
[ -f "$OUT/MANIFEST.txt" ] || { echo "package.sh: $OUT has no MANIFEST.txt: not a game directory that build/all.sh made" >&2; exit 1; }

# The fresh files, staged beside the directory and renamed into it.
STAGE=".pkg-$NAME"
rm -rf "$PARENT/$STAGE"
mkdir -p "$PARENT/$STAGE"
trap 'rm -rf "$PARENT/$STAGE"' EXIT
# <DIR>/... is <NAME>/... in the archives, and so is the stage
NAMES=(--transform="s|^$STAGE/|$NAME/|")
[ "$DIR" = "$NAME" ] || NAMES+=(--transform="s|^$DIR/|$NAME/|" --transform="s|^$DIR\$|$NAME|")

# what neither archive holds
EXCLUDE=(--exclude="$DIR/Save/*" --exclude="$DIR/autoexec.cfg"
         --exclude="$DIR/NOT-PLAYABLE.txt" --exclude='*.log' --exclude='*.part'
         --exclude="$DIR/ShogoSrv.cfg" --exclude="$DIR/shogosrv.cfg"
         --exclude="$DIR/launcher.ini")

if [[ $ARCHIVES == *" private "* ]] && [ -n "$NODISCS" ]; then
    if [ -n "${SHOGOSRC_ARCHIVES:-}" ]; then
        echo "   $PKG: $OUT was built without the retail game, but SHOGOSRC_ARCHIVES asks for it" >&2
        exit 1
    fi
    echo "   $PKG: skipped (built without the retail game)"
elif [[ $ARCHIVES == *" private "* ]]; then
    cp "$OUT/autoexec.cfg.retail" "$PARENT/$STAGE/autoexec.cfg"
    tar -C "$PARENT" -h -cf - "${EXCLUDE[@]}" \
        "${NAMES[@]}" \
        "$DIR" "$STAGE/autoexec.cfg" |
        gzip -6 > "$PKG.part"
    mv "$PKG.part" "$PKG"
    echo "   $PKG: $(du -h "$PKG" | cut -f1) (unpacks to $NAME/)"
fi
[[ $ARCHIVES == *" public "* ]] || exit 0
if grep -q "^INTERIM [^ :]*:" "$OUT/MANIFEST.txt"; then
    echo "   $PARENT/$NAME-public.tar.gz: none (the game directory has retail engine binaries of the 2.2 patch, INTERIM: no install script can give them)"
    exit 0
fi

# The public archive: the install scripts beside the rest, the retail files
# left out.
PUB="$PARENT/$NAME-public.tar.gz"
python3 "$HERE/mkinstall.py" "$OUT" "$PARENT/$STAGE"
sed "s|^|$DIR/|" "$PARENT/$STAGE/disc-files.txt" > "$PARENT/$STAGE/exclude.txt"
# RETAIL-<disc>.sha256: the retail files that are different on the Europe
# disc and on the USA disc
REGION_SUMS=()
for f in "$PARENT/$STAGE"/RETAIL-*.sha256; do
    [ -f "$f" ] && REGION_SUMS+=("$STAGE/$(basename "$f")")
done
tar -C "$PARENT" -h -cf "$PARENT/$STAGE/public.tar" "${EXCLUDE[@]}" \
    --anchored --no-wildcards --exclude-from="$PARENT/$STAGE/exclude.txt" \
    "${NAMES[@]}" \
    "$DIR" "$STAGE/linux-install.sh" "$STAGE/windows-install.bat" \
    "$STAGE/mac-install.command" "$STAGE/RETAIL.sha256" "${REGION_SUMS[@]}"
# Last, SHA256SUMS: every file of the archive (our files: none from the
# discs). `sha256sum -c SHA256SUMS` in the unpacked directory checks them.
python3 - "$PARENT/$STAGE/public.tar" > "$PARENT/$STAGE/SHA256SUMS" <<'PY'
import hashlib, sys, tarfile
lines = []
with tarfile.open(sys.argv[1]) as t:
    for m in t:
        rel = m.name.split("/", 1)[1] if "/" in m.name else ""
        if m.isfile() and rel:
            lines.append(f"{hashlib.sha256(t.extractfile(m).read()).hexdigest()}  {rel}")
names = [l[66:] for l in lines]
if len(set(n.lower() for n in names)) != len(names):
    sys.exit("package.sh: a file twice in SHA256SUMS")
for l in sorted(lines, key=lambda l: l[66:].lower()):
    sys.stdout.write(l + "\n")
PY
tar -C "$PARENT" -rf "$PARENT/$STAGE/public.tar" --transform="s|^$STAGE/|$NAME/|" "$STAGE/SHA256SUMS"
gzip -6 < "$PARENT/$STAGE/public.tar" > "$PUB.part"
mv "$PUB.part" "$PUB"
echo "   $PUB: $(du -h "$PUB" | cut -f1) (unpacks to $NAME/; its data from the discs)"
