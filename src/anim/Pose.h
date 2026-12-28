#pragma once
#include "render/Math.h"

namespace dog {
// Foot order everywhere: front left, front right, hind left, hind right.
struct FootPose { float x = 0, y = 0, z = 0; float pitch = 0; };  // offset from standing, and the lower leg's tilt

// Everything that shapes the body. Only floats, so any two poses can be blended.
struct Pose {
    float height = 1;                       // pelvis height, as a share of standing
    float shiftX = 0, shiftY = 0;           // pelvis offset over the feet
    float pitch = 0, roll = 0;              // chest up; roll onto the right side
    float spineYaw = 0, spinePitch = 0;     // total bend along the back
    float neckPitch = 0, neckYaw = 0, headPitch = 0, headYaw = 0, headRoll = 0;
    float jaw = 0, tongue = 0;              // 0 closed .. 1 wide
    float lids = 0;                         // 0 open .. 1 shut
    float ears = 0;                         // -1 back .. 1 forward
    float tailPitch = 0, tailYaw = 0, tailCurl = 0;
    float relaxFront = 0, relaxHind = 0;    // 0: feet placed on the floor, 1: feet move with the body
    float look = 1;                         // how far the head may follow a target
    FootPose foot[4];
};
constexpr int kPoseFloats = sizeof(Pose) / sizeof(float);
inline Pose Blend(const Pose& a, const Pose& b, float t) {
    Pose o; auto *x = reinterpret_cast<const float*>(&a), *y = reinterpret_cast<const float*>(&b); auto* z = reinterpret_cast<float*>(&o);
    for (int i = 0; i < kPoseFloats; ++i) z[i] = Lerp(x[i], y[i], t);
    return o;
}

enum class PoseId { Stand, Sit, Lie, LieHeadDown, SleepSide, SleepCurl, Belly, Bow, StretchBack, HeadLow, PawUp, Beg, Scratch, Rear, Crouch, Count };
const char* PoseName(PoseId id);
// legScale adapts foot placement to short-legged breeds.
Pose MakePose(PoseId id, float legScale);
}
