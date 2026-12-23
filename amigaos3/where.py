#!/usr/bin/env python3
"""Turn the output of tests/where.c into names.  where.py BUILD PROGRAM FILE"""
import glob, struct, sys
def symbols(path):
    b = open(path, "rb").read(); p = 0; syms = {}; h = -1
    def u():
        nonlocal p
        p += 4
        return struct.unpack_from(">I", b, p - 4)[0]
    u()
    while u(): pass
    u(); a = u(); z = u(); p += 4 * (z - a + 1)
    while p < len(b):
        t = u() & 0x3fffffff
        if t in (0x3e9, 0x3ea): h += 1; n = u() & 0x3fffffff; p += 4 * n
        elif t == 0x3eb: h += 1; u()
        elif t == 0x3ec:
            while True:
                n = u()
                if not n: break
                p += 4 * n + 4
        elif t in (0x3f7, 0x3fc):
            while True:
                n = struct.unpack_from(">H", b, p)[0]; p += 2
                if not n: break
                p += 2 * n + 2
            p += -p % 4
        elif t == 0x3f0:
            while True:
                n = u()
                if not n: break
                nm = b[p:p + 4 * n].rstrip(b"\0").decode("latin-1"); p += 4 * n
                syms.setdefault(h, []).append((u(), nm))
        elif t == 0x3f1: n = u(); p += 4 * n
        elif t != 0x3f2: raise SystemExit("hunk %x" % t)
    return syms
cache = {}
for l in open(sys.argv[3]):
    w = l.split()
    if len(w) != 3 or w[1] == "hunks": print(l.rstrip()); continue
    if w[0] not in cache:
        cache[w[0]] = symbols(sys.argv[2] if w[0] == "program" else
                              glob.glob(sys.argv[1] + "/lib*/" + w[0])[0])
    o = int(w[2], 16)
    s = [x for x in cache[w[0]].get(int(w[1]), []) if x[0] <= o]
    n = max(s) if s else (0, "hunk" + w[1])
    print("   %-20s %s+%x" % (w[0], n[1], o - n[0]))
