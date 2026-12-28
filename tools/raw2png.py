"""Composites dogshot output over a light, mid and dark backdrop, to expose bad edges. raw2png.py <prefix> <out.png> <names>"""
import sys
import numpy as np
from PIL import Image
ims = []
for i, n in enumerate(sys.argv[3].split(",")):
    b = open(sys.argv[1] + n + ".raw", "rb").read(); w, h = np.frombuffer(b[:8], "<u4")
    a = np.frombuffer(b[8:], np.uint8).reshape(h, w, 4).astype(float)
    bg = np.array([(235, 238, 242), (96, 120, 150), (30, 33, 40), (200, 205, 212)][i % 4], float)[::-1]
    ims.append(Image.fromarray((a[..., :3] + bg * (1 - a[..., 3:] / 255)).clip(0, 255).astype(np.uint8)[..., ::-1]))
H = max(i.height for i in ims); s = Image.new("RGB", (sum(i.width for i in ims), H), (128, 128, 128)); x = 0
for i in ims: s.paste(i, (x, H - i.height)); x += i.width
s.save(sys.argv[2])
