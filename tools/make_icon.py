"""Builds the app icon from a rendered head shot. make_icon.py <face.raw> <dog.ico>"""
import sys
import numpy as np
from PIL import Image
b = open(sys.argv[1], "rb").read(); w, h = np.frombuffer(b[:8], "<u4"); a = np.frombuffer(b[8:], np.uint8).reshape(h, w, 4).astype(float)
rgb = np.where(a[..., 3:] > 0, a[..., :3] * 255 / np.maximum(a[..., 3:], 1), 0).clip(0, 255); im = Image.fromarray(np.dstack([rgb[..., ::-1], a[..., 3]]).astype(np.uint8), "RGBA")
c = [float(x) for x in sys.argv[3].split(",")]; im = im.crop((int(w * c[0]), int(h * c[1]), int(w * c[2]), int(h * c[3]))); s = max(im.size); q = Image.new("RGBA", (s, s)); q.paste(im, ((s - im.width) // 2, s - im.height)); q.resize((256, 256), Image.LANCZOS).save(sys.argv[2], sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (256, 256)])
