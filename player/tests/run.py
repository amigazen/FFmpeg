#!/usr/bin/env python3
"""Run FFreeplay in FS-UAE on a copy of an Amiga system disk.

    run.py --rom FILE --system DIR [--file F]... [--set 'x = y']...
           [--limit S] [--keep DIR] BUILD LINE...

DIR is the unpacked system disk (Host/scripts/ffsread.py makes one from a
hard disk image).  With RTG, AHI and ReAction in it, those are used; add
--rtg for the emulated graphics card.  BUILD is the FFmpeg build with FFreeplay.
Each LINE is a line of the start-up script, run after LoadMonDrvs, IPrefs
and RexxMast; its output is printed.
"""
import argparse, glob, os, shutil, subprocess, sys, tempfile, time

FSUAE = os.environ.get("FSUAE", "/Applications/FS-UAE.app/Contents/MacOS/fs-uae")
ap = argparse.ArgumentParser()
ap.add_argument("build"); ap.add_argument("line", nargs="+")
ap.add_argument("--rom", required=True); ap.add_argument("--system", required=True)
ap.add_argument("--file", action="append", default=[])
ap.add_argument("--set", action="append", default=[])
ap.add_argument("--rtg", action="store_true"); ap.add_argument("--workbench", action="store_true")
ap.add_argument("--limit", type=int, default=60); ap.add_argument("--keep")
o = ap.parse_args()
top = tempfile.mkdtemp(prefix="ffreeplay-emu-"); d = top + "/dh0"
os.mkdir(d); os.mkdir(top + "/base")
for x in "C Libs Devs Classes L S Fonts Prefs Rexxc System".split():
    if os.path.isdir(o.system + "/" + x):
        subprocess.check_call(["cp", "-Rc", o.system + "/" + x, d + "/" + x])
for x in "S", "T", "Libs", "FF": os.makedirs(d + "/" + x, exist_ok=True)
for f in glob.glob(o.build + "/lib*/*.library"):
    shutil.copyfile(f, d + "/Libs/" + os.path.basename(f))
for f in [o.build + "/FFreeplay", o.build + "/player/grab", o.build + "/player/rtgscreen", o.build + "/player/key"] + o.file:
    shutil.copy(f, d)
s = """FailAt 9999
Stack 16384
C:SetPatch QUIET
MakeDir RAM:T RAM:ENV RAM:ENV/Sys RAM:Clipboards
Assign T: RAM:T
Assign ENV: RAM:ENV
Assign CLIPS: RAM:Clipboards
Assign REXX: S:
If EXISTS SYS:Classes
  Assign LIBS: SYS:Classes ADD
EndIf
If EXISTS SYS:Prefs/Env-Archive
  Assign ENVARC: SYS:Prefs/Env-Archive
  C:Copy >NIL: ENVARC: RAM:ENV ALL NOREQ QUIET
EndIf
"""
for c in "C:LoadMonDrvs", "C:IPrefs", "SYS:System/RexxMast >NIL:":
    if os.path.exists(d + "/" + c.split(":", 1)[1].split()[0]): s += c + "\n"
# LoadMonDrvs alone does not start this one
if o.rtg and os.path.exists(d + "/Devs/Monitors/uaegfx"): s += "SYS:Devs/Monitors/uaegfx\n"
if o.workbench: s += "C:LoadWB\nWait 3\n"
s += "Echo started >SYS:T/started\nExecute SYS:S/Test\nEcho done >SYS:T/done\n"
open(d + "/S/Startup-Sequence", "w").write(s)
t = "FailAt 9999\n"
# datatypes.library, and so ReAction, opens only after this
if os.path.exists(d + "/C/AddDataTypes"): t += "AddDataTypes >SYS:T/dt LIST\n"
for i, c in enumerate(o.line):
    a = c.split(" ", 1)
    t += c + "\n" if ">" in c else "%s >SYS:T/out%02d %s\n" % (a[0], i, (a + [""])[1])
open(d + "/S/Test", "w").write(t)
cfg = ["[fs-uae]", "base_dir = " + top + "/base", "hard_drive_0 = " + d,
       "kickstart_file = " + os.path.abspath(o.rom), "amiga_model = A1200",
       "cpu = 68030", "fpu = 68882", "zorro_iii_memory = 131072", "uae_cpu_speed = max",
       "volume = 0", "automatic_input_grab = 0", "joystick_port_0 = none",
       "joystick_port_1 = none", "window_width = 640", "window_height = 480"]
if o.rtg: cfg += ["graphics_card = uaegfx", "graphics_memory = 16384"]
open(top + "/t.fs-uae", "w").write("\n".join(cfg + o.set) + "\n")
t = time.time()
p = subprocess.Popen([FSUAE, top + "/t.fs-uae", "-ApplePersistenceIgnoreState", "YES"],
                     stdout=open(top + "/log", "w"), stderr=subprocess.STDOUT)
while time.time() - t < o.limit and p.poll() is None and not os.path.exists(d + "/T/done"):
    time.sleep(0.2)
done = os.path.exists(d + "/T/done"); time.sleep(0.3); p.terminate()
try: p.wait(5)
except subprocess.TimeoutExpired: p.kill(); p.wait()
for i, c in enumerate(o.line):
    f = d + "/T/out%02d" % i
    if os.path.exists(f): print("> %s\n%s" % (c, open(f, encoding="latin-1").read()))
print("%s after %.0f s" % ("finished" if done else "TIMED OUT" if
      os.path.exists(d + "/T/started") else "DID NOT BOOT", time.time() - t))
if o.keep:
    os.makedirs(o.keep, exist_ok=True)
    for f in glob.glob(d + "/*.ppm"):
        shutil.move(f, o.keep)
    shutil.copy(top + "/log", o.keep)
shutil.rmtree(top)
sys.exit(not done)
