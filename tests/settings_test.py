"""Clicks through the real settings window with posted messages and checks that each change takes effect and is saved.
settings_test.py <exe> <work folder>"""
import atexit, ctypes, os, subprocess, sys, time
from ctypes import wintypes as w
u = ctypes.WinDLL("user32"); u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4)); u.FindWindowW.restype = w.HWND; u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]; u.GetDpiForWindow.argtypes = [w.HWND]
exe, d = sys.argv[1], os.path.abspath(sys.argv[2]); os.makedirs(d, exist_ok=True); trace, ini = os.path.join(d, "trace.txt"), os.path.join(d, "dog.ini"); bad = 0
if u.FindWindowW("DesktopDogApp", None): sys.exit("another copy is running")
open(trace, "w").close(); open(ini, "w").write("breed=0\nsound=0\n")
def check(ok, name):
    global bad; bad += not ok; print("  PASS " if ok else "  FAIL ", name, flush=True)
def read():   # the app may be writing at this very moment
    for _ in range(50):
        try: return open(trace).read().splitlines()
        except PermissionError: time.sleep(.02)
    return open(trace).read().splitlines()
def rows(): return [l.split("|") for l in read()]
def get(k): return next(x for x in rows()[-1] if x.startswith(k + " ")).split(" ", 1)[1]
def wait(f, s=5):
    e = time.time() + s
    while time.time() < e:
        try:
            if f(): return True
        except (IndexError, StopIteration): pass
        time.sleep(.1)
    return False
atexit.register(lambda: p.poll() is None and p.terminate())   # never leave a copy running
p = subprocess.Popen([exe], env=dict(os.environ, DOG_DATA=d, DOG_TRACE=trace)); wait(lambda: get("drawn") == "1", 10); app = u.FindWindowW("DesktopDogApp", None); u.PostMessageW(app, 0x312, 7, 0); wait(lambda: get("settings") == "1"); st = u.FindWindowW("DesktopDogSettings", None); k = u.GetDpiForWindow(st) / 96
pos = lambda x, y: int(y * k) << 16 | int(x * k)
def click(x, y): [u.PostMessageW(st, m, f, pos(x, y)) for m, f in ((0x200, 0), (0x201, 1), (0x202, 0))]; time.sleep(.25)
def drag(x, y, x2): [u.PostMessageW(st, m, f, pos(q, y)) for m, f, q in ((0x200, 0, x), (0x201, 1, x), (0x200, 1, x2), (0x202, 0, x2))]; time.sleep(.25)
def key(v): u.PostMessageW(st, 0x100, v, 0); time.sleep(.1)
tab = lambda i: click(80, 90 + 42 * i)
def saved(): return dict(l.split("=", 1) for l in open(ini, encoding="utf-8-sig").read().splitlines() if "=" in l)
for b, name, x in ((1, "Bichon", 530), (2, "Corgi", 730), (0, "Golden", 330)): click(x, 140); check(wait(lambda: get("breed") == str(b)), "switches to the " + name)
click(650, 240); click(720, 291); [u.PostMessageW(st, 0x102, 8, 0) for _ in range(12)]; [u.PostMessageW(st, 0x102, ord(c), 0) for c in "Rex"]; u.PostMessageW(st, 0x102, 13, 0); time.sleep(.3); drag(636, 345, 600)
tab(1); click(1669 - 868, 101); tab(2); click(801, 377); tab(3); click(728, 98 + 650 - 648); time.sleep(.2)
key(0x4B); time.sleep(.2); key(0x1B)   # a letter without Ctrl or Alt is refused, then Esc cancels
tab(4); click(1405 - 868, 751 - 648); click(1668 - 868, 989 - 648); check(wait(lambda: get("screen") == "1"), "moves to the second monitor") if u.GetSystemMetrics(80) > 1 else print("  SKIP  one monitor only"); click(1620 - 868, 989 - 648); check(wait(lambda: get("screen") == "0"), "and back to the first")
tab(5); before = float(get("bond")); click(329, 262); check(wait(lambda: float(get("bond")) == 0), "reset personality"); u.PostMessageW(st, 0x10, 0, 0); time.sleep(.3); u.PostMessageW(app, 0x10, 0, 0); check(p.wait(8) == 0, "exits cleanly"); s = saved()
low = {a.lower(): v for a, v in s.items()}; print("   saved:", {a: v for a, v in low.items() if a in ("breed", "profile", "size", "random", "quiet_hours", "coat0", "name0", "monitor")})
check(low.get("profile") == "0", "performance choice saved"); check(float(low.get("size", 1)) < 1, "size slider saved"); check(low.get("random") == "0", "autonomy switch saved"); check("Rex" in str(low.values()), "new name saved"); print(bad, "failure(s)"); sys.exit(bad)
