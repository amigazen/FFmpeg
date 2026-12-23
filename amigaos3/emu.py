#!/usr/bin/env python3
"""Run a build in FS-UAE, on a real Kickstart.

    emu.py --rom FILE --system DIR [--file F]... [--set 'x = y']... BUILD CMD...

BUILD is a build directory: its .libraries go to LIBS:, its programs to the
current directory, with each --file.  --system holds, from the Workbench disk
for that Kickstart, C/SetPatch and the libraries mathieeedoubbas and
mathieeedoubtrans in Libs.  Each CMD is an AmigaDOS
command line; its output and return code are printed.  Files that the
commands write can be kept with --keep DIR.

The machine is a 68030 with a 68882.  Without FPU (--set 'cpu = 68020'), use
Kickstart 3.1.4 or later: in mathieeesingbas.library of the A1200, A4000 and
CD32 ROMs of 3.1, IEEESPMul and IEEESPDiv then jump into a table and crash.
A 68040 (--set 'cpu = 68040-NOMMU') needs 68040.library in Libs too.
"""
import argparse, glob, os, re, shutil, subprocess, sys, tempfile, time

FSUAE = os.environ.get("FSUAE", "/Applications/FS-UAE.app/Contents/MacOS/fs-uae")
ap = argparse.ArgumentParser()
ap.add_argument("build"); ap.add_argument("cmd", nargs="+")
ap.add_argument("--rom", required=True); ap.add_argument("--system", required=True)
ap.add_argument("--file", action="append", default=[])
ap.add_argument("--set", action="append", default=[])
ap.add_argument("--limit", type=int, default=60); ap.add_argument("--keep")
o = ap.parse_args()

top = tempfile.mkdtemp(prefix="ffmpeg-emu-"); d = top + "/dh0"
for x in "/base", "/dh0/S", "/dh0/Libs", "/dh0/T": os.makedirs(top + x)
for f in glob.glob(o.build + "/lib*/*.library"):
    shutil.copyfile(f, d + "/Libs/" + os.path.basename(f))
for x in "C", "Libs":
    shutil.copytree("%s/%s" % (o.system, x), "%s/%s" % (d, x), dirs_exist_ok=True)
for f in [o.build + "/ffmpeg", o.build + "/ffprobe"] + o.file:
    if os.path.exists(f): shutil.copy(f, d)
here = os.path.dirname(os.path.abspath(__file__))
subprocess.check_call([here + "/ac-cc", "-o", d + "/setup", here + "/tests/setup.c"])
s = "FailAt 9999\nC:SetPatch QUIET\nStack 8192\nsetup\nEcho started >SYS:T/started\n"
for i, c in enumerate(o.cmd):
    prog, _, args = c.partition(" ")
    s += "%s >SYS:T/out%d %s\nEcho $RC >SYS:T/rc%d\n" % (prog, i, args, i)
s += "Echo done >SYS:T/done\n"
open(d + "/S/Startup-Sequence", "w").write(s)
cfg = ["[fs-uae]", "base_dir = " + top + "/base", "hard_drive_0 = " + d,
       "kickstart_file = " + os.path.abspath(o.rom), "amiga_model = A1200",
       "cpu = 68030", "fpu = 68882", "zorro_iii_memory = 131072", "uae_cpu_speed = max",
       "volume = 0", "automatic_input_grab = 0", "joystick_port_0 = none",
       "joystick_port_1 = none", "window_width = 360", "window_height = 284"]
open(top + "/t.fs-uae", "w").write("\n".join(cfg + o.set) + "\n")
t = time.time()
p = subprocess.Popen([FSUAE, top + "/t.fs-uae", "-ApplePersistenceIgnoreState", "YES"],
                     stdout=open(top + "/log", "w"), stderr=subprocess.STDOUT)
while time.time() - t < o.limit and p.poll() is None and not os.path.exists(d + "/T/done"):
    time.sleep(0.2)
done = os.path.exists(d + "/T/done"); time.sleep(0.3); p.terminate()
try: p.wait(5)
except subprocess.TimeoutExpired: p.kill(); p.wait()
bad = not done
for i, c in enumerate(o.cmd):
    f = lambda n: open("%s/T/%s%d" % (d, n, i), encoding="latin-1").read() \
        if os.path.exists("%s/T/%s%d" % (d, n, i)) else ""
    rc = f("rc").strip(); bad |= rc != "0"
    print("== %s -> %s\n%s" % (c, rc or "DID NOT FINISH", f("out")))
print("%s after %.0f s" % ("finished" if done else "TIMED OUT" if
      os.path.exists(d + "/T/started") else "DID NOT BOOT", time.time() - t))
if o.keep:
    os.makedirs(o.keep, exist_ok=True)
    for f in os.listdir(d):
        if os.path.isfile(d + "/" + f) and f not in ("ffmpeg", "ffprobe", "setup"):
            shutil.copy(d + "/" + f, o.keep)
shutil.rmtree(top)
sys.exit(bad)
