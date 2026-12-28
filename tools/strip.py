"""Contact sheet for app test images of differing sizes. strip.py <dir> <out.png> <width of each>"""
import glob, sys
import numpy as np
from PIL import Image
W = int(sys.argv[3]); ims = []
for p in sorted(glob.glob(sys.argv[1] + "/[0-9][0-9].raw")):
    b = open(p, "rb").read(); w, h = np.frombuffer(b[:8], "<u4"); a = np.frombuffer(b[8:], np.uint8).reshape(h, w, 4).astype(float)
    i = Image.fromarray((a[..., :3] + np.array([205, 190, 176.]) * (1 - a[..., 3:] / 255)).clip(0, 255).astype(np.uint8)[..., ::-1]); ims.append(i.resize((W, int(h * W / w)), Image.LANCZOS))
rows = [ims[i:i + 2] for i in range(0, len(ims), 2)]; s = Image.new("RGB", (W * 2 + 8, sum(max(i.height for i in r) + 8 for r in rows)), (60, 60, 60)); y = 0
for r in rows:
    for k, i in enumerate(r): s.paste(i, (k * (W + 8), y))
    y += max(i.height for i in r) + 8
s.save(sys.argv[2])
