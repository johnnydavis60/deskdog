"""Measures what the app costs in each state and profile, from its own trace. perf_test.py <exe> <work folder> <profile 0..3> [breed]"""
import atexit, ctypes, os, subprocess, sys, time
u = ctypes.WinDLL("user32"); u.FindWindowW.restype = ctypes.c_void_p; u.PostMessageW.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_size_t, ctypes.c_ssize_t]
exe, d, prof = sys.argv[1], os.path.abspath(sys.argv[2]), sys.argv[3]; breed = sys.argv[4] if len(sys.argv) > 4 else "0"; os.makedirs(d, exist_ok=True); trace = os.path.join(d, "trace.txt")
open(trace, "w").close(); open(os.path.join(d, "dog.ini"), "w", encoding="utf-8").write("breed=%s\nprofile=%s\nsound=0\n" % (breed, prof))
atexit.register(lambda: p.poll() is None and p.terminate())   # never leave a copy running
p = subprocess.Popen([exe], env=dict(os.environ, DOG_DATA=d, DOG_TRACE=trace)); time.sleep(2.5); app = u.FindWindowW("DesktopDogApp", None); hot = lambda i: u.PostMessageW(app, 0x312, i, 0)
def read():   # the app may be writing at this very moment
    for _ in range(50):
        try: return open(trace).read().splitlines()
        except PermissionError: time.sleep(.02)
    return open(trace).read().splitlines()
def rows(): return [l.split("|") for l in read()]
num = lambda f, k: float(next(x for x in f if x.startswith(k + " ")).split()[1])
def report(name, a, b):
    r = [f for f in rows() if a <= float(f[0]) <= b]
    if len(r) < 2: return print("  %-10s no samples" % name)
    dt = float(r[-1][0]) - float(r[0][0]); fps = (num(r[-1], "frames") - num(r[0], "frames")) / dt; cpu = (num(r[-1], "cpu") - num(r[0], "cpu")) / dt * 100; ms = sum(num(f, "gpu") for f in r) / len(r)
    print("  %-10s %5.1f fps  cpu %5.2f%% of one core  gpu %5.2f ms a frame = %4.1f%% busy  detail %.2f  memory %.0f MB  %s" % (name, fps, cpu, ms, ms * fps / 10, num(r[-1], "detail"), num(r[-1], "private"), next(x for x in r[-1] if x.startswith("image")))); sys.stdout.flush()
now = lambda: float(rows()[-1][0])
print("profile", ["battery", "balanced", "high", "ultra"][int(prof)], "breed", breed); time.sleep(5); report("calm", now() - 5, now()); hot(4); time.sleep(7); report("playing", now() - 6, now())
for _ in range(3): u.PostMessageW(app, 0x111, 310, 0)   # thirty snowballs of all sizes
for _ in range(20): hot(1); time.sleep(.15)
hot(8); time.sleep(4); report("snow+treats", now() - 6, now()); print("  ", [x for x in rows()[-1] if x.startswith(("snow", "treats"))])
for _ in range(3): u.PostMessageW(app, 0x111, 330, 0)   # two dozen water balloons
hot(9); time.sleep(6); report("balloons", now() - 5, now()); print("  ", [x for x in rows()[-1] if x.startswith(("snow", "balloon"))])
time.sleep(5); MSLEEP = 106; u.PostMessageW(app, 0x111, MSLEEP, 0)
t = time.time()
while time.time() - t < 30 and "asleep 1" not in rows()[-1]: time.sleep(.5)
time.sleep(4); a = now(); time.sleep(6); report("asleep" if "asleep 1" in rows()[-1] else "not asleep", a, now()); hot(6); time.sleep(1.5); a = now(); time.sleep(4); report("hidden", a, now()); u.PostMessageW(app, 0x10, 0, 0); p.wait(8)
