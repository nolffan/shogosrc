#!/usr/bin/env python3
"""Split a long-format import library into two libraries.

  splitimplib.py <in.lib> <imports.lib> <descriptor.lib>

<imports.lib> gets the members of the imported functions (one object for
each import). <descriptor.lib> gets the three members of the DLL itself:
__IMPORT_DESCRIPTOR_<dll>, __NULL_IMPORT_DESCRIPTOR and the
<dll>_NULL_THUNK_DATA. The member bytes do not change. Each output has the
two linker members (the symbol tables) that LINK reads.

A link that names <imports.lib> early and <descriptor.lib> late loads the
import objects early and the import descriptor late. One library cannot do
this: LINK loads the descriptor in the same search as the first import of
the library.
"""
import struct
import sys

DESCRIPTOR_MARKS = (b"__IMPORT_DESCRIPTOR_", b"__NULL_IMPORT_DESCRIPTOR",
                    b"_NULL_THUNK_DATA")


def members(data):
    """[(offset, header, body)] of the archive, linker members included."""
    assert data[:8] == b"!<arch>\n", "not an archive"
    out = []
    pos = 8
    while pos + 60 <= len(data):
        hdr = data[pos:pos + 60]
        size = int(hdr[48:58])
        out.append((pos, hdr, data[pos + 60:pos + 60 + size]))
        pos += 60 + size + (size & 1)
    return out


def symbols(first):
    """{member offset: [symbol]} from the first linker member."""
    n = struct.unpack(">I", first[:4])[0]
    offs = struct.unpack(">%dI" % n, first[4:4 + 4 * n])
    names = first[4 + 4 * n:].split(b"\0")[:n]
    syms = {}
    for off, name in zip(offs, names):
        syms.setdefault(off, []).append(name)
    return syms


def header(name, size):
    h = b"%-16s%-12s%-6s%-6s%-8s%-10d`\n" % (name, b"0", b"", b"", b"0", size)
    assert len(h) == 60
    return h


def write(path, objs):
    """Write an archive of objs, [(header, body, [symbol])], in that order."""
    names = [(s, i) for i, (_, _, syms) in enumerate(objs) for s in syms]
    first_sz = 4 + 4 * len(names) + sum(len(s) + 1 for s, _ in names)
    second_sz = (4 + 4 * len(objs) + 4 + 2 * len(names)
                 + sum(len(s) + 1 for s, _ in names))
    pos = 8 + 60 + first_sz + (first_sz & 1) + 60 + second_sz + (second_sz & 1)
    offsets = []
    for _, body, _ in objs:
        offsets.append(pos)
        pos += 60 + len(body) + (len(body) & 1)
    first = (struct.pack(">I", len(names))
             + b"".join(struct.pack(">I", offsets[i]) for _, i in names)
             + b"".join(s + b"\0" for s, _ in names))
    srt = sorted(names)
    second = (struct.pack("<I", len(objs))
              + b"".join(struct.pack("<I", o) for o in offsets)
              + struct.pack("<I", len(srt))
              + b"".join(struct.pack("<H", i + 1) for _, i in srt)
              + b"".join(s + b"\0" for s, _ in srt))
    assert (len(first), len(second)) == (first_sz, second_sz)
    blob = b"!<arch>\n"
    for body in (first, second):
        blob += header(b"/", len(body)) + body + (b"\n" if len(body) & 1 else b"")
    for hdr, body, _ in objs:
        blob += hdr + body + (b"\n" if len(body) & 1 else b"")
    with open(path, "wb") as f:
        f.write(blob)


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    src, imports_lib, descriptor_lib = sys.argv[1:]
    mems = members(open(src, "rb").read())
    syms = symbols(mems[0][2])
    objs = [(hdr, body, syms[off]) for off, hdr, body in mems[2:] if off in syms]
    # a long-name table ("//") would follow the linker members; an import
    # library made by LINK has none (each member is named after the DLL)
    assert all(not hdr.startswith(b"//") for _, hdr, _ in mems), "long names"
    desc = [o for o in objs if any(m in s for s in o[2] for m in DESCRIPTOR_MARKS)]
    imps = [o for o in objs if o not in desc]
    assert len(desc) == 3, "expected 3 descriptor members, found %d" % len(desc)
    write(imports_lib, imps)
    write(descriptor_lib, desc)
    print("%s: %d import members; %s: %d descriptor members"
          % (imports_lib, len(imps), descriptor_lib, len(desc)))


if __name__ == "__main__":
    main()
