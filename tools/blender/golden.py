"""Golden Retriever: a sturdy, feathered retriever with a broad head and a long flag of a tail."""
from breedlib import *

MID, LIGHT, CREAM, DARK, EAR = (.47, .245, .105), (.60, .395, .220), (.72, .585, .410), (.36, .165, .065), (.27, .112, .042)


def body(_):
    down, P = (-.25, 0, -1), []
    # Trunk
    P += [
        el("chest", (.13, 0, .478), (.175, .112, .160), k=.05, flow=(-1, 0, -.35), length=.066, lift=.27, color=MID, gravity=.35),
        el("spine2", (0, 0, .495), (.170, .106, .136), k=.05, flow=(-1, 0, -.40), length=.064, lift=.25, color=MID, gravity=.35),
        el("spine1", (-.13, 0, .522), (.135, .092, .106), k=.05, flow=(-1, 0, -.40), length=.064, lift=.25, color=MID, gravity=.4),
        el("pelvis", (-.235, 0, .528), (.105, .092, .094), k=.05, flow=(-1, 0, -.45), length=.064, lift=.25, color=MID, gravity=.35),
        el("chest", (.10, 0, .580), (.110, .042, .036), k=.05, flow=(-1, 0, -.05), length=.042, lift=.18, color=DARK, gravity=.2),
        el("chest", (.250, 0, .455), (.052, .070, .090), k=.05, flow=(-.15, 0, -1), length=.100, lift=.45, color=LIGHT, gravity=.6),
        el("spine2", (.02, 0, .372), (.190, .066, .036), k=.05, flow=(-.6, 0, -1), length=.150, lift=.40, color=CREAM, gravity=.8),
    ]
    # Neck with its ruff
    P += [
        rc("neck1", (.185, 0, .555), (.275, 0, .635), .098, .086, k=.05, flow=(-.7, 0, -.8), length=.078, lift=.40, color=MID, gravity=.4),
        rc("neck2", (.275, 0, .635), (.350, 0, .710), .084, .070, k=.04, flow=(-.75, 0, -.7), length=.062, lift=.36, color=MID, gravity=.35),
        rc("neck1", (.300, 0, .560), (.360, 0, .655), .056, .048, k=.05, flow=(-.25, 0, -1), length=.085, lift=.44, color=LIGHT, gravity=.6),
    ]
    # Fore legs
    fl = dict(lift=.14, gravity=.1)
    P += both(
        rc("scapula_L", (.120, .056, .570), (.222, .074, .435), .044, .052, k=.045, flow=(-.6, 0, -.9), length=.042, lift=.18, color=MID, gravity=.35),
        rc("humerus_L", (.222, .074, .435), (.125, .078, .338), .050, .044, k=.04, flow=(-.6, 0, -1), length=.040, lift=.18, color=MID, gravity=.35),
        rc("radius_L", (.125, .078, .338), (.148, .075, .140), .0400, .0235, k=.025, flow=(-.3, 0, -1), length=.018, color=LIGHT, **fl),
        rc("radius_L", (.100, .078, .330), (.128, .075, .170), .0200, .0100, k=.02, flow=(-1, 0, -.8), length=.105, color=CREAM, lift=.62, gravity=.7),
        el("carpus_L", (.150, .075, .135), (.024, .022, .026), k=.018, flow=down, length=.012, color=LIGHT, **fl),
        rc("carpus_L", (.150, .075, .135), (.172, .075, .052), .0205, .0205, k=.018, flow=down, length=.012, color=LIGHT, **fl),
        el("foot_f_L", (.186, .075, .032), (.036, .029, .026), k=.018, flow=(1, 0, -.5), length=.011, color=LIGHT, **fl),
        *[rc("foot_f_L", (.192, .075 + y, .030), (.214 + dx, .075 + y * 1.25, .0165), .0125, .0125, k=.006, flow=(1, 0, -.5), length=.008, color=CREAM, **fl)
          for y, dx in ((-.020, -.008), (-.0068, .004), (.0068, .004), (.020, -.008))],
    )
    # Hind legs with feathered breeches
    P += both(
        rc("femur_L", (-.225, .055, .500), (-.168, .083, .350), .072, .052, k=.045, flow=(-.6, 0, -1), length=.042, lift=.18, color=MID, gravity=.35),
        el("femur_L", (-.252, .064, .430), (.062, .042, .105), k=.04, flow=(-.9, 0, -.9), length=.100, lift=.42, color=LIGHT, gravity=.6),
        rc("tibia_L", (-.168, .083, .350), (-.308, .080, .192), .046, .0205, k=.03, flow=(-.6, 0, -1), length=.026, color=LIGHT, **fl),
        rc("tibia_L", (-.250, .078, .330), (-.318, .078, .215), .0260, .0110, k=.025, flow=(-1, 0, -.9), length=.090, color=CREAM, lift=.55, gravity=.6),
        rc("metatarsus_L", (-.312, .080, .188), (-.297, .080, .055), .0215, .0190, k=.018, flow=(-.1, 0, -1), length=.012, color=LIGHT, **fl),
        el("foot_h_L", (-.282, .080, .031), (.035, .027, .025), k=.018, flow=(1, 0, -.5), length=.011, color=LIGHT, **fl),
        *[rc("foot_h_L", (-.276, .080 + y, .029), (-.255 + dx, .080 + y * 1.25, .0160), .0120, .0120, k=.006, flow=(1, 0, -.5), length=.008, color=CREAM, **fl)
          for y, dx in ((-.019, -.008), (-.0064, .004), (.0064, .004), (.019, -.008))],
    )
    # Tail with a long flag
    T = [(-.318, 0, .540), (-.385, 0, .530), (-.450, 0, .497), (-.507, 0, .452), (-.555, 0, .402), (-.595, 0, .350)]
    R = [.027, .021, .017, .0145, .012, .008]
    for i in range(5):
        a, b = T[i], T[i + 1]
        d = norm(v(*b) - v(*a))
        P.append(rc(f"tail{i + 1}", a, b, R[i], R[i + 1], k=.02, flow=d * .8 + v(0, 0, -.62), length=.100 + .025 * min(i, 3), lift=.40,
                    color=MID if i < 2 else LIGHT, gravity=.75))
    return P


def ears(_):
    """Folded leather, set level with the eye and reaching the jaw, with wavy hair at the top and a fringe below."""
    size, along, front = (.094, .039, .0050), (.14, .20, -1), (.26, 1, .20)
    return both(
        rc("ear1_L", (.358, .040, .797), (.366, .068, .789), .0165, .0125, k=.018, flow=(-.2, .8, -.7), length=.044, lift=.34, color=MID, gravity=.55),
        leaf("ear1_L", (.368, .0690, .796), size, along, front, (-.34, .10, .62, .22, 0, .55), k=.014, flow=(-.25, .12, -1), length=.040, lift=.26, color=EAR, gravity=.4),
        leaf("ear2_L", (.368, .0690, .796), size, along, front, (-.34, .10, .62, .22, .45, 1), k=.006, flow=(-.15, .05, -1), length=.040, lift=.24, color=EAR, gravity=.5),
    )


def dome(_):   # a broad, gently rounded skull between the ears
    return [el("head", (.392, 0, .786), (.050, .044, .0320), k=.030, flow=(-1, 0, .10), length=.017, color=MID, lift=.16, gravity=.05)]


def paint(b, q, c):   # deeper gold on the brow and beside the bridge, pale under the eyes and along the lips
    c = mix(c, MID, .75 * blob(q, (.462, .020, .752), (.026, .013, .016)))
    c = mix(c, DARK, .18 * blob(q, (.448, .010, .792), (.020, .010, .022)))
    c = mix(c, CREAM, .22 * blob(q, (.446, .030, .7885), (.013, .012, .0065)))
    c = mix(c, CREAM, .60 * blob(q, (.446, .046, .738), (.034, .022, .018)))
    c = mix(c, (.80, .70, .55), .65 * blob(q, (b.mx(.530), .012, .712), (.030, .022, .014)))
    c = mix(c, LIGHT, .55 * blob(q, (b.mx(.525), 0, .690), (.030, .030, .012)))
    return mix(c, (.20, .13, .08), .50 * blob(q, (b.mx(.556), .0, .722), (.012, .016, .016)))


JOINTS = {  # bone: (parent, rest position before the build is scaled)
    "pelvis": (None, (-.235, 0, .525)), "spine1": ("pelvis", (-.170, 0, .530)), "spine2": ("spine1", (-.060, 0, .530)),
    "chest": ("spine2", (.060, 0, .525)), "neck1": ("chest", (.185, 0, .555)), "neck2": ("neck1", (.275, 0, .635)),
    "tail1": ("pelvis", (-.318, 0, .540)), "tail2": ("tail1", (-.385, 0, .530)), "tail3": ("tail2", (-.450, 0, .497)),
    "tail4": ("tail3", (-.507, 0, .452)), "tail5": ("tail4", (-.555, 0, .402)),
    "ear1_L": ("head", (.362, .050, .790)), "ear2_L": ("ear1_L", (.380, .0745, .735)),
    "scapula_L": ("chest", (.120, .056, .570)), "humerus_L": ("scapula_L", (.222, .074, .435)), "radius_L": ("humerus_L", (.125, .078, .338)),
    "carpus_L": ("radius_L", (.150, .075, .135)), "foot_f_L": ("carpus_L", (.176, .075, .042)),
    "femur_L": ("pelvis", (-.225, .055, .500)), "tibia_L": ("femur_L", (-.168, .083, .350)), "metatarsus_L": ("tibia_L", (-.312, .080, .190)),
    "foot_h_L": ("metatarsus_L", (-.297, .080, .045)),
}
BREED = Breed("Golden Retriever", neck=(.345, 0, .735 * .90), scale=1.12, squat=.90, compact=.93, muzzle=1.06, snout=1.10, nose=.92, eye=1.04, open=.98, cheek=.90, paint=paint, tilt=-9, smile=.007, front=.0045, extra_head=dome, body=body, ears=ears, joints=JOINTS, feet=((.214, .075), (-.255, .080)),
              colors=dict(top=MID, cheek=LIGHT, bridge=(.54, .325, .165), lip=CREAM, chin=CREAM, eye=DARK, under=CREAM, vary=1.1, depth=.75), iris=(.042, .020, .010), whisker=dict(length=.042, color=(.55, .50, .42), other=(.03, .02, .015), mix=.7),
              face=dict(skull=.017, back=.030, cheek=.022, bridge=.0060, lip=.0085), coat=dict(clump=.55, size=.010, lock=.42, lock_size=.034, wave=.30, frizz=.10, head_wave=.035, head_clump=.22))
