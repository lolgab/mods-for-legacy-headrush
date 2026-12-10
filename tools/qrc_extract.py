#!/usr/bin/env python3
"""qrc_extract -- write the Qt resources compiled into an `Evil` binary to a directory, with their real paths.

  qrc_extract.py <Evil> <outdir>

The binary carries one or more rcc bundles (tree, names, data). No symbols are needed: every tree root is found by
its shape, the names table by voting (each node's name offset has to land on a name entry whose stored qt_hash
matches), the data table by chaining entry sizes. Compressed (qCompress) entries are inflated. The output is meant
for tools/qml_harness only; it is the user's own firmware and must never be committed (CONTRIBUTING.md).
"""
import os
import re
import struct
import sys
import zlib
from collections import Counter


def qt_hash(units):
    h = 0
    for c in units:
        h = (h << 4) + c
        h ^= (h & 0xF0000000) >> 23
        h &= 0x0FFFFFFF
    return h


def name_entries(d):
    """{position: name} of every plausible rcc name entry ([be16 len][be32 hash][UTF-16BE chars])."""
    out = {}
    for m in re.finditer(rb"(?:\x00[\x20-\x7e]){1,200}", d):
        s = m.start()
        # a run can start in the middle of a longer one or after the entry's header: try every start inside the run
        for p in range(s, min(m.end(), s + 400), 2):
            if p < 6:
                continue
            n, h = struct.unpack_from(">HI", d, p - 6)
            if n == 0 or p + 2 * n > m.end():
                continue
            units = struct.unpack_from(">%dH" % n, d, p)
            if qt_hash(units) == h:
                out[p - 6] = bytes(units).decode("ascii", "replace")
    return out


class Tree:
    def __init__(self, d, at, node_size):
        self.d, self.at, self.ns = d, at, node_size

    def node(self, i):
        off = self.at + i * self.ns
        name, flags = struct.unpack_from(">IH", self.d, off)
        if flags & 2:
            count, first = struct.unpack_from(">II", self.d, off + 6)
            return name, flags, count, first
        _country, _lang, data = struct.unpack_from(">HHI", self.d, off + 6)
        return name, flags, None, data

    def walk(self, i=0, path=""):
        """(path, flags, data_offset) of every file under node i."""
        name, flags, count, first = self.node(i)
        if count is None:
            yield path, flags, first
            return
        if count > 5000:
            raise ValueError("not a tree")
        for c in range(first, first + count):
            cname, _f, _c, _x = self.node(c)
            yield from self.walk(c, (path, cname))


def find_trees(d):
    """Candidate tree roots: name 0, flags 2 (directory), first child 1."""
    for m in re.finditer(rb"\x00\x00\x00\x00\x00\x02", d):
        at = m.start()
        count, first = struct.unpack_from(">II", d, at + 6)
        if first == 1 and 0 < count < 200:
            for ns in (22, 14):
                yield Tree(d, at, ns)


def flatten(tree, names_base, names):
    out = []
    for path, flags, data in tree.walk():
        parts = []
        p = path
        while p:
            p, nameoff = p
            parts.append(names[names_base + nameoff])
        out.append(("/".join(reversed(parts)), flags, data))
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    d = open(sys.argv[1], "rb").read()
    outdir = sys.argv[2]
    names = name_entries(d)
    total = 0
    seen = set()
    for tree in find_trees(d):
        try:
            nodes = list(tree.walk())
        except (ValueError, struct.error, RecursionError):
            continue
        if not nodes:
            continue
        # names base: vote over every node's name offset
        offs = set()
        stack = [0]
        try:
            while stack:
                i = stack.pop()
                nm, _f, count, first = tree.node(i)
                if i:
                    offs.add(nm)
                if count is not None:
                    stack.extend(range(first, first + count))
        except struct.error:
            continue
        votes = Counter()
        sample = sorted(offs)[:40]
        for pos in names:
            for o in sample:
                votes[pos - o] += 1
        if not votes:
            continue
        base, n = votes.most_common(1)[0]
        if n < len(sample) * 0.9 or not all(base + o in names for o in offs):
            continue
        try:
            files = flatten(tree, base, names)
        except KeyError:
            continue
        # data base: chain the sizes of the entries in offset order
        datas = sorted({f[2] for f in files})
        if len(datas) < 2:
            continue
        gap = datas[1] - datas[0] - 4
        if gap < 0:
            continue
        data_base = None
        for m in re.finditer(re.escape(struct.pack(">I", gap)), d):
            b = m.start() - datas[0]
            if b < 0:
                continue
            ok = True
            for a, c in zip(datas[:20], datas[1:21]):
                if b + c + 4 > len(d) or struct.unpack_from(">I", d, b + a)[0] != c - a - 4:
                    ok = False
                    break
            if ok:
                data_base = b
                break
        if data_base is None or (tree.at, base, data_base) in seen:
            continue
        seen.add((tree.at, base, data_base))
        for path, flags, off in files:
            size, = struct.unpack_from(">I", d, data_base + off)
            blob = d[data_base + off + 4:data_base + off + 4 + size]
            if flags & 1:
                blob = zlib.decompress(blob[4:])
            dst = os.path.join(outdir, path)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with open(dst, "wb") as f:
                f.write(blob)
            total += 1
        print("tree @0x%x (%d-byte nodes): %d files" % (tree.at, tree.ns, len(files)))
    if not total:
        sys.exit("no rcc bundle found")
    print("%d files written to %s" % (total, outdir))


if __name__ == "__main__":
    main()
