import collections, os, re, sys
log = open(sys.argv[1], errors="replace").read()
files = {}
cur = re.compile(r"^(\S+?):(\d+):(\d+): (error|warning): (.*)$", re.M)
failed = set(re.findall(r"make: \*\*\* \[(?:[^\]]*: )?(\S+\.o)\] Error", log))
objs = [os.path.join(d, f) for d, _, n in os.walk(".") for f in n if f.endswith(".o")]
print("objects built %d, failed %d" % (len(objs), len(failed)))
kinds, warn = collections.Counter(), collections.Counter()
for f, l, c, k, m in cur.findall(log):
    (kinds if k == "error" else warn)[re.sub(r"'[^']*'", "'X'", m)[:90]] += 1
for t, c in (("errors", kinds), ("warnings", warn)):
    print("--", t)
    for m, n in c.most_common(25): print("%6d %s" % (n, m))
# Per translation unit: its first error with the source line, from the driver's
# per-file logs (AC_LOGDIR).
d = os.environ.get("AC_LOGDIR", "aclog")
firsts, where = collections.Counter(), {}
if os.path.isdir(d):
    for n in sorted(os.listdir(d)):
        m = re.search(r"^(\S+?):(\d+):(\d+): error: (.*)$",
                      open(os.path.join(d, n), errors="replace").read(), re.M)
        if m:
            k = "%s:%s %s" % (m[1].split("../")[-1], m[2], m[4][:70])
            firsts[k] += 1; where.setdefault(k, n)
    print("-- first error in each failing file (%d places)" % len(firsts))
    for k, n in firsts.most_common(int(os.environ.get("TOP", "40"))):
        print("%5d %s   [%s]" % (n, k, where[k]))
