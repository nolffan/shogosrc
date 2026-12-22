#!/usr/bin/env python3
"""Install the retail game from your own disc image and the 2.2 patch, and
check it.

  build/discs.py install <outdir> [file ...]
  build/discs.py verify  <outdir>
  build/discs.py find    [file ...]
  build/discs.py scan    [file ...]
  build/discs.py ranges  write|check <retaildir>

The retail game is Shogo: Mobile Armor Division, from the redump dump of
its disc, with Monolith's last patch, 2.2 (9 March 1999), over it. Two
discs are good: the Europe disc and the USA disc. Each is a set of its own
(S lines). The Europe set comes first: if both discs are there, the script
uses the Europe disc. The two discs install the same files, but for
SHOGO.REZ: the USA disc has another splash screen in it
(INTERFACE/SPLASH.pcx), and so another layout (A lines). No part of the
game is in this repository. build/retail-files.txt is the list of its
files: for each file, its size, its SHA-256, and where its bytes are (on
which disc, or in the patch). This script uses that list and nothing else
to install the game. It runs nothing from the disc or the patch.

The files are the ones you give on the command line. If you give no files,
the script looks in $SHOGOSRC_ISOS, or else in isos/ at the root of the
repository. They are:

* The disc image. It can be:
    .zip   the redump zip, which holds the .bin and the .cue (it is read
           in place; nothing is unpacked to the disk)
    .cue   a cue sheet: the .bin it names is used
    .bin   a raw image, 2352-byte MODE1 sectors (the redump dump)
    .iso   a plain image, 2048-byte sectors
  The disc is recognised by the volume label and the volume size of its
  file system.
* The 2.2 patch, as Monolith released it: shogo_2214_full.zip (the "full"
  patch of build 2.2.14, which updates any version to 2.2; you unzip it
  into the game directory; it is read in place). Or the same files in a
  7-Zip archive, Shogo-MAD_v2.2-FULL.7z (a repack of the zip's 55 files,
  byte for byte); its archive uses the BCJ2 filter, so the script unpacks
  it with 7-Zip (`7z`, in the build image) into a temporary directory
  beside <outdir>. Either is recognised by its size and SHA-256.

Each file must also be one of the known-good files in isos/SHA256SUMS:
`install` hashes it and stops if it is not. SHOGOSRC_IMAGE_CHECK=0 skips
that check (a .zip or .7z that is not a disc and not a known patch
archive is then used as the patch); then the install is correct only if
every file matches the list, which is always checked.

What the install is (Monolith's InstallShield 5 setup on the disc, read
from its SETUP.INS: it copies whole folders):

  The disc   setup type "Custom", with the components "Shogo", "Shogo
             Data" and "Shogo Movies" (all but "DirectX 6"): the disc's
             Game\\ and Data\\ folders, subfolders and all ("Normal
             Install" copies these two), and its Movies\\ folder (intro.smk,
             logo.smk), all into the game directory. The game plays the
             movies from its working directory if intro.smk is there, else
             from the CD-ROM's Movies\\ (CWinUtil::GetMoviesPath).
  The patch  every file of the patch, into the game directory, over the
             disc's files. A file the disc already installed keeps the
             disc's name (ShogoP.rez, not SHOGOP.REZ), as on Windows.

`install` writes the game into <outdir> (the build uses
out/retail/shogo-eu-2.2/; the name is the Europe set's, also for an
install from the USA disc, as avp2src names its releases). A file that is
already correct stays. Each file is written to <name>.part, checked, and
then renamed. At the end the script writes <outdir>/MANIFEST.txt (each
file and where it came from) and <outdir>/.retail-files, a copy of the list
that it installed (also each as a new file, renamed into place: a file of
<outdir> can be a hard link of another tree). `verify` checks every file
of <outdir> against the list: all the files must be there, with the
correct size and SHA-256 (of one variant: the files of one set), and no
others. Exit status 0 if they are, 1 if not. `find` shows which file is
which disc and which the patch, and the set it chooses. `scan` writes the
list again from the two discs and the patch.

Exit status 3 if the disc image or the patch is missing or is not a
known-good file: the message tells you what to supply.

`ranges` writes or checks build/retail-ranges.txt from the installed game
<retaildir>: the retail game DLLs inside the disc's .rez archives, which
the build writes zeros over, and each archive's SHA-256 after that (see
that file). Each row names the sets of its variant of the archive. `write`
writes the rows of the variant that is installed, and keeps the rows of
the other sets; `check` checks the rows of the installed variant. The
patch's archives are not in it: assets/update/ has them with their game
DLLs zeroed already (build/assets.py). build/mkinstall.py reads the two
lists: the install scripts of a public archive read the same byte ranges
out of the player's disc image.
"""
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIST = os.path.join(REPO, "build", "retail-files.txt")
SUMS = os.path.join(REPO, "isos", "SHA256SUMS")
ENV = "SHOGOSRC_ISOS"
CHECK_ENV = "SHOGOSRC_IMAGE_CHECK"
SECTOR = 2048
RAW_SECTOR = 2352
SYNC = b"\x00" + b"\xff" * 10 + b"\x00"
CHUNK = 1 << 20
IMAGE_EXTS = (".iso", ".bin", ".cue", ".zip")   # the order they are looked at in
PATCH_EXTS = (".zip", ".7z")
RELEASE = "shogo-eu-2.2"


class Disc:
    """One disc of the list ("D")."""
    def __init__(self, ident, label, blocks, size, sha, name):
        self.id, self.label, self.blocks = ident, label, int(blocks)
        self.size, self.sha, self.name = int(size), sha, name


class Patch:
    """One form of the patch archive of the list ("P"): zip or 7z."""
    def __init__(self, ident, fmt, size, sha, name):
        self.id, self.fmt, self.size, self.sha, self.name = ident, fmt, int(size), sha, name


class Variant:
    """One variant of a file: its size, SHA-256 and ways to read it. The
    sets of an A line, or None (the F line: the sets no A line names)."""
    def __init__(self, sets, size, sha):
        self.sets, self.size, self.sha = sets, int(size), sha
        self.ways = []                      # [([sets], kind, ranges or member)]


class File:
    """One file of the install ("F"), its variants ("A") and its ways ("W").
    size, sha, kind, ranges and member are those of the F line's variant
    and its first way (the Europe set's)."""
    def __init__(self, path, size, sha):
        self.path = path
        self.variants = [Variant(None, size, sha)]

    @property
    def size(self):
        return self.variants[0].size

    @property
    def sha(self):
        return self.variants[0].sha

    @property
    def kind(self):
        return self.variants[0].ways[0][1]

    @property
    def ranges(self):
        w = self.variants[0].ways[0]
        return w[2] if w[1] == "copy" else []

    @property
    def member(self):
        w = self.variants[0].ways[0]
        return w[2] if w[1] == "patch" else None

    def variant(self, set_name):
        """The variant the set installs."""
        return next((v for v in self.variants[1:] if set_name in v.sets), self.variants[0])

    def way(self, set_name):
        """(kind, ranges or member) of the variant the set installs, in that set."""
        for sets, kind, where in self.variant(set_name).ways:
            if set_name in sets:
                return kind, where
        return None

    def variant_sets(self, v, all_sets):
        """The sets of a variant (those of the F line: the sets no A line names)."""
        if v.sets is not None:
            return list(v.sets)
        named = {s for o in self.variants[1:] for s in o.sets}
        return [s for s in all_sets if s not in named]


class List:
    def __init__(self, path=LIST):
        self.discs = {}                     # id -> Disc, in the order of the list
        self.patches = []                   # the forms of the one patch
        self.sets = []                      # [(name, [disc id])], the first is preferred
        self.files = []
        for line in open(path, encoding="utf-8"):
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            f = line.split("\t")
            if f[0] == "D":
                self.discs[f[1]] = Disc(*f[1:7])
            elif f[0] == "P":
                self.patches.append(Patch(*f[1:6]))
            elif f[0] == "S":
                self.sets.append((f[1], f[2].split(" ")))
            elif f[0] == "F":
                self.files.append(File(*f[1:4]))
            elif f[0] == "A" and self.files:
                self.files[-1].variants.append(Variant(f[1].split(","), f[2], f[3]))
            elif f[0] == "W" and self.files and f[2] in ("copy", "patch"):
                sets, v = f[1].split(","), self.files[-1].variants[-1]
                if v.sets is not None and not set(sets) <= set(v.sets):
                    sys.exit(f"discs.py: {path}: a W line names a set its A line does not: {line[:60]}")
                if f[2] == "copy":
                    where = []
                    for r in f[3].split(" "):
                        ident, off, n = r.split(":")
                        where.append((ident, int(off), int(n)))
                else:
                    where = f[3].split(":", 1)[1]
                v.ways.append((sets, f[2], where))
            else:
                sys.exit(f"discs.py: {path}: an unknown line: {line[:60]}")
        names = [n for n, _ids in self.sets]
        for f in self.files:
            for s in names:
                if f.way(s) is None:
                    sys.exit(f"discs.py: {path}: {f.path} has no way to read it in the set {s}")

    @property
    def set_names(self):
        return [n for n, _ids in self.sets]

    def set_of(self, name):
        return next(ids for n, ids in self.sets if n == name)


# --- the disc image -----------------------------------------------------------

def cue_bin(path):
    """The .bin a cue sheet names (one MODE1 data track)."""
    text = open(path, encoding="latin-1").read()
    m = re.search(r'^\s*FILE\s+"([^"]+)"', text, re.M | re.I)
    if not m or not re.search(r"TRACK\s+01\s+MODE1/(2352|2048)", text, re.I):
        raise ValueError("not a cue sheet of one MODE1 data track")
    return os.path.join(os.path.dirname(path), m.group(1))


class Image:
    """The 2048-byte user data of one disc image, read from any of the
    accepted formats. Reads that go forward are cheap in all of them; a
    .zip goes back to the start of its member for a read that goes back."""

    def __init__(self, path):
        self.path = path
        self.zip = self.f = None
        src = cue_bin(path) if path.lower().endswith(".cue") else path
        if zipfile.is_zipfile(src):
            self.zip = zipfile.ZipFile(src)
            members = [i for i in self.zip.infolist()
                       if i.filename.lower().endswith((".bin", ".iso"))]
            if len(members) != 1:
                raise ValueError("not one .bin or .iso in the zip")
            self.member = members[0]
            self.f = self.zip.open(self.member)
            self.length = self.member.file_size
        else:
            self.f = open(src, "rb")
            self.length = os.path.getsize(src)
        head = self.f.read(16)
        self.raw = head[:12] == SYNC and self.length % RAW_SECTOR == 0
        self._rewind()

    def _rewind(self):
        if self.zip:
            self.f.close()
            self.f = self.zip.open(self.member)
        else:
            self.f.seek(0)
        self.pos = 0

    def _seek(self, raw_off):
        if raw_off < self.pos:
            self._rewind()
        if self.zip:
            while self.pos < raw_off:      # forward: read and drop
                n = len(self.f.read(min(CHUNK, raw_off - self.pos)))
                if not n:
                    raise EOFError
                self.pos += n
        else:
            self.f.seek(raw_off)
            self.pos = raw_off

    def _read(self, n):
        b = self.f.read(n)
        self.pos += len(b)
        return b

    def chunks(self, off, n):
        """The user data bytes off .. off + n, in chunks."""
        if not self.raw:
            self._seek(off)
            while n:
                b = self._read(min(CHUNK, n))
                if not b:
                    raise EOFError
                n -= len(b)
                yield b
            return
        sec, within = divmod(off, SECTOR)
        self._seek(sec * RAW_SECTOR)
        per = CHUNK // SECTOR
        while n:
            count = min(per, (within + n + SECTOR - 1) // SECTOR)
            buf = self._read(RAW_SECTOR * count)
            if len(buf) < RAW_SECTOR:
                raise EOFError
            buf = buf[:len(buf) - len(buf) % RAW_SECTOR]
            data = b"".join(buf[i + 16:i + 16 + SECTOR] for i in range(0, len(buf), RAW_SECTOR))
            data = data[within:within + n]
            within = 0
            n -= len(data)
            yield data

    def read(self, off, n):
        return b"".join(self.chunks(off, n))

    def volume(self):
        """(volume label, volume size in blocks) of its ISO 9660 file system."""
        pvd = self.read(16 * SECTOR, SECTOR)
        if pvd[1:6] != b"CD001" or pvd[0] != 1:
            return None
        return pvd[40:72].decode("ascii", "replace").rstrip(), struct.unpack_from("<I", pvd, 80)[0]

    def sources(self):
        """The files the image is made of (the .cue and its .bin, or one file)."""
        if self.path.lower().endswith(".cue"):
            return [self.path, cue_bin(self.path)]
        return [self.path]


class Iso:
    """The file system of an image, with the names as Windows shows them:
    {path: (extent, size)}. The Joliet tree if the disc has one (the Europe
    disc), else the ISO 9660 tree (the USA disc has no Joliet volume
    descriptor; its ISO 9660 names are in mixed case, with no ";1")."""
    def __init__(self, img):
        self.img, self.files = img, {}
        root, self.joliet = None, False
        for lba in range(16, 32):
            vd = img.read(lba * SECTOR, SECTOR)
            if vd[1:6] != b"CD001" or vd[0] == 255:
                break
            if vd[0] == 1 and root is None:
                root = vd[156:190]
            elif vd[0] == 2 and vd[88:91] in (b"%/@", b"%/C", b"%/E"):
                root, self.joliet = vd[156:190], True
        if root is None:
            raise ValueError("no ISO 9660 volume descriptor")
        self._walk(*struct.unpack_from("<I4xI", root, 2), "")

    def _walk(self, extent, size, prefix):
        data = self.img.read(extent * SECTOR, size)
        subdirs = []
        p = 0
        while p < len(data):
            n = data[p]
            if n == 0:                      # the rest of the sector is empty
                p = (p // SECTOR + 1) * SECTOR
                continue
            ext, sz = struct.unpack_from("<I4xI", data, p + 2)
            flags, nl = data[p + 25], data[p + 32]
            raw = data[p + 33:p + 33 + nl]
            p += n
            if raw in (b"\0", b"\1"):
                continue
            name = raw.decode("utf-16-be" if self.joliet else "latin-1").split(";")[0]
            if not self.joliet and not flags & 2:
                name = name.rstrip(".")     # ISO 9660: "NAME." for no extension
            if flags & 2:
                subdirs.append((ext, sz, prefix + name + "/"))
            else:
                self.files[prefix + name] = (ext, sz)
        for ext, sz, sub in subdirs:
            self._walk(ext, sz, sub)


# --- the patch ----------------------------------------------------------------

class Archive:
    """The files of a patch archive: a zip is read in place; a 7z is
    unpacked with 7-Zip into workdir first (and removed by close())."""

    def __init__(self, path, fmt, workdir):
        self.path, self.fmt, self.workdir = path, fmt, None
        if fmt == "zip":
            self.zip = zipfile.ZipFile(path)
            self.names = {i.filename: i for i in self.zip.infolist() if not i.is_dir()}
            return
        if not shutil.which("7z"):
            raise OSError("7-Zip (7z) is not installed: run this in the build container "
                          "(make retail), or use the zip")
        self.workdir = workdir
        shutil.rmtree(workdir, ignore_errors=True)
        os.makedirs(workdir)
        r = subprocess.run(["7z", "x", "-y", "-bd", "-o" + workdir, path],
                           stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        if r.returncode:
            raise ValueError("7z could not unpack it: " + r.stderr.decode(errors="replace").strip())
        self.names = {}
        for top, _dirs, names in os.walk(workdir):
            for n in names:
                q = os.path.join(top, n)
                self.names[os.path.relpath(q, workdir).replace(os.sep, "/")] = q

    def chunks(self, member):
        if member not in self.names:
            raise ValueError(f"the patch has no {member}")
        f = self.zip.open(self.names[member]) if self.fmt == "zip" else open(self.names[member], "rb")
        with f:
            yield from iter(lambda: f.read(CHUNK), b"")

    def close(self):
        if self.workdir:
            shutil.rmtree(self.workdir, ignore_errors=True)


def patch_format(path):
    return "zip" if path.lower().endswith(".zip") else "7z"


# --- finding the files ----------------------------------------------------------

def candidates(args, exts):
    """The files to look at: the arguments, or the files in $SHOGOSRC_ISOS
    or isos/ (and the directories given)."""
    if not args:
        args = [os.environ.get(ENV) or os.path.join(REPO, "isos")]
    out = []
    for a in args:
        if os.path.isdir(a):
            order = {e: i for i, e in enumerate(exts)}
            names = [n for n in os.listdir(a) if os.path.splitext(n)[1].lower() in order]
            names.sort(key=lambda n: (order[os.path.splitext(n)[1].lower()], n))
            out += [os.path.join(a, n) for n in names]
        elif a.lower().endswith(exts):
            out.append(a)
    return out


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(CHUNK), b""):
            h.update(b)
    return h.hexdigest()


def known_sums():
    """{SHA-256: name} of the known-good files (isos/SHA256SUMS)."""
    sums = {}
    if os.path.isfile(SUMS):
        for line in open(SUMS, encoding="utf-8"):
            m = re.match(r"([0-9a-f]{64}) [ *](.+)$", line.strip())
            if m:
                sums[m.group(1)] = m.group(2)
    return sums


def find_discs(lst, args, check, say):
    """({disc id: its Image}, the first set all of whose discs are found or
    None, why a disc image was refused or None). Every disc of the list is
    looked for: the set is chosen after that."""
    sums = known_sums() if check else {}
    found, seen, why = {}, set(), None
    for p in candidates(args, IMAGE_EXTS):
        if len(found) == len(lst.discs):
            break
        try:
            real = os.path.realpath(cue_bin(p) if p.lower().endswith(".cue") else p)
        except (OSError, ValueError):
            real = p
        if real in seen:
            continue
        seen.add(real)
        try:
            img = Image(p)
            vol = img.volume()
        except (OSError, ValueError, EOFError, zipfile.BadZipFile) as e:
            say(f"   {os.path.basename(p)}: not read ({e})")
            continue
        disc = next((d for d in lst.discs.values()
                     if d.id not in found and vol == (d.label, d.blocks)), None)
        if disc is None:
            say(f"   {os.path.basename(p)}: not a disc of this release (or one found already)")
            continue
        say(f"   {os.path.basename(p)}: {disc.name}")
        bad = None
        for src in img.sources() if check else []:
            h = sha256_file(src)
            if h not in sums:
                bad = f"{os.path.basename(src)} (SHA-256 {h}) is not in isos/SHA256SUMS"
                break
            say(f"      {os.path.basename(src)}: SHA-256 OK ({sums[h]})")
        if bad:
            say(f"      {bad}")
            why = bad
            continue
        found[disc.id] = img
    chosen = next((name for name, ids in lst.sets if all(i in found for i in ids)), None)
    if chosen:
        say(f"   the {chosen} set" + (" (it comes first)" if len(found) > len(lst.set_of(chosen)) else ""))
    return found, chosen, why


def find_patch(lst, args, check, say, found=None):
    """(the patch archive's path and its Patch, None), or (None, why not).
    A file of the right size is hashed; the disc images are skipped."""
    others = []
    skip = {os.path.realpath(p) for img in (found or {}).values() for p in img.sources()}
    for p in candidates(args, PATCH_EXTS):
        if os.path.realpath(p) in skip:
            continue
        size = os.path.getsize(p)
        forms = [f for f in lst.patches if f.size == size]
        h = sha256_file(p) if forms else None
        for f in forms:
            if h == f.sha:
                say(f"   {os.path.basename(p)}: the 2.2 patch, SHA-256 OK ({f.name})")
                return (p, f), None
        if patch_format(p) == "7z" or not zipfile.is_zipfile(p) or not \
                any(n.lower().endswith((".bin", ".iso")) for n in zipfile.ZipFile(p).namelist()):
            others.append((p, h))
    if others and not check:
        p = others[0][0]
        say(f"   {os.path.basename(p)}: taken as the 2.2 patch ({CHECK_ENV}=0)")
        return (p, Patch(lst.patches[0].id, patch_format(p), 0, "", os.path.basename(p))), None
    if others:
        p, h = others[0]
        return None, (f"{os.path.basename(p)} (SHA-256 {h or sha256_file(p)}) is not "
                      + " or ".join(f.name for f in lst.patches))
    return None, None


def missing_message(lst, found, disc_why, patch_why, have_disc, have_patch):
    lines = ["error: the retail game's disc image or its 2.2 patch is missing, or is not the known-good file."]
    if not have_disc:
        lines.append("  the disc image, one of these sets (the first is preferred): "
                     + (disc_why or "not found"))
        for name, ids in lst.sets:
            for i in ids:
                d = lst.discs[i]
                state = "found:  " if i in (found or {}) else "missing:"
                lines.append(f"    {name}: {state} {d.name} (volume label \"{d.label}\", {d.blocks} blocks)")
    if not have_patch:
        forms = " or ".join(f"{f.name} ({f.size} bytes)" for f in lst.patches)
        lines.append(f"  the 2.2 patch, {forms}: " + (patch_why or "not found"))
    lines += [
        "Put the redump dump of the disc and the patch archive in isos/ at the root of the",
        "repository (a hard link is good: ln <file> isos/), or set SHOGOSRC_ISOS=<directory>.",
        "The disc can be the redump .zip, its .bin with its .cue, or a .iso of it;",
        "isos/SHA256SUMS lists the known-good files. SHOGOSRC_IMAGE_CHECK=0 accepts other",
        "files whose contents are correct. See docs/BUILDING.md, \"What you need\".",
    ]
    return "\n".join(lines)


# --- install and verify -----------------------------------------------------------

def correct(path, v):
    return os.path.isfile(path) and os.path.getsize(path) == v.size and \
        sha256_file(path) == v.sha


def write_new(path, data):
    """Write a file as a new one (a hard link there is replaced, not changed)."""
    with open(path + ".part", "wb") as out:
        out.write(data)
    os.replace(path + ".part", path)


def install(outdir, args):
    lst = List()
    check = os.environ.get(CHECK_ENV, "1") != "0"
    found, chosen, disc_why = find_discs(lst, args, check, print)
    patch, patch_why = find_patch(lst, args, check, print, found)
    if not chosen or not patch:
        print(missing_message(lst, found, disc_why, patch_why, chosen, patch), file=sys.stderr)
        return 3
    patch_path, form = patch
    outdir = os.path.abspath(outdir)
    os.makedirs(outdir, exist_ok=True)
    stamp = os.path.join(outdir, ".retail-files")
    if os.path.exists(stamp):
        os.unlink(stamp)                   # not whole until the end
    todo = [f for f in lst.files if not correct(os.path.join(outdir, f.path), f.variant(chosen))]
    kept = len(lst.files) - len(todo)
    arc = None
    if any(f.way(chosen)[0] == "patch" for f in todo):
        work = os.path.join(os.path.dirname(outdir), f".{os.path.basename(outdir)}.patch")
        if form.fmt == "7z":
            print(f"   unpacking {os.path.basename(patch_path)} (7z)")
        try:
            arc = Archive(patch_path, form.fmt, work)
        except (OSError, ValueError, zipfile.BadZipFile) as e:
            print(f"error: {os.path.basename(patch_path)}: {e}", file=sys.stderr)
            return 1
    # the disc's files in the order of their data: one pass forward
    todo.sort(key=lambda f: (f.way(chosen)[0] != "copy",
                             f.way(chosen)[1][0][1] if f.way(chosen)[0] == "copy" else 0))
    written = 0
    for f in todo:
        v, (kind, where) = f.variant(chosen), f.way(chosen)
        dest = os.path.join(outdir, f.path)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        part = dest + ".part"
        h, size = hashlib.sha256(), 0
        try:
            with open(part, "wb") as out:
                if kind == "copy":
                    gen = (b for i, off, n in where for b in found[i].chunks(off, n))
                else:
                    gen = arc.chunks(where)
                for b in gen:
                    h.update(b)
                    size += len(b)
                    out.write(b)
        except (EOFError, ValueError, zipfile.BadZipFile, zlib.error) as e:
            os.unlink(part)
            print(f"error: {f.path}: cannot read it ({e or 'the image ends too soon'})", file=sys.stderr)
            return 1
        if size != v.size or h.hexdigest() != v.sha:
            os.unlink(part)
            print(f"error: {f.path} is not the retail file (SHA-256 {h.hexdigest()}, "
                  f"the list has {v.sha}): the disc image or the patch is not a correct copy",
                  file=sys.stderr)
            return 1
        os.replace(part, dest)
        written += 1
    if arc:
        arc.close()
    rows = [f"# {RELEASE}: where each file came from (build/discs.py; the {chosen} set)\n"]
    for f in sorted(lst.files, key=lambda f: f.path.lower()):
        kind, where = f.way(chosen)
        origin = lst.discs[where[0][0]].name if kind == "copy" else f"{form.name}:{where}"
        rows.append(f"{f.path}\t{origin}\n")
    write_new(os.path.join(outdir, "MANIFEST.txt"), "".join(rows).encode())
    with open(LIST, "rb") as src:
        write_new(stamp, src.read())
    print(f"   {written} files written, {kept} already correct -> {outdir} (the {chosen} set)")
    return 0


def installed_sets(lst, outdir, bad=None):
    """The sets whose variant of every file is the file in outdir (each
    file hashed once). bad, a list, gets the files that are no variant."""
    sets = set(lst.set_names)
    for f in lst.files:
        p = os.path.join(outdir, f.path)
        if not os.path.isfile(p):
            if bad is not None:
                bad.append(f"missing  {f.path}")
            continue
        size = os.path.getsize(p)
        sha = sha256_file(p) if any(v.size == size for v in f.variants) else None
        match = [v for v in f.variants if (v.size, v.sha) == (size, sha)]
        if not match:
            if bad is not None:
                bad.append(f"changed  {f.path}")
            continue
        sets &= {s for v in match for s in f.variant_sets(v, lst.set_names)}
    return [s for s in lst.set_names if s in sets]


def verify(outdir):
    lst = List()
    bad = []
    want = {f.path for f in lst.files} | {"MANIFEST.txt", ".retail-files"}
    sets = installed_sets(lst, outdir, bad)
    for top, _dirs, names in os.walk(outdir):
        for n in names:
            rel = os.path.relpath(os.path.join(top, n), outdir).replace(os.sep, "/")
            if rel not in want:
                bad.append(f"extra    {rel}")
    if not bad and not sets:
        bad.append("mixed    the files do not all come from one set: "
                   + ", ".join(lst.set_names))
    for line in bad:
        print(f"   {line}")
    if bad:
        return 1
    print(f"   all {len(lst.files)} files match build/retail-files.txt (the {sets[0]} set)")
    return 0


# --- scan: the list, written again from the discs and the patch --------------------

# The discs (their ids, sets, volume labels and sizes, redump names), in
# the order of preference: the Europe disc first (GOTY/EU first, USA
# next); their folders the install takes (and where each goes); and the
# patch's two forms (format, size, SHA-256, name).
SCAN_DISCS = [
    ("eu", "Europe", "SHOGO", 348439, "Shogo - Mobile Armor Division (Europe)"),
    ("us", "USA", "SHOGO", 323584, "Shogo - Mobile Armor Division (USA)"),
]
SCAN_FOLDERS = [("Game/", ""), ("Data/", ""), ("Movies/", "")]
SCAN_PATCH = "p22"
SCAN_FORMS = [
    ("zip", 9588227, "d5a131c00b4ff69f5fac7e0684fdedee22797ea4949adf119300cffde02b1b8d",
     "shogo_2214_full.zip"),
    ("7z", 6922423, "130496f86e5e1a907f3292c9dd459a6dadc84741b3894ae319892581dc527624",
     "Shogo-MAD_v2.2-FULL.7z"),
]
HEAD = """\
## The retail game the build takes its data from: Shogo: Mobile Armor
## Division, as its setup installs it from the disc (the Game, Data and
## Movies folders), with Monolith's 2.2 patch over it. Two discs are good,
## each a set of its own: the Europe disc (preferred) and the USA disc. They
## install the same files, but for SHOGO.REZ (the USA disc has another
## splash screen in it). This list holds no game data. It tells
## build/discs.py (`make retail`) which bytes of which disc image, or which
## file of the patch, make each file, and what each file must be (its size
## and SHA-256). `build/discs.py scan` writes it again from the two discs
## and the patch. build/mkinstall.py reads it too, for the install scripts
## of a public archive.
##
## D <id> <volume label> <volume blocks> <image size> <image SHA-256> <redump name>
##   One disc, recognised by its volume label and its volume size (blocks
##   of 2048 bytes). The image size and SHA-256 are those of the .iso made
##   from the redump .bin (2048-byte sectors, every sector of the .bin).
## P <id> zip|7z <size> <SHA-256> <name>
##   A form of the patch archive, recognised by its size and SHA-256. Every
##   form of one patch holds the same files under the same names.
## S <name> <id> ...
##   A set of discs that the game installs from. The first set whose discs
##   are all found is used: the order is the order of preference.
## F <path> <size> <SHA-256>
##   One installed file: its path in the game directory, its size and
##   SHA-256. One or more W lines follow.
## W <sets> copy <id>:<offset>:<length> ...
##   In the sets named (comma-separated), the file is those byte ranges of
##   the disc image (of its 2048-byte-sector form), joined.
## W <sets> patch <id>:<path>
##   In the sets named, the file is that file of the patch archive.
## A <sets> <size> <SHA-256>
##   A variant of the file above: in those sets the file has this size and
##   SHA-256, not those of the F line. The W lines after the A line read
##   this variant, and they name only its sets. The F line and the W lines
##   between it and the first A line are the variant of the other sets.
## The fields are separated by one TAB.
"""


def scan(args):
    """Write build/retail-files.txt again from the disc images (all the
    discs of SCAN_DISCS) and the patch (each form of it that is there:
    their files must be the same)."""
    lst = List.__new__(List)
    lst.discs = {i: Disc(i, label, blocks, 0, "", name) for i, _s, label, blocks, name in SCAN_DISCS}
    lst.sets = [(s, [i]) for i, s, _l, _b, _n in SCAN_DISCS]
    lst.patches = [Patch(SCAN_PATCH, *f) for f in SCAN_FORMS]
    found, _chosen, why = find_discs(lst, args, False, print)
    if len(found) != len(lst.discs):
        sys.exit(missing_message(lst, found, why or "scan needs every disc", None, False, True))
    work = os.path.join(REPO, "out", ".scan-patch")
    forms = []
    for form in lst.patches:
        one = List.__new__(List)
        one.patches = [form]
        (got, _why) = find_patch(one, args, True, lambda s: None, found)
        if got:
            print(f"   {os.path.basename(got[0])}: the 2.2 patch ({form.name})")
            forms.append((got[0], form))
    if not forms:
        sys.exit(missing_message(lst, found, None, None, True, None))
    lines = [HEAD]
    for i, _s, label, blocks, name in SCAN_DISCS:
        img = found[i]
        h, size = hashlib.sha256(), 0
        whole = img.length // RAW_SECTOR * SECTOR if img.raw else img.length
        for b in img.chunks(0, whole):
            h.update(b)
            size += len(b)
        lines.append(f"D\t{i}\t{label}\t{blocks}\t{size}\t{h.hexdigest()}\t{name}\n")
    lines += [f"P\t{f.id}\t{f.fmt}\t{f.size}\t{f.sha}\t{f.name}\n" for f in lst.patches]
    lines += [f"S\t{s}\t{' '.join(ids)}\n" for s, ids in lst.sets]
    contents = []
    for path, form in forms:
        arc = Archive(path, form.fmt, work)
        contents.append({m: hashlib.sha256(b"".join(arc.chunks(m))).hexdigest() for m in arc.names})
        arc.close()
    if any(c != contents[0] for c in contents[1:]):
        sys.exit("discs.py scan: the forms of the patch do not hold the same files")
    arc = Archive(forms[0][0], forms[0][1].fmt, work)
    # each set: lower-case path -> [path, kind, where]
    per_set = {}
    for i, s, _l, _b, _n in SCAN_DISCS:
        files = {}
        for path, (ext, sz) in Iso(found[i]).files.items():
            for folder, dest in SCAN_FOLDERS:
                if path.lower().startswith(folder.lower()):
                    p = dest + path[len(folder):]
                    if p.lower() in files:
                        raise ValueError(f"{p}: on the {s} disc twice")
                    files[p.lower()] = [p, "copy", (i, ext * SECTOR, sz)]
        for member in sorted(arc.names):
            old = files.get(member.lower())
            p = old[0] if old else member   # the disc's name, as on Windows
            files[member.lower()] = [p, "patch", member]
        per_set[s] = files
    first = SCAN_DISCS[0][1]
    for s, files in per_set.items():
        if set(files) != set(per_set[first]):
            sys.exit(f"discs.py scan: the {s} disc does not install the files the {first} disc does: "
                     f"{sorted(set(files) ^ set(per_set[first]))[:5]}")
    nvar = 0
    for key in sorted(per_set[first]):
        path = per_set[first][key][0]
        variants = []                       # [[(size, sha), [(set, way line)]]]
        for s, files in per_set.items():
            p, kind, where = files[key]
            if p != path:
                sys.exit(f"discs.py scan: {path} is {p} on the {s} disc")
            h, size = hashlib.sha256(), 0
            if kind == "copy":
                gen, way = found[where[0]].chunks(*where[1:]), f"copy\t{where[0]}:{where[1]}:{where[2]}"
            else:
                gen, way = arc.chunks(where), f"patch\t{SCAN_PATCH}:{where}"
            for b in gen:
                h.update(b)
                size += len(b)
            v = next((v for v in variants if v[0] == (size, h.hexdigest())), None)
            if v is None:
                v = [(size, h.hexdigest()), []]
                variants.append(v)
            v[1].append((s, way))
        for n, ((size, sha), ways) in enumerate(variants):
            if n == 0:
                lines.append(f"F\t{path}\t{size}\t{sha}\n")
            else:
                lines.append(f"A\t{','.join(s for s, _w in ways)}\t{size}\t{sha}\n")
                nvar += 1
            # one W line for each way: the sets that read it the same way
            byway = {}
            for s, way in ways:
                byway.setdefault(way, []).append(s)
            for way, sets in byway.items():
                lines.append(f"W\t{','.join(sets)}\t{way}\n")
        print(f"   {variants[0][0][0]:11} {path} ({per_set[first][key][1]}"
              + (f"; {len(variants)} variants" if len(variants) > 1 else "") + ")")
    arc.close()
    write_new(LIST, "".join(lines).encode("utf-8"))
    print(f"   {len(per_set[first])} files ({nvar} with a variant) -> {os.path.relpath(LIST, REPO)}")
    return 0


# --- ranges: what the build zeroes in the disc's archives -----------------------

RANGES = os.path.join(REPO, "build", "retail-ranges.txt")
RANGES_HEAD = """\
## What the build changes in the retail game's files that it copies from the
## disc: the retail game DLLs inside the .rez archives, which it writes
## zeros over (ext/tools/retailextract.py resources). This list holds no
## game data: only names, offsets, sizes and SHA-256 values. build/discs.py
## writes it from the installed retail game (`make retail-ranges`), and
## every build with the retail game checks it. A build without it
## (NODISCS=1) and the install scripts of a public archive
## (build/mkinstall.py) use it in place of the retail game. The patch's
## archives are not here: assets/update/ holds them zeroed (build/assets.py).
## An archive with variants (build/retail-files.txt's A lines: SHOGO.REZ,
## which is different on the USA disc) has rows for each variant. `make
## retail-ranges` writes the rows of the variant that is installed and keeps
## the others.
##
## ZERO <release> <archive> <offset> <size> <entry> <sets>
##   A retail game DLL in an archive: the build writes zeros over its data
##   in the game directory's copy. The offset is in the archive. <sets>
##   are the sets (comma-separated) of build/retail-files.txt that install
##   this variant of the archive.
## ZSUM <release> <archive> <size> <SHA-256> <sets>
##   The game directory's copy of that archive, with those zeros.
## The fields are separated by one TAB.
"""


def ranges_rows(retaildir):
    """{(archive, sets): [rows]} of the archives installed in retaildir."""
    sys.path.insert(0, os.path.join(REPO, "ext", "tools"))
    import retailextract as rx  # noqa: E402  (ext/tools: the layout, rez_pe_entries)
    lst = List()
    disc = {f.path.lower(): f for f in lst.files if f.kind == "copy"}
    out = {}
    for name in rx.REZ:
        f = disc.get(name.lower())
        if f is None:
            continue
        path = os.path.join(retaildir, name)
        hits = rx.rez_pe_entries(path)
        if not hits:
            continue
        data = bytearray(open(path, "rb").read())
        sha = hashlib.sha256(data).hexdigest()
        v = next((v for v in f.variants if (v.size, v.sha) == (len(data), sha)), None)
        if v is None:
            sys.exit(f"discs.py ranges: {path} is no variant of build/retail-files.txt")
        sets = ",".join(f.variant_sets(v, lst.set_names))
        rows = []
        for ename, pos, sz in sorted(hits, key=lambda h: h[1]):
            rows.append(f"ZERO\t{RELEASE}\t{name}\t{pos}\t{sz}\t{ename}\t{sets}")
            data[pos:pos + sz] = bytes(sz)
        rows.append(f"ZSUM\t{RELEASE}\t{name}\t{len(data)}\t{hashlib.sha256(data).hexdigest()}\t{sets}")
        out[(name, sets)] = rows
    return out


def ranges_file():
    """{(archive, sets): [rows]} of build/retail-ranges.txt, in its order."""
    out = {}
    if os.path.exists(RANGES):
        for line in open(RANGES, encoding="utf-8"):
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            f = line.split("\t")
            if f[0] not in ("ZERO", "ZSUM") or len(f) != (7 if f[0] == "ZERO" else 6):
                sys.exit(f"discs.py: build/retail-ranges.txt: an unknown line: {line[:60]}")
            out.setdefault((f[2], f[-1]), []).append(line)
    return out


def ranges(mode, retaildir):
    new, old = ranges_rows(retaildir), ranges_file()
    if mode == "write":
        rows = dict(old)
        rows.update(new)
        order = {s: n for n, s in enumerate(List().set_names)}
        keys = sorted(rows, key=lambda k: (k[0].lower(), order.get(k[1].split(",")[0], 99)))
        text = RANGES_HEAD + "".join(r + "\n" for k in keys for r in rows[k])
        write_new(RANGES, text.encode("utf-8"))
        kept = [k for k in old if k not in new]
        print(f"   wrote {RANGES}" + (f" (kept the rows of {', '.join(f'{a} ({s})' for a, s in kept)})"
                                      if kept else ""))
        return 0
    stale = [k for k in new if old.get(k) != new[k]]
    if stale or open(RANGES, encoding="utf-8").read().find(RANGES_HEAD) != 0:
        print("error: build/retail-ranges.txt is not what the retail game gives: "
              "run make retail-ranges", file=sys.stderr)
        return 1
    print("   build/retail-ranges.txt matches the retail game ("
          + ", ".join(f"{a}: {s}" for a, s in new) + ")")
    return 0


def main():
    a = sys.argv[1:]
    if a[:1] == ["ranges"] and len(a) == 3 and a[1] in ("write", "check"):
        return ranges(a[1], a[2])
    if a[:1] == ["install"] and len(a) >= 2:
        return install(a[1], a[2:])
    if a[:1] == ["verify"] and len(a) == 2:
        return verify(a[1])
    if a[:1] == ["scan"]:
        return scan(a[1:])
    if a[:1] == ["find"]:
        lst = List()
        check = os.environ.get(CHECK_ENV, "1") != "0"
        found, chosen, why = find_discs(lst, a[1:], check, print)
        patch, pwhy = find_patch(lst, a[1:], check, print, found)
        if not chosen or not patch:
            print(missing_message(lst, found, why, pwhy, chosen, patch), file=sys.stderr)
            return 3
        return 0
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main())
