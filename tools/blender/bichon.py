"""Bichon Frise: a small, square dog inside a cloud of soft white curls."""
from breedlib import *

SNOW, IVORY, SHADE = (.72, .700, .665), (.70, .655, .595), (.62, .555, .50)


def body(_):
    kw = dict(k=.035, color=SNOW, gravity=.10)
    P = [
        el("chest", (.062, 0, .212), (.105, .072, .080), flow=(-.8, 0, -.7), length=.044, lift=.95, **kw), el("spine2", (-.010, 0, .214), (.105, .068, .072), flow=(-.8, 0, -.6), length=.042, lift=.95, **kw),
        el("spine1", (-.072, 0, .218), (.090, .064, .066), flow=(-.8, 0, -.6), length=.042, lift=.95, **kw), el("pelvis", (-.128, 0, .220), (.066, .062, .064), flow=(-.8, 0, -.7), length=.044, lift=.98, **kw),
        el("chest", (.152, 0, .215), (.030, .046, .052), flow=(.1, 0, -1), length=.050, lift=.9, **kw), el("spine2", (-.010, 0, .155), (.105, .042, .018), flow=(-.4, 0, -1), length=.044, lift=.7, **kw),
        rc("neck1", (.092, 0, .258), (.150, 0, .322), .064, .056, flow=(-.6, 0, -.8), length=.050, lift=.95, **kw), rc("neck2", (.150, 0, .322), (.196, 0, .362), .058, .054, flow=(-.7, 0, -.7), length=.050, lift=.95, **kw),
    ]
    P += both(
        rc("scapula_L", (.048, .036, .256), (.110, .047, .190), .028, .033, flow=(-.5, 0, -1), length=.042, lift=.9, **kw), rc("humerus_L", (.110, .047, .190), (.070, .048, .138), .031, .026, flow=(-.4, 0, -1), length=.040, lift=.9, **kw),
        rc("radius_L", (.070, .048, .138), (.088, .046, .060), .0235, .0175, k=.018, flow=(0, 0, -1), length=.040, lift=1.0, color=SNOW, gravity=.12), rc("carpus_L", (.088, .046, .060), (.099, .046, .032), .0150, .0145, k=.014, flow=(0, 0, -1), length=.032, lift=.95, color=SNOW, gravity=.15),
        el("foot_f_L", (.108, .046, .021), (.023, .020, .017), k=.012, flow=(.6, 0, -.9), length=.015, lift=.5, color=IVORY, gravity=.2), *paw("foot_f_L", .110, .046, .66, IVORY, .010),
        rc("femur_L", (-.122, .034, .216), (-.082, .049, .140), .046, .033, flow=(-.5, 0, -1), length=.042, lift=.95, **kw), rc("tibia_L", (-.082, .049, .140), (-.152, .046, .080), .030, .0170, k=.020, flow=(-.4, 0, -1), length=.041, lift=1.0, color=SNOW, gravity=.12),
        rc("metatarsus_L", (-.153, .046, .078), (-.144, .046, .031), .0145, .0140, k=.014, flow=(0, 0, -1), length=.032, lift=.95, color=SNOW, gravity=.15),
        el("foot_h_L", (-.134, .046, .021), (.022, .019, .017), k=.012, flow=(.6, 0, -.9), length=.015, lift=.5, color=IVORY, gravity=.2), *paw("foot_h_L", -.132, .046, .64, IVORY, .010),
    )
    T, R = [(-.182, 0, .252), (-.204, 0, .286), (-.200, 0, .324), (-.172, 0, .350), (-.134, 0, .358), (-.100, 0, .348)], [.017, .014, .012, .010, .008, .005]
    for i in range(5):   # plume carried over the back
        d = norm(v(*T[i + 1]) - v(*T[i])); P.append(rc(f"tail{i + 1}", T[i], T[i + 1], R[i], R[i + 1], k=.014, flow=d + v(0, 0, -.30), length=.074, lift=.75, color=SNOW, density=3.2, gravity=.40))
    return P


def ears(_):   # small drop ears lost in long hair
    return both(rc("ear1_L", (.366, .050, .786), (.368, .068, .770), .0140, .0120, k=.018, flow=(0, .6, -1), length=.050, lift=.6, color=SNOW, gravity=.3),
                el("ear1_L", (.372, .0745, .742), (.030, .0085, .034), (8, 6, 4), k=.012, flow=(.05, .3, -1), length=.055, lift=.6, color=SNOW, gravity=.4),
                el("ear2_L", (.378, .0765, .712), (.022, .0070, .024), (4, 10, 6), k=.012, flow=(.05, .2, -1), length=.058, lift=.55, color=IVORY, gravity=.5))


def powder_puff(_):   # the round topknot and beard that make the breed's silhouette
    k = dict(color=SNOW, gravity=.05, k=.02)
    return [el("head", (.392, 0, .802), (.040, .040, .016), flow=(-.5, 0, .4), length=.062, lift=1.5, **k), *both(el("head", (.404, .046, .742), (.030, .016, .030), flow=(-.6, .6, -.5), length=.054, lift=1.2, **k)),
            *both(el("head", (.476, .022, .712), (.022, .010, .014), flow=(-.5, .5, -.9), length=.034, lift=.8, **k))]


def ball(q):
    """Half sizes of the head ball for each point: the front is flatter, so the topknot ends above the eyes instead of jutting out."""
    return np.where(q[:, :1] > .386, v(.088, .134, .124), v(.119, .134, .124))


def scissor(b, roots, N, ar):
    """Cuts the head hair to a round outline: every hair grows until it reaches the same ball, except around the eyes and nose."""
    q = (roots - b.neck) / b.scale + NECK; C, R = v(.386, 0, .758), ball(q)
    d = norm(q - C + N * .03); o = (q - C) / R; u = d / R
    A, B, D = (u * u).sum(1), (o * u).sum(1), (o * o).sum(1) - 1
    reach = (-B + np.sqrt(np.maximum(B * B - A * D, 0))) / A * b.scale
    face = np.clip((q[:, 0] - .418) / .022, 0, 1) * np.clip((.822 - q[:, 2]) / .034, 0, 1)   # 1 over the eyes and muzzle
    low = np.clip((q[:, 2] - .640) / .030, 0, 1) * np.clip((q[:, 0] - .200) / .030, 0, 1); m = low * (1 - face)
    ar["length"] = ar["length"] * (1 - m) + np.clip(reach, .010, .094) * 1.02 * m
    ar["flow"] = norm(ar["flow"] * (1 - m)[:, None] + d * m[:, None]); ar["lift"] = ar["lift"] * (1 - m) + 1.5 * m; ar["gravity"] = ar["gravity"] * (1 - .7 * m); ar["even"] = m


def trim(b, P, m):
    """The last pass of the scissors: every strand is stretched or cut to end on the round outline."""
    C, R = (v(.386, 0, .758) - NECK) * b.scale + b.neck, ball((P[:, 0] - b.neck) / b.scale + NECK) * b.scale * (.95 + .07 * np.random.default_rng(4).random((len(P), 1)))
    root, d = P[:, 0], P[:, -1] - P[:, 0]
    o, u = (root - C) / R, d / R
    A, B, D = (u * u).sum(1), (o * u).sum(1), (o * o).sum(1) - 1
    k = np.clip((-B + np.sqrt(np.maximum(B * B - A * D, 0))) / np.maximum(A, 1e-9), .3, 1.8)
    return root[:, None] + (P - root[:, None]) * (1 + (k - 1) * m)[:, None, None]


JOINTS = {
    "pelvis": (None, (-.128, 0, .224)), "spine1": ("pelvis", (-.092, 0, .228)), "spine2": ("spine1", (-.036, 0, .228)), "chest": ("spine2", (.020, 0, .228)), "neck1": ("chest", (.092, 0, .258)), "neck2": ("neck1", (.150, 0, .322)),
    "tail1": ("pelvis", (-.182, 0, .252)), "tail2": ("tail1", (-.204, 0, .286)), "tail3": ("tail2", (-.200, 0, .324)), "tail4": ("tail3", (-.172, 0, .350)), "tail5": ("tail4", (-.134, 0, .358)),
    "ear1_L": ("head", (.366, .053, .784)), "ear2_L": ("ear1_L", (.374, .075, .728)),
    "scapula_L": ("chest", (.048, .036, .256)), "humerus_L": ("scapula_L", (.110, .047, .190)), "radius_L": ("humerus_L", (.070, .048, .138)), "carpus_L": ("radius_L", (.088, .046, .060)), "foot_f_L": ("carpus_L", (.102, .046, .028)),
    "femur_L": ("pelvis", (-.122, .034, .216)), "tibia_L": ("femur_L", (-.082, .049, .140)), "metatarsus_L": ("tibia_L", (-.153, .046, .078)), "foot_h_L": ("metatarsus_L", (-.142, .046, .029)),
}
BREED = Breed("Bichon Frise", neck=(.200, 0, .378), scale=.80, compact=.93, shape=scissor, puff=trim, points=10, body=body, ears=ears, joints=JOINTS, feet=((.1245, .046), (-.118, .046)), paw=.66, muzzle=.72, snout=.86, eye=1.04, open=1.22, lashes=0, nose=.90, voxel=.0027,
              colors=dict(top=SNOW, cheek=SNOW, bridge=IVORY, lip=SNOW, chin=SNOW, eye=SHADE, under=IVORY, vary=.30, root=.74, depth=1.0, clear=1.7), whisker=None, iris=(.018, .008, .005), lid=(.21, .175, .155), extra_head=powder_puff,
              face=dict(skull=.050, back=.052, brow=.024, cheek=.046, bridge=.014, lip=.032, chin=.040, throat=.042, lift=1.0, gravity=.08), eye_move=(.004, -.002, -.004),
              coat=dict(clump=.58, size=.009, lock=.12, lock_size=.020, wave=.30, frizz=.20, curl=30, radius=.0046, head_wave=.10, head_size=.0060, head_clump=.22, head_curl=.35))
