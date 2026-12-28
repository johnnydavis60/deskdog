#pragma once
#include "anim/Pose.h"
#include "render/DogAsset.h"

namespace dog {
// Per-breed movement style.
struct MotionStyle {
    float legScale = 1;        // stride and foot placement relative to the Golden
    float cadence = 1;         // step rate
    float bounce = 1;          // body lift when moving
    float tailCarriage = 0;    // resting tail angle, upwards
    float tailCurl = 0;        // upwards curl along the tail
    float wagWidth = 1;
    float hipSway = 1;
};

// What the behaviour layer asks for. The animator eases towards it.
struct MotionInput {
    Vec3 position; float heading = 0;        // on the floor; heading 0 faces screen right
    float speed = 0, turnRate = 0;           // actual movement, used to place the feet
    float air = 0, airPitch = 0;             // jump height in metres, and body tilt
    Pose pose; float poseTime = .45f;        // target pose and how long the change should take
    bool hasLook = false; Vec3 lookAt;       // where the dog is looking
    float wag = 0, wagSpeed = 1;             // 0..1
    float excitement = 0;                    // breathing rate and general liveliness
    float pant = 0, chew = 0, lap = 0;       // 0..1 rhythmic mouth actions
    float shake = 0;                         // whole-body shake
    float scratch = 0, dream = 0;            // hind leg scratching; paws twitching asleep
    float blink = 0;                         // extra eyelid closure, for enjoyment
};

class Animator {
public:
    void Init(const DogAsset& asset, const MotionStyle& style);
    void Snap(const MotionInput& in);        // jump straight to a state
    void Update(const MotionInput& in, float dt);

    const std::vector<BoneMatrix>& bones() const { return skin_; }
    Vec3 BonePos(int bone) const { return pos_[size_t(bone)]; }
    Quat BoneRot(int bone) const { return rot_[size_t(bone)]; }
    Vec3 PointOn(int bone, Vec3 rest) const { return pos_[size_t(bone)] + rot_[size_t(bone)].Rotate(rest - asset_->rest[size_t(bone)]); }
    Vec3 mouth() const;                      // where a carried toy sits
    Vec3 foot(int i) const { return pos_[size_t(b_.foot[i])]; }
    float footHeight(int i) const { return std::max(pos_[size_t(b_.foot[i])].z - asset_->rest[size_t(b_.foot[i])].z, 0.f); }
    bool planted(int i) const { return planted_[i]; }
    bool footLanded(int i) const { return landed_[i]; }  // touched down this frame, for step sounds
    float motion() const { return motion_; } // how much is changing, for the frame-rate governor
    float breath() const { return breath_; }

    struct Bones {
        int pelvis, spine1, spine2, chest, neck1, neck2, head, jaw, tongue1, tongue2, tail[5], ear1[2], ear2[2], eye[2], lidU[2], lidD[2];
        int upper[4], mid[4], low[4], ankle[4], foot[4];   // upper is the scapula in front and unused behind
    };
    const Bones& id() const { return b_; }

private:
    void Solve(const MotionInput& in, float dt);
    void Leg(int i, Vec3 target, Quat segment, Vec3 pole);
    const DogAsset* asset_ = nullptr;
    MotionStyle style_;
    Bones b_{};
    Pose pose_, velocity_;                    // critically damped towards the requested pose
    std::vector<Quat> rot_; std::vector<Vec3> pos_, last_, lag_, lagV_; std::vector<BoneMatrix> skin_;
    Vec3 lookDir_{1, 0, 0}, eyeDir_{1, 0, 0};
    float lookW_ = 0, eyeW_ = 0, phase_ = 0, move_ = 0, run_ = 0, wag_ = 0, wagPhase_ = 0, breathPhase_ = 0, breath_ = 0, time_ = 0;
    float blinkAt_ = 2, blinkT_ = 1, saccadeAt_ = 0, sacX_ = 0, sacY_ = 0, earFlick_[2] = {1, 1}, earAt_[2] = {3, 5}, earS_[2] = {}, earV_[2] = {};
    float headSize_ = 1, tongue_ = 0, mouthPhase_ = 0, headYawPrev_ = 0, motion_ = 0, footLift_[4] = {}; bool landed_[4] = {}, planted_[4] = {}, first_ = true;
    std::vector<std::pair<int, Vec3>> hull_;   // trunk surface points, relative to their bone
    Vec3 earTip_[2];
    uint32_t seed_ = 12345; float Rand() { seed_ = seed_ * 1664525u + 1013904223u; return float(seed_ >> 8) / 16777216.f; }
};
}
