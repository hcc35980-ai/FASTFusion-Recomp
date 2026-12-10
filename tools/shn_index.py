#!/usr/bin/env python3
"""Where each shader is in the game files of a game that keeps them in LZ4-packed "SHN!" files (FAST Fusion).

    tools/shn_index.py <romfs> <blob dir> [<blob dir> ...] > runtime/nvn/shader_shn.txt

A blob dir is cache/blobs of a run: the shaders the game used, kept on this machine (see shader_blob_keep in
runtime/nvn/shader_prep.c). Each one is looked for in the game files, and found ones get a line:

    <hash> <file under romfs> <packed start> <packed end> <unpacked size> <offset> <size> <const offset> <const size>

Only locations and hashes: no game code. The preparation unpacks that part of the player's own file at the start and
checks the hash before it uses what it finds there.
"""
import os
import struct
import sys

EXTS = ('.shdr', '.w3d', '.w3p', '.vma')


def lz4(src, limit=1 << 26):
    out = bytearray()
    i = 0
    while i < len(src):
        t = src[i]
        i += 1
        n = t >> 4
        if n == 15:
            while True:
                b = src[i]
                i += 1
                n += b
                if b != 255:
                    break
        out += src[i:i + n]
        i += n
        if i >= len(src):
            break
        off = src[i] | src[i + 1] << 8
        i += 2
        if off == 0 or off > len(out):
            raise ValueError('bad offset')
        m = (t & 15) + 4
        if (t & 15) == 15:
            while True:
                b = src[i]
                i += 1
                m += b
                if b != 255:
                    break
        for _ in range(m):
            out.append(out[-off])
        if len(out) > limit:
            raise ValueError('too big')
    return bytes(out)


def streams(d):
    """(start, end, unpacked) of each packed part: the header's words give the candidates."""
    if d[:4] != b'SHN!' or len(d) < 8:
        return
    hs = struct.unpack_from('<I', d, 4)[0]
    if hs < 8 or hs > len(d) or hs % 4:
        return
    w = struct.unpack_from('<%dI' % (hs // 4), d)
    for s in sorted(set(x for x in w if hs <= x < len(d))):
        best = None
        for e in sorted(set([len(d)] + [x for x in w if s < x <= len(d)] + [s + x for x in w if s + x <= len(d)])):
            try:
                o = lz4(d[s:e])
            except (ValueError, IndexError):
                continue
            if not best or len(o) > len(best[2]):
                best = (s, e, o)
        if best:
            yield best


def fnv(b):
    h = 0xcbf29ce484222325
    for c in b:
        h = ((h ^ c) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def main():
    romfs, dirs = sys.argv[1], sys.argv[2:]
    want = {}
    for bd in dirs:
        for name in os.listdir(bd):
            if len(name) != 20 or not name.endswith('.bin'):
                continue
            x = open(os.path.join(bd, name), 'rb').read()
            magic, size, coff, csize = struct.unpack_from('<4I', x)
            code = x[16:16 + size]
            if magic != 0x3142534C or len(code) != size or fnv(code) != int(name[:16], 16):
                continue
            want[int(name[:16], 16)] = (code, coff, csize)
    found = {}
    for root, _, files in sorted(os.walk(romfs)):
        for f in sorted(files):
            if not f.endswith(EXTS):
                continue
            path = os.path.join(root, f)
            rel = os.path.relpath(path, romfs).replace(os.sep, '/')
            d = open(path, 'rb').read()
            for s, e, o in streams(d):
                for h, (code, coff, csize) in want.items():
                    if h in found:
                        continue
                    at = o.find(code)
                    if at >= 0:
                        found[h] = (rel, s, e, len(o), at, len(code), coff, csize)
    for h in sorted(found):
        rel, s, e, n, at, size, coff, csize = found[h]
        print('%016x %s %d %d %d %d %d %d %d' % (h, rel, s, e, n, at, size, coff, csize))
    print('%d of %d shaders found' % (len(found), len(want)), file=sys.stderr)


if __name__ == '__main__':
    main()
