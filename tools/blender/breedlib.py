"""What all breeds share: head modelling space, meshing, coat colouring and grooming.

Heads are modelled around one reference skull (origin NECK) and then moved to the
breed's own neck, so face detail such as eyelids and lips stays consistent.
"""
from doglib import *

NECK = v(.345, 0, .735)
EYE = v(.4430, .0295, .7660)
SKULL = ("head", "jaw", "ear", "eye", "lid", "tongue")


class Breed:
    def __init__(self, name, neck, scale, body, joints, ears, colors, feet, squat=1.0, muzzle=1.0, snout=1.0, eye=1.0, paw=1.0, iris=(.120, .040, .010),
                 lid=(.105, .055, .026), voxel=.0040, coat=None, face=None, nose=1.0, extra_head=None, eye_move=(0, 0, 0), compact=1.0, tilt=0, shape=None, whisker=None, points=8, open=1.0, lashes=12, paint=None, cheek=1.0, smile=0.0, puff=False, front=0.0):
        self.name, self.neck, self.scale, self.body, self.squat, self.compact, self.tilt = name, v(*neck), scale, body, squat, compact, tilt
        self.shape, self.whisker, self.points, self.open, self.lashes = shape, whisker, points, open, lashes
        self.paint, self.cheek, self.smile, self.puff, self.front = paint, cheek, smile, puff, front   # front: how far the middle of the upper lip comes down, so the mouth does not arch like a frown
        self.joint_table, self.ears, self.c, self.feet, self.paw = joints, ears, colors, feet, paw
        self.m, self.s, self.e, self.iris, self.lid, self.voxel, self.nose = muzzle, snout, eye, iris, lid, voxel, nose
        self.coat = dict(clump=.55, size=.011, lock=0, lock_size=.03, wave=.22, frizz=.09, curl=0, radius=.004, head_wave=.08, head_size=.005); self.coat.update(coat or {})
        self.face = dict(skull=.015, back=.034, brow=.009, cheek=.026, bridge=.0065, lip=.0080, chin=.009, throat=.018, lift=.16, gravity=.05); self.face.update(face or {})
        self.extra_head, self.eye = extra_head, EYE + v(*eye_move)

    def mx(self, x):  # muzzle length control: positions in front of the stop
        return .44 + (x - .44) * self.m if x > .44 else x

    def bx(self, q):  # back length control: everything behind the shoulder moves towards it
        q = np.array(q, float); q[0] = .06 + (q[0] - .06) * self.compact if q[0] < .06 else q[0]
        return q * v(1, 1, self.squat)

    def hp(self, *q):
        return (np.array(q, float) - NECK) * self.scale + self.neck

    def model(self, p):
        """Points on the dog, back in the reference skull's own space, with the left and right halves folded together."""
        q = (np.asarray(p, float) - self.neck) / self.scale + NECK
        return np.stack([q[:, 0], np.abs(q[:, 1]), q[:, 2]], 1)

    def coat_colour(self, p, col, hair):
        """Markings that follow the face: the breed's own, dark skin showing round the eyes, and rows of whisker spots."""
        q = self.model(p); face = np.clip((q[:, 0] - .350) / .02, 0, 1) * np.clip((q[:, 2] - .672) / .01, 0, 1) * (np.abs(q[:, 1]) < .12)
        out = self.paint(self, q, col) if self.paint else col
        d = np.linalg.norm((q - self.eye - v(.0085, .0045, -.0006) * self.e) / (v(.0170, .0165, .0120) * self.e), axis=1)
        out = mix(out, (.050, .026, .016), self.c.get("liner", .8) * np.clip(1.5 - d, 0, 1) ** 1.5)
        if self.whisker:
            for z in (.7320, .7235, .7150):
                for i in range(5):
                    out = mix(out, (.05, .03, .02), .75 * np.exp(-(((q[:, 0] - self.mx(.536 - .0100 * i)) / .0013) ** 2 + ((q[:, 2] - z) / .0012) ** 2)) * (q[:, 1] > .008))
        return col + (out - col) * face[:, None]

    def head(self):
        c, f, s, mx, e, E = self.c, self.face, self.s, self.mx, self.e, self.eye
        hd = dict(k=.022, lift=f["lift"], gravity=f["gravity"]); sn = dict(k=.018, lift=min(f["lift"], .5) * .75, gravity=f["gravity"] * 2)
        P = [
            el("head", (.380, 0, .764), (.070, .060, .0535), flow=(-1, 0, .10), length=f["skull"], color=c["top"], **hd),
            el("head", (.335, 0, .752), (.042, .048, .046), flow=(-.9, 0, -.4), length=f["back"], color=c["top"], **hd),
            *both(el("head", (.434, .0215, .7855), (.020, .017, .0115), flow=(-.8, .3, .5), length=f["brow"], color=c["top"], **{**hd, "k": .022})),
            *both(el("head", (.398, .042 * self.cheek, .734), (.050, .022, .036), flow=(-1, .15, -.25), length=f["cheek"], color=c["cheek"], **hd)),
            rc("head", (.440, 0, .7425), (mx(.538), 0, .7400), .0315 * (.5 + .5 * s), .0245 * s, flow=(-1, 0, .12), length=f["bridge"], color=c["bridge"], **{**sn, "k": .022}),
            *both(rc("head", (.452, .0165 * s, .722), (mx(.538), .0112 * s, .7205), .0215 * s, .0172 * s, flow=(-1, .1, -.30), length=f["lip"], color=c["lip"], **sn)),
            *both(el("head", (mx(.497), .0190 * s, .7085 + (1 - s) * .012), (.046 * self.m, .0112 * s, .0175 * s), flow=(-1, .1, -.45), length=f["lip"], color=c["lip"], **{**sn, "k": .014})),
            el("head", (mx(.533), 0, .7105 - self.front + (1 - s) * .012), (.0150, .0150 * s + self.front, .0105 * s + self.front * .4), flow=(-1, 0, -.5), length=f["lip"], color=c["lip"], **{**sn, "k": .012}),
            *(self.extra_head(self) if self.extra_head else []),
            rc("head", (.440, 0, .6985 + self.smile), (mx(.541), 0, .6905 - self.front * 1.5 + (1 - s) * .012), .0215 * s, .0100 * s - self.front * .3, k=.004, op="sub"),
            el("head", (mx(.5570), 0, .7250), (.0100, .0010, .0150), k=.004, op="sub"),
            *both(el("head", E, v(.0142, .0142, .0128) * e, (0, 0, 30), k=.012, flow=(-1, .3, .2), length=.0040, color=c["eye"], lift=.08, gravity=0)),
            *both(el("head", E + v(.0098, .0062, .0002) * e, v(.0115, .0098, .0060 * self.open) * e, (self.tilt, 0, 32), k=.0022, op="sub")),
            *both(el("head", E + v(.0118, -.0042, -.0022) * e, v(.0070, .0046, .0014) * e, (-24, 0, 20), k=.0020, op="sub")),
            *both(el("head", E, (.0130 * e,) * 3, k=.0005, op="sub")),
        ]
        P += [
            rc("jaw", (.400, 0, .706), (.462, 0, .696 + self.smile * .5), .0270 * (.4 + .6 * s), .0195 * s, flow=(-1, 0, -.3), length=f["throat"], color=c["chin"], k=.02, lift=f["lift"] + .04, gravity=.2, part="jaw"),
            rc("jaw", (.462, 0, .696 + self.smile * .5), (mx(.512), 0, .6942 + (1 - s) * .009), .0195 * s, .0108 * s, flow=(-1, 0, -.3), length=f["chin"], color=c["chin"], k=.02, lift=min(f["lift"], .6), gravity=.1, part="jaw"),
            el("jaw", (mx(.508), 0, .6950 + (1 - s) * .009), (.0170, .0150 * s, .0085 * s), flow=(.10, 0, -1), length=f["chin"] * 1.25, color=c["chin"], k=.012, lift=min(f["lift"], .6), gravity=.1, part="jaw"),
        ]
        return P + self.ears(c)

    def anatomy(self):
        out = []
        for p in self.head() + self.body(self.c):
            skull = p.bone.startswith(SKULL)
            f, g = (lambda q: self.hp(*q), self.scale) if skull else (lambda q: self.bx(q), 1)
            p.k *= g if skull else 1
            if skull and self.scale < .9 and p.length < .02:
                p.length *= self.scale
            if p.kind == "rc":
                a, b, ra, rb = p.geo; p.geo = (f(a), f(b), ra * g, rb * g)
            else:
                a, r, rot = p.geo; p.geo = (f(a), tuple(np.array(r) * g), rot)
            out.append(p)
        return out

    def nose_field(self):
        n, X = self.nose, self.mx(.5565)
        q = lambda x, y, z: (X + (x - .5565) * n, y * n, .7490 + (z - .7490) * n)
        r = lambda *a: tuple(np.array(a) * n)
        P = [el("n", q(.5560, 0, .7495), r(.0140, .0172, .0124), k=.004), el("n", q(.5600, 0, .7385), r(.0095, .0112, .0100), k=.009),
             *both(el("n", q(.5702, .0077, .7470), r(.0068, .0041, .0046), (0, 0, 30), k=.003, op="sub")),
             *both(el("n", q(.5630, .0142, .7438), r(.0088, .0042, .0021), (0, -12, 0), k=.003, op="sub")),
             el("n", q(.5715, 0, .740), r(.0050, .0007, .0120), k=.002, op="sub")]
        return Field(P, (X - .024, -.03, .720), (X + .028, .03, .772), .0006)

    def joints(self):
        head = {"head": ("neck2", tuple(NECK)), "jaw": ("head", (.405, 0, .722)), "tongue1": ("jaw", (.440, 0, .705)), "tongue2": ("tongue1", (self.mx(.490), 0, .7065)),
                "eye_L": ("head", self.eye), "lidU_L": ("head", self.eye), "lidD_L": ("head", self.eye)}
        return {**{k: p for k, p in self.joint_table.items() if not k.startswith("ear")}, **head, **{k: p for k, p in self.joint_table.items() if k.startswith("ear")}}

    def build(self, count, rng, only):
        """Mesh, coat colour and strands for one part: body, head or jaw."""
        prims, hp, e = self.anatomy(), self.hp, self.e
        src = [p for p in prims if p.part == ("jaw" if only == "jaw" else "body")]
        cut, zc = self.neck[0], hp(0, 0, .655)[2]  # body and head meet inside the ruff
        if only == "body":
            bb = [p.bbox(.03) for p in src]  # the whole dog, so hair near the head seam follows the real surface
            f = Field(src, np.min([b[0] for b in bb], 0), np.max([b[1] for b in bb], 0), self.voxel)
        elif only == "head":
            reach = 1.25 * max(p.length for p in src if p.bone.startswith(("neck", "jaw", "head"))) + .01  # throat hair hangs below the join and must still feel the skin
            top = max(p.bbox(.012)[1][2] for p in src); wide = max(p.bbox(.012)[1][1] for p in src if p.bone.startswith(SKULL))
            f = Field(src, (cut - .06, -wide, zc - reach), (hp(.605, 0, 0)[0], wide, top), .0012 * (.35 + .65 * self.scale))
        else:
            f = Field(src, (hp(.36, 0, 0)[0], -.055, hp(0, 0, .655)[2]), (hp(.56, 0, 0)[0], .055, hp(0, 0, .75)[2]), .0013 * self.scale)
        keep = {"body": lambda p: ~((p[:, 0] > cut) & (p[:, 2] > zc + .006)), "head": lambda p: (p[:, 0] > cut - .006) & (p[:, 2] > zc), "jaw": lambda p: np.ones(len(p), bool)}[only]
        pts, quads = f.mesh(); quads = quads[keep(pts)[quads].all(1)]
        used, inv = np.unique(quads, return_inverse=True); pts, quads = pts[used], inv.reshape(-1, 4)
        names, bw, at = attributes(src, pts); skull = sum(bw[:, i] for i, b in enumerate(names) if b.startswith(SKULL)) > .5
        bare = np.zeros(len(pts), bool)
        if only != "body":
            at["color"] = self.coat_colour(pts, at["color"], False)
        ink = np.zeros(len(pts), bool)
        for s in (1, -1):  # eye openings, with a dark hairless rim
            c = hp(self.eye[0] + .0085 * e, (self.eye[1] + .0053 * e) * s, self.eye[2])
            rim = np.linalg.norm(((pts - c) @ euler(self.tilt * s, 0, 32 * s)) / (v(.0130, .0112, .0076 * self.open) * self.scale * e), axis=1)
            tear = np.linalg.norm((pts - hp(self.eye[0] + .0118 * e, (self.eye[1] - .0044 * e) * s, self.eye[2] - .0024 * e)) / (v(.0080, .0056, .0026) * self.scale * e), axis=1); rim = np.minimum(rim, tear)
            bare |= rim < .97; at["color"] = np.where((rim < 1.07)[:, None], .010, at["color"])
        nz = np.linalg.norm((pts - hp(self.mx(.5605), 0, .7480)) / (v(.0172, .0200, .0145) * self.scale * self.nose), axis=1)
        bare |= nz < .94   # the coat darkens towards the nose, and a fine line runs down to the lip
        seam = np.exp(-(pts[:, 1] / (.0014 * self.scale)) ** 2) * (pts[:, 0] > hp(self.mx(.545), 0, 0)[0]) * (pts[:, 2] < hp(0, 0, .745)[2])
        dark = np.maximum(1 - np.clip((nz - .88) / .24, 0, 1) ** 2 * (3 - 2 * np.clip((nz - .88) / .24, 0, 1)), seam * .9)[:, None]
        at["color"] = at["color"] * (1 - dark) + np.array([.020, .015, .013]) * dark
        up = f.normal(pts)[:, 2]; inside = np.zeros(len(pts), bool)
        cutter = [q for q in prims if q.op == "sub" and q.kind == "rc"][0]; k = self.scale * self.s
        if only == "head":
            ink |= (cutter.dist(pts) < self.c.get("lips", .0055) * k) & (up < .25) & (pts[:, 0] > hp(.435, 0, 0)[0]); inside = (np.abs(cutter.dist(pts)) < .0016) & (np.abs(pts[:, 1]) < .0165 * k) & (pts[:, 0] < hp(self.mx(.541), 0, 0)[0])
        elif only == "jaw":
            ink |= ((up > .30) & (pts[:, 0] > hp(.440, 0, 0)[0])) | ((self.model(pts)[:, 2] > .6992 + (1 - self.s) * .009) & (pts[:, 0] > hp(.47, 0, 0)[0])); inside = (up > .5) & (pts[:, 0] > hp(.43, 0, 0)[0]) & (np.abs(pts[:, 1]) < .0145 * k) & (pts[:, 0] < hp(self.mx(.533), 0, 0)[0])
        inside &= skull; ink &= skull; bare |= inside | ink; at["color"] = np.where(ink[:, None], np.array([.016, .012, .011]), at["color"]); at["color"] = np.where(inside[:, None], np.array([.11, .030, .028]), at["color"]); bare |= pts[:, 2] < .006
        dens = np.where(bare, 0, 1) * at["density"] * np.clip(.034 / np.maximum(at["length"], .004), .85, 3.2)
        share = {"body": .68, "head": .285, "jaw": .035}[only]; g = self.coat
        roots = scatter(pts, quads, int(count * share), dens, rng); ar = attributes(src, roots)[2]; n = noise(roots, 9, 3)[:, :1]
        if only != "body":
            ar["color"] = self.coat_colour(roots, ar["color"], True)
            lip = np.abs(cutter.dist(roots)) / k; ar["length"] = ar["length"] * np.where(self.model(roots)[:, 0] > .43, np.clip(lip / .018, .14, 1) if only == "head" else .85, 1)   # hair stops short of the lips
            q = self.model(roots); edge = np.clip(1.5 - lip / .007, 0, 1) * (q[:, 0] > .435) if only == "head" else np.clip((q[:, 2] - .6945 - (1 - self.s) * .009) / .005, 0, 1) * (q[:, 0] > .47)
            ar["color"] = mix(ar["color"], (.045, .032, .027), self.c.get("lipline", .75) * edge)
        if self.shape:
            self.shape(self, roots, f.normal(roots), ar)
        for s in (1, -1):  # hair is short beside the eyes, so it never falls over them
            near = np.linalg.norm(roots - hp(self.eye[0] + .006 * e, (self.eye[1] + .001 * e) * s, self.eye[2] - .001), axis=1) / (self.scale * e)
            ar["length"] = ar["length"] * np.clip((near - .010) / .022, .12, 1) ** self.c.get("clear", 1)
        P, L, under, h, shade = groom(f, roots, ar, rng, even=ar.get("even"), points=self.points, clump=g["clump"] if only == "body" else g.get("head_clump", g["clump"]), clump_size=g["size"] if only == "body" else g["head_size"], lock=g["lock"] if only == "body" else g["lock"] * .7, lock_size=g["lock_size"] * (1 if only == "body" else .6), wave=g["wave"] if only == "body" else g["head_wave"], frizz=g["frizz"], seed=1)
        if g["curl"]:
            P = curl(P, roots, f, L, g["curl"], g["radius"] * (g.get("head_curl", 1) if only != "body" else 1), rng, h)
        if self.puff and only == "head":
            P = self.puff(self, P, ar["even"])
        w = self.c.get("vary", 1.0); sleek = 1 if only == "body" else np.clip(L / .030, .25, 1)[:, None]   # short face hair lies flat, without dark gaps
        tone = (1 + .16 * w * n) * (1 + .20 * w * (rng.random((len(P), 1)) - .5)) * (1 + .22 * w * sleek * (((h % 97) / 97)[:, None] - .5)) * (1 - g.get("depth", 1) * sleek * (1 - shade[:, None]))
        base = ar["color"] * tone; base = np.where(under[:, None], base * .75 + np.array(self.c["under"]) * .25, base)
        t = np.linspace(0, 1, P.shape[1])[None, :, None]; lo = self.c.get("root", .62)
        col = np.clip(base[:, None] * (lo + (1.17 - lo) * t), 0, .92)
        return (only, pts, quads, at["color"] * np.where(bare, 1, .66)[:, None], f), (P, col), src


def mix(a, b, t):
    """Blend colours; t is one weight per point."""
    t = np.clip(t, 0, 1)[:, None]
    return a * (1 - t) + np.asarray(b, float) * t


def blob(q, c, r):
    """1 at c, fading to 0 about one radius away."""
    return np.exp(-1.4 * (((q - v(*c)) / v(*r)) ** 2).sum(1))


def eye_frame(br, s):
    """Gaze, outward and up axes of one eye, turned by the breed's eye slant (negative lowers the outer corner)."""
    g = norm(v(1, .42 * s, .02)); up = norm(v(0, 0, 1) - g * g[2]); a = np.cross(up, g); t = math.radians(br.tilt) * s
    return g, a * math.cos(t) + up * math.sin(t), up * math.cos(t) - a * math.sin(t)


def lid_edge(br, th, sign):
    """How far the lid's edge sits from the middle of the open eye: an almond, highest towards the nose above and away from it below."""
    u = np.clip((th + (.10 if sign > 0 else -.12)) / .95, -1, 1)
    return math.radians((29 if sign > 0 else 25) * br.open) * (1 - u * u) ** .70


def details(br, f, rng):
    """Whiskers, brow hairs and lashes. They are always drawn, whatever the level of detail."""
    out, H, k, w = [], br.hp, br.scale, br.whisker
    t = np.linspace(0, 1, br.points)[:, None]
    def add(root, d, length, sag, col, bone, n):
        d = norm(np.asarray(d, float)); p = root + d * length * t + np.asarray(sag) * length * t ** 2
        out.append((p, np.array(col), bone, n))
    for s, side in ((1, "_L"), (-1, "_R")):
        if w:
            for row, z in enumerate((.7320, .7235, .7150)):
                for i in range(4 - row // 2):
                    x = br.mx(.532 - .0110 * i - .003 * (row % 2) + rng.normal() * .001); q = H(x, s * .035 * br.s, z + rng.normal() * .001)[None]
                    for _ in range(12):
                        d, n = f.both(q); q = q - n * d[:, None]
                    L = k * w["length"] * (.55 + .13 * i) * (.8 + .4 * rng.random())
                    add(q[0], (-.95 - .12 * i + rng.normal() * .12, s * (.85 - .06 * i), .06 - .20 * row + rng.normal() * .10), L, (-.22, 0, -.30), w["color"] if rng.random() < w.get("mix", 1) else w["other"], "head", n[0])
            for i in range(2):
                q = H(br.eye[0] + .002 - .005 * i, s * (br.eye[1] - .008 + .003 * i), br.eye[2] + .022)[None]
                for _ in range(12):
                    d, n = f.both(q); q = q - n * d[:, None]
                add(q[0], (.45, s * .5, .8 + rng.normal() * .1), k * w["length"] * .30, (-.55, 0, -.25), w["color"], "head", n[0])
        e, er = H(br.eye[0], br.eye[1] * s, br.eye[2]), .0121 * br.e * k
        g, a, up = eye_frame(br, s)
        fur, rs = (np.array(br.c["top"]) + br.c["eye"] + np.array(br.c["lip"])) * .18, (.0116 * br.e + .0009) * k   # short hair on the upper lid, seen when the eye closes
        for _ in range(760):
            th = rng.uniform(-1.45, 1.45); ph = float(lid_edge(br, np.float64(th * s), 1)) + rng.uniform(.17, 1.45); rise = np.clip((ph - 1.15) / .45, 0, 1) + np.clip((abs(th) - .75) / .4, 0, 1); f1 = ph + np.linspace(0, .34 + .14 * min(rise, 1), br.points); t1 = th * (1 + .10 * np.linspace(0, 1, br.points))
            q = norm(np.stack([np.cos(f1) * np.cos(t1 * .9), np.sin(t1 * .9) * (1 - .25 * np.sin(f1) ** 2), np.sin(f1) * np.cos(t1 * .42)], -1)) @ np.stack([g, a, up])
            out.append((e + q * (rs + np.linspace(0, 1, br.points) ** .7 * (.0005 + .0032 * br.e * min(rise, 1)) * k)[:, None], fur * (.8 + .4 * rng.random()), "lidU" + side, q[0]))
        for th in np.linspace(-.72, .72, br.lashes):
            ph = float(lid_edge(br, np.float64(th * s), 1)) + .02 + rng.normal() * .015; q = norm(math.cos(ph) * math.cos(th) * g + math.sin(th) * a + math.sin(ph) * math.cos(th * .6) * up)
            add(e + q * er, g * .8 + a * math.sin(th) * .8 + up * .15, k * br.e * (.0026 + .0016 * rng.random()), up * .55, (.012, .009, .008), "lidU" + side, q)
    return out


def curl(P, roots, f, L, turns, radius, rng, key):
    """Wind each strand into a loose coil shared by its neighbours, which gives soft curls."""
    ph = (key * 97 % 628)[:, None] / 100 + rng.normal(size=(len(P), 1)) * .30; hand = np.where(key % 2, 1.0, -1.0)[:, None]
    T = norm(P[:, -1] - P[:, 0]); B = norm(np.cross(T, f.normal(roots))); C = np.cross(B, T); t = np.linspace(0, 1, P.shape[1])[None]
    s = hand * t * L[:, None] * turns * 6.28 + ph; r = radius * np.clip(t * 2.2, 0, 1) * (.8 + .4 * rng.random((len(P), 1)))
    return P + (r * np.cos(s))[..., None] * B[:, None] + (r * np.sin(s))[..., None] * C[:, None]


def paw(bone, x, y, k, c, length=.008):
    """Four toes in front of the pad."""
    kw = dict(flow=(1, 0, -.5), length=length, color=c, lift=.14, gravity=.1)
    return [rc(bone, (x, y + o * k, .030 * k), (x + (.022 + d) * k, y + o * 1.25 * k, .0165 * k), .0125 * k, .0125 * k, k=.006 * k, **kw) for o, d in ((-.020, -.008), (-.0068, .004), (.0068, .004), (.020, -.008))]
