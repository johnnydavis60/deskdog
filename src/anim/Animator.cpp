#include "anim/Animator.h"

namespace dog {
namespace {
Quat RY(float a) { return Quat::Axis({0, 1, 0}, -a); }   // positive lifts the nose
Quat RZ(float a) { return Quat::Axis({0, 0, 1}, a); }    // positive turns left
Quat RX(float a) { return Quat::Axis({1, 0, 0}, a); }
float Ease(float dt, float time) { return 1 - std::exp(-dt / std::max(time, 1e-3f)); }
}

void Animator::Init(const DogAsset& a, const MotionStyle& style) {
    asset_ = &a; style_ = style;
    auto f = [&](const std::string& n) { return std::max(a.Find(n.c_str()), 0); };
    b_.pelvis = f("pelvis"); b_.spine1 = f("spine1"); b_.spine2 = f("spine2"); b_.chest = f("chest"); b_.neck1 = f("neck1"); b_.neck2 = f("neck2");
    b_.head = f("head"); b_.jaw = f("jaw"); b_.tongue1 = f("tongue1"); b_.tongue2 = f("tongue2");
    for (int i = 0; i < 5; ++i) b_.tail[i] = f("tail" + std::to_string(i + 1));
    for (int s = 0; s < 2; ++s) {
        const std::string e = s ? "_R" : "_L";
        b_.ear1[s] = f("ear1" + e); b_.ear2[s] = f("ear2" + e); b_.eye[s] = f("eye" + e); b_.lidU[s] = f("lidU" + e); b_.lidD[s] = f("lidD" + e);
        b_.upper[s] = f("scapula" + e); b_.mid[s] = f("humerus" + e); b_.low[s] = f("radius" + e); b_.ankle[s] = f("carpus" + e); b_.foot[s] = f("foot_f" + e);
        b_.upper[s + 2] = b_.pelvis; b_.mid[s + 2] = f("femur" + e); b_.low[s + 2] = f("tibia" + e); b_.ankle[s + 2] = f("metatarsus" + e); b_.foot[s + 2] = f("foot_h" + e);
    }
    headSize_ = Length(a.rest[size_t(b_.eye[0])] - a.rest[size_t(b_.head)]) / .1295f;   // 1 for the Golden
    for (int i = 0; i < 2; ++i) { float far = 0; earTip_[i] = {}; for (const Vertex& v : a.vertices) if (v.bone[0] == b_.ear2[i]) { const Vec3 q = v.pos - a.rest[size_t(b_.ear2[i])]; const float l = Length(v.pos - a.rest[size_t(b_.ear1[i])]); if (l > far) { far = l; earTip_[i] = q; } } }
    // The outermost trunk vertices in many directions stand in for the whole trunk.
    hull_.clear();
    for (int b : {b_.pelvis, b_.spine1, b_.spine2, b_.chest}) for (int i = 0; i < 24; ++i) for (float x : {-.6f, 0.f, .6f}) {
        const float t = float(i) * 2 * kPi / 24; const Vec3 d{x, std::cos(t), std::sin(t)}; float best = -1; Vec3 at;
        for (const Vertex& v : a.vertices) if (v.bone[0] == b && v.weight[0] > 140) { const Vec3 q = v.pos - a.rest[size_t(b)]; if (Dot(q, d) > best) { best = Dot(q, d); at = q; } }
        if (best > 0) hull_.push_back({b, at});
    }
    const size_t n = a.rest.size();
    rot_.assign(n, {}); pos_ = a.rest; last_ = a.rest; lag_.assign(n, {}); lagV_.assign(n, {}); skin_.assign(n, MakeBone({}, {}, {})); first_ = true;
}

Vec3 Animator::mouth() const {
    const Vec3 j = asset_->rest[size_t(b_.tongue2)];
    return Lerp(PointOn(b_.head, j + Vec3{.012f, 0, .010f}), PointOn(b_.jaw, j + Vec3{.012f, 0, 0}), .5f);
}

void Animator::Snap(const MotionInput& in) {
    pose_ = in.pose; velocity_ = Blend(Pose{}, Pose{}, 0); auto* v = reinterpret_cast<float*>(&velocity_); std::fill(v, v + kPoseFloats, 0.f);
    lookW_ = 0; first_ = true; Solve(in, 1 / 60.f); std::fill(lag_.begin(), lag_.end(), Vec3{}); std::fill(lagV_.begin(), lagV_.end(), Vec3{}); last_ = pos_;
}

void Animator::Update(const MotionInput& in, float dt) {
    dt = std::clamp(dt, 0.f, .1f);
    // Critically damped springs: any pose can be interrupted by another without a jolt.
    auto *x = reinterpret_cast<float*>(&pose_), *v = reinterpret_cast<float*>(&velocity_); auto* g = reinterpret_cast<const float*>(&in.pose);
    const float w = 4.2f / std::max(in.poseTime, .05f); float change = 0;
    for (int i = 0; i < kPoseFloats; ++i) {
        const float e = std::exp(-w * dt), d = x[i] - g[i], t = (v[i] + w * d) * dt;
        v[i] = (v[i] - w * t) * e; x[i] = g[i] + (d + t) * e; change = std::max(change, std::fabs(v[i]));
    }
    motion_ = Clamp01(change * .6f) + Clamp01(std::fabs(in.speed)) + Clamp01(std::fabs(in.turnRate)) + in.wag * .5f + in.shake + in.scratch + in.chew + in.lap + in.dream * .4f + in.pant * .4f + (in.air > 0 ? 1 : 0);
    Solve(in, dt);
}

// Two-bone IK for the upper leg, then the lower segment and paw follow the target.
void Animator::Leg(int i, Vec3 target, Quat seg, Vec3 pole) {
    const auto& R = asset_->rest; const size_t m = size_t(b_.mid[i]), l = size_t(b_.low[i]), k = size_t(b_.ankle[i]), f = size_t(b_.foot[i]), u = size_t(b_.upper[i]);
    pos_[m] = pos_[u] + rot_[u].Rotate(R[m] - R[u]);
    const Vec3 ankle = target - seg.Rotate(R[f] - R[k]), a = R[l] - R[m], b = R[k] - R[l]; const float la = Length(a), lb = Length(b);
    Vec3 d = ankle - pos_[m]; const float dist = std::clamp(Length(d), std::fabs(la - lb) * 1.02f + .005f, (la + lb) * .998f); d = Normalize(d);
    const float along = (la * la - lb * lb + dist * dist) / (2 * dist), out = std::sqrt(std::max(la * la - along * along, 0.f));
    const Vec3 side = Normalize(pole - d * Dot(pole, d)), knee = pos_[m] + d * along + side * out, end = pos_[m] + d * dist;
    rot_[m] = Normalize(FromTo(rot_[u].Rotate(a), knee - pos_[m]) * rot_[u]); pos_[l] = knee;
    rot_[l] = Normalize(FromTo(rot_[m].Rotate(b), end - knee) * rot_[m]); pos_[k] = end; rot_[k] = seg; pos_[f] = end + seg.Rotate(R[f] - R[k]);
}

void Animator::Solve(const MotionInput& in, float dt) {
    const auto& R = asset_->rest; const Pose& p = pose_; time_ += dt;
    auto at = [](int i) { return size_t(i); };
    auto child = [&](int b, int parent, Quat local) { pos_[at(b)] = pos_[at(parent)] + rot_[at(parent)].Rotate(R[at(b)] - R[at(parent)]); rot_[at(b)] = Normalize(rot_[at(parent)] * local); };

    // ---- gait: walk, trot and gallop blend by speed
    const float sp = std::fabs(in.speed), turn = std::fabs(in.turnRate), k = style_.legScale;
    move_ += (Clamp01(sp / .10f + turn / .5f) - move_) * Ease(dt, .10f);
    const float trot = Smooth((sp / k - .85f) / .5f), gallop = Smooth((sp / k - 2.0f) / .8f); run_ += (gallop - run_) * Ease(dt, .12f);
    const float cycle = Lerp(Lerp(.95f, .52f, trot), .42f, run_) / style_.cadence * std::sqrt(k) * Lerp(1.25f, 1, Clamp01(sp / .5f)), duty = std::min(Lerp(Lerp(.66f, .50f, trot), .34f, run_), .40f * k * Lerp(1, .56f, run_) / (cycle * std::max(sp, .05f)));   // the faster the dog, the shorter each footfall, so no leg has to over-reach
    if (move_ > .02f) phase_ = std::fmod(phase_ + dt / cycle, 1.f);
    static const float walkAt[4] = {.25f, .75f, 0, .5f}, trotAt[4] = {0, .5f, .5f, 0}, gallopAt[4] = {.50f, .62f, .0f, .10f};
    const float bob = std::sin(phase_ * 4 * kPi) * .008f * move_ * (1 - run_) * style_.bounce + std::sin(phase_ * 2 * kPi + .6f) * .034f * run_ * style_.bounce;
    const float flex = std::sin(phase_ * 2 * kPi) * run_, sway = std::sin(phase_ * 2 * kPi) * .05f * move_ * (1 - run_) * style_.hipSway;

    // ---- breathing
    breathPhase_ = std::fmod(breathPhase_ + dt * Lerp(Lerp(.26f, .42f, 1 - p.lids), 2.9f, std::max(in.pant, in.excitement * .25f)), 1.f);
    breath_ = .5f - .5f * std::cos(breathPhase_ * 2 * kPi); const float swell = breath_ * Lerp(.030f, .016f, in.pant);

    // ---- trunk
    const Quat yaw = RZ(in.heading); const Vec3 base = in.position; const size_t P = at(b_.pelvis);
    const float shakeA = std::sin(time_ * 31) * in.shake, shakeB = std::sin(time_ * 31 - .9f) * in.shake, shakeC = std::sin(time_ * 31 - 1.9f) * in.shake;
    pos_[P] = base + yaw.Rotate({R[P].x + p.shiftX, p.shiftY + sway * .12f, R[P].z * (p.height - move_ * Lerp(Lerp(.055f, .075f, trot), .13f, run_)) + bob + in.air});
    rot_[P] = yaw * RY(p.pitch + in.airPitch - flex * .10f) * RX(p.roll + sway + shakeC * .16f) * RZ(-sway * .6f);
    const Quat bend = RZ(p.spineYaw / 3 + in.turnRate * .045f * move_ + sway * .4f) * RY(p.spinePitch / 3 + flex * .085f);
    child(b_.spine1, b_.pelvis, bend); child(b_.spine2, b_.spine1, bend * RX(-sway * .5f - shakeC * .2f + shakeB * .15f)); child(b_.chest, b_.spine2, bend * RX(-sway * .5f + shakeB * .2f));
    float under = .006f;   // rest the trunk on its own surface instead of letting it sink through the floor
    for (const auto& [bone, point] : hull_) under = std::min(under, pos_[size_t(bone)].z + rot_[size_t(bone)].Rotate(point).z - base.z);
    if (under < .006f) for (int b : {b_.pelvis, b_.spine1, b_.spine2, b_.chest}) pos_[at(b)].z += .006f - under;

    // ---- head: pose first, then turn towards the look target
    const float nod = std::sin(phase_ * 4 * kPi + .8f) * .030f * move_ * (1 - run_), chewA = std::sin(mouthPhase_ * 2 * kPi);
    child(b_.neck1, b_.chest, RZ(p.neckYaw * .4f) * RY(p.neckPitch * .45f - flex * .06f + shakeB * .02f));
    child(b_.neck2, b_.neck1, RZ(p.neckYaw * .4f) * RY(p.neckPitch * .55f + nod) * RX(shakeA * .22f));
    child(b_.head, b_.neck2, RZ(p.neckYaw * .2f + p.headYaw) * RY(p.headPitch + in.chew * chewA * .03f - in.lap * chewA * .035f) * RX(p.headRoll + shakeA * .75f));
    const Vec3 eyes = Lerp(pos_[at(b_.head)], (R[at(b_.eye[0])] + R[at(b_.eye[1])]) * .5f - R[at(b_.head)] + pos_[at(b_.head)], .5f);
    Vec3 want = in.hasLook ? Normalize(in.lookAt - eyes) : yaw.Rotate({1, 0, 0});
    const Vec3 local = yaw.Inv().Rotate(want); float ly = std::atan2(local.y, local.x), lp = std::asin(std::clamp(local.z, -1.f, 1.f));
    ly = std::clamp(ly, -1.35f, 1.35f); lp = std::clamp(lp, -.75f, .80f);
    const Vec3 limited = yaw.Rotate({std::cos(lp) * std::cos(ly), std::cos(lp) * std::sin(ly), std::sin(lp)});
    if (first_) { lookDir_ = eyeDir_ = limited; }
    lookDir_ = Normalize(lookDir_ + (limited - lookDir_) * Ease(dt, .20f)); eyeDir_ = Normalize(eyeDir_ + (want - eyeDir_) * Ease(dt, .045f));
    lookW_ += ((in.hasLook ? p.look : 0) * (1 - in.shake) - lookW_) * Ease(dt, .28f); eyeW_ += ((in.hasLook ? 1.f : 0.f) - eyeW_) * Ease(dt, .10f);
    if (lookW_ > .001f) {
        const Vec3 face = rot_[at(b_.head)].Rotate({1, 0, 0}); const Quat full = FromTo(face, Lerp(face, lookDir_, .9f));
        const Quat n1 = Slerp({}, full, lookW_ * .22f), n2 = Slerp({}, full, lookW_ * .52f), h = Slerp({}, full, lookW_);
        const Quat q1 = rot_[at(b_.neck1)], q2 = rot_[at(b_.neck2)], q3 = rot_[at(b_.head)];
        rot_[at(b_.neck1)] = n1 * q1; pos_[at(b_.neck2)] = pos_[at(b_.neck1)] + rot_[at(b_.neck1)].Rotate(R[at(b_.neck2)] - R[at(b_.neck1)]);
        rot_[at(b_.neck2)] = n2 * q2; pos_[at(b_.head)] = pos_[at(b_.neck2)] + rot_[at(b_.neck2)].Rotate(R[at(b_.head)] - R[at(b_.neck2)]); rot_[at(b_.head)] = Normalize(h * q3);
    }

    // ---- keep the head above the floor by raising the neck
    {
        const size_t h = at(b_.head), n = at(b_.neck1); const Quat q = rot_[h]; const Vec3 skull = pos_[h] + q.Rotate({.05f * headSize_, 0, .02f}), snout = pos_[h] + q.Rotate({.20f * headSize_, 0, -.03f});
        const float need = base.z + in.air + std::max(.072f * headSize_ - skull.z, .040f * headSize_ - snout.z);
        if (need > 0) { const Vec3 d = pos_[h] - pos_[n]; const Quat fix = FromTo(d, d + Vec3{0, 0, need});
            for (size_t b : {at(b_.neck2), h}) pos_[b] = pos_[n] + fix.Rotate(pos_[b] - pos_[n]);
            rot_[n] = Normalize(fix * rot_[n]); rot_[at(b_.neck2)] = Normalize(fix * rot_[at(b_.neck2)]); rot_[h] = Normalize(Slerp({}, fix, .4f) * q); }
    }

    // ---- mouth
    mouthPhase_ = std::fmod(mouthPhase_ + dt * (in.lap > 0 ? 3.1f : in.chew > 0 ? 2.6f : 1.f), 1.f);
    const float pantA = .5f + .5f * std::sin(breathPhase_ * 2 * kPi);
    const float jaw = Clamp01(p.jaw + in.pant * (.36f + .12f * pantA) + in.chew * (.26f + .24f * chewA) + in.lap * (.24f + .10f * chewA));
    const float tongueTo = std::max({p.tongue, in.pant * (.62f + .12f * pantA), in.lap * (.55f + .55f * chewA)}); tongue_ += (tongueTo - tongue_) * Ease(dt, .05f);
    child(b_.jaw, b_.head, RY(-jaw * .62f)); child(b_.tongue1, b_.jaw, RY(tongue_ * .10f - .02f)); child(b_.tongue2, b_.tongue1, RY(-tongue_ * .85f));
    pos_[at(b_.tongue1)] += rot_[at(b_.jaw)].Rotate({tongue_ * .034f, 0, tongue_ * .006f}); pos_[at(b_.tongue2)] += rot_[at(b_.jaw)].Rotate({tongue_ * .040f, 0, tongue_ * .006f});

    // ---- eyes: small darting movements, and blinks that come at uneven intervals
    if (time_ > saccadeAt_) { saccadeAt_ = time_ + .4f + Rand() * 2.2f; sacX_ = (Rand() - .5f) * .10f; sacY_ = (Rand() - .5f) * .06f; }
    if (time_ > blinkAt_) { blinkT_ = 0; blinkAt_ = time_ + (Rand() < .15f ? .28f : 1.8f + Rand() * 5.5f); }
    blinkT_ += dt; const float bl = blinkT_ < .07f ? blinkT_ / .07f : 1 - Clamp01((blinkT_ - .07f) / .13f), shut = Clamp01(std::max({p.lids, bl, in.blink}));
    for (int s = 0; s < 2; ++s) {
        const Quat H = rot_[at(b_.head)]; const Vec3 l = H.Inv().Rotate(eyeDir_); const float ey = std::clamp(std::atan2(l.y, std::max(l.x, .05f)), -.55f, .55f) * eyeW_ + sacX_, ep = std::clamp(std::asin(std::clamp(l.z, -1.f, 1.f)), -.30f, .30f) * eyeW_ + sacY_;
        child(b_.eye[s], b_.head, RZ(ey * .62f) * RY(ep * .8f));
        const Vec3 gaze = Normalize(Vec3{1, s ? -.42f : .42f, 0}), axis = Cross(gaze, {0, 0, 1});   // lids hinge across the eye
        child(b_.lidU[s], b_.head, Quat::Axis(axis, -(shut * .92f - ep * .30f))); child(b_.lidD[s], b_.head, Quat::Axis(axis, shut * .24f));
    }

    // ---- ears: carried by mood, swinging with the head, with the odd flick
    const Vec3 hf = rot_[at(b_.head)].Rotate({1, 0, 0}); const float hy = std::atan2(hf.z, .6f); const float dy = first_ ? 0 : (hy - headYawPrev_) / std::max(dt, .004f); headYawPrev_ = hy;
    for (int s = 0; s < 2; ++s) {
        if (time_ > earAt_[s]) { earFlick_[s] = 0; earAt_[s] = time_ + 4 + Rand() * 14; } earFlick_[s] += dt;
        const float flick = earFlick_[s] < .35f ? std::sin(earFlick_[s] / .35f * 3 * kPi) * (1 - earFlick_[s] / .35f) * .28f : 0, push = -dy * .10f - bob * 9 + (s ? shakeA : -shakeA) * 1.1f;
        earV_[s] += ((push - earS_[s]) * 160 - earV_[s] * 11) * dt; earS_[s] = std::clamp(earS_[s] + earV_[s] * dt, -1.2f, 1.2f); const float sg = s ? -1.f : 1.f;
        const Quat e = RX(sg * (std::max(earS_[s], -.12f) * .7f + flick + std::max(p.ears, 0.f) * .16f)) * RY(-p.ears * .20f + earS_[s] * .25f) * RZ(sg * -p.ears * .10f);
        child(b_.ear1[s], b_.head, e); child(b_.ear2[s], b_.ear1[s], RX(sg * (std::max(earS_[s], -.10f) * .8f + flick * 1.4f)) * RY(earS_[s] * .3f));
    }

    for (int i = 0; i < 2; ++i) {   // an upright ear folds against the floor when the dog rolls over
        const size_t e1 = at(b_.ear1[i]), e2 = at(b_.ear2[i]); const Vec3 d = pos_[e2] + rot_[e2].Rotate(earTip_[i]) - pos_[e1]; const float need = base.z + .012f - pos_[e1].z - d.z;
        if (need > 0) { Vec3 e = d; e.z = std::max(d.z + need, -Length(d)); const float flat = std::hypot(d.x, d.y), room = std::sqrt(std::max(Dot(d, d) - e.z * e.z, 0.f)); if (flat > .001f) { e.x *= room / flat; e.y *= room / flat; } else e.x = room; const Quat fix = FromTo(d, e); rot_[e1] = Normalize(fix * rot_[e1]); pos_[e2] = pos_[e1] + fix.Rotate(pos_[e2] - pos_[e1]); rot_[e2] = Normalize(fix * rot_[e2]); }
    }

    // ---- tail: a wave that travels to the tip
    wag_ += (in.wag - wag_) * Ease(dt, .18f); wagPhase_ = std::fmod(wagPhase_ + dt * (1.5f + 2.2f * wag_) * in.wagSpeed, 1.f);
    for (int i = 0; i < 5; ++i) {
        const float a = std::sin(wagPhase_ * 2 * kPi - i * .55f) * wag_ * style_.wagWidth * (i ? .20f : .34f), idle = std::sin(time_ * .7f - i * .6f) * .02f;
        const float lift = (i ? 0 : p.tailPitch + style_.tailCarriage + wag_ * .30f + run_ * .30f) + (style_.tailCurl + (p.tailCurl) * .30f);
        child(b_.tail[i], i ? b_.tail[i - 1] : b_.pelvis, RZ(a + idle + p.tailYaw * (i ? .22f : .25f) - in.turnRate * .03f * move_) * RY(-lift));
    }
    if (p.roll < .8f) for (int i = 1; i < 5; ++i) {   // the tail rests on the floor instead of passing through it
        const size_t t = at(b_.tail[i]); const float need = base.z + .030f - pos_[t].z;
        if (need > 0) { const size_t pr = at(b_.tail[i - 1]); Vec3 d = pos_[t] - pos_[pr]; const float len = Length(d); Vec3 e = d; e.z += need; e = Normalize(e) * len; const Quat fix = FromTo(d, e);
            for (int j = i; j < 5; ++j) { rot_[at(b_.tail[j])] = Normalize(fix * rot_[at(b_.tail[j])]); pos_[at(b_.tail[j])] = pos_[pr] + fix.Rotate(pos_[at(b_.tail[j])] - pos_[pr]); } rot_[pr] = Normalize(fix * rot_[pr]); }
    }

    // ---- legs
    for (int i = 0; i < 4; ++i) {
        const bool front = i < 2; const size_t f = at(b_.foot[i]); FootPose fp = p.foot[i]; const float side = (i & 1) ? -1.f : 1.f;
        float off = Lerp(Lerp(walkAt[i], trotAt[i], trot), gallopAt[i], run_), ph = std::fmod(phase_ + off, 1.f), lift = 0, along; const bool stance = ph < duty;
        if (stance) along = .5f - ph / duty; else { const float s = (ph - duty) / (1 - duty); along = -.5f + Smooth(s); lift = std::sin(s * kPi); }
        const Vec3 arm{R[f].x + .235f * 0, R[f].y, 0}; const float reach = cycle * duty;
        // A planted foot moves backwards exactly as fast as the body moves over it.
        const float dx = (in.speed - in.turnRate * arm.y) * reach * along, dyy = in.turnRate * arm.x * reach * along;
        landed_[i] = move_ > .5f && stance && footLift_[i] > .004f; footLift_[i] = lift * move_ * Lerp(Lerp(.045f, .075f, trot), .11f, run_) * k;
        planted_[i] = stance; if (first_) landed_[i] = false;
        const float kick = front ? -lift * .9f : lift * .55f, push = stance ? std::max(-along, 0.f) * Lerp(.5f, 1.1f, run_) : 0;
        fp.x += dx * move_; fp.y += dyy * move_ - side * .010f * move_; fp.z += footLift_[i]; fp.pitch += (kick * Lerp(1, 1.5f, trot) - push * (front ? .5f : .8f)) * move_;
        if (in.air > .01f) { const float a = Clamp01(in.air / .08f); fp.x += (front ? .06f : -.07f) * a; fp.pitch += (front ? -.5f : -.55f) * a; }
        if (i == 2 && in.scratch > 0) { const float s = std::sin(time_ * 34); fp.x += s * .022f * in.scratch; fp.z += s * .028f * in.scratch; fp.pitch += s * .22f * in.scratch; }
        if (in.dream > 0) { const float s = std::max(0.f, std::sin(time_ * 9 + i * 1.7f)) * in.dream; fp.x += s * .020f; fp.pitch += s * .30f * (front ? -1 : 1); }
        const Vec3 rest{R[f].x + fp.x, R[f].y + fp.y, R[f].z + fp.z}; const float relax = Clamp01(front ? p.relaxFront : p.relaxHind);
        const int body = front ? b_.chest : b_.pelvis; const Vec3 floorPos = base + yaw.Rotate(rest) + Vec3{0, 0, in.air};
        const Vec3 bodyPos = pos_[at(body)] + rot_[at(body)].Rotate(rest - R[at(body)]); Vec3 target = Lerp(floorPos, bodyPos, relax); target.z = std::max(target.z, base.z + .020f);
        const Quat seg = Slerp(yaw, rot_[at(body)], relax) * RY(fp.pitch * -1.f * (front ? 1 : 1) * -1.f);
        const Vec3 pole = Slerp(yaw, rot_[at(body)], std::max(relax, .35f)).Rotate({front ? -1.f : 1.f, side * .12f, front ? -.1f : .2f});
        if (front) child(b_.upper[i], b_.chest, RY(std::clamp((fp.x + (relax > .5f ? .05f : 0)) * 1.1f, -.35f, .40f)));
        Leg(i, target, Normalize(seg), pole);
        const Quat flat = Slerp(yaw * RY((stance ? 0 : lift * .5f * move_ * (front ? -1 : 1))), rot_[at(body)], relax); rot_[f] = Normalize(Slerp(seg, flat, relax > .5f ? .3f : .92f));
    }

    // ---- skinning matrices, with fur trailing behind the movement of each bone
    for (size_t i = 0; i < pos_.size(); ++i) {
        const Vec3 vel = first_ ? Vec3{} : (pos_[i] - last_[i]) * (1 / std::max(dt, .002f)); Vec3 to = vel * -.020f; const float l = Length(to); if (l > .035f) to = to * (.035f / l);
        const Vec3 acc = (to - lag_[i]) * 190 - lagV_[i] * 16; const float h = std::min(dt, .033f); lagV_[i] += acc * h; lag_[i] += lagV_[i] * h; last_[i] = pos_[i];
        skin_[i] = MakeBone(rot_[i], pos_[i], R[i], lag_[i]);
    }
    for (int b : {b_.spine2, b_.chest, b_.spine1}) {   // ribs widen as the dog breathes in
        const float s = 1 + swell * (b == b_.spine1 ? .8f : 1.f); auto& m = skin_[at(b)]; const Vec3 r = R[at(b)];
        for (int row = 0; row < 3; ++row) { m.r[row][3] += m.r[row][1] * r.y * (1 - s) + m.r[row][2] * r.z * (1 - s); m.r[row][1] *= s; m.r[row][2] *= s; }
    }
    first_ = false;
}
}
