"""Writes one part of a breed (body, head, jaw, extras), or packs the parts into assets/<breed>.dog.

  blender -b -P export_dog.py -- part <breed> <part> <cache> <strands>
  blender -b -P export_dog.py -- pack <breed> <cache> <file.dog>
"""
import importlib, os, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from breedlib import *

SKIN, EYE, NOSE, HORN, WET, LID = range(6)
TRIS = {"body": 26000, "head": 44000, "jaw": 9000}


def skeleton(br):
    names, parent, pos = [], [], []
    for b, (par, q) in br.joints().items():
        for side in (("_L", "_R") if b.endswith("_L") else ("",)):
            n = b[:-2] + side if side else b
            pr = (par[:-2] + side if par and par.endswith("_L") else par)
            x = v(*q) * v(1, -1 if side == "_R" else 1, 1)
            names.append(n); parent.append(-1 if pr is None else names.index(pr)); pos.append(br.hp(*x) if b.startswith(SKULL) else br.bx(x))
    return names, parent, np.array(pos)


def top4(names, bones, W):
    """Keep each point's four strongest bones, as bytes that sum to 255."""
    idx = np.array([names.index(b) for b in bones])
    o = np.argsort(-W, 1)[:, :4]
    if o.shape[1] < 4:
        o = np.pad(o, ((0, 0), (0, 4 - o.shape[1])))
        w = np.take_along_axis(W, o, 1); w[:, W.shape[1]:] = 0
    else:
        w = np.take_along_axis(W, o, 1)
    w = w / w.sum(1, keepdims=True)
    q = np.round(w * 255).astype(int); q[:, 0] += 255 - q.sum(1)
    return idx[o].astype(np.uint8), q.astype(np.uint8)


def decimate(pts, quads, tris):
    import bpy
    me = bpy.data.meshes.new("t"); me.from_pydata(pts.tolist(), [], quads.tolist())
    ob = bpy.data.objects.new("t", me); bpy.context.scene.collection.objects.link(ob)
    m = ob.modifiers.new("d", "DECIMATE"); m.ratio = min(1, tris / (2 * len(quads))); m.use_symmetry = False
    ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    ev.calc_loop_triangles()
    P = np.empty(len(ev.vertices) * 3, F); ev.vertices.foreach_get("co", P)
    T = np.empty(len(ev.loop_triangles) * 3, np.int32); ev.loop_triangles.foreach_get("vertices", T)
    return P.reshape(-1, 3).astype(float), T.reshape(-1, 3)


def solid(names, bone, pts, tris, col, mat, normals=None, W=None):
    """Mesh record: position, normal, colour, material, bones, weights, triangles."""
    n = len(pts)
    if normals is None:
        fn = np.cross(pts[tris[:, 1]] - pts[tris[:, 0]], pts[tris[:, 2]] - pts[tris[:, 0]])
        normals = np.zeros((n, 3))
        for c in range(3):
            np.add.at(normals, tris[:, c], fn)
        normals = norm(normals)
    bi, bw = (np.zeros((n, 4), np.uint8), np.tile(np.array([255, 0, 0, 0], np.uint8), (n, 1))) if W is None else W
    if W is None:
        bi[:, 0] = names.index(bone)
    col = np.broadcast_to(np.asarray(col, float), (n, 3))
    return dict(p=pts.astype(F), n=normals.astype(F), c=np.c_[np.round(np.clip(col, 0, 1) ** (1 / 2.2) * 255), np.full(n, mat)].astype(np.uint8), bi=bi, bw=bw, t=tris.astype(np.uint32))


def grid_tris(a, b, wrap):
    i, j = np.meshgrid(np.arange(a - 1), np.arange(b if wrap else b - 1), indexing="ij")
    p, q = (i * b + j).ravel(), (i * b + (j + 1) % b).ravel()
    return np.concatenate([np.c_[p, p + b, q], np.c_[q, p + b, q + b]])


def ball(r, a=28, b=40, lo=0.0, hi=math.pi):
    """Sphere section about +X; lo..hi is the angle from the pole."""
    t, u = np.meshgrid(np.linspace(lo, hi, a), np.arange(b) / b * 2 * math.pi, indexing="ij")
    return np.stack([np.cos(t), np.sin(t) * np.cos(u), np.sin(t) * np.sin(u)], -1).reshape(-1, 3) * r, grid_tris(a, b, True)


def cone(base, tip, r, seg=10, rings=5):
    base, tip = v(*base), v(*tip)
    d = norm(tip - base); s = norm(np.cross(d, [0, 1, .13])); u = np.cross(d, s)
    t, a = np.meshgrid(np.linspace(0, 1, rings), np.arange(seg) / seg * 2 * math.pi, indexing="ij")
    rad = (r * np.sqrt(np.clip(1 - t ** 1.6, 0.0004, 1)))[..., None]
    p = base + t[..., None] * (tip - base) + rad * (np.cos(a)[..., None] * s + np.sin(a)[..., None] * u)
    return p.reshape(-1, 3), grid_tris(rings, seg, True)


def extras(br, names):
    k, H, er = br.scale, (lambda p: (np.asarray(p, float) - NECK) * br.scale + br.neck), .0116 * br.e
    out = []
    for s, side in ((1, "_L"), (-1, "_R")):
        e = H(br.eye * v(1, s, 1))
        g, across, up = eye_frame(br, s); M = np.stack([g, across, up], 1)
        p, t = ball(er * k)
        out.append(solid(names, "eye" + side, p @ M.T + e, t, br.iris, EYE, norm(p) @ M.T))
        for lid, sign in (("lidU", 1), ("lidD", -1)):
            # Quarter shells that sit open above and below the eye and turn to close it.
            th, dp = np.meshgrid(np.linspace(-1.75, 1.75, 44), np.linspace(0, 1, 16) ** 1.6 * 1.9, indexing="ij")
            ph = lid_edge(br, th * s, sign) + dp
            q = np.stack([np.cos(ph) * np.cos(th * .9), np.sin(th * .9) * (1 - .25 * np.sin(ph) ** 2), sign * np.sin(ph) * np.cos(th * .42)], -1).reshape(-1, 3)
            q = norm(q)
            edge = np.clip((dp.ravel() - .16) / .14, 0, 1)[:, None]
            col = np.array([.014, .010, .009]) * (1 - edge) + np.array(br.lid) * edge
            tr = grid_tris(44, 16, False)
            if sign > 0:
                tr = tr[:, ::-1]
            out.append(solid(names, lid + side, q * (er + .0007 * br.e) * k @ M.T + e, tr, col, LID, q @ M.T))
    f = br.nose_field()
    p, q = f.mesh(); p, t = decimate(p, q, 6000)
    out.append(solid(names, "head", H(p), t, (.012, .010, .010), NOSE, f.normal(p)))
    # Teeth sit just inside the lips; the tongue rests on the jaw and is weighted along its length.
    x0, x1, z, sw = .446, br.mx(.527), .7010 + (1 - br.s) * .005, br.s
    for s in (1, -1):
        for bone, sg in (("head", -1), ("jaw", 1)):
            zz = z + (.0040 if sg < 0 else -.0020)
            fx = x1 - (.004 if sg < 0 else .008)
            teeth = [((fx - .009, (.0088 if sg < 0 else .0066) * s * sw, zz), .0085 if sg < 0 else .0062, .0021)] + [((fx - .0005 * i, (.0015 + .0027 * i) * s * sw, zz), .0036, .0014) for i in range(3)]
            teeth += [((fx - .018 - .0095 * i * br.m, (.0094 + .0010 * i) * s * sw, zz), .0044 + .0008 * i, .0030) for i in range(5)]
            for b, h, rad in teeth:
                b = v(*b); p, t = cone(b, b + v(-.0012, 0, sg * h), rad)
                out.append(solid(names, bone, H(p), t, (.72, .66, .52), HORN))
    u, a = np.meshgrid(np.linspace(0, 1, 26), np.arange(18) / 18 * 2 * math.pi, indexing="ij")
    w = .0108 * sw * np.sqrt(np.clip(1 - np.clip((u - .72) / .28, 0, 1) ** 2.4, 0.001, 1)) * (.86 + .14 * u)
    th = .0034 * np.sqrt(np.clip(1 - np.clip((u - .80) / .20, 0, 1) ** 2, 0.01, 1))
    groove = -.0012 * np.exp(-(np.cos(a) / .18) ** 2) * (np.sin(a) > 0)
    x = x0 - .006 + u * (x1 - x0 - .006)
    p = np.stack([x, np.cos(a) * w, z - .0010 + np.sin(a) * th + groove], -1).reshape(-1, 3)
    W = np.zeros((len(p), 3)); uu = u.ravel()
    W[:, 2] = np.clip((uu - .42) / .30, 0, 1); W[:, 1] = 1 - W[:, 2]
    out.append(solid(names, None, H(p), grid_tris(26, 18, True)[:, ::-1], (.62, .20, .19), WET, W=top4(names, ["jaw", "tongue1", "tongue2"], W)))
    # Claws
    for (fx, fy), bone in zip(br.feet, ("foot_f", "foot_h")):
        for s, side in ((1, "_L"), (-1, "_R")):
            for y, dx in ((-.0195, -.008), (-.0066, .004), (.0066, .004), (.0195, -.008)):
                q = br.paw; b = v(br.bx((fx, 0, 0))[0] + (dx + .006) * q, (fy + y * 1.25 * q) * s, .0125 * br.squat * q)
                p, t = cone(b, b + v(.0105, 0, -.0085) * q, .0030 * q)
                out.append(solid(names, bone + side, p, t, (.050, .036, .028), HORN))
    return out


def join(ms):
    o, T = 0, []
    for m in ms:
        T.append(m["t"] + o); o += len(m["p"])
    return {**{k: np.concatenate([m[k] for m in ms]) for k in ("p", "n", "c", "bi", "bw")}, "t": np.concatenate(T)}


if __name__ == "__main__":
    mode, breed, *a = sys.argv[sys.argv.index("--") + 1:]
    br = importlib.import_module(breed).BREED; names, parent, pos = skeleton(br); t0 = time.time()
    if mode == "part":
        part, cache, count = a[0], a[1], int(a[2])
        if part == "extras":
            np.savez(f"{cache}_extras.npz", **join(extras(br, names)))
        else:
            (_, P, Q, C, f), (S, sc), prims = br.build(count, np.random.default_rng(5), part)
            soft = (.016 if part == "body" else .010) * (1 if br.scale > .95 else .75)
            p, t = decimate(P, Q, TRIS[part])
            # Colours come from the nearest original vertex, so eye rims and lips stay sharp.
            from mathutils import kdtree
            kd = kdtree.KDTree(len(P)); [kd.insert(q, i) for i, q in enumerate(P)]; kd.balance()
            near = np.array([kd.find(q)[1] for q in p])
            b, W, _ = attributes(prims, p, soft)
            m = solid(names, None, p, t, C[near], SKIN, f.normal(p), top4(names, b, W))
            b, W, _ = attributes(prims, S[:, 0], soft)
            bi, bw = top4(names, b, W)
            g = lambda x: np.round(np.clip(x, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)
            sn, fine = norm(f.normal(S[:, 0]) * .4 + f.normal(S[:, S.shape[1] // 2])), np.full(len(S), 255 if part == "body" else br.c.get("fine", 95), np.uint8)
            D = details(br, f, np.random.default_rng(9)) if part == "head" else []
            if D:
                wt = np.zeros((len(D), 4), np.uint8); wt[:, 0] = 255; ix = np.zeros((len(D), 4), np.uint8); ix[:, 0] = [names.index(d[2]) for d in D]
                dc = np.array([d[1] for d in D])[:, None].repeat(S.shape[1], 1)
                S, sc, bi, bw, sn = (np.concatenate(q) for q in ((S, [d[0] for d in D]), (sc, dc), (bi, ix), (bw, wt), (sn, [d[3] for d in D])))
                fine = np.r_[fine, np.full(len(D), 254, np.uint8)]   # 254 marks strands that no level of detail may drop
            np.savez(f"{cache}_{part}.npz", **m, S=S.astype(F), sbi=bi, sbw=bw, c0=g(sc[:, 0]), c1=g(sc[:, -1]), sn=sn.astype(F), fine=fine)
        print("PART", part, round(time.time() - t0, 1), "s")
    else:
        cache, path = a
        D = {n: dict(np.load(f"{cache}_{n}.npz")) for n in ("body", "head", "jaw", "extras")}
        M = join(list(D.values()))
        fur = [D[n] for n in ("body", "head", "jaw")]
        S, bi, bw, c0, c1, sn, fine = (np.concatenate([d[k] for d in fur]) for k in ("S", "sbi", "sbw", "c0", "c1", "sn", "fine"))
        o = np.random.default_rng(1).permutation(len(S))  # any prefix is then an even thinning
        o = np.r_[o[fine[o] == 254], o[fine[o] != 254]]; fine = np.where(fine == 254, 95, fine).astype(np.uint8)
        S, bi, bw, c0, c1, sn, fine = (x[o] for x in (S, bi, bw, c0, c1, sn, fine))
        lo, hi = S.min((0, 1)), S.max((0, 1))
        q = np.round((S - lo) / (hi - lo) * 65535).astype(np.uint16)
        with open(path, "wb") as f:
            f.write(b"DOG1" + struct.pack("<5I", len(names), len(M["p"]), len(M["t"]) * 3, len(S), S.shape[1]))
            f.write(struct.pack("<6f", *lo, *(hi - lo)))
            for n, pr, x in zip(names, parent, pos):
                f.write(struct.pack("<20si3f", n.encode(), pr, *x))
            vt = np.zeros(len(M["p"]), [("p", F, 3), ("n", F, 3), ("c", "u1", 4), ("bi", "u1", 4), ("bw", "u1", 4)])
            for k in ("p", "n", "c", "bi", "bw"):
                vt[k] = M[k]
            f.write(vt.tobytes()); f.write(M["t"].astype("<u4").tobytes())
            st = np.zeros(len(S), [("bi", "u1", 4), ("bw", "u1", 4), ("c0", "u1", 3), ("w", "u1"), ("c1", "u1", 3), ("r", "u1"), ("n", "i1", 4)])
            st["bi"], st["bw"], st["c0"], st["c1"], st["w"] = bi, bw, c0, c1, fine
            st["r"] = np.random.default_rng(2).integers(0, 256, len(S)); st["n"][:, :3] = np.round(sn * 127)
            f.write(st.tobytes()); f.write(q.tobytes())
        print("PACKED", len(names), "bones", len(M["p"]), "verts", len(M["t"]), "tris", len(S), "strands", round(os.path.getsize(path) / 1e6, 1), "MB")
