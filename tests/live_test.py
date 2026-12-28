"""Drives the real app the way Windows does, by posting messages to its own windows, and checks its trace.
Never moves the user's cursor or types keys. live_test.py <DesktopDog.exe> <work folder>"""
import atexit, ctypes, os, subprocess, sys, time
from ctypes import wintypes as w
u = ctypes.WinDLL("user32", use_last_error=True); u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
u.FindWindowW.restype = w.HWND; u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]; u.GetWindowLongW.argtypes = [w.HWND, ctypes.c_int]
exe, d = sys.argv[1], os.path.abspath(sys.argv[2]); os.makedirs(d, exist_ok=True); trace = os.path.join(d, "trace.txt"); ini = os.path.join(d, "dog.ini")
env = dict(os.environ, DOG_DATA=d, DOG_TRACE=trace); bad = 0
if u.FindWindowW("DesktopDogApp", None): sys.exit("another copy is running")
open(trace, "w").close()
def check(ok, name):
    global bad; bad += not ok; print("  PASS " if ok else "  FAIL ", name, flush=True)
def read():   # the app may be writing at this very moment
    for _ in range(50):
        try: return open(trace).read().splitlines()
        except PermissionError: time.sleep(.02)
    return open(trace).read().splitlines()
def state():
    L = read()
    if not L: return {}
    f = L[-1].split("|"); return dict(t=float(f[0]), doing=f[1], **{k.split(" ", 1)[0]: k.split(" ", 1)[1] for k in f[2:]})
def wait(cond, secs):
    end = time.time() + secs
    while time.time() < end:
        s = state()
        if s and cond(s): return s
        time.sleep(.2)
    return None
def windows(pid):
    out = []; cb = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def f(h, _):
        p = w.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(p)); c = ctypes.create_unicode_buffer(80); u.GetClassNameW(h, c, 80)
        if p.value == pid: out.append((h, c.value))
        return True
    u.EnumWindows(cb(f), 0); return out
atexit.register(lambda: p.poll() is None and p.terminate())   # never leave a copy running
p = subprocess.Popen([exe], env=env); s = wait(lambda s: s["drawn"] == "1", 10); check(bool(s), "starts and draws"); app = u.FindWindowW("DesktopDogApp", None)
over = [h for h, c in windows(p.pid) if "Overlay" in c or (c not in ("DesktopDogApp", "DesktopDogSettings") and u.IsWindowVisible(h))]; check(bool(over), "overlay window present")
ex = u.GetWindowLongW(over[0], -20) if over else 0; check(bool(ex & 0x20) and bool(ex & 0x8) and bool(ex & 0x8000000), "click-through, topmost, never takes focus")
fg = u.GetForegroundWindow(); check(all(fg != h for h, _ in windows(p.pid)), "did not steal the foreground")
free = [chr(k) for k in map(ord, "TFWBCHSNP") if u.RegisterHotKey(None, 900 + k, 3 | 0x4000, k)]; [u.UnregisterHotKey(None, 900 + ord(k)) for k in "TFWBCHSNP"]; check(not free, "all nine shortcuts are registered with Windows" + (" (free: %s)" % free if free else ""))
hot = lambda i: u.PostMessageW(app, 0x312, i, 0)   # WM_HOTKEY, exactly what Windows sends
hot(1); check(bool(wait(lambda s: s["doing"] == "having a treat", 4)), "treat shortcut"); time.sleep(1)
hot(2); check(bool(wait(lambda s: s["food"] == "1" and s["doing"] == "eating", 4)), "food shortcut")
hot(3); check(bool(wait(lambda s: s["water"] == "1" and s["doing"] == "drinking", 4)), "water shortcut")
hot(4); check(bool(wait(lambda s: s["toy"].startswith("1"), 4)), "toy shortcut"); check(bool(wait(lambda s: s["toy"].startswith("1 1"), 15)), "dog picks the toy up")
hot(6); check(bool(wait(lambda s: s["hidden"] == "1" and s["drawn"] == "0", 4)), "hide shortcut"); hot(6); check(bool(wait(lambda s: s["hidden"] == "0" and s["drawn"] == "1", 5)), "show shortcut")
hot(5); check(bool(wait(lambda s: s["away"] == "0" and s["drawn"] == "1", 6)), "call shortcut"); time.sleep(3)
was = int(state()["snow"].split()[1]); hot(8); check(bool(wait(lambda s: s["doing"] == "playing in the snow", 4)), "snowball shortcut"); check(bool(wait(lambda s: int(s["snow"].split()[1]) > was, 5)), "the snowball hits")
for _ in range(12): hot(8); time.sleep(.15)
check(bool(wait(lambda s: int(s["snow"].split()[1]) > was + 6, 8)), "a dozen in a row, most of them hit"); check(bool(wait(lambda s: int(s["snow"].split()[2]) <= 3, 20)), "the coat is all but clean again"); hot(5); time.sleep(3)
was = int(state()["balloon"].split()[0]); hot(9); check(bool(wait(lambda s: int(s["balloon"].split()[0]) > was and float(s["balloon"].split()[1]) > .3, 6)), "water balloon shortcut soaks the dog"); check(bool(wait(lambda s: float(s["balloon"].split()[1]) < .3, 15)), "it shakes itself drier"); hot(5); time.sleep(3)
def mouse(msg, x, y):
    pt = w.POINT(x, y); u.ScreenToClient(over[0], ctypes.byref(pt)); u.PostMessageW(over[0], msg, 1, (pt.y & 0xffff) << 16 | (pt.x & 0xffff))
petted = False; before = float(state()["bond"])
for _ in range(4):   # stroke wherever the head is now
    x, y = map(int, state()["head"].split(",")); mouse(0x201, x, y)
    for i in range(14): mouse(0x200, x + (i % 5 - 2) * 14, y); time.sleep(.06)
    mouse(0x202, x, y)
    if wait(lambda s: s["doing"] == "being petted", 1.2): petted = True; break
check(petted, "petting with the mouse"); check(float(state()["bond"]) > before, "petting builds the bond")
hot(7); check(bool(wait(lambda s: s["settings"] == "1", 4)), "settings window opens"); st = u.FindWindowW("DesktopDogSettings", None); time.sleep(.5); u.PostMessageW(st, 0x10, 0, 0); check(bool(wait(lambda s: s["settings"] == "0", 4)), "settings window closes")
second = subprocess.run([exe], env=env, timeout=10); check(second.returncode == 0 and p.poll() is None, "a second copy exits and leaves the first running")
u.PostMessageW(app, 0x2B1, 7, 0); time.sleep(1.5); a = int(state()["frames"]); time.sleep(3); b = int(state()["frames"]); check(b - a < 12, "nearly stops while the PC is locked (%d frames in 3 s)" % (b - a)); u.PostMessageW(app, 0x2B1, 8, 0); check(bool(wait(lambda s: s["drawn"] == "1", 6)), "returns after unlock")
u.PostMessageW(app, 0x7E, 32, 0); time.sleep(1.5); check(p.poll() is None and bool(wait(lambda s: s["drawn"] == "1" or s["away"] == "1", 5)), "survives a display change"); u.PostMessageW(app, 0x218, 0x12, 0); time.sleep(1); check(p.poll() is None, "survives resume from sleep")
bond = float(state()["bond"]); u.PostMessageW(app, 0x10, 0, 0)
try: rc = p.wait(8)
except subprocess.TimeoutExpired: rc = "still running"
check(rc == 0, "exits cleanly (%s)" % rc); check(os.path.exists(ini) and "bond" in open(ini, encoding="utf-8-sig").read(), "saves on exit")
open(trace, "w").close(); p = subprocess.Popen([exe], env=env); s = wait(lambda s: s["drawn"] == "1", 10); check(bool(s) and abs(float(s["bond"]) - bond) < .01, "remembers the bond after a restart"); u.PostMessageW(u.FindWindowW("DesktopDogApp", None), 0x10, 0, 0); p.wait(8)
print(bad, "failure(s)"); sys.exit(bad)
