#!/usr/bin/env bash
# linux-install.sh -- install the game data from your Shogo disc.
#
#   ./linux-install.sh <disc image>
#   ./linux-install.sh                 (finds it in this directory or the
#                                       one above it)
#   ./linux-install.sh --prepare       (prepares the retail files that you
#                                       copied here yourself)
#   ./linux-install.sh --verify        (checks the retail files here)
#
# The image is the disc of Shogo: Mobile Armor Division, the Europe disc or
# the USA disc, as any of
#
#   .iso   a plain image (2048-byte sectors), e.g. your own rip
#   .bin   a raw image (2352-byte sectors), e.g. the redump dump, or its .cue
#   .zip   a .zip that holds the .bin (and its .cue), e.g. redump's
#
# The files of Monolith's 2.2 patch (its archives, Miles, the joystick
# configurations) are in this archive already: you need no patch. A .bin,
# .cue or .zip is first converted to a temporary .iso in this directory
# (0.7 GB, removed at the end). The script checks the image's SHA-256, then
# copies the game's data out of it into this directory -- the .rez
# archives SHOGO.REZ and SOUND.REZ, the music, the settings files, and
# Smacker and the music runtime -- and checks every file it writes. Then it
# does what --prepare and --verify do. Nothing is installed or run from the
# disc, and nothing else is changed. It can be run again: a file already
# in place is checked and kept. Then play with ./linux-run.sh.
#
# --prepare: in the retail .rez archives here, write zeros over the retail
# game DLLs (the game DLLs here are built from source). It reads the
# directory of each archive and finds the DLLs by name, thus it works on
# the archives of any edition. It also makes the settings (autoexec.cfg)
# from the shipped ones (autoexec.cfg.retail), if they are not there. A
# prepared file stays as it is. Use it after you copy the retail files from
# an installed game (docs/INSTALL.md, "Manual install").
#
# --verify: check each retail file here against RETAIL.sha256, and show
# each file as OK, MISSING or DIFFERENT. The files that are different on
# the two discs (SHOGO.REZ, logo.smk) are in RETAIL-Europe.sha256 and
# RETAIL-USA.sha256: all the files of one of them must be OK. The exit
# status is 0 only if each file is OK. It needs no disc image.
#
# The setup of the disc copies whole folders: each file is on the disc in
# one piece. The script needs bash, python3, sha256sum, stat and sed (GNU
# coreutils; a Steam Deck has them all). --prepare needs python3, --verify
# sha256sum. The list of files, at the end of this script, says for each
# one which bytes of the image it is made of (build/mkinstall.py).
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SELF="$HERE/$(basename "${BASH_SOURCE[0]}")"
ME=linux-install.sh

MODE=install
case "${1:-}" in
--prepare) MODE=prepare; shift ;;
--verify)  MODE=verify; shift ;;
-h|--help) sed -n '2,9p' "$SELF" | sed 's/^# \{0,1\}//'; exit 0 ;;
-*)        echo "$ME: $1: not an option (--prepare, --verify, or the disc image)" >&2; exit 2 ;;
esac
if [ "$MODE" != install ] && [ $# -gt 0 ]; then
    echo "$ME: --$MODE takes no arguments" >&2
    exit 2
fi
case $MODE in
install) TOOLS="python3 sha256sum stat sed" ;;
prepare) TOOLS="python3" ;;
verify)  TOOLS="sha256sum" ;;
esac
for t in $TOOLS; do
    command -v "$t" >/dev/null || { echo "$ME: needs $t" >&2; exit 1; }
done

data() { sed -n '/^__SHOGO_INSTALL_DATA__$/,$p' "$SELF" | tail -n +2; }

# prepare: --prepare (the list's P and O lines). python3 reads the
# directory of each archive: a REZ archive (RezMgr, version 1) has a header
# (127 bytes of text, then the version, the position and the size of its
# root directory), and each directory is a list of entries: a directory
# (type 1, its position, size and time, its name) or a resource (type 0,
# its position, size, time, ID, type, number of keys, its name, its
# comment, its keys). The extension of a resource's name is its type,
# reversed ("LLD" is .dll). It writes zeros over the data of the named
# resources, in a copy that then replaces the archive.
prepare() {
    python3 - "$SELF" "$HERE" <<'PY'
import os, shutil, struct, sys
self_path, here = sys.argv[1], sys.argv[2]
text = open(self_path, "rb").read().decode("latin-1")
marker = "\n__SHOGO_INSTALL_DATA__\n"
lines = text[text.index(marker) + len(marker):].splitlines()
CHUNK = 1 << 20

def entries(f):
    """{lower-case name: (name, offset, size)} of each resource."""
    f.seek(0, 2)
    end = f.tell()
    f.seek(0)
    head = f.read(139)
    if len(head) < 139 or b"RezMgr" not in head[:127]:
        raise ValueError("not a REZ archive")
    version, root, rsize = struct.unpack_from("<3I", head, 127)
    if version != 1:
        raise ValueError(f"REZ version {version}, not 1")
    out, todo, seen = {}, [(root, rsize, "")], set()
    def cstr(data, off):
        z = data.index(b"\0", off)
        return data[off:z].decode("latin-1"), z + 1
    try:
        while todo:
            pos, size, prefix = todo.pop()
            if size == 0:          # an empty directory
                continue
            if pos + size > end or (pos, size) in seen:
                raise ValueError("a damaged directory")
            seen.add((pos, size))
            f.seek(pos)
            data = f.read(size)
            off = 0
            while off < size:
                kind, = struct.unpack_from("<I", data, off)
                if kind == 1:
                    dpos, dsize, _t = struct.unpack_from("<3I", data, off + 4)
                    name, off = cstr(data, off + 16)
                    todo.append((dpos, dsize, f"{prefix}{name}/"))
                elif kind == 0:
                    rpos, rlen, _t, _id, rtype, nkeys = struct.unpack_from("<6I", data, off + 4)
                    name, off = cstr(data, off + 28)
                    _desc, off = cstr(data, off)
                    off += 4 * nkeys
                    ext = struct.pack("<I", rtype).rstrip(b"\0")[::-1].decode("latin-1").lower()
                    full = f"{prefix}{name}" + (f".{ext}" if ext else "")
                    if rpos + rlen > end:
                        raise ValueError(f"{full} goes past the end")
                    out[full.lower()] = (full, rpos, rlen)
                else:
                    raise ValueError("a damaged directory")
    except (struct.error, ValueError, UnicodeDecodeError) as e:
        raise ValueError(f"a damaged directory ({e})")
    return out

def zeros(f, pos, n):
    f.seek(pos)
    while n:
        b = f.read(min(n, CHUNK))
        if b.count(0) != len(b):
            return False
        n -= len(b)
    return True

bad, done = 0, set()
for l in lines:
    p = l.split(" ")
    if p[0] == "P" and p[1] not in done:  # (one P line for each variant)
        done.add(p[1])
        name, names = p[1], p[4:]
        path = os.path.join(here, name)
        if not os.path.isfile(path):
            print(f"{name}: not here (skipped)")
            continue
        try:
            with open(path, "rb") as f:
                ents = entries(f)
                lack = [n for n in names if n.lower() not in ents]
                hits = [ents[n.lower()] for n in names if n.lower() in ents]
                todo = [h for h in hits if not zeros(f, h[1], h[2])]
        except (OSError, ValueError) as e:
            print(f"{name}: {e}", file=sys.stderr)
            bad += 1
            continue
        if lack:
            print(f"{name}: it has no {', '.join(lack)}: not an archive this script knows",
                  file=sys.stderr)
            bad += 1
            continue
        if not todo:
            print(f"{name}: prepared")
            continue
        part = path + ".part"
        shutil.copyfile(path, part)
        with open(part, "r+b") as f:
            for _n, pos, n in todo:
                f.seek(pos)
                while n:
                    k = min(n, CHUNK)
                    f.write(bytes(k))
                    n -= k
        os.replace(part, path)
        print(f"{name}: zeroed {', '.join(h[0] for h in todo)}")
    elif p[0] == "O":
        live, src = os.path.join(here, p[1]), os.path.join(here, p[2])
        if os.path.exists(live) or not os.path.isfile(src):
            continue
        os.makedirs(os.path.dirname(live), exist_ok=True)
        shutil.copyfile(src, live + ".part")
        os.replace(live + ".part", live)
        print(f"{p[1]}: made from {p[2]}")
os.makedirs(os.path.join(here, "Save"), exist_ok=True)
sys.exit(1 if bad else 0)
PY
}

# verify: --verify. RETAIL.sha256 lists the retail files, but the files
# that are different on the Europe disc and on the USA disc:
# RETAIL-<disc>.sha256 lists those, as each disc gives them. The first of
# these lists whose files are all OK is the one shown; if none is, the
# first is shown.
declare -A GOT
# check <list> <show>: the counts of a list's files in OK, MISS and DIFF
check() {
    local sum path
    OK=0 MISS=0 DIFF=0
    while read -r sum path; do
        path=${path%$'\r'}
        path=${path#\*}
        [ -n "$path" ] || continue
        if [ ! -f "$HERE/$path" ]; then
            [ "$2" = 0 ] || echo "  MISSING    $path"
            MISS=$((MISS + 1))
            continue
        fi
        if [ -z "${GOT[$path]:-}" ]; then
            GOT[$path]=$(sha256sum < "$HERE/$path")
            GOT[$path]=${GOT[$path]%% *}
        fi
        if [ "${GOT[$path]}" = "$sum" ]; then
            [ "$2" = 0 ] || echo "  OK         $path"
            OK=$((OK + 1))
        else
            [ "$2" = 0 ] || echo "  DIFFERENT  $path"
            DIFF=$((DIFF + 1))
        fi
    done < "$1"
}

verify() {
    local ok miss diff list show= name
    if [ ! -f "$HERE/RETAIL.sha256" ]; then
        echo "$ME: RETAIL.sha256 is not here" >&2
        return 1
    fi
    echo "RETAIL.sha256:"
    check "$HERE/RETAIL.sha256" 1
    ok=$OK miss=$MISS diff=$DIFF
    for list in "$HERE"/RETAIL-*.sha256; do
        [ -f "$list" ] || continue
        [ -n "$show" ] || show=$list
        check "$list" 0
        if [ $((MISS + DIFF)) -eq 0 ]; then show=$list; break; fi
    done
    if [ -n "$show" ]; then
        name=$(basename "$show" .sha256)
        echo "$(basename "$show") (the files of the ${name#RETAIL-} disc):"
        check "$show" 1
        ok=$((ok + OK)) miss=$((miss + MISS)) diff=$((diff + DIFF))
    fi
    echo "verify: $ok OK, $miss MISSING, $diff DIFFERENT"
    if [ $((miss + diff)) -ne 0 ]; then
        echo "Some retail files are not correct. docs/INSTALL.md (\"Manual install\") tells what to do." >&2
        return 1
    fi
    echo "verify: all the retail files are correct."
}

case $MODE in
prepare) prepare; exit ;;
verify)  verify; exit ;;
esac

# The images: their sizes and checksums, and the sets the game installs
# from, from the list.
declare -A SIZE SHA NAME RAW HAVE
SETS=()
while read -r tag id size sha name; do
    case "$tag" in
    D)   SIZE[$id]=$size; SHA[$id]=$sha; NAME[$id]=$name ;;
    R)   RAW[$id]=$size ;;
    S)   SETS+=("$id $size $sha $name") ;;   # name, then its images
    esac
done < <(data)

# complete: is there a set every image of which is found?
complete() {
    local s i ok
    for s in "${SETS[@]}"; do
        ok=1
        for i in ${s#* }; do [ -n "${HAVE[$i]:-}" ] || ok=0; done
        [ $ok = 0 ] || return 0
    done
    return 1
}

# Converted images, removed however the script ends.
TEMPS=()
cleanup() { [ ${#TEMPS[@]} -eq 0 ] || rm -f "${TEMPS[@]}"; }
trap cleanup EXIT

# raw <cmd> <file> [out]: a redump image's raw (2352-byte sector) data.
#   raw size <.bin|.zip>          its size (a .zip's one .bin)
#   raw iso  <.bin|.zip> <out>    the 2048 bytes of user data of each sector
#                                 (after the 16-byte sync and header, and
#                                 on a MODE2 track its 8-byte subheader)
raw() {
    python3 - "$@" <<'PY'
import sys, zipfile
cmd, src = sys.argv[1], sys.argv[2]
try:
    z = zipfile.ZipFile(src) if zipfile.is_zipfile(src) else None
except (zipfile.BadZipFile, OSError):    # not a disc: matches no size
    z = None
    if src.lower().endswith(".zip"):
        print(0)
        sys.exit(0)
if z:
    bins = [i for i in z.infolist() if i.filename.lower().endswith(".bin")]
    if len(bins) != 1:                    # not a disc: matches no size
        print(0)
        sys.exit(0)
    size, f = bins[0].file_size, (z.open(bins[0]) if cmd == "iso" else None)
else:
    import os
    size, f = os.path.getsize(src), (open(src, "rb") if cmd == "iso" else None)
if cmd == "size":
    print(size)
    sys.exit(0)
S, B, k = 2352, 512, None
with open(sys.argv[3], "wb") as out:
    while True:
        buf = f.read(S * B)
        if not buf:
            break
        while len(buf) % S:               # a zip stream can read short
            more = f.read(S - len(buf) % S)
            if not more:
                sys.exit(f"linux-install.sh: {src}: not whole 2352-byte sectors")
            buf += more
        # the user data: after the 16-byte sync and header (MODE1: Shogo's
        # disc), or also the 8-byte subheader of MODE2 (form 1), the
        # track's mode as its first sector's header gives it
        if k is None:
            k = 24 if buf[15] == 2 else 16
        out.write(b"".join(buf[i + k:i + k + 2048] for i in range(0, len(buf), S)))
PY
}

# take <file> <label>: which image a file is, if any (by size, then SHA-256)
take() {
    local f=$1 label=$2 size id sum=
    size=$(stat -L -c %s "$f")
    for id in "${!SIZE[@]}"; do
        [ -z "${HAVE[$id]:-}" ] && [ "$size" = "${SIZE[$id]}" ] || continue
        if [ -z "$sum" ]; then
            echo "checking $label ..."
            sum=$(sha256sum < "$f" | cut -d' ' -f1)
        fi
        if [ "$sum" = "${SHA[$id]}" ]; then
            HAVE[$id]=$f
            echo "  ${NAME[$id]}"
            return 0
        fi
    done
    [ -z "$sum" ] || echo "  the size of an image, but not its contents (a bad copy?)"
    return 1
}

CANDIDATES=("$@")
if [ ${#CANDIDATES[@]} -eq 0 ]; then
    # .iso first: one is used as it is, the others need converting.
    shopt -s nullglob nocaseglob
    CANDIDATES=("$HERE"/*.iso "$HERE"/../*.iso
                "$HERE"/*.bin "$HERE"/../*.bin "$HERE"/*.zip "$HERE"/../*.zip)
    shopt -u nullglob nocaseglob
fi
for f in "${CANDIDATES[@]}"; do
    complete && break
    [ -f "$f" ] || { echo "$ME: $f: no such file" >&2; exit 1; }
    label=$(basename "$f")
    case "${f,,}" in
    *.cue)
        bin=$(sed -n 's/^[[:space:]]*FILE[[:space:]]*"\(.*\)"[[:space:]].*/\1/p' "$f" | head -1)
        grep -qi 'TRACK[[:space:]]*01[[:space:]]*MODE[12]/2352' "$f" && [ -n "$bin" ] || {
            echo "  $label: not a one-track MODE1/2352 or MODE2/2352 cue sheet; skipped"; continue; }
        f="$(dirname "$f")/$bin"
        [ -f "$f" ] || { echo "$ME: $label names $bin, which is not beside it" >&2; exit 1; }
        ;& # on as the .bin
    *.bin|*.zip)
        size=$(raw size "$f")
        for id in "${!RAW[@]}"; do
            [ -z "${HAVE[$id]:-}" ] && [ "$size" = "${RAW[$id]}" ] || continue
            tmp="$HERE/.disc-${#TEMPS[@]}.iso.part"
            TEMPS+=("$tmp")
            echo "converting $label to an .iso ..."
            raw iso "$f" "$tmp"
            take "$tmp" "$label (converted)" || rm -f "$tmp"
            break
        done ;;
    *)  take "$f" "$label" || true ;;
    esac
done
if ! complete; then
    echo "$ME: these are needed, and not all were found:" >&2
    for s in "${SETS[@]}"; do
        echo "  ${s%% *}:" >&2
        for id in ${s#* }; do
            if [ -n "${HAVE[$id]:-}" ]; then echo "    found:   ${NAME[$id]}" >&2
            else echo "    missing: ${NAME[$id]} (${SIZE[$id]} bytes, SHA-256 ${SHA[$id]})" >&2; fi
        done
    done
    echo "  (a disc as an .iso, or redump's .bin/.cue or .zip of it)" >&2
    exit 1
fi

# The files: python3 reads the list and the images, writes each file beside
# its place, checks it and moves it there. An archive that --prepare
# prepared already (P: its SHA-256 then) is in place too. A file with
# variants (F records with the flag alt: SHOGO.REZ and logo.smk, which are
# different on the USA disc) is the first variant whose retail file the
# image found has; any of them in place stays.
ARGS=()
for id in "${!HAVE[@]}"; do ARGS+=("$id=${HAVE[$id]}"); done
python3 - "$SELF" "$HERE" "${ARGS[@]}" <<'PY'
import hashlib, os, struct, sys, zlib
self_path, here = sys.argv[1], sys.argv[2]
have = dict(a.split("=", 1) for a in sys.argv[3:])
text = open(self_path, "rb").read().decode("latin-1")
marker = "\n__SHOGO_INSTALL_DATA__\n"
lines = text[text.index(marker) + len(marker):].splitlines()
CHUNK = 1 << 20

def fail(msg):
    sys.exit(f"linux-install.sh: {msg}")

def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(CHUNK), b""):
            h.update(b)
    return h.hexdigest()

memory = {}
files = {}
def read_ranges(ranges):
    for ident, off, n in ranges:
        if ident in memory:
            yield memory[ident][off:off + n]
            continue
        f = files.get(ident) or files.setdefault(ident, open(have[ident], "rb"))
        f.seek(off)
        while n:
            b = f.read(min(n, CHUNK))
            if not b:
                fail(f"{have[ident]} ended early")
            yield b
            n -= len(b)

def inflate(ranges):
    """InstallShield 6: chunks of a 16-bit length and a raw deflate stream."""
    buf, gen = b"", read_ranges(ranges)
    def need(n):
        nonlocal buf
        while len(buf) < n:
            more = next(gen, None)
            if more is None:
                return False
            buf += more
        return True
    while need(2):
        n, = struct.unpack_from("<H", buf)
        if not need(2 + n):
            fail("a compressed file ends early")
        yield zlib.decompress(buf[2:2 + n], -15)
        buf = buf[2 + n:]

class Reader:
    """A retail file's bytes, in order."""
    def __init__(self, kind, ranges):
        self.gen = read_ranges(ranges) if kind == "copy" else inflate(ranges)
        self.buf = b""
    def take(self, n):
        out = []
        while n:
            if not self.buf:
                self.buf = next(self.gen, b"")
                if not self.buf:
                    fail("a retail file ends early")
            b, self.buf = self.buf[:n], self.buf[n:]
            out.append(b)
            n -= len(b)
        return out

ways, vid = {}, None
for l in lines:
    p = l.split(" ")
    if p[0] == "V":
        vid = p[1]
    elif p[0] == "W" and vid not in ways:
        ranges = [(r.split(":")[0], int(r.split(":")[1]), int(r.split(":")[2])) for r in p[2:]]
        if all(i in have or i in memory for i, _, _ in ranges):
            ways[vid] = (p[1], ranges)

def ok(path, size, sha):
    return ok_any(path, [(size, sha)])

def ok_any(path, good):
    """Is the file there, with one of the (size, SHA-256) pairs?"""
    if not os.path.isfile(path):
        return False
    size = os.path.getsize(path)
    if not any(s == size for s, _h in good):
        return False
    h = sha256(path)
    return any((s, x) == (size, h) for s, x in good)

# in place too: a prepared archive (P: one for each variant of it), and any
# variant of a file with variants (alt), so that a second run with the
# other disc keeps the files of one disc together
also = {}
for l in lines:
    p = l.split(" ")
    if p[0] == "P" or p[0] == "F" and p[4] == "alt":
        also.setdefault(p[1], []).append((int(p[2]), p[3]))

written = kept = 0
skip, out = True, None
alts, done = set(), set()
for l in lines:
    p = l.split(" ")
    tag = p[0]
    if tag == "F":
        name, size, sha, flag, vid = p[1], int(p[2]), p[3], p[4], p[5]
        dest = os.path.join(here, name)
        if flag == "alt":
            alts.add(name)
            skip = name in done or (vid not in ways and not ok(dest, size, sha))
            if skip:
                continue
            done.add(name)
        skip = ok_any(dest, [(size, sha)] + also.get(name, []))
        if skip:
            kept += 1
            continue
        print(name, flush=True)
        if vid not in ways:
            fail(f"{name}: none of the images found has it")
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        part = dest + ".part"
        out, src = open(part, "wb"), Reader(*ways[vid])
    elif skip or tag not in ("C", "E"):
        continue
    elif tag == "C":
        for b in src.take(int(p[1])):
            out.write(b)
    elif tag == "E":
        out.close()
        if not ok(part, size, sha):
            os.remove(part)
            fail(f"{name} came out wrong (a disk error?); the files before it are in place")
        os.replace(part, dest)
        written += 1
for name in sorted(alts - done):
    fail(f"{name}: none of the images found has it")
print(f"copied: {written} files written, {kept} already in place.")
PY

# Then the same steps as the manual install: --prepare, then --verify.
cleanup                       # the converted images: not needed now
TEMPS=()
echo "preparing ..."
prepare
echo "verifying ..."
verify
if [ -e "$HERE/linux-run.sh" ]; then
    echo "done. Play with ./linux-run.sh"
else
    echo "done."
fi
exit 0
