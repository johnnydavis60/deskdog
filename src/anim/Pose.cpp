#include "anim/Pose.h"

namespace dog {
const char* PoseName(PoseId id) {
    static const char* n[] = {"stand", "sit", "lie", "lie_down", "side", "curl", "belly", "bow", "stretch", "head_low", "paw", "beg", "scratch", "rear", "crouch"};
    return n[int(id)];
}

Pose MakePose(PoseId id, float k) {
    Pose p;
    auto feet = [&](int a, float x, float y, float z, float pitch) {   // a: 0 front pair, 2 hind pair; y spreads outwards
        p.foot[a] = {x * k, y, z, pitch}; p.foot[a + 1] = {x * k, -y, z, pitch}; };
    switch (id) {
    case PoseId::Sit:
        p.height = .36f; p.pitch = .74f; p.shiftX = .10f * k; p.neckPitch = -.18f; p.headPitch = -.50f;
        feet(0, -.075f, -.012f, 0, 0); feet(2, .235f, .040f, -.012f, 1.42f); p.tailPitch = -.62f; p.tailCurl = .25f;
        { const float lean = k < .5f ? .45f : k < .9f ? .10f : .06f; p.pitch -= lean; p.headPitch += lean * .5f; }   // the front paws reach the floor; a long back on short legs sits lowest
        break;
    case PoseId::Lie: case PoseId::LieHeadDown:
        p.height = .385f; p.pitch = .03f; p.shiftX = .02f;
        feet(0, .125f, .005f, -.004f, 1.38f); feet(2, .150f, .055f, -.012f, 1.46f); p.tailPitch = -.05f; p.tailCurl = .1f; p.neckPitch = .10f;
        if (id == PoseId::LieHeadDown) { p.neckPitch = -1.35f; p.headPitch = 1.05f; p.look = .12f; p.ears = -.2f; }
        break;
    case PoseId::SleepSide:
        p.height = .235f; p.roll = 1.42f; p.relaxFront = p.relaxHind = 1; p.neckPitch = -.35f; p.headPitch = .10f; p.lids = 1; p.look = 0;
        feet(0, .02f, 0, .10f, .45f); feet(2, .10f, 0, .08f, .35f); p.foot[1].x += .05f; p.foot[3].x += .05f; p.tailPitch = -.1f; break;
    case PoseId::SleepCurl:
        p.height = .30f; p.roll = .42f; p.spineYaw = -1.25f; p.neckYaw = -1.25f; p.neckPitch = -1.35f; p.headPitch = .95f; p.headYaw = -.40f; p.headRoll = .25f; p.lids = 1; p.look = 0; p.ears = -.2f;
        feet(0, .02f, -.02f, -.004f, 1.40f); feet(2, .20f, .02f, -.010f, 1.46f); p.foot[0].y = p.foot[1].y = -.09f; p.foot[2].y = p.foot[3].y = -.05f; p.tailYaw = 1.15f; p.tailCurl = .2f; p.tailPitch = -.75f; break;
    case PoseId::Belly:
        p.height = .255f; p.roll = 2.80f; p.relaxFront = p.relaxHind = 1; p.neckPitch = -.10f; p.headRoll = -.5f; p.headPitch = .15f; p.jaw = .25f; p.look = .3f; p.ears = -.6f;
        feet(0, -.02f, .015f, .17f, 1.25f); feet(2, .13f, .055f, .15f, .75f); break;
    case PoseId::Bow:
        p.height = 1.0f; p.pitch = -.50f; p.neckPitch = .62f; p.headPitch = .10f; feet(0, .20f, .015f, 0, 1.05f); p.tailPitch = .85f; p.ears = .4f; break;
    case PoseId::StretchBack:
        p.height = .93f; p.pitch = .06f; p.shiftX = .07f; p.neckPitch = .30f; p.headPitch = .12f; feet(2, -.10f, 0, 0, -.45f); p.tailPitch = .25f; p.spinePitch = -.15f; break;
    case PoseId::HeadLow:
        p.pitch = -.30f; p.neckPitch = -1.72f; p.headPitch = .62f; p.height = .97f; feet(0, .075f, .022f, 0, .22f); p.look = .05f; p.ears = .1f; break;
    case PoseId::PawUp:
        p = MakePose(PoseId::Sit, k); p.foot[0] = {.10f * k, 0, .21f * k, .85f}; p.shiftY = -.012f; p.headRoll = .10f; p.ears = .3f; break;
    case PoseId::Beg:
        p = MakePose(PoseId::Sit, k); p.pitch = 1.22f; p.height = .39f; p.headPitch = -.85f; p.relaxFront = 1; feet(0, .07f, 0, .13f, 1.45f); break;
    case PoseId::Scratch:
        p = MakePose(PoseId::Sit, k); p.roll = -.16f; p.neckYaw = .30f; p.headRoll = .52f; p.headPitch = -.35f; p.foot[2] = {.30f * k, .05f, .26f * k, 1.0f}; p.lids = .55f; p.jaw = .12f; p.ears = -.4f; p.look = .1f; break;
    case PoseId::Rear:
        p.height = .90f; p.pitch = 1.02f; p.shiftX = .10f * k; p.neckPitch = -.10f; p.headPitch = -.45f; p.relaxFront = 0; feet(0, -.02f, 0, .52f * k, .55f); feet(2, .05f, .015f, 0, .10f); p.tailPitch = -.35f; p.ears = .4f; break;
    case PoseId::Crouch:
        p.height = .72f; p.pitch = -.06f; p.neckPitch = -.22f; p.headPitch = .20f; feet(0, .05f, .012f, 0, .15f); feet(2, .04f, .012f, 0, .20f); p.ears = .7f; p.tailPitch = .35f; break;
    default: break;
    }
    return p;
}
}
