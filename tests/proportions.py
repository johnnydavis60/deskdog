"""Measures each dog's proportions on its skin, without the coat. proportions.py <file.dog>..."""
import struct, sys
import numpy as np
for path in sys.argv[1:]:
    b = open(path, "rb").read(); nb, nv, ni, ns, k = struct.unpack("<5I", b[4:24]); o = 48; J = {}
    for i in range(nb):
        n, _, *p = struct.unpack("<20si3f", b[o:o + 36]); J[n.rstrip(b"\0").decode()] = np.array(p); o += 36
    names = list(J); v = np.frombuffer(b, [("p", "<f4", 3), ("n", "<f4", 3), ("c", "u1", 4), ("bi", "u1", 4), ("bw", "u1", 4)], nv, o)
    p, top = v["p"], np.array(names)[v["bi"][:, 0]]; mat = v["c"][:, 3]; skin = mat == 0
    trunk = skin & np.isin(top, ["pelvis", "spine1", "spine2", "chest", "neck1", "femur_L", "femur_R"]) & (np.abs(p[:, 1]) < .12)
    sh = J["scapula_L"]; withers = p[trunk & (np.abs(p[:, 0] - sh[0]) < .02), 2].max()
    low = trunk & (p[:, 2] < sh[2]); length = p[low, 0].max() - p[low & ~np.char.startswith(top, "neck"), 0].min()
    head = skin & (top == "head"); eye = J["eye_L"]; nose = p[mat == 2, 0].max(); stop = eye[0] - .003; back = p[head & (np.abs(p[:, 1]) < .02) & (p[:, 2] > eye[2]), 0].min()
    chest = p[trunk & (np.abs(p[:, 0] - sh[0]) < .02) & (np.abs(p[:, 1]) < .02), 2].min()
    print("%-28s withers %.0f cm  length/height %.2f  chest depth %.0f%%  muzzle/skull %.2f" % (path.replace("\\", "/").split("/")[-1], withers * 100, length / withers, 100 * (withers - chest) / withers, (nose - stop) / (stop - back)))
