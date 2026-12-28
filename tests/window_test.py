"""Opens one plain window of its own and has the real app play with it. The app is told to ignore every other window.
window_test.py <exe> <work folder> <activity_with_underscores> <breed> <low|floor|raised>"""
import ctypes, os, subprocess, sys, time
from ctypes import wintypes as w
import numpy as np
from PIL import Image, ImageDraw
u = ctypes.WinDLL("user32"); u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4)); u.CreateWindowExW.restype = w.HWND; u.CreateWindowExW.argtypes = [w.DWORD, w.LPCWSTR, w.LPCWSTR, w.DWORD] + [ctypes.c_int] * 4 + [w.HWND, w.HMENU, w.HINSTANCE, w.LPVOID]
u.SetWindowPos.argtypes = [w.HWND, w.HWND] + [ctypes.c_int] * 4 + [w.UINT]; u.ShowWindow.argtypes = [w.HWND, ctypes.c_int]; dwm = ctypes.WinDLL("dwmapi")
exe, d, act, breed, shape = sys.argv[1], os.path.abspath(sys.argv[2]), sys.argv[3], sys.argv[4], sys.argv[5]; os.makedirs(d, exist_ok=True); trace = os.path.join(d, "trace.txt"); open(trace, "w").close(); bad = 0
open(os.path.join(d, "dog.ini"), "w").write("breed=%s\nprofile=1\nsound=0\nmonitor=0\n" % breed)
W = u.CreateWindowExW(0x08000000, "Static", "Desktop Dog window test", 0x00CF0000, 700, 200, 900, 400, None, None, None, None); u.ShowWindow(W, 4)
def pump(s):
    m = w.MSG(); e = time.time() + s
    while time.time() < e:
        while u.PeekMessageW(ctypes.byref(m), None, 0, 0, 1): u.DispatchMessageW(ctypes.byref(m))
        time.sleep(.02)
def place(x0, top, x1, bottom): u.SetWindowPos(W, w.HWND(1), int(x0), int(top), int(x1 - x0), int(bottom - top), 0x10)
def frame():
    r = w.RECT(); dwm.DwmGetWindowAttribute(w.HWND(W), 9, ctypes.byref(r), 16); return [r.left, r.top, r.right, r.bottom]
def rows():
    for _ in range(50):
        try: return [l.split("|") for l in open(trace).read().splitlines()]
        except PermissionError: time.sleep(.01)   # the app is writing a line
def get(f, k): return next(x for x in f if x.startswith(k + " ")).split(" ", 1)[1]
def check(ok, name):
    global bad; bad += not ok; print("  PASS " if ok else "  FAIL ", act, "-", name)
name = act.replace("_", " "); shots = [8, 10, 12, 14, 16, 18, 20, 22]
p = subprocess.Popen([exe, "--test", d, "3.5:do_%s " % act + " ".join("%d:shot" % t for t in shots) + " 25:quit"], env=dict(os.environ, DOG_DATA=d, DOG_TRACE=trace, DOG_WINDOW=str(W)))
pump(1.6); f = rows()[-1]; ppm, floor = float(get(f, "ppm")), float(get(f, "floor")); cx = 1300
top, bottom = {"low": (.55, .02), "floor": (1.3, .02), "raised": (1.5, .82)}[shape]; top *= (1 if breed == "0" else .62); place(cx - 1.0 * ppm, floor - top * ppm, cx + 1.0 * ppm, floor - bottom * ppm); pump(.3); start = frame(); front = u.GetForegroundWindow(); moved = False; followed = None; seen = set()
while p.poll() is None:
    pump(.4); f = rows()[-1]; seen.add(f[1])
    if f[1] == name and get(f, "mask").startswith("1") and "-700000" not in get(f, "mask") and not moved:
        check(max(abs(a - b) for a, b in zip(map(float, get(f, "mask").split()[1].split(",")), start)) <= 2, "hides exactly behind the window"); check(frame() == start, "window was not moved or resized by the app")
        place(cx - 1.0 * ppm + 40, floor - top * ppm - 10, cx + 1.0 * ppm + 40, floor - bottom * ppm - 10); moved = True; pump(1.6); f = rows()[-1]
        if get(f, "mask").startswith("1"): check(max(abs(a - b) for a, b in zip(map(float, get(f, "mask").split()[1].split(",")), frame())) <= 2, "keeps up when the window is dragged")
check(name in seen, "ran"); check(p.returncode == 0, "exits cleanly"); check(u.GetForegroundWindow() != W, "focus was left alone")
if not moved: check(frame() == start, "window was not moved or resized by the app")
r = frame(); T = {round(float(f[0])): f for f in rows()}; tiles = []
for i, t in enumerate(shots):   # draw the test window's outline round what the app rendered; no picture of the desktop is taken
    b = open(os.path.join(d, "%02d.raw" % i), "rb").read(); iw, ih = np.frombuffer(b[:8], "<u4"); a = np.frombuffer(b[8:], np.uint8).reshape(ih, iw, 4).astype(float); f = min(rows(), key=lambda f: abs(float(f[0]) - t)); ox, oy = map(int, get(f, "origin").split(","))
    c = Image.new("RGB", (int(3.6 * ppm), int(1.75 * ppm)), (176, 190, 205)); X, Y = cx - 1.8 * ppm, floor - 1.6 * ppm; g = ImageDraw.Draw(c); g.rectangle([r[0] - X, r[1] - Y, r[2] - X, r[3] - Y], fill=(240, 240, 244), outline=(90, 90, 110), width=4); g.line([0, floor - Y, c.width, floor - Y], fill=(120, 130, 145), width=3)
    al = Image.fromarray(a[..., 3].astype(np.uint8)); un = Image.fromarray(np.clip(a[..., :3] * 255 / np.maximum(a[..., 3:], 1), 0, 255).astype(np.uint8)[..., ::-1]); c.paste(un, (int(ox - X), int(oy - Y)), al); tiles.append(c.resize((400, 400 * c.height // c.width), Image.LANCZOS))
s = Image.new("RGB", (1600, tiles[0].height * 2)); [s.paste(t, (i % 4 * 400, i // 4 * tiles[0].height)) for i, t in enumerate(tiles)]; s.save(os.path.join(d, "sheet.png")); print(bad, "failure(s)"); sys.exit(bad)
