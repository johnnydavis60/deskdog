"""Shared dog builder: blended volumes -> skin mesh, bone weights, groom, preview.

Axes: +X forward, +Y the dog's left, +Z up. Units are metres.
"""
import hashlib, math, os, tempfile
import numpy as np

F = np.float32


def v(*a):
    return np.array(a, dtype=np.float64)


def norm(a, axis=-1):
    return a / np.maximum(np.linalg.norm(a, axis=axis, keepdims=True), 1e-9)


def euler(rx=0, ry=0, rz=0):
    rx, ry, rz = map(math.radians, (rx, ry, rz))
    X = np.array([[1, 0, 0], [0, math.cos(rx), -math.sin(rx)], [0, math.sin(rx), math.cos(rx)]])
    Y = np.array([[math.cos(ry), 0, math.sin(ry)], [0, 1, 0], [-math.sin(ry), 0, math.cos(ry)]])
    Z = np.array([[math.cos(rz), -math.sin(rz), 0], [math.sin(rz), math.cos(rz), 0], [0, 0, 1]])
    return Z @ Y @ X


class Prim:
    """A tapered capsule (a, b, ra, rb), an ellipsoid (c, r, rot) or an ear leaf (c, (height, half width, thickness), rot) with coat attributes."""

    def __init__(self, bone, kind, geo, k=0.02, flow=(-1, 0, -0.3), length=0.03, lift=0.25,
                 color=(0.5, 0.27, 0.1), density=1.0, gravity=0.3, part="body", op="add", shape=()):
        self.bone, self.kind, self.geo, self.k = bone, kind, geo, k
        self.flow = norm(np.array(flow, float))
        self.length, self.lift, self.color = length, lift, np.array(color, float)
        self.density, self.gravity, self.part, self.op, self.shape = density, gravity, part, op, shape

    def mirrored(self):
        m = v(1, -1, 1)
        if self.kind == "rc":
            a, b, ra, rb = self.geo
            geo = (np.array(a) * m, np.array(b) * m, ra, rb)
        else:
            c, r, rot = self.geo
            M = np.diag(m)
            geo = (np.array(c) * m, r, M @ rot @ M)
        q = Prim(self.bone.replace("_L", "_R"), self.kind, geo, self.k, self.flow * m, self.length,
                 self.lift, self.color, self.density, self.gravity, self.part, self.op, self.shape)
        return q

    def bbox(self, pad):
        if self.kind == "rc":
            a, b, ra, rb = self.geo
            a, b = np.array(a), np.array(b)
            return np.minimum(a - ra, b - rb) - pad, np.maximum(a + ra, b + rb) + pad
        c, r, rot = self.geo
        if self.kind == "leaf":
            tip = np.array(c) + rot[:, 2] * r[0]
            return np.minimum(c, tip) - r[1] * 1.4 - pad, np.maximum(c, tip) + r[1] * 1.4 + pad
        e = np.sqrt(((rot * np.array(r)) ** 2).sum(1))
        return np.array(c) - e - pad, np.array(c) + e + pad

    def dist(self, p):
        if self.kind == "rc":
            a, b, ra, rb = self.geo
            a, b = np.asarray(a, F), np.asarray(b, F)
            ab = b - a
            t = np.clip(((p - a) @ ab) / max(float(ab @ ab), 1e-9), 0, 1)
            return np.linalg.norm(p - a - t[..., None] * ab, axis=-1) - (ra + (rb - ra) * t)
        c, r, rot = self.geo
        if self.kind == "leaf":
            return self.leaf(p)
        r = np.asarray(r, F)
        q = (p - np.asarray(c, F)) @ np.asarray(rot, F)
        k0 = np.linalg.norm(q / r, axis=-1)
        k1 = np.linalg.norm(q / (r * r), axis=-1)
        return np.where(k0 < 1e-4, -r.min(), k0 * (k0 - 1) / np.maximum(k1, 1e-6))


    def leaf(self, p):
        """An ear: a curved blade that widens above its base and narrows to a soft tip. Local axes: front, across, along."""
        c, (H, W, th), rot = self.geo
        cup, bend, sharp, base, t0, t1 = self.shape
        q = (p - np.asarray(c, F)) @ np.asarray(rot, F)
        n, w, u = q[..., 0], q[..., 1], q[..., 2]
        t = np.clip(u / H, 0, 1)
        prof = lambda x: np.sqrt(x + base) * np.power(np.clip(1 - x, 0, 1), sharp)
        hw = np.maximum(W * prof(t) / prof(np.linspace(0, 1, 200)).max(), .0006)
        x, c1 = np.clip(w / W, -1.2, 1.2), cup * (1.25 - .6 * t)
        front = np.abs(n - W * c1 * x * x - H * bend * t * t) / np.sqrt(1 + (2 * c1 * x) ** 2)
        a = np.stack([front - th * (1 - .35 * t) * np.sqrt(np.clip(1 - .8 * (w / hw) ** 2, .15, 1)), np.abs(w) - hw, np.maximum(t0 * H - u, u - t1 * H)], -1)
        return np.linalg.norm(np.maximum(a, 0), axis=-1) + np.minimum(a.max(-1), 0)


def leaf(bone, c, size, along, front, shape, **kw):
    """size: height, half width, thickness. shape: cup, bend, tip sharpness, base width, first and last part of the length."""
    u = norm(v(*along)); n = v(*front); n = norm(n - u * (n @ u))
    return Prim(bone, "leaf", (v(*c), tuple(size), np.stack([n, np.cross(u, n), u], 1)), shape=tuple(shape), **kw)


def rc(bone, a, b, ra, rb, **kw):
    return Prim(bone, "rc", (v(*a), v(*b), ra, rb), **kw)


def el(bone, c, r, rot=(0, 0, 0), **kw):
    return Prim(bone, "el", (v(*c), r, euler(*rot)), **kw)


def both(*prims):
    return [q for p in prims for q in (p, p.mirrored())]


class Field:
    """A signed distance grid that can be sampled for distance and surface normal."""

    def __init__(self, prims, lo, hi, voxel):
        self.lo, self.h = np.array(lo, float), voxel
        n = np.ceil((np.array(hi, float) - self.lo) / voxel).astype(int) + 1
        self.n, self.d = n, np.full(n, 0.06, F)
        key = hashlib.sha1(repr([3] + [(p.kind, p.op, p.k, p.shape, [np.asarray(g).round(7).tolist() for g in p.geo]) for p in prims] + [list(lo), list(hi), voxel]).encode()).hexdigest()[:16]
        cache = os.path.join(os.environ.get("DOG_CACHE", tempfile.gettempdir()), f"dogfield_{key}.npy")
        if os.path.exists(cache):
            self.d = np.load(cache)
            return
        ax = [np.asarray(self.lo[i] + np.arange(n[i]) * voxel, F) for i in range(3)]
        for op in ("add", "sub"):
            for p in prims:  # ellipsoid distances read short, so they need a wider box or the blend ends in a step
                if p.op != op:
                    continue
                a, b = p.bbox(max(0.03, p.k) * (2.2 if p.kind == "el" else 1) if op == "add" else p.k + 2 * voxel)
                i0 = np.maximum(np.floor((a - self.lo) / voxel).astype(int), 0)
                i1 = np.minimum(np.ceil((b - self.lo) / voxel).astype(int) + 1, n)
                if (i1 <= i0).any():
                    continue
                s = tuple(slice(i0[i], i1[i]) for i in range(3))
                g = np.stack(np.meshgrid(*(ax[i][s[i]] for i in range(3)), indexing="ij"), -1)
                d, cur, k = p.dist(g), self.d[s], max(p.k, 1e-5)
                if op == "add":
                    h = np.maximum(k - np.abs(d - cur), 0) / k
                    self.d[s] = np.minimum(d, cur) - h * h * k * 0.25
                else:
                    h = np.maximum(k - np.abs(-d - cur), 0) / k
                    self.d[s] = np.maximum(-d, cur) + h * h * k * 0.25
        np.save(cache, self.d)

    def both(self, p):
        """Distance and unit normal together, from one trilinear lookup."""
        q = np.clip((np.asarray(p, F) - self.lo.astype(F)) / F(self.h), 0, (self.n - 1.001).astype(F))
        i = q.astype(np.int32)
        x, y, z = (q - i).T
        sy, sz = int(self.n[1] * self.n[2]), int(self.n[2])
        b, d = i[:, 0] * sy + i[:, 1] * sz + i[:, 2], self.d.ravel()
        c = [d.take(b + o) for o in (0, 1, sz, sz + 1, sy, sy + 1, sy + sz, sy + sz + 1)]
        X, Y, Z = 1 - x, 1 - y, 1 - z
        a00, a01, a10, a11 = (c[k] * Z + c[k + 1] * z for k in (0, 2, 4, 6))
        lo, hi = a00 * Y + a01 * y, a10 * Y + a11 * y
        gz = ((c[1] - c[0]) * Y + (c[3] - c[2]) * y) * X + ((c[5] - c[4]) * Y + (c[7] - c[6]) * y) * x
        g = np.stack([hi - lo, (a01 - a00) * X + (a11 - a10) * x, gz], 1)
        return lo * X + hi * x, norm(g)

    def sample(self, p):
        return self.both(p)[0]

    def normal(self, p):
        return self.both(p)[1]

    def mesh(self):
        import openvdb
        g = openvdb.FloatGrid(0.06)
        g.copyFromArray(self.d)
        pts, quads = g.convertToQuads(0.0)
        return np.asarray(pts, float) * self.h + self.lo, np.asarray(quads, int)


def attributes(prims, pts, soft=0.010):
    """Blend each nearby volume's bone, fur flow, length and colour at the given points."""
    add = [p for p in prims if p.op == "add"]
    bones = sorted({p.bone for p in add})
    W = np.zeros((len(pts), len(bones)), F)
    acc = {n: np.zeros((len(pts), 3), F) for n in ("flow", "color")}
    sca = {n: np.zeros(len(pts), F) for n in ("length", "lift", "density", "gravity")}
    D = np.stack([p.dist(np.asarray(pts, F)) for p in add], 1)
    w = np.exp(-np.clip((D - D.min(1, keepdims=True)) / soft, 0, 30))
    w /= w.sum(1, keepdims=True)
    for i, p in enumerate(add):
        W[:, bones.index(p.bone)] += w[:, i]
        for n in acc:
            acc[n] += w[:, i:i + 1] * np.asarray(getattr(p, n), F)
        for n in sca:
            sca[n] += w[:, i] * getattr(p, n)
    return bones, W, {**acc, **sca}


def scatter(pts, quads, count, weight, rng):
    """Random roots over a quad mesh, proportional to area * weight."""
    tri = np.concatenate([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
    a, b, c = pts[tri[:, 0]], pts[tri[:, 1]], pts[tri[:, 2]]
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1) * weight[tri].mean(1)
    t = rng.choice(len(tri), count, p=area / area.sum())
    u, w = rng.random(count), rng.random(count)
    f = u + w > 1
    u[f], w[f] = 1 - u[f], 1 - w[f]
    return a[t] + u[:, None] * (b - a)[t] + w[:, None] * (c - a)[t]


def noise(p, scale, seed):
    """Cheap smooth 3-vector noise, for waves and colour variation."""
    r = np.random.default_rng(seed)
    out = np.zeros((len(p), 3))
    for o in range(4):
        k = r.normal(size=(3, 3)) * scale * (1.6 ** o)
        out += np.sin(p @ k.T + r.random(3) * 6.28) / (1.4 ** o)
    return out / 2.4


def cells(roots, size, rng):
    """Irregular patches of skin about `size` across: nearest leader for each root, and how close it sits to a border (0)."""
    from mathutils import kdtree
    count = max(len(np.unique(np.floor(roots / size).astype(np.int64) @ np.array([73856093, 19349663, 83492791]))) // 2, 2)
    lead = rng.choice(len(roots), min(count, len(roots)), replace=False)
    kd = kdtree.KDTree(len(lead)); [kd.insert(roots[i], k) for k, i in enumerate(lead)]; kd.balance()
    near = [kd.find_n(p, 2) for p in roots]
    d1, d2 = np.array([n[0][2] for n in near]), np.array([n[-1][2] for n in near])
    return lead[[n[0][1] for n in near]], np.clip((d2 - d1) / np.maximum(d2 + d1, 1e-9) * 2.2, 0, 1), d1


def groom(field, roots, at, rng, even=None, points=8, clump=0.5, clump_size=0.010, lock=0.0, lock_size=0.028, wave=0.15, wave_scale=55, frizz=0.10, seed=1):
    """Grow strands along the body, held off the skin by the distance field, then gather them into tufts and larger locks."""
    n = len(roots)
    N = field.normal(roots)
    long = rng.random(n)
    # Undercoat strands are short and pale; guard hairs vary in length.
    under = rng.random(n) < 0.35
    length = at["length"] * np.where(under, 0.45 + 0.25 * long, 0.75 + 0.45 * long)
    if even is not None:   # trimmed hair: almost every strand reaches the same outline
        length = length * (1 - even) + at["length"] * even * np.where(under, .70 + .28 * long, .95 + .05 * long)
    P = np.empty((n, points, 3))
    P[:, 0] = roots - N * 0.0008
    step = length / (points - 1)
    jitter = norm(rng.normal(size=(n, 3)))
    cur, wob, slow = P[:, 0].copy(), noise(roots, wave_scale, seed), noise(roots, wave_scale * .35, seed + 3)
    nn = N
    for i in range(1, points):
        t = i / (points - 1)
        f = at["flow"] - (at["flow"] * nn).sum(1, keepdims=True) * nn
        d = norm(f) + nn * (at["lift"] * (1.25 - 0.9 * t))[:, None]
        d = d + (wob * t + slow * .7 * math.cos(t * 5)) * wave + jitter * frizz
        d[:, 2] -= at["gravity"] * t * np.clip(length / 0.05, 0, 1.5)
        cur = cur + norm(d) * step[:, None]
        # Keep the strand outside the skin, with a little body to the coat.
        dist, nn = field.both(cur)
        cur = cur + nn * np.maximum(0.0012 + 0.12 * length * t * at["lift"] - dist, 0)[:, None]
        P[:, i] = cur
    tt = np.linspace(0, 1, points)[None, :, None]
    lead, inner, d1 = cells(roots, clump_size, rng)
    shade = .74 + .26 * inner   # light does not reach between tufts
    big = None
    if lock:
        big, inner2, d2 = cells(roots, lock_size, rng)
        shade = shade * (.80 + .20 * inner2)
    for ld, dd, size, amount, power in ((lead, d1, clump_size, clump, 1.3), (big, d2 if lock else None, lock_size, lock, 1.7)):
        if ld is None:
            continue
        a = amount * (0.6 + 0.8 * rng.random(n))[:, None, None] * tt ** power
        same = (dd < size * 1.6) & ((N * N[ld]).sum(1) > .3)
        P = np.where(same[:, None, None], P + (P[ld] - P) * np.clip(a, 0, 0.95), P)
    return P, length, under, lead, shade


# ---------------------------------------------------------------- Blender preview
def add_mesh(name, pts, faces, color=None, smooth=True):
    import bpy
    me = bpy.data.meshes.new(name)
    me.from_pydata(pts.tolist(), [], [list(map(int, f)) for f in faces])
    if smooth:
        me.polygons.foreach_set("use_smooth", np.ones(len(me.polygons), bool))
    if color is not None:
        a = me.attributes.new("col", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.c_[color, np.ones(len(color))].astype(F).ravel())
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def add_hair(name, P, color, root_r, tip_r):
    import bpy
    n, k, _ = P.shape
    cu = bpy.data.hair_curves.new(name)
    cu.add_curves([k] * n)
    cu.attributes["position"].data.foreach_set("vector", P.astype(F).ravel())
    rad = np.linspace(1, 0, k)[None] ** 0.6 * (root_r - tip_r) + tip_r
    a = cu.attributes.get("radius") or cu.attributes.new("radius", "FLOAT", "POINT")
    a.data.foreach_set("value", np.broadcast_to(rad, (n, k)).astype(F).ravel())
    c = cu.attributes.new("col", "FLOAT_COLOR", "POINT")
    cc = np.concatenate([color, np.ones((n, k, 1))], -1) if color.ndim == 3 else np.repeat(np.c_[color, np.ones(n)][:, None], k, 1)
    c.data.foreach_set("color", cc.astype(F).ravel())
    ob = bpy.data.objects.new(name, cu)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def material(name, color=None, rough=0.5, hair=False, coat=0.0, spec=0.5, sss=0.0):
    import bpy
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    if hair:
        s = nt.nodes.new("ShaderNodeBsdfHairPrincipled")
        s.inputs["Roughness"].default_value = 0.32
        s.inputs["Radial Roughness"].default_value = 0.45
        s.inputs["Random Roughness"].default_value = 0.2
    else:
        s = nt.nodes.new("ShaderNodeBsdfPrincipled")
        s.inputs["Roughness"].default_value = rough
        s.inputs["Coat Weight"].default_value = coat
        s.inputs["Coat Roughness"].default_value = 0.08
        s.inputs["Specular IOR Level"].default_value = spec
        s.inputs["Subsurface Weight"].default_value = sss
        s.inputs["Subsurface Radius"].default_value = (0.006, 0.002, 0.001)
    sock = s.inputs["Color" if hair else "Base Color"]
    if color is None:
        a = nt.nodes.new("ShaderNodeAttribute")
        a.attribute_name = "col"
        nt.links.new(a.outputs["Color"], sock)
    else:
        sock.default_value = (*color, 1)
    nt.links.new(s.outputs[0], out.inputs[0])
    return m


def stage(res=640, samples=48):
    """Soft daylight studio with a shadow-catching floor."""
    import bpy
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    p = bpy.context.preferences.addons["cycles"].preferences
    try:
        p.compute_device_type = "OPTIX"; p.get_devices()
        for d in p.devices:
            d.use = d.type == "OPTIX"
        sc.cycles.device = "GPU"
    except Exception:
        pass
    sc.cycles.samples, sc.cycles.use_denoising = samples, True
    sc.render.resolution_x = sc.render.resolution_y = res
    sc.view_settings.view_transform = "AgX"
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True
    bg = w.node_tree.nodes.get("Background") or w.node_tree.nodes.new("ShaderNodeBackground")
    bg.inputs[0].default_value, bg.inputs[1].default_value = (0.62, 0.70, 0.80, 1), 0.55
    for loc, e, size, col in (((1.6, 1.8, 2.4), 75, 1.0, (1, .95, .88)), ((-1.8, -1.2, 1.8), 40, 1.2, (.85, .92, 1)),
                              ((1.8, -1.6, 0.9), 18, 1.5, (1, 1, 1))):
        l = bpy.data.lights.new("a", "AREA"); l.energy, l.size, l.color = e, size, col
        o = bpy.data.objects.new("a", l); o.location = loc
        from mathutils import Vector
        o.rotation_euler = (Vector((0, 0, .45)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        sc.collection.objects.link(o)
    f = add_mesh("floor", np.array([[-4, -4, 0], [4, -4, 0], [4, 4, 0], [-4, 4, 0.]]), [[0, 1, 2, 3]])
    f.data.materials.append(material("floor", (.35, .36, .38), .8))


def shoot(path, eye, target, lens=70):
    import bpy
    from mathutils import Vector
    sc = bpy.context.scene
    if not sc.camera:
        c = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
        c.data.clip_start = 0.01
        sc.collection.objects.link(c); sc.camera = c
    sc.camera.data.lens = lens
    sc.camera.location = eye
    sc.camera.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
