"""The shared library part of ac-cc: what makes an Amiga .library.

A function is called through the library's jump table with its C arguments
on the stack, so one stub fits every function, whatever its arguments:

        move.l  _AVUtilBase,a0
        jmp     -N(a0)

slots/NAME.txt fixes the place of each function in the table.  New functions
go at the end; one that this build lacks keeps its slot, which returns 0.
"""
import fnmatch, os, re, struct

HERE = os.path.dirname(os.path.abspath(__file__))
FIRST = 8                       # exec's 4 slots, enter, leave, 2 reserved
BASES = {"avutil": "AVUtilBase", "avcodec": "AVCodecBase",
         "avformat": "AVFormatBase", "avfilter": "AVFilterBase",
         "avdevice": "AVDeviceBase", "swscale": "SWScaleBase",
         "swresample": "SWResampleBase", "postproc": "PostProcBase"}

def symbols(path):
    """Defined names of a hunk object: {name: 'code' | 'data' | 'bss'}."""
    b = open(path, "rb").read(); p = 0; kind = None; defs = {}; kinds = set()
    def long():
        nonlocal p
        p += 4
        return struct.unpack_from(">I", b, p - 4)[0]
    while p < len(b):
        t = long() & 0x3fffffff
        if t in (0x3e7, 0x3e8, 0x3f1): n = long(); p += 4 * n
        elif t in (0x3e9, 0x3ea):
            kind = "code" if t == 0x3e9 else "data"
            n = long() & 0x3fffffff; p += 4 * n
            if n: kinds.add(kind)
        elif t == 0x3eb: kind = "bss"; long()
        elif t in (0x3ec, 0x3ed, 0x3ee, 0x3f7, 0x3f8, 0x3f9):
            while True:
                n = long()
                if not n: break
                p += 4 * n + 4
        elif t == 0x3f0:
            while True:
                n = long()
                if not n: break
                p += 4 * n + 4
        elif t == 0x3ef:
            while True:
                h = long()
                if not h: break
                n = h & 0xffffff
                name = b[p:p + 4 * n].rstrip(b"\0").decode("latin-1"); p += 4 * n
                if h >> 24 in (1, 2, 3):
                    long(); defs[name[1:]] = kind
                else:
                    if h >> 24 in (130, 137): long()
                    n = long(); p += 4 * n
        elif t != 0x3f2: raise SystemExit("%s: unknown hunk %x" % (path, t))
    return defs, kinds

def pad(s):
    s = s.encode("latin-1")
    s += b"\0" * (-len(s) % 4)
    return struct.pack(">I", len(s) // 4), s

def ext(kind, name):
    n, s = pad("_" + name)
    return struct.pack(">I", kind << 24 | struct.unpack(">I", n)[0]) + s

def unit(name):
    return struct.pack(">I", 0x3e7) + b"".join(pad(name))

def stub(name, base, offset):
    return (unit(name) + struct.pack(">II", 0x3e9, 3)
            + struct.pack(">HIHhH", 0x2079, 0, 0x4ee8, -offset, 0x4e71)
            + struct.pack(">I", 0x3ef) + ext(1, name) + struct.pack(">I", 0)
            + ext(129, base) + struct.pack(">III", 1, 2, 0)
            + struct.pack(">I", 0x3f2))

def write_stubs(path, lib, major, slots, objs):
    """The link library: the base, a stub per function, constant tables."""
    base = BASES[lib]
    with open(path, "wb") as f:
        f.write(unit("%s.library/%d/%s" % (lib, major, base))
                + struct.pack(">III", 0x3eb, 1, 0x3ef) + ext(1, base)
                + struct.pack(">III", 0, 0, 0x3f2))
        for name, offset in slots: f.write(stub(name, base, offset))
        for o in objs:
            with open(o, "rb") as g: f.write(g.read())

def stub_info(path):
    """(file name, version, base) if path is a link library made above."""
    with open(path, "rb") as f: d = f.read(80)
    if d[:4] != b"\0\0\3\xe7": return None
    n = struct.unpack(">I", d[4:8])[0]
    m = re.fullmatch(rb"(\w+\.library)/(\d+)/(\w+)", d[8:8 + 4 * n].rstrip(b"\0"))
    return m and (m[1].decode(), int(m[2]), m[3].decode())

def lib_table(infos):
    """ff_libs[] in assembler; infos in link order, users before used."""
    s = "\tSECTION\tfflibs,DATA\n\tXDEF\t_ff_libs\n_ff_libs:\n"
    infos = infos[::-1]
    for i, (name, version, base) in enumerate(infos):
        s += "\tXREF\t_%s\n\tdc.l\tn%d,%d,_%s\n" % (base, i, version, base)
    s += "\tdc.l\t0,0,0\n"
    for i, x in enumerate(infos):
        s += "n%d:\tdc.b\t'%s',0\n" % (i, x[0])
    return s + "\tCNOP\t0,4\n"

def read_ver(path):
    """lib, major, minor and export patterns, from FFmpeg's lib*.ver."""
    t = open(path).read()
    lib = re.fullmatch(r"lib(\w+)\.ver", os.path.basename(path))[1]
    major = int(re.search(r"LIB\w+_(\d+)\s*{", t)[1])
    v = open(path[:-4] + ".version").read()
    minor = int(re.search(r"VERSION_MINOR=(\d+)", v)[1])
    pats = re.findall(r"([\w*]+);", t.split("global:")[1].split("local:")[0])
    return lib, major, minor, pats

def library(ver, objs, infos, stubs):
    """Update the slot list, write the stubs, return the head's assembler."""
    lib, major, minor, pats = read_ver(ver)
    funcs, tables = set(), []
    for o in objs:
        defs, kinds = symbols(o)
        out = {n: k for n, k in defs.items()
               if any(fnmatch.fnmatchcase(n, p) for p in pats)}
        funcs |= {n for n, k in out.items() if k == "code"}
        if "code" not in kinds and any(k == "data" for k in out.values()):
            tables.append(o)
    path = "%s/slots/%s.txt" % (HERE, lib)
    old = open(path).read().split() if os.path.exists(path) else []
    names = old + sorted(funcs - set(old))
    if names != old:
        with open(path, "w") as f: f.write("".join(n + "\n" for n in names))
    slots = [(n, 6 * (FIRST + 1 + i)) for i, n in enumerate(names) if n in funcs]
    write_stubs(stubs, lib, major, slots, tables)

    table = ["ff_lib_open", "ff_lib_close", "ff_lib_expunge", "ff_lib_null",
             "ff_lib_enter", "ff_lib_leave", "ff_lib_null", "ff_lib_null"]
    table += [n if n in funcs else "ff_lib_null" for n in names]
    s = """\tSECTION\tfflib,CODE
\tmoveq\t#-1,d0
\trts
\tXREF\t_ff_lib_init
romtag:
\tdc.w\t$4AFC
\tdc.l\tromtag,romend
\tdc.b\t$80,%d,9,0
\tdc.l\t_ff_libname,_ff_libid,inittab
romend:
\tCNOP\t0,4
inittab:
\tdc.l\t40,functab,0,_ff_lib_init
functab:
""" % major
    for n in sorted(set(table)): s += "\tXREF\t_%s\n" % n
    for n in table: s += "\tdc.l\t_%s\n" % n
    s += """\tdc.l\t-1
\tXDEF\t_ff_version
\tXDEF\t_ff_revision
\tXDEF\t_ff_libname
\tXDEF\t_ff_libid
_ff_version:\tdc.w\t%d
_ff_revision:\tdc.w\t%d
_ff_libname:\tdc.b\t'%s.library',0
\tdc.b\t'$VER: '
_ff_libid:\tdc.b\t'%s.library %d.%d (FFmpeg)',13,10,0
\tCNOP\t0,4
""" % (major, minor, lib, lib, major, minor)
    return lib, s + lib_table(infos) + "\tEND\n"
