"""Finds steps in a head mesh: height bands with far more triangles than their neighbours. check_mesh.py <head.npz> <z of the join> <x of the join>"""
import sys, numpy as np
d = np.load(sys.argv[1]); p, t = d["p"].astype(float), d["t"]; zc, x = float(sys.argv[2]), float(sys.argv[3])
c = p[t].mean(1); m = c[:, 0] > x; h, _ = np.histogram(c[m, 2] - zc, bins=np.arange(.002, .034, .004))
r = h[1:-1] / np.maximum(np.maximum(h[:-2], h[2:]), 1); print(h, "worst jump %.2f" % r.max(), "STEP" if r.max() > 1.8 else "smooth"); sys.exit(r.max() > 1.8)
