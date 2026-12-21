#!/usr/bin/env python3
"""Install the retail game from your own disc image and the 2.2 patch, and
check it.

  build/discs.py install <outdir> [file ...]
  build/discs.py verify  <outdir>
  build/discs.py find    [file ...]
  build/discs.py scan    [file ...]
  build/discs.py ranges  write|check <retaildir>

The retail game is Shogo: Mobile Armor Division (Europe), from the redump
dump of its disc, with Monolith's last patch, 2.2 (9 March 1999), over it.
No part of it is in this repository. build/retail-files.txt is the list of
its files: for each file, its size, its SHA-256, and where its bytes are
(on the disc, or in the patch). This script uses that list and nothing else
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
that check (a .zip or .7z that is not the disc and not a known patch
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
out/retail/shogo-eu-2.2/). A file that is already correct stays. Each file
is written to <name>.part, checked, and then renamed. At the end the script
writes <outdir>/MANIFEST.txt (each file and where it came from) and
<outdir>/.retail-files, a copy of the list that it installed. `verify`
checks every file of <outdir> against the list: all the files must be
there, with the correct size and SHA-256, and no others. Exit status 0 if
they are, 1 if not. `find` shows which file is the disc and which the
patch. `scan` writes the list again from the disc and the patch.

Exit status 3 if the disc image or the patch is missing or is not a
known-good file: the message tells you what to supply.

`ranges` writes or checks build/retail-ranges.txt from the installed game
<retaildir>: the retail game DLLs inside the disc's .rez archives, which
the build writes zeros over, and each archive's SHA-256 after that (see
that file). The patch's archives are not in it: assets/update/ has them
with their game DLLs zeroed already (build/assets.py). build/mkinstall.py
reads the two lists: the install scripts of a public archive read the same
byte ranges out of the player's disc image.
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
    """The disc image of the list ("D")."""
    def __init__(self, ident, label, blocks, size, sha, name):
        self.id, self.label, self.blocks = ident, label, int(blocks)
        self.size, self.sha, self.name = int(size), sha, name


class Patch:
    """One form of the patch archive of the list ("P"): zip or 7z."""
    def __init__(self, ident, fmt, size, sha, name):
        self.id, self.fmt, self.size, self.sha, self.name = ident, fmt, int(size), sha, name


class File:
    """One file of the install ("F"), and its way ("W")."""
    def __init__(self, path, size, sha):
        self.path, self.size, self.sha = path, int(size), sha
        self.kind, self.ranges, self.member = None, [], None


class List:
    def __init__(self, path=LIST):
        self.disc = None
        self.patches = []                   # the forms of the one patch
        self.files = []
        for line in open(path, encoding="utf-8"):
            line = line.rstrip("\n")
            if not line or line.startswith("#"):
                continue
            f = line.split("\t")
            if f[0] == "D":
                self.disc = Disc(*f[1:7])
            elif f[0] == "P":
                self.patches.append(Patch(*f[1:6]))
            elif f[0] == "F":
                self.files.append(File(*f[1:4]))
            elif f[0] == "W" and f[1] == "copy":
                self.files[-1].kind = "copy"
                for r in f[2].split(" "):
                    ident, off, n = r.split(":")
                    self.files[-1].ranges.append((ident, int(off), int(n)))
            elif f[0] == "W" and f[1] == "patch":
                self.files[-1].kind = "patch"
                self.files[-1].member = f[2].split(":", 1)[1]
            else:
                sys.exit(f"discs.py: {path}: an unknown line: {line[:60]}")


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
    """The Joliet file system of an image (the names as Windows shows them):
    {path: (extent, size)}."""
    def __init__(self, img):
        self.img, self.files = img, {}
        root = None
        for lba in range(16, 32):
            vd = img.read(lba * SECTOR, SECTOR)
            if vd[1:6] != b"CD001" or vd[0] == 255:
                break
            if vd[0] == 2 and vd[88:91] in (b"%/@", b"%/C", b"%/E"):
                root = vd[156:190]
        if root is None:
            raise ValueError("no Joliet volume descriptor")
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
            name = raw.decode("utf-16-be").split(";")[0]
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


def find_disc(lst, args, check, say):
    """(the Image of the disc, None), or (None, why not)."""
    sums = known_sums() if check else {}
    seen, why = set(), None
    for p in candidates(args, IMAGE_EXTS):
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
        if vol != (lst.disc.label, lst.disc.blocks):
            say(f"   {os.path.basename(p)}: not the disc of this release")
            continue
        say(f"   {os.path.basename(p)}: {lst.disc.name}")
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
        return img, None
    return None, why


def find_patch(lst, args, check, say, disc=None):
    """(the patch archive's path and its Patch, None), or (None, why not).
    A file of the right size is hashed; the disc image is skipped."""
    others = []
    skip = {os.path.realpath(p) for p in (disc.sources() if disc else [])}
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


def missing_message(lst, disc_why, patch_why, have_disc, have_patch):
    lines = ["error: the retail game's disc image or its 2.2 patch is missing, or is not the known-good file."]
    if not have_disc:
        lines.append(f"  {lst.disc.name} (volume label \"{lst.disc.label}\", {lst.disc.blocks} blocks): "
                     + (disc_why or "not found"))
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

def correct(path, f):
    return os.path.isfile(path) and os.path.getsize(path) == f.size and \
        sha256_file(path) == f.sha


def install(outdir, args):
    lst = List()
    check = os.environ.get(CHECK_ENV, "1") != "0"
    img, disc_why = find_disc(lst, args, check, print)
    patch, patch_why = find_patch(lst, args, check, print, img)
    if not img or not patch:
        print(missing_message(lst, disc_why, patch_why, img, patch), file=sys.stderr)
        return 3
    patch_path, form = patch
    outdir = os.path.abspath(outdir)
    os.makedirs(outdir, exist_ok=True)
    stamp = os.path.join(outdir, ".retail-files")
    if os.path.exists(stamp):
        os.unlink(stamp)                   # not whole until the end
    todo = [f for f in lst.files if not correct(os.path.join(outdir, f.path), f)]
    kept = len(lst.files) - len(todo)
    arc = None
    if any(f.kind == "patch" for f in todo):
        work = os.path.join(os.path.dirname(outdir), f".{os.path.basename(outdir)}.patch")
        if form.fmt == "7z":
            print(f"   unpacking {os.path.basename(patch_path)} (7z)")
        try:
            arc = Archive(patch_path, form.fmt, work)
        except (OSError, ValueError, zipfile.BadZipFile) as e:
            print(f"error: {os.path.basename(patch_path)}: {e}", file=sys.stderr)
            return 1
    # the disc's files in the order of their data: one pass forward
    todo.sort(key=lambda f: (f.kind != "copy", f.ranges[0][1] if f.ranges else 0))
    written = 0
    for f in todo:
        dest = os.path.join(outdir, f.path)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        part = dest + ".part"
        h, size = hashlib.sha256(), 0
        try:
            with open(part, "wb") as out:
                if f.kind == "copy":
                    gen = (b for _i, off, n in f.ranges for b in img.chunks(off, n))
                else:
                    gen = arc.chunks(f.member)
                for b in gen:
                    h.update(b)
                    size += len(b)
                    out.write(b)
        except (EOFError, ValueError, zipfile.BadZipFile, zlib.error) as e:
            os.unlink(part)
            print(f"error: {f.path}: cannot read it ({e or 'the image ends too soon'})", file=sys.stderr)
            return 1
        if size != f.size or h.hexdigest() != f.sha:
            os.unlink(part)
            print(f"error: {f.path} is not the retail file (SHA-256 {h.hexdigest()}, "
                  f"the list has {f.sha}): the disc image or the patch is not a correct copy",
                  file=sys.stderr)
            return 1
        os.replace(part, dest)
        written += 1
    if arc:
        arc.close()
    with open(os.path.join(outdir, "MANIFEST.txt"), "w") as m:
        m.write(f"# {RELEASE}: where each file came from (build/discs.py)\n")
        for f in sorted(lst.files, key=lambda f: f.path.lower()):
            origin = (f"{lst.disc.name}" if f.kind == "copy"
                      else f"{form.name}:{f.member}")
            m.write(f"{f.path}\t{origin}\n")
    with open(LIST, "rb") as src, open(stamp, "wb") as out:
        out.write(src.read())
    print(f"   {written} files written, {kept} already correct -> {outdir}")
    return 0


def verify(outdir):
    lst = List()
    bad = []
    want = {f.path for f in lst.files} | {"MANIFEST.txt", ".retail-files"}
    for f in lst.files:
        p = os.path.join(outdir, f.path)
        if not os.path.isfile(p):
            bad.append(f"missing  {f.path}")
        elif os.path.getsize(p) != f.size or sha256_file(p) != f.sha:
            bad.append(f"changed  {f.path}")
    for top, _dirs, names in os.walk(outdir):
        for n in names:
            rel = os.path.relpath(os.path.join(top, n), outdir).replace(os.sep, "/")
            if rel not in want:
                bad.append(f"extra    {rel}")
    for line in bad:
        print(f"   {line}")
    if bad:
        return 1
    print(f"   all {len(lst.files)} files match build/retail-files.txt")
    return 0


# --- scan: the list, written again from the disc and the patch ---------------------

# The disc (its volume label and size), its folders the install takes (and
# where each goes), and the patch's two forms (format, size, SHA-256, name).
SCAN_DISC = ("eu", "SHOGO", 348439, "Shogo - Mobile Armor Division (Europe)")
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
## Division (Europe), as its setup installs it from the disc (the Game,
## Data and Movies folders), with Monolith's 2.2 patch over it. This list
## holds no game data. It tells build/discs.py (`make retail`) which bytes
## of the disc image, or which file of the patch, make each file, and what
## each file must be (its size and SHA-256). `build/discs.py scan` writes it
## again from the disc and the patch.
##
## D <id> <volume label> <volume blocks> <image size> <image SHA-256> <redump name>
##   The disc image, recognised by its volume label and its volume size
##   (blocks of 2048 bytes). The image size and SHA-256 are those of the
##   .iso made from the redump .bin (2048-byte sectors, every sector of the
##   .bin).
## P <id> zip|7z <size> <SHA-256> <name>
##   A form of the patch archive, recognised by its size and SHA-256. Every
##   form of one patch holds the same files under the same names.
## F <path> <size> <SHA-256>
##   One installed file: its path in the game directory, its size and
##   SHA-256.
## W copy <id>:<offset>:<length> ...
##   The file is those byte ranges of the disc image (of its 2048-byte-
##   sector form), joined.
## W patch <id>:<path>
##   The file is that file of the patch archive.
## The fields are separated by one TAB.
"""


def scan(args):
    """Write build/retail-files.txt again from the disc image and the patch
    (each form of it that is there: their files must be the same)."""
    ident, label, blocks, name = SCAN_DISC
    lst = List.__new__(List)
    lst.disc = Disc(ident, label, blocks, 0, "", name)
    lst.patches = [Patch(SCAN_PATCH, *f) for f in SCAN_FORMS]
    img, why = find_disc(lst, args, False, print)
    if not img:
        sys.exit(missing_message(lst, why, None, img, True))
    work = os.path.join(REPO, "out", ".scan-patch")
    found = []
    for form in lst.patches:
        one = List.__new__(List)
        one.patches = [form]
        (got, _why) = find_patch(one, args, True, lambda s: None, img)
        if got:
            print(f"   {os.path.basename(got[0])}: the 2.2 patch ({form.name})")
            found.append((got[0], form))
    if not found:
        sys.exit(missing_message(lst, None, None, img, None))
    h, size = hashlib.sha256(), 0
    whole = img.length // RAW_SECTOR * SECTOR if img.raw else img.length
    for b in img.chunks(0, whole):
        h.update(b)
        size += len(b)
    lines = [HEAD, f"D\t{ident}\t{label}\t{blocks}\t{size}\t{h.hexdigest()}\t{name}\n"]
    lines += [f"P\t{f.id}\t{f.fmt}\t{f.size}\t{f.sha}\t{f.name}\n" for f in lst.patches]
    iso = Iso(img)
    files = {}                              # lower-case path -> [path, kind, where]
    for path, (ext, sz) in iso.files.items():
        for folder, dest in SCAN_FOLDERS:
            if path.lower().startswith(folder.lower()):
                p = dest + path[len(folder):]
                if p.lower() in files:
                    raise ValueError(f"{p}: on the disc twice")
                files[p.lower()] = [p, "copy", (ext * SECTOR, sz)]
    contents = []
    for path, form in found:
        arc = Archive(path, form.fmt, work)
        contents.append({m: hashlib.sha256(b"".join(arc.chunks(m))).hexdigest() for m in arc.names})
        arc.close()
    if any(c != contents[0] for c in contents[1:]):
        sys.exit("discs.py scan: the forms of the patch do not hold the same files")
    arc = Archive(found[0][0], found[0][1].fmt, work)
    for member in sorted(arc.names):
        old = files.get(member.lower())
        p = old[0] if old else member       # the disc's name, as on Windows
        files[member.lower()] = [p, "patch", member]
    for _k, (path, kind, where) in sorted(files.items()):
        h, size = hashlib.sha256(), 0
        if kind == "copy":
            gen, way = img.chunks(*where), f"copy\t{ident}:{where[0]}:{where[1]}"
        else:
            gen, way = arc.chunks(where), f"patch\t{SCAN_PATCH}:{where}"
        for b in gen:
            h.update(b)
            size += len(b)
        lines.append(f"F\t{path}\t{size}\t{h.hexdigest()}\n")
        lines.append(f"W\t{way}\n")
        print(f"   {size:11} {path} ({kind})")
    arc.close()
    with open(LIST, "w", encoding="utf-8") as out:
        out.writelines(lines)
    print(f"   {len(files)} files -> {os.path.relpath(LIST, REPO)}")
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
##
## ZERO <release> <archive> <offset> <size> <entry>
##   A retail game DLL in an archive: the build writes zeros over its data
##   in the game directory's copy. The offset is in the archive.
## ZSUM <release> <archive> <size> <SHA-256>
##   The game directory's copy of that archive, with those zeros.
## The fields are separated by one TAB.
"""


def ranges_text(retaildir):
    sys.path.insert(0, os.path.join(REPO, "ext", "tools"))
    import retailextract as rx  # noqa: E402  (ext/tools: the layout, rez_pe_entries)
    disc = {f.path.lower() for f in List().files if f.kind == "copy"}
    lines = [RANGES_HEAD.rstrip("\n")]
    for name in rx.REZ:
        if name.lower() not in disc:
            continue
        path = os.path.join(retaildir, name)
        hits = rx.rez_pe_entries(path)
        if not hits:
            continue
        data = bytearray(open(path, "rb").read())
        for ename, pos, sz in sorted(hits, key=lambda h: h[1]):
            lines.append(f"ZERO\t{RELEASE}\t{name}\t{pos}\t{sz}\t{ename}")
            data[pos:pos + sz] = bytes(sz)
        lines.append(f"ZSUM\t{RELEASE}\t{name}\t{len(data)}\t{hashlib.sha256(data).hexdigest()}")
    return "\n".join(lines) + "\n"


def ranges(mode, retaildir):
    text = ranges_text(retaildir)
    if mode == "write":
        with open(RANGES, "w", encoding="utf-8") as f:
            f.write(text)
        print(f"   wrote {RANGES}")
        return 0
    old = open(RANGES, encoding="utf-8").read() if os.path.exists(RANGES) else ""
    if old != text:
        print("error: build/retail-ranges.txt is not what the retail game gives: "
              "run make retail-ranges", file=sys.stderr)
        return 1
    print("   build/retail-ranges.txt matches the retail game")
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
        img, why = find_disc(lst, a[1:], check, print)
        patch, pwhy = find_patch(lst, a[1:], check, print, img)
        if not img or not patch:
            print(missing_message(lst, why, pwhy, img, patch), file=sys.stderr)
            return 3
        return 0
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main())
