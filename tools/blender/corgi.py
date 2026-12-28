"""Pembroke Welsh Corgi: long and low, foxy face, big upright ears, dense double coat."""
from breedlib import *

RED, FAWN, WHITE, SABLE, EDGE = (.42, .178, .058), (.56, .320, .145), (.74, .705, .645), (.17, .070, .026), (.24, .095, .034)


def body(_):
    P = [
        el("chest", (.100, 0, .228), (.145, .093, .102), k=.04, flow=(-1, 0, -.30), length=.038, lift=.32, color=RED, gravity=.25),
        el("spine2", (-.020, 0, .232), (.150, .087, .090), k=.04, flow=(-1, 0, -.35), length=.036, lift=.30, color=RED, gravity=.25),
        el("spine1", (-.130, 0, .238), (.120, .080, .078), k=.04, flow=(-1, 0, -.35), length=.036, lift=.30, color=RED, gravity=.25),
        el("pelvis", (-.222, 0, .240), (.085, .080, .080), k=.04, flow=(-1, 0, -.45), length=.044, lift=.36, color=RED, gravity=.25),
        el("spine2", (-.020, 0, .312), (.200, .036, .014), k=.03, flow=(-1, 0, 0), length=.036, lift=.26, color=SABLE, gravity=.1),
        el("chest", (.226, 0, .222), (.050, .074, .084), k=.04, flow=(-.15, 0, -1), length=.050, lift=.75, color=WHITE, gravity=.45),
        el("spine2", (0, 0, .150), (.170, .058, .026), k=.04, flow=(-.6, 0, -1), length=.044, lift=.36, color=WHITE, gravity=.5),
        *both(el("pelvis", (-.292, .034, .215), (.030, .040, .058), k=.03, flow=(-1, .2, -.7), length=.056, lift=.62, color=FAWN, gravity=.35)),
        rc("neck1", (.135, 0, .280), (.200, 0, .336), .088, .080, k=.04, flow=(-.8, 0, -.7), length=.048, lift=.55, color=RED, gravity=.3),
        rc("neck2", (.200, 0, .336), (.244, 0, .386), .078, .068, k=.03, flow=(-.8, 0, -.6), length=.044, lift=.55, color=RED, gravity=.25),
        rc("neck1", (.226, 0, .270), (.264, 0, .340), .058, .046, k=.04, flow=(-.25, 0, -1), length=.046, lift=.75, color=WHITE, gravity=.45),
        *both(rc("neck1", (.180, .062, .282), (.222, .050, .346), .034, .028, k=.03, flow=(-.5, .1, -1), length=.046, lift=.70, color=WHITE, gravity=.4)),
    ]
    leg = dict(lift=.20, gravity=.1)
    P += both(
        rc("scapula_L", (.072, .050, .292), (.160, .066, .202), .036, .043, k=.035, flow=(-.6, 0, -.9), length=.036, lift=.28, color=RED, gravity=.25),
        rc("humerus_L", (.160, .066, .202), (.096, .068, .138), .041, .036, k=.03, flow=(-.6, 0, -1), length=.032, lift=.26, color=RED, gravity=.25),
        rc("radius_L", (.096, .068, .138), (.121, .066, .064), .0315, .0225, k=.022, flow=(-.3, 0, -1), length=.017, color=WHITE, **leg),
        rc("carpus_L", (.121, .066, .064), (.134, .066, .036), .0225, .0205, k=.016, flow=(-.2, 0, -1), length=.012, color=WHITE, **leg),
        el("foot_f_L", (.148, .066, .026), (.031, .026, .022), k=.016, flow=(1, 0, -.5), length=.010, color=WHITE, **leg), *paw("foot_f_L", .152, .066, .88, WHITE),
        rc("femur_L", (-.212, .046, .236), (-.160, .070, .152), .060, .043, k=.035, flow=(-.6, 0, -1), length=.040, lift=.32, color=RED, gravity=.25),
        el("femur_L", (-.232, .056, .188), (.052, .036, .068), k=.03, flow=(-.9, 0, -.9), length=.050, lift=.44, color=FAWN, gravity=.4),
        rc("tibia_L", (-.160, .070, .152), (-.262, .066, .087), .037, .0205, k=.025, flow=(-.6, 0, -1), length=.022, color=FAWN, **leg),
        rc("metatarsus_L", (-.264, .066, .085), (-.252, .066, .034), .0205, .0190, k=.016, flow=(-.1, 0, -1), length=.012, color=WHITE, **leg),
        el("foot_h_L", (-.238, .066, .025), (.030, .025, .021), k=.016, flow=(1, 0, -.5), length=.010, color=WHITE, **leg), *paw("foot_h_L", -.234, .066, .86, WHITE),
    )
    T, R = [(-.296, 0, .272), (-.332, 0, .280), (-.366, 0, .292), (-.396, 0, .310), (-.420, 0, .332), (-.438, 0, .356)], [.024, .020, .017, .014, .011, .008]
    for i in range(5):
        d = norm(v(*T[i + 1]) - v(*T[i])); P.append(rc(f"tail{i + 1}", T[i], T[i + 1], R[i], R[i + 1], k=.018, flow=d + v(0, 0, -.25), length=.058, lift=.50, color=RED if i < 3 else FAWN, gravity=.3))
    return P


def ears(_):
    """Upright, broad at the base, softly pointed, with a pale furred hollow facing forward and a little outward."""
    size, along, front, at = (.092, .039, .0046), (-.12, .60, 1), (1, .42, .02), (.367, .0350, .778)
    P = both(
        leaf("ear1_L", at, size, along, front, (.50, -.05, .56, .22, 0, .58), k=.014, flow=(-.2, .1, 1), length=.013, lift=.20, color=RED, gravity=0),
        leaf("ear2_L", at, size, along, front, (.50, -.05, .56, .22, .50, 1), k=.004, flow=(-.2, .1, 1), length=.010, lift=.16, color=EDGE, gravity=0),
        rc("ear1_L", (.366, .036, .788), (.364, .046, .806), .0200, .0170, k=.018, flow=(-.4, .2, 1), length=.018, lift=.25, color=RED, gravity=0),
    )
    n = P[0].geo[2][:, 0]; inner = tuple(np.array(at) + n * .0040 + v(0, .004, .014))
    return P + both(leaf("ear1_L", inner, (.074, .0330, .0026), along, front, (.50, -.05, .62, .30, 0, 1), k=.006, flow=(.2, .55, 1), length=.024, lift=.42, color=(.72, .60, .50), density=1.1, gravity=0))


def blaze(b):   # white stripe up the forehead, and white cheeks behind the lips
    k = dict(k=.012, lift=.12, gravity=0)
    return [rc("head", (.452, 0, .7660), (.420, 0, .8000), .0070, .0035, flow=(-1, 0, .3), length=.009, color=WHITE, **k),
            *both(el("head", (.436, .036, .722), (.030, .016, .020), flow=(-1, .2, -.4), length=.020, color=WHITE, k=.018, lift=.2, gravity=.1))]


def paint(b, q, c):   # fox mask: white muzzle and cheeks, a pale spot over each eye, red between
    x, y, z = q.T
    white = np.clip((.742 + (x - .440) * .10 - z) / .010, 0, 1) * np.clip((x - .395) / .025, 0, 1)
    c = mix(c, WHITE, white)
    c = mix(c, FAWN, .85 * blob(q, (.462, .021, .757), (.020, .010, .011)))
    c = mix(c, (.76, .62, .45), .60 * blob(q, (.446, .026, .7885), (.011, .0105, .0062)))
    c = mix(c, RED, .60 * blob(q, (.425, .046, .772), (.022, .012, .020)))
    ear = np.clip((z - .800) / .008, 0, 1) * np.clip((q[:, 0] - .360) / .010, 0, 1)
    return mix(c, (.17, .075, .062), .92 * ear * blob(q, (.374, .053, .822), (.024, .017, .030)))


JOINTS = {
    "pelvis": (None, (-.222, 0, .245)), "spine1": ("pelvis", (-.160, 0, .250)), "spine2": ("spine1", (-.065, 0, .250)), "chest": ("spine2", (.030, 0, .250)),
    "neck1": ("chest", (.135, 0, .280)), "neck2": ("neck1", (.200, 0, .336)),
    "tail1": ("pelvis", (-.296, 0, .272)), "tail2": ("tail1", (-.332, 0, .280)), "tail3": ("tail2", (-.366, 0, .292)), "tail4": ("tail3", (-.396, 0, .310)), "tail5": ("tail4", (-.420, 0, .332)),
    "ear1_L": ("head", (.370, .040, .806)), "ear2_L": ("ear1_L", (.364, .063, .858)),
    "scapula_L": ("chest", (.072, .050, .292)), "humerus_L": ("scapula_L", (.160, .066, .202)), "radius_L": ("humerus_L", (.096, .068, .138)), "carpus_L": ("radius_L", (.121, .066, .064)), "foot_f_L": ("carpus_L", (.138, .066, .032)),
    "femur_L": ("pelvis", (-.212, .046, .236)), "tibia_L": ("femur_L", (-.160, .070, .152)), "metatarsus_L": ("tibia_L", (-.264, .066, .085)), "foot_h_L": ("metatarsus_L", (-.250, .066, .032)),
}
BREED = Breed("Pembroke Welsh Corgi", neck=(.246, 0, .404), scale=.95, compact=.92, body=body, ears=ears, joints=JOINTS, feet=((.171, .066), (-.215, .066)), paw=.88, muzzle=.71, snout=.84, eye=.99, nose=.84, open=1.04, smile=.006, paint=paint, tilt=-6, voxel=.0031,
              colors=dict(top=RED, cheek=RED, bridge=WHITE, lip=WHITE, chin=WHITE, eye=SABLE, under=FAWN, vary=1.0, depth=.8), whisker=dict(length=.040, color=(.70, .68, .64), other=(.02, .015, .012), mix=.6), iris=(.038, .017, .008), lid=(.095, .046, .020), extra_head=blaze,
              face=dict(skull=.012, back=.026, brow=.009, cheek=.022, throat=.022, lift=.20), coat=dict(clump=.50, size=.008, lock=.25, lock_size=.024, wave=.18, frizz=.13, head_wave=.04, head_clump=.22))
