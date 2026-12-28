"""Checks toy dragging, the right-click menu, click-through and hiding for full-screen apps, on the real app.
Steps that need the real cursor or focus run only if nobody has touched the PC for 30 s. They never click, and the cursor is put back.
pointer_test.py <exe> <work folder>"""
import atexit, ctypes, os, subprocess, sys, time
from ctypes import wintypes as w
u = ctypes.WinDLL("user32"); u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4)); u.FindWindowW.restype = u.GetForegroundWindow.restype = u.CreateWindowExW.restype = w.HWND
u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]; u.GetWindowLongW.argtypes = [w.HWND, ctypes.c_int]; u.CreateWindowExW.argtypes = [w.DWORD, w.LPCWSTR, w.LPCWSTR, w.DWORD] + [ctypes.c_int] * 4 + [w.HWND, w.HMENU, w.HINSTANCE, w.LPVOID]
u.SetForegroundWindow.argtypes = u.DestroyWindow.argtypes = [w.HWND]; u.ScreenToClient.argtypes = [w.HWND, ctypes.c_void_p]
exe, d = sys.argv[1], os.path.abspath(sys.argv[2]); os.makedirs(d, exist_ok=True); trace = os.path.join(d, "trace.txt"); bad = 0
if u.FindWindowW("DesktopDogApp", None): sys.exit("another copy is running")
class LII(ctypes.Structure): _fields_ = [("n", w.UINT), ("t", w.DWORD)]
def idle(): i = LII(8, 0); u.GetLastInputInfo(ctypes.byref(i)); return ((ctypes.windll.kernel32.GetTickCount() - i.t) & 0xffffffff) / 1000
def check(ok, name):
    global bad; bad += not ok; print("  PASS " if ok else "  FAIL ", name, flush=True)
def last():
    for _ in range(50):
        try: L = open(trace).read().splitlines(); return L[-1].split("|") if L else None
        except PermissionError: time.sleep(.01)
def get(k): return next(x for x in last() if x.startswith(k + " ")).split(" ", 1)[1]
def wait(f, s=5):
    e = time.time() + s
    while time.time() < e:
        if last() and f(): return True
        time.sleep(.1)
    return False
def windows(pid):
    out = []; cb = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def f(h, _):
        p = w.DWORD(); u.GetWindowThreadProcessId(w.HWND(h), ctypes.byref(p)); c = ctypes.create_unicode_buffer(80); u.GetClassNameW(w.HWND(h), c, 80)
        if p.value == pid and u.IsWindowVisible(w.HWND(h)): out.append((h, c.value))
        return True
    u.EnumWindows(cb(f), 0); return out
open(trace, "w").close(); two = u.GetSystemMetrics(80) > 1; open(os.path.join(d, "dog.ini"), "w").write("breed=0\nprofile=1\nsound=0\nrandom=0\nmonitor=%d\n" % two)
atexit.register(lambda: p.poll() is None and p.terminate())   # never leave a copy running
p = subprocess.Popen([exe], env=dict(os.environ, DOG_DATA=d, DOG_TRACE=trace)); check(wait(lambda: get("drawn") == "1", 10), "starts on the chosen monitor (%s)" % get("screen")); app = u.FindWindowW("DesktopDogApp", None)
over = next(h for h, c in windows(p.pid) if c not in ("DesktopDogApp", "DesktopDogSettings")); through = lambda: bool(u.GetWindowLongW(over, -20) & 0x20)
def mouse(msg, x, y): pt = w.POINT(int(x), int(y)); u.ScreenToClient(over, ctypes.byref(pt)); u.PostMessageW(over, msg, 1, (pt.y & 0xffff) << 16 | (pt.x & 0xffff))
toy = lambda: get("toy").replace(",", " ").split()
u.PostMessageW(app, 0x312, 4, 0); wait(lambda: toy()[0] == "1" and toy()[1] == "1", 15); u.PostMessageW(app, 0x312, 5, 0); time.sleep(5)   # throw, then call the dog back
if toy()[1] == "1":   # a stroke makes the dog let go; then the toy can be picked up off the floor
    x, y = map(int, get("head").split(",")); mouse(0x201, x, y); time.sleep(.1); mouse(0x202, x, y); check(wait(lambda: toy()[1] == "0", 4), "lets go of the toy when petted"); time.sleep(3)
if toy()[0] == "1":
    x, y = int(toy()[2]), int(toy()[3]); step = 25 if x < 1400 else -25; grabbed = False
    mouse(0x201, x, y - 6)
    for i in range(24): mouse(0x200, x + step * i // 2, y - 6 - i * 8); time.sleep(.05)
    time.sleep(1.1); nx, ny = int(toy()[2]), int(toy()[3]); check(ny < y - 60, "toy lifts with the pointer (%d px up)" % (y - ny)); mouse(0x202, x + step * 12, y - 190); time.sleep(2.5); check(abs(int(toy()[3]) - float(get("floor"))) < 60, "and falls to the floor when let go gently")
    x, y = int(toy()[2]), int(toy()[3]); mouse(0x201, x, y)
    for i in range(1, 9): mouse(0x200, x + step * i * 2, y - i * 22); time.sleep(.016)
    mouse(0x202, x + step * 16, y - 176); check(wait(lambda: last()[1] == "playing fetch", 3), "a quick flick starts a fetch"); check(wait(lambda: toy()[1] == "1", 15), "and the dog picks it up")
else: check(False, "toy is out to be dragged")
def tug(far, secs):   # take hold of the toy in its mouth and keep pulling; returns how long the dog held on, or None if it won
    x, y = int(toy()[2]), int(toy()[3]); side = 1 if x > int(get("head").split(",")[0]) else -1; mouse(0x201, x, y); t0 = time.time(); r = 0; ppm = float(get("ppm"))
    if not wait(lambda: get("tug").startswith("1"), 2.5): return -1
    while time.time() - t0 < secs:
        x, y = int(toy()[2]), int(toy()[3]); r = min(r + .02, far); mouse(0x200, x + side * r * ppm, y - .3 * r * ppm); time.sleep(.05)
        if toy()[1] == "0": return time.time() - t0
    return None
def carry():   # throw, call it back while it has the toy, and wait until it stands still (the trace is a second old)
    for _ in range(4):
        if toy()[1] != "1": u.PostMessageW(app, 0x312, 4, 0); wait(lambda: toy()[1] == "1", 15)
        u.PostMessageW(app, 0x312, 5, 0); time.sleep(3); old = None
        for _ in range(8):
            now = toy()
            if now[1] == "1" and old and abs(int(now[2]) - int(old[2])) < 6 and abs(int(now[3]) - int(old[3])) < 6: return True
            old = now; time.sleep(1.1)
    return False
carry()
if toy()[1] == "1":
    t = tug(.05, 2); x, y = int(toy()[2]), int(toy()[3]); check(t is None or t > 0, "grabbing the toy in its mouth starts a tug"); mouse(0x202, x, y); time.sleep(1.2)
    if t is None: check(toy()[1] == "1" and last()[1] == "keeping the toy", "it keeps the toy if you let go")
    carry()
    t = tug(.42, 40); check(t is not None and t > 0, "pulling hard gets it free (%.1f s)" % (t or -1)); time.sleep(1.2); x, y = int(toy()[2]), int(toy()[3]); up = float(get("floor")) - y; check(toy()[1] == "0" and up > 60, "and it is in your hand (%d px up)" % up); mouse(0x202, x, y); time.sleep(1.5)
else: check(False, "dog has the toy, for a tug")
for i in range(12): u.PostMessageW(app, 0x312, 1, 0); time.sleep(.15)
time.sleep(1.1); n = int(get("treats")); check(n >= 9, "twelve quick treats all land (%d waiting)" % n); check(wait(lambda: get("treats") == "0", 60), "and every one is eaten"); time.sleep(4)
u.PostMessageW(app, 0x312, 5, 0); time.sleep(4)
if idle() < 30: print("  SKIP  menu, pointer and full-screen steps: the PC is in use")
else:
    front = u.GetForegroundWindow(); home = w.POINT(); u.GetCursorPos(ctypes.byref(home))
    try:
        x, y = map(int, get("head").split(",")); u.SetCursorPos(x, y - 420); time.sleep(.6); check(through(), "clicks pass through with the pointer elsewhere"); u.SetCursorPos(x, y); time.sleep(.9)
        for _ in range(6):
            x, y = map(int, get("head").split(",")); u.SetCursorPos(x, y); time.sleep(.4)
            if not through(): break
        check(not through(), "resting the pointer on the dog lets you pet it"); u.SetCursorPos(x, y - 420); time.sleep(.5); check(through(), "moving off lets clicks through again")
    finally: u.SetCursorPos(home.x, home.y)
    x, y = map(int, get("head").split(",")); mouse(0x205, x, y); time.sleep(.8); menu = any(c == "#32768" for _, c in windows(p.pid)); check(menu, "right-click opens the menu"); u.PostMessageW(app, 0x1F, 0, 0); time.sleep(.5); check(not any(c == "#32768" for _, c in windows(p.pid)), "menu closes")
    r = w.RECT(); mon = u.MonitorFromWindow(w.HWND(over), 2)
    class MI(ctypes.Structure): _fields_ = [("n", w.DWORD), ("m", w.RECT), ("k", w.RECT), ("f", w.DWORD)]
    u.MonitorFromWindow.restype = w.HMONITOR; mi = MI(ctypes.sizeof(MI)); u.GetMonitorInfoW(w.HMONITOR(u.MonitorFromWindow(w.HWND(over), 2)), ctypes.byref(mi)); m = mi.m
    F = u.CreateWindowExW(0, "Static", "Desktop Dog full-screen test", 0x90000000, m.left, m.top, m.right - m.left, m.bottom - m.top, None, None, None, None); u.SetForegroundWindow(F); time.sleep(.3)
    if u.GetForegroundWindow() == F: a = wait(lambda: get("drawn") == "0", 4); u.DestroyWindow(F); check(a, "hides for a full-screen app"); check(wait(lambda: get("drawn") == "1", 6), "comes back afterwards")
    else: u.DestroyWindow(F); print("  SKIP  full-screen step: Windows kept focus elsewhere")
    if front: u.SetForegroundWindow(front)
u.PostMessageW(app, 0x10, 0, 0); check(p.wait(8) == 0, "exits cleanly"); print(bad, "failure(s)"); sys.exit(bad)
