"""Leaves the real app running while using every shortcut, and checks that memory and handles do not creep up.
A leak only shows over many minutes, so this one is long on purpose. soak_test.py <exe> <work folder> [minutes]"""
import atexit, ctypes, os, random, subprocess, sys, time
u = ctypes.WinDLL("user32"); u.FindWindowW.restype = ctypes.c_void_p; u.PostMessageW.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_size_t, ctypes.c_ssize_t]
exe, d = sys.argv[1], os.path.abspath(sys.argv[2]); mins = float(sys.argv[3]) if len(sys.argv) > 3 else 9; os.makedirs(d, exist_ok=True); trace = os.path.join(d, "trace.txt")
if u.FindWindowW("DesktopDogApp", None): sys.exit("another copy is running")
open(trace, "w").close(); open(os.path.join(d, "dog.ini"), "w").write("breed=0\nprofile=1\nsound=0\n"); random.seed(4)
atexit.register(lambda: p.poll() is None and p.terminate())   # never leave a copy running
p = subprocess.Popen([exe], env=dict(os.environ, DOG_DATA=d, DOG_TRACE=trace)); time.sleep(3); app = u.FindWindowW("DesktopDogApp", None); end = time.time() + mins * 60; k = 0
class Gui(ctypes.Structure): _fields_ = [("cb", ctypes.c_uint), ("flags", ctypes.c_uint), ("windows", ctypes.c_void_p * 6), ("caret", ctypes.c_long * 4)]
u.GetWindowThreadProcessId.argtypes = [ctypes.c_void_p, ctypes.c_void_p]; tid = u.GetWindowThreadProcessId(app, None); touched = []
def rest(secs):   # an open menu pauses the app, so notice if a person uses it during the run
    for _ in range(int(secs * 2)):
        g = Gui(cb=ctypes.sizeof(Gui)); u.GetGUIThreadInfo(tid, ctypes.byref(g)); touched.extend([1] if g.flags & 20 else []); time.sleep(.5)
while time.time() < end and p.poll() is None:
    k += 1
    if k % 6 == 0: u.PostMessageW(app, 0x111, 200 + k // 6 % 3, 0)            # change breed
    elif k % 11 == 0: [(u.PostMessageW(app, 0x312, 6, 0), time.sleep(2)) for _ in range(2)]   # hide, show
    else: u.PostMessageW(app, 0x312, random.choice((1, 2, 3, 4, 5, 8, 9)), 0)
    rest(9)
alive = p.poll() is None; u.PostMessageW(app, 0x10, 0, 0); rc = p.wait(10) if alive else p.returncode
rows = [l.split("|") for l in open(trace).read().splitlines()]; num = lambda f, n: float(next(x for x in f if x.startswith(n + " ")).split()[1])
third = len(rows) // 3; early, late = rows[third // 2:third], rows[-third // 2:]; avg = lambda r, n: sum(num(f, n) for f in r) / len(r); low = lambda r, n: min(num(f, n) for f in r); bad = 0
if touched: print("  NOTE  someone opened the menu during the run; the gap and handle checks do not count")
def check(ok, name):
    global bad; bad += not ok; print("  PASS " if ok else "  FAIL ", name)
check(alive and rc == 0, "ran %.0f minutes and exited cleanly (%s)" % (mins, rc))
check(low(late, "private") < low(early, "private") * 1.15 + 10, "memory floor steady: %.0f MB early, %.0f MB late (peak %.0f)" % (low(early, "private"), low(late, "private"), max(num(f, "private") for f in rows)))
check(low(late, "handles") < low(early, "handles") + 25, "handles steady: %.0f early, %.0f late" % (low(early, "handles"), low(late, "handles"))); check(low(late, "gdi") <= low(early, "gdi") + 5, "GDI objects steady: %.0f, %.0f" % (low(early, "gdi"), low(late, "gdi")))
gaps = [float(b[0]) - float(a[0]) for a, b in zip(rows, rows[1:])]; check(max(gaps) < 4, "never froze: longest gap %.1f s" % max(gaps)); print("  average cpu %.2f%% of one core, %d different activities" % ((num(rows[-1], "cpu") - num(rows[0], "cpu")) / (float(rows[-1][0]) - float(rows[0][0])) * 100, len({f[1] for f in rows}))); print(bad, "failure(s)"); sys.exit(bad)
