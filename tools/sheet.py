"""Lays posesheet frames out in a grid. sheet.py <prefix> <out.png> <columns>"""
import glob, sys
import numpy as np
from PIL import Image
f = sorted(glob.glob(sys.argv[1] + "[0-9][0-9].raw")); c = int(sys.argv[3]); ims = []
for p in f:
    b = open(p, "rb").read(); w, h = np.frombuffer(b[:8], "<u4"); a = np.frombuffer(b[8:], np.uint8).reshape(h, w, 4).astype(float)
    ims.append(Image.fromarray((a[..., :3] + np.array([228, 222, 216.]) * (1 - a[..., 3:] / 255)).clip(0, 255).astype(np.uint8)[..., ::-1]))
w, h = ims[0].size; s = Image.new("RGB", (w * c, h * ((len(ims) + c - 1) // c)))
for i, m in enumerate(ims): s.paste(m, (w * (i % c), h * (i // c)))
s.save(sys.argv[2])
