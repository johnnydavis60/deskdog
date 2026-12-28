#include "brain/Brain.h"
#include <cstring>

namespace dog {
namespace {
constexpr float kUser = -kPi / 2;   // heading that faces the viewer
float Wrap(float a) { while (a > kPi) a -= 2 * kPi; while (a < -kPi) a += 2 * kPi; return a; }
float Toward(float v, float to, float step) { return v < to ? std::min(v + step, to) : std::max(v - step, to); }
}

const char* PropName(PropKind k) {
    static const char* n[] = {"Tennis ball", "Rubber ball", "Frisbee", "Plush toy", "Rope toy", "Squeaky toy", "Bone toy", "Biscuit", "Training treat", "Bone treat", "Meat treat", "Food bowl", "Water bowl"};
    return n[int(k)];
}

void Brain::Init(const DogAsset& asset, const Traits& tr, const MotionStyle& style, unsigned seed) {
    asset_ = &asset; traits = tr; style_ = style; seed_ = seed ? seed : 1; steps_.clear(); m_ = {}; m_.heading = -.6f; m_.pose = MakePose(PoseId::Stand, style.legScale);
    asleep_ = away_ = going_ = turning_ = hasMask = false; holding_ = -1; priority_ = 0;
    // Where the mouth ends up with the head lowered: bowls and toys are approached to that distance.
    Animator probe; probe.Init(asset, style); MotionInput in; in.pose = MakePose(PoseId::HeadLow, style.legScale); probe.Snap(in); probe.Update(in, .016f);
    reachX_ = probe.mouth().x; reachZ_ = probe.mouth().z; in.pose = MakePose(PoseId::Stand, style.legScale); probe.Snap(in); size_ = probe.BonePos(probe.id().head).z / .66f;
    const Traits& p = tr;
    choices_ = {
        {"sitting", 1.5f, 12, &Brain::SitLook}, {"watching the screen", 1.2f, 15, &Brain::Observe}, {"lying down", 1.0f, 45, &Brain::LieDown}, {"strolling", 1.5f * p.curious, 10, &Brain::Stroll},
        {"looking at you", 1.1f * p.cuddly, 20, &Brain::WatchUser}, {"tilting its head", .8f * p.tilts, 35, &Brain::TiltHead}, {"sniffing", 1.2f * p.curious, 25, &Brain::SniffAround},
        {"scratching", .35f, 120, &Brain::ScratchEar}, {"licking a paw", .4f, 110, &Brain::LickPaw}, {"stretching", .3f, 150, &Brain::Stretch}, {"yawning", .3f, 100, &Brain::Yawn},
        {"shaking", .28f * p.shakes, 140, &Brain::ShakeOff}, {"wagging", .9f * p.cuddly, 30, &Brain::HappyWag}, {"panting", .6f * p.energetic, 60, &Brain::PantAbout},
        {"watching the cursor", 1.0f * p.curious, 25, &Brain::WatchCursor}, {"looking over the edge", .5f * p.curious, 90, &Brain::EdgeLook}, {"zoomies", .16f * p.energetic * p.playful, 300, &Brain::Zoomies},
        {"asking for attention", .4f * p.cuddly, 900, &Brain::AskAttention}, {"napping", .5f, 240, &Brain::Nap}, {"exploring", .28f * p.independent, 420, &Brain::LeaveScreen}, {"spinning", .5f * p.spins, 90, &Brain::Spin},
        {"dancing", .5f * p.dances, 110, &Brain::Dance}, {"hopping", .6f * p.hops, 70, &Brain::Hop}, {"barking", .10f * p.vocal, 800, &Brain::BarkOnce}, {"play bowing", .4f * p.playful, 90, &Brain::PlayBow},
        {"bringing a toy", .28f * p.bringsToys, 360, &Brain::BringToy}, {"daydreaming", .4f * p.daydreams, 100, &Brain::Daydream}, {"scratching at a window", .3f * p.curious, 260, &Brain::WindowScratch},
        {"leaning on a window", .3f * p.curious, 260, &Brain::WindowPaws}, {"looking over a window", .3f * p.curious, 260, &Brain::WindowOver}, {"resting its chin on the edge", .32f * p.cuddly, 280, &Brain::ChinRest}, {"peeking round a window", .3f * p.curious, 280, &Brain::WindowPeek}, {"sitting by a window", .4f, 200, &Brain::WindowSit},
        {"chasing the cursor", .3f * p.playful, 120, &Brain::ChaseCursor}, {"rolling over", .16f * p.cuddly, 260, &Brain::RollOver}};
}

void Brain::Neutral() {
    m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.poseTime = .45f; m_.wag = .06f * needs.happiness; m_.wagSpeed = 1; m_.pant = m_.chew = m_.lap = m_.shake = m_.scratch = m_.dream = m_.blink = 0; m_.hasLook = false; m_.excitement = 0; going_ = turning_ = false; userLook_ = false;
}

float Brain::RoomSide() { return m_.position.x - s_.left > s_.right - m_.position.x ? -1.f : 1.f; }
float Brain::CallSpot() const { const float m = std::min(.8f * size_, (s_.right - s_.left) * .3f); return std::clamp(s_.cursorHere ? s_.cursor.x : (s_.left + s_.right) / 2, s_.left + m, s_.right - m); }

// ---------------------------------------------------------------- reusable steps
bool Brain::Reach(float x, float y, float speed) { goal_ = {x, y, 0}; goSpeed_ = speed; going_ = true; return Length(Vec3{x, y, 0} - m_.position) < .045f; }

void Brain::Go(float x, float speed, float y) {
    Do([=, this](float t, float) { if (t == 0) { m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.poseTime = .35f; } if (Reach(x, y, speed) || t > 25) { going_ = false; return true; } return false; });
}
void Brain::Face(float h) { Do([=, this](float t, float) { turning_ = true; faceTo_ = h; if (std::fabs(Wrap(h - m_.heading)) < .08f || t > 3) { turning_ = false; return true; } return false; }); }
void Brain::FaceUser() { const float d = dir(); Face(d > 0 ? R(-1.15f, -.55f) : -kPi + R(.55f, 1.15f)); }

void Brain::Hold(PoseId p, float lo, float hi, std::function<void(float, float)> also) {
    const float d = R(lo, hi) / std::clamp(s_.frequency, .4f, 2.5f);
    Do([=, this](float t, float dt) { if (t == 0) { m_.pose = MakePose(p, style_.legScale); m_.poseTime = p == PoseId::Stand ? .40f : .55f; } if (also) also(t, dt); return t > d; });
}

// ---------------------------------------------------------------- quiet behaviours
void Brain::SitLook() {
    if (R() < .6f) FaceUser(); const float a = R(-1.2f, 1.2f), b = R(-1, 1); const bool u = R() < .4f;
    Hold(PoseId::Sit, 6, 16, [=, this](float t, float) { userLook_ = u && t > 3; lookX_ = std::sin(t * .45f + a) * 1.8f + b; m_.hasLook = true; m_.pose.headRoll = std::sin(t * .3f + b) * .05f; });
}
void Brain::Observe() { FaceUser(); const float a = R(0, 6); Hold(PoseId::Stand, 4, 9, [=, this](float t, float) { m_.hasLook = true; lookX_ = std::sin(t * .5f + a) * 2.2f; m_.pose.ears = .3f; }); }
void Brain::LieDown() {
    if (R() < .7f) FaceUser(); const float a = R(0, 6); Hold(PoseId::Lie, 12, 32, [=, this](float t, float) { m_.poseTime = .8f; m_.hasLook = true; lookX_ = std::sin(t * .28f + a) * 1.8f; userLook_ = std::sin(t * .21f + a) > .75f; });
    if (R() < .5f) Hold(PoseId::LieHeadDown, 8, 26, [=, this](float t, float) { m_.poseTime = .9f; m_.pose.lids = .25f + .30f * Smooth(std::sin(t * .33f)); if (t < .03f && R() < .3f) Cue(Sound::Sigh, .3f); });
}
void Brain::Stroll() { const float x = R(s_.left + .5f, s_.right - .5f); Go(x, traits.walk * R(.85f, 1.2f), R(-.10f, .16f)); if (R() < .4f) SniffAround(); else Observe(); }
void Brain::WatchUser() { FaceUser(); const PoseId p = R() < .6f ? PoseId::Sit : PoseId::Stand; Hold(p, 5, 11, [this](float t, float) { userLook_ = true; m_.hasLook = true; m_.wag = t > 1 ? .35f * needs.happiness : .1f; m_.pose.ears = .35f; }); }
void Brain::TiltHead() {
    FaceUser(); const float s = R() < .5f ? -1.f : 1.f; const PoseId p = R() < .6f ? PoseId::Sit : PoseId::Stand;
    Hold(p, 1.2f, 2, [this](float, float) { userLook_ = m_.hasLook = true; m_.pose.ears = .7f; });
    Hold(p, 1.6f, 3.2f, [=, this](float, float) { userLook_ = m_.hasLook = true; m_.pose.headRoll = .46f * s; m_.pose.ears = .8f; m_.poseTime = .28f; });
    if (R() < .45f) Hold(p, 1.2f, 2.2f, [=, this](float, float) { userLook_ = m_.hasLook = true; m_.pose.headRoll = -.40f * s; m_.pose.ears = .8f; m_.poseTime = .30f; });
}
void Brain::SniffAround() {
    for (int i = 0, n = 1 + int(R() * 3); i < n; ++i) {
        Hold(PoseId::HeadLow, 1.4f, 3, [this](float t, float dt) { m_.poseTime = .5f; m_.pose.neckYaw = std::sin(t * 2.1f) * .28f; m_.pose.headPitch += std::sin(t * 9) * .03f; soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = R(.5f, 1.1f); Cue(Sound::Sniff, .28f); } });
        if (i + 1 < n) { const float d = dir(), x = std::clamp(m_.position.x + d * R(.15f, .5f) * float(i + 1), s_.left + .4f, s_.right - .4f); Go(x, traits.walk * .6f); }
    }
}
void Brain::ScratchEar() { Hold(PoseId::Sit, .8f, 1.2f); Hold(PoseId::Scratch, 2.2f, 4.2f, [this](float t, float dt) { m_.scratch = t > .5f ? 1.f : 0.f; soundTimer_ -= dt; if (t > .5f && soundTimer_ < 0) { soundTimer_ = .19f; Cue(Sound::Scratch, .14f); } }); Hold(PoseId::Sit, 1, 2, [this](float, float) { m_.scratch = 0; }); if (R() < .4f) ShakeOff(); }
void Brain::LickPaw() {
    Hold(PoseId::Lie, 1, 1.6f); Hold(PoseId::Lie, 4, 9, [this](float t, float dt) { m_.pose.neckPitch = -.95f; m_.pose.headPitch = -.05f; m_.pose.neckYaw = .22f; m_.pose.foot[0].z = .035f; m_.pose.look = 0; m_.lap = .8f; m_.pose.lids = .35f + .2f * std::sin(t); soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = .62f; Cue(Sound::Lap, .10f); } });
    Hold(PoseId::Lie, 3, 6, [this](float, float) { m_.lap = 0; m_.hasLook = true; });
}
void Brain::Stretch() { Hold(PoseId::Bow, 1.8f, 2.8f, [this](float t, float) { m_.poseTime = .8f; m_.pose.lids = .5f; m_.pose.jaw = t > .7f && t < 1.9f ? .8f : 0; if (t < .02f) Cue(Sound::Yawn, .22f); }); Hold(PoseId::StretchBack, 1.3f, 2, [this](float, float) { m_.poseTime = .7f; }); if (R() < .5f) ShakeOff(); }
void Brain::Yawn() {
    const PoseId p = R() < .5f ? PoseId::Sit : PoseId::Stand; Hold(p, .5f, 1);
    Hold(p, 1.7f, 2.1f, [this](float t, float) { const float a = Smooth(t / .6f) * (1 - Smooth((t - 1.35f) / .35f)); m_.poseTime = .18f; m_.pose.jaw = a; m_.pose.tongue = a * .5f; m_.pose.lids = a * .9f; m_.pose.headPitch += a * .30f; m_.pose.ears = -a * .7f; if (t < .02f) Cue(Sound::Yawn, .30f); }); Hold(p, 1.2f, 2.5f);
}
void Brain::ShakeOff() { Hold(PoseId::Stand, 1.0f, 1.4f, [this](float t, float) { m_.shake = t > .25f ? 1.f : 0.f; m_.pose.lids = .6f; if (t < .02f) { Cue(Sound::Shake, .35f); Cue(Sound::Jingle, .35f); } }); Hold(PoseId::Stand, .6f, 1.4f, [this](float, float) { m_.shake = 0; }); }
void Brain::HappyWag() { FaceUser(); Hold(R() < .5f ? PoseId::Sit : PoseId::Stand, 4, 8, [this](float, float) { m_.wag = .8f; userLook_ = m_.hasLook = true; m_.pant = needs.happiness > .6f ? .5f : 0; }); }
void Brain::PantAbout() { FaceUser(); Hold(R() < .5f ? PoseId::Lie : PoseId::Sit, 6, 13, [this](float t, float dt) { m_.pant = 1; m_.hasLook = true; lookX_ = std::sin(t * .4f) * 1.5f; m_.wag = .15f; soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = 1.4f; Cue(Sound::Pant, .16f); } }); }
void Brain::RollOver() { Hold(PoseId::Lie, 1, 2); Hold(PoseId::Belly, 5, 10, [this](float t, float) { m_.poseTime = .7f; m_.wag = .4f; m_.pose.roll += std::sin(t * 2.4f) * .16f; m_.pose.foot[0].x += std::sin(t * 3) * .02f; m_.pose.foot[3].x += std::sin(t * 2.6f + 1) * .03f; }); Hold(PoseId::Lie, 1.5f, 3); ShakeOff(); }

// ---------------------------------------------------------------- lively behaviours
void Brain::Hop() { FaceUser(); for (int i = 0, n = 2 + int(R() * 3); i < n; ++i) Do([this](float t, float) { if (t == 0) { m_.pose = MakePose(PoseId::Crouch, style_.legScale); m_.poseTime = .10f; } m_.wag = 1; userLook_ = m_.hasLook = true; if (t > .16f && jump_ < 0 && t < .3f) { jump_ = 0; jumpHigh_ = .10f * size_; jumpTime_ = .28f; m_.pose = MakePose(PoseId::Stand, style_.legScale); } return t > .52f; }); Hold(PoseId::Stand, 1.5f, 3, [this](float, float) { m_.wag = .7f; userLook_ = m_.hasLook = true; }); }
void Brain::Spin() {
    const float s = R() < .5f ? -1.f : 1.f, turns = 1 + float(int(R() * 2.4f)); const float from = m_.heading;
    Do([=, this](float t, float dt) { const float total = turns * 2 * kPi, rate = 7.5f * Smooth(t / .2f); (void)from; if (t == 0) { m_.pose = MakePose(PoseId::Stand, style_.legScale); dur_ = 0; } dur_ += rate * dt; m_.heading = Wrap(m_.heading + s * rate * dt); m_.turnRate = s * rate; m_.wag = 1; m_.pose.neckYaw = .35f * s; m_.pose.spineYaw = .4f * s; if (dur_ >= total) { m_.turnRate = 0; return true; } return false; });
    FaceUser(); Hold(PoseId::Stand, 1.4f, 2.6f, [this](float, float) { userLook_ = m_.hasLook = true; m_.wag = 1; m_.pant = .6f; });
}
void Brain::Dance() {
    FaceUser(); Hold(PoseId::Beg, 2.2f, 3.6f, [this](float t, float) { m_.poseTime = .35f; m_.wag = 1; userLook_ = m_.hasLook = true; m_.pose.roll = std::sin(t * 6) * .10f; m_.pose.foot[0].x += std::sin(t * 9) * .035f; m_.pose.foot[1].x -= std::sin(t * 9) * .035f; m_.pose.spineYaw = std::sin(t * 3) * .2f; }); if (R() < .6f) Spin(); else Hop();
}
void Brain::PlayBow() { FaceUser(); Hold(PoseId::Bow, 1.8f, 3.2f, [this](float t, float) { m_.poseTime = .25f; m_.wag = 1; m_.wagSpeed = 1.3f; userLook_ = m_.hasLook = true; if (t < .02f && R() < .25f * traits.vocal) Cue(Sound::Bark, .30f); }); Hop(); }
void Brain::Zoomies() { float x = m_.position.x; for (int i = 0, n = 3 + int(R() * 3); i < n; ++i) { x = x < (s_.left + s_.right) / 2 ? s_.right - R(.6f, 1.1f) : s_.left + R(.6f, 1.1f); Go(x, traits.run * R(.85f, 1), R(-.1f, .15f)); } PlayBow(); PantAbout(); }
void Brain::BarkOnce() { FaceUser(); for (int i = 0, n = 1 + int(R() * 2); i < n; ++i) Do([this](float t, float) { if (t == 0) { m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.poseTime = .10f; if (!s_.quiet) Cue(Sound::Bark, .42f); } m_.pose.jaw = t < .14f ? .7f : 0; m_.pose.headPitch = t < .14f ? .16f : 0; m_.pose.ears = .4f; userLook_ = m_.hasLook = true; return t > .55f; }); Hold(PoseId::Stand, 1.5f, 3, [this](float, float) { m_.wag = .5f; userLook_ = m_.hasLook = true; }); }
void Brain::Daydream() {   // follows something only the dog can see
    const float a = R(0, 6), y = R(.4f, 1.1f); Hold(PoseId::Stand, 3, 5, [=, this](float t, float) { m_.hasLook = true; lookX_ = std::sin(t * 1.4f + a) * 1.6f; m_.lookAt.z = y; m_.pose.ears = 1; m_.pose.headRoll = .15f * std::sin(t); });
    if (R() < .6f) { Do([this](float t, float) { if (t == 0) { m_.pose = MakePose(PoseId::Crouch, style_.legScale); m_.poseTime = .15f; } if (t > .4f && jump_ < 0 && t < .5f) { jump_ = 0; jumpHigh_ = .20f * size_; jumpTime_ = .42f; } m_.pose.jaw = t > .55f && t < .75f ? .7f : 0; return t > 1; }); } TiltHead();
}
void Brain::AskAttention() {   // one gentle request, never repeated insistence
    Go(CallSpot(), traits.walk * 1.3f); FaceUser(); Hold(PoseId::Sit, 2, 4, [this](float, float) { userLook_ = m_.hasLook = true; m_.wag = .5f; m_.pose.ears = .4f; });
    Hold(PoseId::PawUp, 1.8f, 3, [this](float t, float) { userLook_ = m_.hasLook = true; m_.wag = .7f; m_.pose.foot[0].z += std::sin(t * 7) * .02f; if (t < .02f && R() < .25f * traits.vocal && !s_.quiet) Cue(Sound::Whine, .16f); }); Hold(PoseId::Sit, 4, 7, [this](float, float) { userLook_ = m_.hasLook = true; m_.wag = .4f; });
}
void Brain::BringToy() {
    const int k = int(R() * kToyCount); toy = PropKind(k); for (int i = 0; i < kToyCount; ++i) props[i].active = false; const float side = R() < .5f ? -1.f : 1.f, out = side < 0 ? s_.left - 1.1f : s_.right + 1.1f;
    Go(out, traits.trot); Do([=, this](float t, float) { away_ = true; if (t > 2) { props[k] = {}; props[k].active = props[k].held = true; holding_ = k; away_ = false; return true; } return false; });
    Go(CallSpot(), traits.trot); FaceUser(); Hold(PoseId::Stand, 1, 2, [this](float, float) { userLook_ = m_.hasLook = true; m_.wag = 1; }); Do([this](float t, float) { if (t == 0) { m_.pose = MakePose(PoseId::HeadLow, style_.legScale); m_.poseTime = .30f; } if (t > .4f && holding_ >= 0) { props[holding_].held = false; holding_ = -1; } return t > .7f; }); PlayBow();
}

// ---------------------------------------------------------------- the cursor and windows
void Brain::WatchCursor() { FaceUser(); Hold(R() < .5f ? PoseId::Sit : PoseId::Stand, 5, 11, [this](float, float) { m_.hasLook = true; if (s_.cursorHere) m_.lookAt = s_.cursor + Vec3{0, -.45f, 0}; m_.pose.ears = .5f; m_.pose.headRoll = s_.cursorSpeed > 1.5f ? .2f : 0; }); }
void Brain::ChaseCursor() {
    if (!s_.cursorHere || s_.cursor.z > 1.3f * size_) return WatchCursor();
    Do([this](float t, float) { if (t == 0) { m_.pose = MakePose(PoseId::Crouch, style_.legScale); m_.poseTime = .25f; } m_.hasLook = true; m_.lookAt = s_.cursor + Vec3{0, -.2f, 0}; m_.wag = .8f; return t > .8f; });
    Do([this](float t, float) { m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.hasLook = true; m_.lookAt = s_.cursor; const float d = s_.cursor.x > m_.position.x ? 1.f : -1.f, x = std::clamp(s_.cursor.x - d * .42f * size_, s_.left + .4f, s_.right - .4f); return Reach(x, 0, traits.trot) || t > 4 || !s_.cursorHere; });
    Do([this](float t, float) { going_ = false; m_.hasLook = true; m_.lookAt = s_.cursor; if (t == 0) { m_.pose = MakePose(PoseId::PawUp, style_.legScale); m_.poseTime = .22f; } m_.pose.foot[0].z = (.24f + .05f * std::sin(t * 12)) * style_.legScale; m_.pose.jaw = std::sin(t * 7) > .8f ? .45f : 0; m_.wag = 1; return t > 2.6f || !s_.cursorHere; }); Hop();
}
void Brain::EdgeLook() { const float side = RoomSide() * (R() < .7f ? -1.f : 1.f), x = side < 0 ? s_.left + .52f * size_ : s_.right - .52f * size_; Go(x, traits.walk); Face(side < 0 ? kPi - .01f : 0); Hold(PoseId::Stand, 2.5f, 5, [=, this](float t, float) { m_.pose.neckPitch = -.55f; m_.pose.headPitch = .15f; m_.pose.shiftX = .03f; m_.pose.ears = .6f; m_.pose.neckYaw = std::sin(t) * .12f; }); if (R() < .5f) TiltHead(); }

const WindowBox* Brain::FindWindow(float lo, float hi, bool side) {
    std::vector<const WindowBox*> ok;
    for (const auto& w : s_.windows) {
        if (w.right - w.left < .8f * size_) continue;
        if (side) { if (w.bottom > .45f * size_ || w.top < .5f * size_) continue; if (w.left - s_.left < .9f * size_ && s_.right - w.right < .9f * size_) continue; }
        else if (w.bottom < lo * size_ || w.bottom > hi * size_) continue;
        ok.push_back(&w);
    }
    return ok.empty() ? nullptr : ok[size_t(R() * float(ok.size())) % ok.size()];
}
void Brain::WindowScratch() {
    const WindowBox* w = FindWindow(0, 0, true); if (!w) return SniffAround(); target_ = *w; const bool l = w->left - s_.left > .9f * size_ && (s_.right - w->right < .9f * size_ || R() < .5f); const float d = l ? 1.f : -1.f, edge = l ? w->left : w->right;
    Go(edge - d * .46f * size_, traits.walk); Face(d > 0 ? 0 : kPi - .01f); Hold(PoseId::Stand, .8f, 1.4f, [this](float, float) { m_.pose.ears = .6f; m_.pose.neckPitch = -.2f; });
    Hold(PoseId::PawUp, 2.4f, 4, [this](float t, float dt) { m_.poseTime = .25f; const float s = std::fmod(t * 2.6f, 1.f); m_.pose.foot[0].x = (.17f - .05f * s) * style_.legScale; m_.pose.foot[0].z = (.32f - .20f * s) * style_.legScale; m_.pose.neckPitch = -.35f; m_.pose.look = 0; m_.wag = .5f; soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = .385f; Cue(Sound::Scratch, .18f); } }); WatchUser();
}
void Brain::WindowPaws() {
    const WindowBox* w = FindWindow(.62f, 1.02f, false); if (!w) return WindowSit(); target_ = *w; const float m = .5f * size_, x = std::clamp(R(w->left + m, w->right - m), s_.left + m, s_.right - m), h = w->bottom;
    Go(x, traits.walk); FaceUser(); Hold(PoseId::Rear, 4, 8, [=, this](float t, float) { m_.poseTime = .5f; for (int i = 0; i < 2; ++i) m_.pose.foot[i].z = h - .05f; m_.pose.foot[0].x += .02f; m_.hasLook = true; lookX_ = std::sin(t * .7f) * 1.2f; m_.wag = .6f; m_.pose.ears = .5f; }); Hold(PoseId::Stand, 1, 2);
}
void Brain::WindowPeek() {   // walk behind a window, then look out from its edge
    const WindowBox* w = FindWindow(0, 0, true); if (!w || w->bottom > .12f * size_) return WindowScratch(); target_ = *w; const bool l = w->left - s_.left > .9f * size_; const float d = l ? -1.f : 1.f, edge = l ? w->left : w->right;
    Go(edge + d * .8f * size_, traits.walk); Do([this](float, float) { hasMask = true; mask = target_; return true; }); Go(edge - d * .75f * size_, traits.walk); Do([](float t, float) { return t > 1.8f; });
    Go(edge - d * .30f * size_, traits.walk * .5f); Hold(PoseId::Stand, 3, 5.5f, [this](float t, float) { userLook_ = m_.hasLook = true; m_.pose.headRoll = std::sin(t * 1.1f) * .25f; m_.pose.ears = .7f; m_.wag = .5f; }); Go(edge + d * .7f * size_, traits.walk); Do([this](float, float) { hasMask = false; return true; }); WatchUser();
}
void Brain::WindowSit() { const WindowBox* w = FindWindow(0, 0, true); if (!w) return SitLook(); const bool l = w->left - s_.left > .9f * size_; const float d = l ? 1.f : -1.f, edge = l ? w->left : w->right; Go(edge - d * .60f * size_, traits.walk); Face(d > 0 ? -.55f : -kPi + .55f); Hold(PoseId::Sit, 10, 24, [=, this](float t, float) { m_.hasLook = true; userLook_ = std::sin(t * .3f) > .7f; lookX_ = d * 1.4f + std::sin(t * .5f) * .4f; m_.wag = .15f; }); }

void Brain::WindowOver() {   // stand up behind a low window, paws on its top edge
    std::vector<const WindowBox*> ok; for (const auto& w : s_.windows) if (w.bottom < .15f * size_ && w.top > .34f * size_ && w.top < .80f * size_ && w.right - w.left > 1.1f * size_ && (w.left - s_.left > .9f * size_ || s_.right - w.right > .9f * size_)) ok.push_back(&w);
    if (ok.empty()) return ChinRest(); target_ = *ok[size_t(R() * float(ok.size())) % ok.size()]; const bool l = target_.left - s_.left > .9f * size_; const float d = l ? -1.f : 1.f, edge = l ? target_.left : target_.right, m = .55f * size_, h = target_.top;
    const float x = std::clamp(R(target_.left + m, target_.right - m), s_.left + m, s_.right - m); Go(edge + d * .8f * size_, traits.walk); Do([this](float, float) { hasMask = true; mask = target_; return true; }); Go(x, traits.walk); Face(-kPi / 2 + R(-.3f, .3f));
    Hold(PoseId::Rear, 5, 10, [=, this](float t, float) { m_.poseTime = .5f; for (int i = 0; i < 2; ++i) m_.pose.foot[i].z = h + .01f; m_.hasLook = true; userLook_ = std::sin(t * .5f) > -.2f; lookX_ = std::sin(t * .6f) * 1.3f; m_.pose.headRoll = std::sin(t * .8f) * .18f; m_.pose.ears = .5f; m_.wag = .6f; });
    Hold(PoseId::Stand, .6f, 1); Go(edge + d * .8f * size_, traits.walk); Do([this](float, float) { hasMask = false; return true; }); WatchUser();
}
void Brain::ChinRest() {   // slips below the screen, then comes up with its chin and paws on the bottom edge
    const float side = RoomSide() * -1.f, out = side < 0 ? s_.left - 1.1f : s_.right + 1.1f, m = std::min(.8f * size_, (s_.right - s_.left) * .3f), x = std::clamp(R() < .5f && s_.cursorHere ? s_.cursor.x : R(s_.left + m, s_.right - m), s_.left + m, s_.right - m), h = -kPi / 2 + R(-.45f, .45f), stay = R(7, 15), sleepy = needs.sleepiness;
    Go(out, traits.walk * 1.3f); Do([=, this](float t, float) { away_ = true; if (t < 1.2f) return false; m_.position = {x, 0, -1.1f * size_}; m_.heading = h; sunk_ = true; m_.pose = MakePose(PoseId::Rear, style_.legScale); return true; });   // still hidden for this frame
    Do([=, this](float t, float dt) {
        away_ = false; const bool leaving = t > stay; const float want = (leaving ? -.45f : Lerp(-.30f, .062f, Smooth(t / 1.6f))) * size_; if (body_) m_.position.z = std::clamp(m_.position.z + (want - body_->mouth().z) * std::min(dt * 7, .5f), -1.2f * size_, -.02f);
        m_.pose = MakePose(PoseId::Rear, style_.legScale); m_.poseTime = .4f; for (int i = 0; i < 2; ++i) { m_.pose.foot[i].z = -m_.position.z + (leaving ? -.12f : -.022f); m_.pose.foot[i].x = .13f * style_.legScale; m_.pose.foot[i].y = (i ? -.055f : .055f) * size_; m_.pose.foot[i].pitch = 1.45f; }
        m_.pose.headPitch = -.35f; m_.pose.look = .35f; m_.hasLook = true; userLook_ = std::sin(t * .45f) > -.4f; lookX_ = std::sin(t * .7f) * 1.5f; m_.pose.headRoll = std::sin(t * .5f) * .12f; m_.pose.lids = std::max(0.f, std::sin(t * .33f)) * .55f * sleepy; m_.pose.ears = .15f; m_.wag = leaving ? .2f : .45f;
        return t > stay + 1.1f; });
    Do([=, this](float t, float) { away_ = t == 0; if (t > 0) return true; sunk_ = false; hasMask = false; m_.position = {out, 0, 0}; m_.heading = side < 0 ? 0 : kPi - .01f; Neutral(); return false; }); Go(CallSpot(), traits.walk * 1.4f); WatchUser();
}

// ---------------------------------------------------------------- sleep and leaving
void Brain::SleepFor(float seconds, bool curl) {
    Hold(PoseId::Lie, 2, 4, [this](float, float) { m_.poseTime = .9f; m_.pose.lids = .4f; }); Hold(PoseId::LieHeadDown, 4, 8, [this](float t, float) { m_.poseTime = 1.1f; m_.pose.lids = Clamp01(t / 4); });
    const float dreamAt = R(20, 60); const float d = seconds; const PoseId a = curl ? PoseId::SleepCurl : PoseId::SleepSide;
    Do([=, this](float t, float dt) {
        if (t == 0) { asleep_ = true; dur_ = R(60, 200); m_.pose = MakePose(R() < .3f ? PoseId::LieHeadDown : a, style_.legScale); m_.pose.lids = 1; m_.poseTime = 1.3f; } m_.wag = 0;
        if (t > dur_) { dur_ = t + R(70, 240); m_.pose = MakePose(R() < .35f ? PoseId::LieHeadDown : R() < .5f ? PoseId::SleepCurl : PoseId::SleepSide, style_.legScale); m_.pose.lids = 1; m_.poseTime = 1.5f; if (R() < .5f) Cue(Sound::Sigh, .22f); }
        const float w = std::fmod(t + dreamAt, 75.f); m_.dream = w < 7 ? Smooth(w) * Smooth(7 - w) * .8f : 0; soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = 3.85f; if (std::fmod(t, 90.f) < 40) Cue(Sound::Snore, .12f); } return t > d; });
    WakeUp(false);
}
void Brain::WakeUp(bool gently) { Do([this](float t, float) { asleep_ = false; m_.dream = 0; if (t == 0) { m_.pose = MakePose(PoseId::Lie, style_.legScale); m_.poseTime = .9f; needs.sleepiness = std::min(needs.sleepiness, .25f); } m_.pose.lids = 1 - Smooth(t / 1.2f); return t > 1.6f; }); if (!gently) { if (R() < .7f) Yawn(); if (R() < .8f) Stretch(); } }
void Brain::Nap() { Go(R() < .6f ? (R() < .5f ? s_.right - R(.7f, 1.1f) * size_ : s_.left + R(.7f, 1.1f) * size_) : m_.position.x, traits.walk * .8f); FaceUser(); const bool tired = needs.sleepiness > .6f || s_.hour >= 22 || s_.hour < 6; SleepFor(tired ? R(300, 1200) : R(70, 280), R() < .55f); }
void Brain::Sleep() { if (away_) { Call(); steps_.pop_back(); } else Start("sleeping", 1); doing_ = "sleeping"; priority_ = 1; FaceUser(); SleepFor(R(300, 900), R() < .55f); }

void Brain::LeaveScreen() {
    const float side = R() < .5f ? -1.f : 1.f, out = side < 0 ? s_.left - 1.2f * size_ : s_.right + 1.2f * size_; const bool run = R() < .3f * traits.energetic; Go(out, run ? traits.run : traits.walk * 1.1f); const float wait = R(8, 45);
    Do([=, this](float t, float) { away_ = true; going_ = false; if (t == 0) wantsOtherMonitor = R() < .4f; return t > wait; });
    Do([this](float, float) { away_ = false; wantsOtherMonitor = false; const bool l = R() < .5f; m_.position = {l ? s_.left - 1.1f * size_ : s_.right + 1.1f * size_, 0, 0}; m_.heading = l ? 0 : kPi - .01f; const float r = R(); if (r < .35f) { for (int i = 0; i < kToyCount; ++i) props[i].active = false; toy = PropKind(int(R() * kToyCount)); auto& p = props[int(toy)]; p = {}; p.active = p.held = true; holding_ = int(toy); } return true; });
    const float x = R(s_.left + .7f, s_.right - .7f), mood = R(); Go(x, mood < .4f ? traits.trot : traits.walk);
    Do([this](float t, float) { if (holding_ < 0) return true; if (t == 0) { m_.pose = MakePose(PoseId::HeadLow, style_.legScale); m_.poseTime = .3f; } if (t > .4f) { props[holding_].held = false; holding_ = -1; } return false; }); if (mood < .4f) PlayBow(); else if (mood < .7f) LieDown(); else HappyWag();
}
void Brain::Call() {
    const bool wasAway = away_ || m_.position.x < s_.left - .2f || m_.position.x > s_.right + .2f; Start("coming to you", 3); asleep_ = false; wantsOtherMonitor = false;
    if (wasAway) { const bool l = m_.position.x < (s_.left + s_.right) / 2; m_.position = {l ? s_.left - .9f * size_ : s_.right + .9f * size_, 0, 0}; m_.heading = l ? 0 : kPi - .01f; away_ = false; } Go(CallSpot(), wasAway ? traits.run * .8f : traits.trot); HappyWag();
}

// ---------------------------------------------------------------- petting
void Brain::Pet(Touch where, float strength, Vec3 at) {
    if (away_ || where == Touch::None) return; petPos_ = at; petQuiet_ = 0; petHeat_ = std::min(petHeat_ + strength * .22f, 1.f); needs.affection = std::min(needs.affection + .010f * strength, 1.f); needs.happiness = std::min(needs.happiness + .008f * strength, 1.f); needs.attention = std::max(needs.attention - .03f * strength, 0.f); bond = std::min(bond + .0004f * strength, 1.f);
    if (asleep_) { m_.pose.ears = R() < .5f ? .5f : 0; if (petHeat_ < .75f) return; Start("waking up", 2); WakeUp(true); petHeat_ = .3f; return; }   // light touches may not wake it
    if (priority_ >= 4) return; if (holding_ >= 0) { props[holding_].held = false; holding_ = -1; }   // a carried toy is let go for a stroke
    if (doing_ == "being petted" && where == petAt_) return;
    const bool lying = m_.pose.height < .5f && m_.pose.pitch < .3f; petAt_ = where; const Touch w = where; Start("being petted", 3);
    if (w != Touch::Belly) FaceUser(); const PoseId base = w == Touch::Belly || (petHeat_ > .8f && w == Touch::Chest && lying) ? PoseId::Belly : lying ? PoseId::Lie : R() < .5f && w != Touch::Back ? PoseId::Sit : PoseId::Stand;
    Do([=, this](float t, float dt) {
        if (t == 0) { m_.pose = MakePose(base, style_.legScale); m_.poseTime = .5f; } const float h = petHeat_, side = petPos_.x > m_.position.x ? 1.f : -1.f, breathe = std::sin(t * 3); m_.wag = .45f + .55f * h; m_.wagSpeed = 1 + .3f * h; m_.hasLook = false; userLook_ = false;
        const Pose b = MakePose(base, style_.legScale);
        if (w == Touch::Head) { m_.blink = Lerp(.6f, 1, h); m_.pose.headPitch = b.headPitch - .12f + breathe * .03f; m_.pose.headRoll = side * dir() * -.16f * h; m_.pose.ears = -.5f; }
        else if (w == Touch::Chest) { m_.blink = .4f; m_.pose.headPitch = b.headPitch + .28f; m_.pose.neckPitch = b.neckPitch + .1f; m_.pant = h > .6f ? .7f : 0; }
        else if (w == Touch::Back) { m_.blink = .35f; m_.pose.roll = b.roll + side * .10f * h + breathe * .015f; m_.pose.spinePitch = -.18f * h; m_.pose.shiftY = -.02f * side; m_.pant = h > .7f ? .6f : 0; }
        else if (w == Touch::Belly) { m_.blink = .5f * h; m_.pose.roll = b.roll + std::sin(t * 2.6f) * .12f; m_.pose.foot[2].x = b.foot[2].x + (h > .6f ? std::sin(t * 30) * .025f : 0); m_.pose.jaw = .3f; m_.pose.tongue = .3f; }
        else if (w == Touch::Paw) { userLook_ = m_.hasLook = true; if (base == PoseId::Sit) { m_.pose.foot[0] = MakePose(PoseId::PawUp, style_.legScale).foot[0]; m_.pose.foot[0].z += .01f * breathe; } }
        else if (w == Touch::Nose) { m_.hasLook = true; m_.lookAt = petPos_ + Vec3{0, -.25f, 0}; m_.pose.shiftX = b.shiftX + .02f + .01f * std::sin(t * 6); soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = .6f; Cue(Sound::Sniff, .3f); } if (t > 1.6f && h > .4f) m_.lap = 1; }
        else { m_.hasLook = true; m_.lookAt = petPos_; m_.pose.spineYaw = -side * dir() * .3f; }
        m_.excitement = h; return petQuiet_ > 1.6f; });
    const float r = R(); if (petHeat_ > .55f && r < .4f * traits.playful) { if (traits.spins > .4f) Spin(); else Hop(); } else HappyWag();
}

// ---------------------------------------------------------------- treats, food and water
void Brain::ThrowTreat(PropKind k) {
    if (away_) Call(); if (treats.size() >= size_t(kMaxTreats)) treats.erase(treats.begin());
    const bool busy = doing_ == "having a treat" && !steps_.empty() && !treatsDone_; float side = RoomSide(); if (busy && R() < .3f) side = -side;   // later ones scatter
    Treat p; p.kind = k; p.id = ++treatId_; p.active = true; p.radius = k == PropKind::Training ? .010f : .020f; const float spread = busy ? R(-.5f, .5f) * size_ : 0;
    p.pos = {std::clamp(m_.position.x + side * R(1.0f, 1.9f), s_.left + .15f, s_.right - .15f), busy ? R(-.15f, .0f) : -.05f, R(1.1f, 1.5f)}; p.vel = {(m_.position.x + side * .55f * size_ + spread - p.pos.x) * 1.3f, 0, 1.2f}; p.spin = {3, 9, 2}; treats.push_back(p);
    if (busy) return;   // already eating: this one joins the rest
    if (holding_ >= 0) LetGo(tug_);   // a fair trade
    const bool slept = asleep_; Start("having a treat", 4); asleep_ = false; treatsDone_ = headDown_ = false; if (slept) WakeUp(true); EatNext(true);
}
Treat* Brain::FindTreat(int id) { for (auto& t : treats) if (t.id == id) return &t; return nullptr; }
int Brain::NextTreat() {   // the least effort: distance to walk, plus turning round
    float best = 1e9f; int id = -1; const float x = m_.position.x, f = dir();
    for (const auto& t : treats) for (float d : {f, -f}) {
        const float g = t.pos.x - d * reachX_, walk = g - x, w = std::fabs(walk) < .05f ? 0.f : walk > 0 ? 1.f : -1.f; float cost = std::fabs(walk) + std::fabs(t.pos.y - m_.position.y) + ((w != 0 && w != f) + ((w == 0 ? f : w) != d)) * .45f * size_;
        if (g < s_.left - .3f || g > s_.right + .3f) cost += 5; if (t.pos.z > .1f) cost += .3f; if (cost < best) { best = cost; id = t.id; side_ = d; } }
    return id;
}
void Brain::EatNext(bool look) {
    if (look) Do([this](float t, float) { if (treats.empty()) return true; const Vec3 at = treats.back().pos; m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.hasLook = true; m_.lookAt = at; m_.pose.ears = 1; m_.wag = 1; turning_ = true; faceTo_ = at.x > m_.position.x ? -.2f : -kPi + .2f; return t > .35f; });
    Do([this](float t, float dt) {   // go to it, and jump for one that comes close enough in the air
        turning_ = false; m_.wag = 1; const Vec3 mouth = body_->mouth(); Treat* p = t == 0 ? nullptr : FindTreat(treat_);
        for (size_t i = 0; i < treats.size(); ++i) if (treats[i].pos.z > .1f && Length(treats[i].pos - mouth) < .11f * size_) { bite_ = int(treats[i].kind); treats.erase(treats.begin() + long(i)); treat_ = -1; noticed_ = 1; going_ = false; return true; }
        if (!p) { treat_ = NextTreat(); arrived_ = false; p = FindTreat(treat_); if (!p) { going_ = false; bite_ = -1; return true; } if (!headDown_ || std::fabs(p->pos.x - side_ * reachX_ - m_.position.x) > .12f || side_ != dir()) { headDown_ = false; m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.poseTime = .3f; } }
        if (!headDown_) { m_.hasLook = true; m_.lookAt = p->pos; } noticed_ = 0; if (p->pos.z > .1f) { side_ = p->pos.x > m_.position.x ? 1.f : -1.f; arrived_ = false; }
        if (p->pos.z > .30f * size_ && p->vel.z < 0 && Length(p->pos - mouth) < .34f * size_ && jump_ < 0) { jump_ = 0; jumpHigh_ = std::clamp(p->pos.z - mouth.z, .05f, .30f); jumpTime_ = .36f; m_.pose.jaw = .8f; }
        const float x = std::clamp(p->pos.x - side_ * reachX_, s_.left - .3f, s_.right + .3f); m_.position.y = Toward(m_.position.y, p->pos.y, dt * .30f);   // sidesteps the small distance in depth instead of turning its back
        if (!arrived_) arrived_ = Reach(x, m_.position.y, traits.trot) && p->pos.z < p->radius * 1.6f && std::fabs(p->vel.x) < .05f;
        if (!arrived_) return t > 12; going_ = false; turning_ = true; faceTo_ = side_ > 0 ? 0 : kPi - .01f; if (std::fabs(Wrap(faceTo_ - m_.heading)) > .12f && t < 12) return false; turning_ = false; return true; });
    Do([this](float t, float dt) {
        going_ = false; Treat* p = FindTreat(treat_); if (!p) return true; m_.position.y = Toward(m_.position.y, p->pos.y, dt * .30f); const float down = headDown_ ? .18f : .55f; if (t == 0) { bite_ = -1; m_.pose = MakePose(PoseId::HeadLow, style_.legScale); m_.poseTime = .32f; Cue(Sound::Sniff, .25f); } m_.pose.jaw = t > down && t < down + .25f ? .4f : 0; if (t < down + .23f) return false;
        bite_ = int(p->kind); treats.erase(treats.begin() + (p - treats.data())); headDown_ = true; return true; });
    Do([this](float t, float dt) {   // with more to come it gulps, otherwise it takes its time
        if (bite_ < 0) return true; const PropKind k = PropKind(bite_); const bool more = !treats.empty(); const float chew = (k == PropKind::Training ? 1.1f : k == PropKind::BoneTreat ? 4.2f : 2.4f) * (more ? .35f : 1); if (!more || !headDown_) m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.pose.lids = .2f; m_.chew = 1; m_.wag = .6f;
        soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = .385f; Cue(k == PropKind::Meat ? Sound::Lap : Sound::Crunch, .22f); } return t > chew; });
    Do([this](float, float) {
        m_.chew = 0; if (bite_ >= 0) { needs.hunger = std::max(needs.hunger - .10f, 0.f); needs.happiness = std::min(needs.happiness + .06f, 1.f); bond = std::min(bond + .002f, 1.f); } bite_ = -1; if (!treats.empty()) { EatNext(false); return true; }
        treatsDone_ = true; headDown_ = false; Do([this](float t, float) { m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.lap = 1; return t > 1.1f; }); Do([this](float, float) { m_.lap = 0; return true; }); HappyWag(); return true; });
}

void Brain::GiveFood(float portion, int food) {
    if (away_) Call(); auto& b = props[int(PropKind::FoodBowl)]; b = {}; b.active = true; b.fill = portion; b.food = food; b.fade = 0; const float side = RoomSide(); b.pos = {std::clamp(m_.position.x + side * 1.15f * size_, s_.left + .25f, s_.right - .25f), 0, 0}; const bool slept = asleep_; Start("eating", 4); asleep_ = false; if (slept) WakeUp(true); EatBowl();
}
void Brain::EatBowl() {
    const int k = int(PropKind::FoodBowl); const float bx = props[k].pos.x, d = bx > m_.position.x ? 1.f : -1.f, portion = std::max(props[k].fill, .1f);
    Do([=, this](float t, float) { m_.hasLook = true; m_.lookAt = props[k].pos; m_.pose.ears = 1; m_.wag = 1; return t > .5f; }); Go(bx - d * reachX_, traits.trot * .8f); Face(d > 0 ? 0 : kPi - .01f);
    Hold(PoseId::HeadLow, 1, 1.5f, [this](float t, float) { m_.pose.headPitch += std::sin(t * 9) * .03f; if (t < .02f) Cue(Sound::Sniff, .3f); m_.wag = .5f; });
    Do([=, this](float t, float dt) { if (t == 0) m_.pose = MakePose(PoseId::HeadLow, style_.legScale); const bool up = std::fmod(t, 6.5f) > 5.3f; m_.pose.neckPitch = MakePose(PoseId::HeadLow, 1).neckPitch + (up ? .35f : .04f * std::sin(t * 5)); m_.chew = 1; m_.wag = .25f; if (!up) props[k].fill = std::max(props[k].fill - dt * .055f, 0.f); soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = .385f; Cue(Sound::Crunch, .20f); } return props[k].fill <= 0 || t > 40; });
    Hold(PoseId::HeadLow, 2, 3.2f, [this](float, float dt) { m_.chew = 0; m_.lap = 1; soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = .32f; Cue(Sound::Lap, .16f); } });
    Do([=, this](float t, float) { if (t == 0) { m_.pose = MakePose(PoseId::Stand, style_.legScale); needs.hunger = std::max(needs.hunger - .7f * portion, 0.f); needs.thirst = std::min(needs.thirst + .15f, 1.f); needs.happiness = std::min(needs.happiness + .1f, 1.f); props[k].age = 1000; } return t > 1.2f; }); Do([this](float, float) { m_.lap = 0; return true; }); HappyWag();
}
void Brain::GiveWater() {
    if (away_) Call(); auto& b = props[int(PropKind::WaterBowl)]; b = {}; b.active = true; b.fill = 1; b.fade = 0; const float side = RoomSide(); b.pos = {std::clamp(m_.position.x + side * 1.05f * size_, s_.left + .25f, s_.right - .25f), 0, 0}; const bool slept = asleep_; Start("drinking", 4); asleep_ = false; if (slept) WakeUp(true); Drink();
}
void Brain::Drink() {
    const int k = int(PropKind::WaterBowl); const float bx = props[k].pos.x, d = bx > m_.position.x ? 1.f : -1.f; const int rounds = 2 + int(needs.thirst * 3); Do([=, this](float t, float) { m_.hasLook = true; m_.lookAt = props[k].pos; m_.pose.ears = .8f; m_.wag = .7f; return t > .5f; }); Go(bx - d * reachX_, traits.walk * 1.3f); Face(d > 0 ? 0 : kPi - .01f);
    for (int i = 0; i < rounds; ++i) {
        Hold(PoseId::HeadLow, 3, 4.5f, [=, this](float t, float dt) { m_.poseTime = .4f; m_.lap = t > .5f ? 1.f : 0.f; if (t > .5f) { props[k].fill = std::max(props[k].fill - dt * .045f, .25f); soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = .322f; Cue(Sound::Lap, .20f); } } });
        Hold(PoseId::Stand, 1, 1.8f, [this](float t, float) { m_.lap = 0; m_.pose.neckPitch = -.25f; m_.chew = t < .5f ? .4f : 0; });
    }
    Do([=, this](float t, float) { m_.lap = t < .9f ? 1.f : 0.f; if (t == 0) { needs.thirst = std::max(needs.thirst - .7f, 0.f); props[k].age = 1000; } return t > 1; }); WatchUser();
}

// ---------------------------------------------------------------- fetch
void Brain::ThrowToy(PropKind kind, float direction, float power) {
    if (away_) Call(); if (holding_ >= 0) { props[holding_].held = false; holding_ = -1; } tug_ = false; const bool had = props[int(kind)].active; Vec3 from = had ? props[int(kind)].pos : Vec3{s_.cursorHere ? s_.cursor.x : m_.position.x, 0, .5f};
    for (int i = 0; i < kToyCount; ++i) if (i != int(kind)) props[i].active = false; toy = kind; auto& p = props[int(kind)]; p = {}; p.active = p.grabbed = true; p.pos = {std::clamp(from.x, s_.left + .1f, s_.right - .1f), R(-.05f, .08f), std::max(from.z, .35f)};
    const float room = direction == 0 ? (p.pos.x - s_.left > s_.right - p.pos.x ? -1.f : 1.f) : direction; const float pw = std::clamp(power, .3f, 1.6f); ReleaseToy({room * (2.4f * pw + R(0, .6f)), 0, 2.2f + 1.4f * pw});
}
void Brain::WaitForThrow() { Hold(PoseId::Crouch, 12, 12, [this](float, float) { m_.poseTime = .25f; m_.hasLook = true; m_.lookAt = props[int(toy)].pos; m_.wag = 1; m_.pose.ears = 1; }); }
void Brain::GrabToy() {
    if (holding_ >= 0) toy = PropKind(holding_); auto& p = props[int(toy)]; if (!p.active || (p.held && away_)) return; tugTo_ = p.pos; catchUp_ = 0; if (p.held) { if (asleep_) LetGo(true); else Tug(); return; }
    p.grabbed = true; if (!asleep_ && !away_ && priority_ < 4) { Start("waiting for a throw", 3); WaitForThrow(); }
}
void Brain::MoveToy(Vec3 to) { auto& p = props[int(toy)]; to.z = std::max(to.z, p.radius); tugTo_ = to; if (p.grabbed) { if (catchUp_ <= 0) p.pos = to; p.vel = {}; } }
void Brain::ReleaseToy(Vec3 v) {
    if (tug_) { TugWon(); return; } auto& p = props[int(toy)]; if (!p.active || !p.grabbed) return; static const float radius[] = {.033f, .034f, .030f, .050f, .024f, .036f, .022f}; p.radius = radius[int(toy)]; p.grabbed = false; const float l = Length(v); p.vel = l > 7 ? v * (7 / l) : v; p.spin = toy == PropKind::Frisbee ? Vec3{0, 0, 22} : Vec3{0, p.vel.x * 8, 2}; p.age = 0; needs.attention = std::max(needs.attention - .15f, 0.f);
    if (l < .5f) return; const bool slept = asleep_; Start("playing fetch", 4); asleep_ = false; if (slept) WakeUp(true); Fetch();
}
void Brain::LetGo(bool toUser) { if (holding_ < 0) return; auto& p = props[holding_]; p.held = false; p.grabbed = toUser; p.vel = {}; catchUp_ = toUser ? .3f : 0; holding_ = -1; tug_ = false; }

// ---------------------------------------------------------------- tug of war
void Brain::Tug() {
    // An easy-going dog sometimes just hands it over. A headstrong or playful one digs in.
    const bool gives = R() < std::clamp(.28f * traits.fetches / std::max(traits.independent, .3f), .05f, .40f); hold_ = (.55f + .35f * traits.independent + .25f * traits.playful) * R(1.0f, 1.6f) * (.7f + .6f * needs.playfulness); grip_ = gives ? .12f : 1;
    Start("playing tug", 4); tug_ = true; tugLast_ = tugTo_; tugSpeed_ = pull_ = steady_ = 0; neck_ = m_.pose.neckPitch; soundTimer_ = .25f; const int k = holding_; const float every = R(1.7f, 2.8f), from = R(0, 1);
    Do([=, this](float t, float dt) {
        const Vec3 mouth = body_->mouth(); Vec3 d = tugTo_ - mouth; d.y = 0; const float far = Length(d); if (far > .02f) tugDir_ = Normalize(Lerp(tugDir_, d * (1 / far), std::min(1.f, dt * 14)));
        pull_ += (std::clamp((far / size_ - .05f) / .30f, 0.f, 1.5f) - pull_) * std::min(1.f, dt * 10); const float rise = (tugTo_.z - mouth.z) / size_; steady_ += (pull_ - steady_) * std::min(1.f, dt * 2); neck_ = std::clamp(neck_ + rise * dt * 5, -1.75f, .6f); const float away = std::max(Dot(tugTo_ - tugLast_, tugDir_) / std::max(dt, .001f), 0.f); tugLast_ = tugTo_; tugSpeed_ += (away - tugSpeed_) * std::min(1.f, dt * 14);
        // Steady pulling wears its grip down, sharp yanks more so, and slack lets it take a better hold.
        grip_ = std::min(grip_ + dt * (steady_ < .2f && tugSpeed_ < .4f ? .12f : 0) - dt * (std::max(steady_ - .40f, 0.f) * .30f + std::clamp(tugSpeed_ / size_ - .8f, 0.f, 4.f) * .70f) / hold_, 1.f);
        if (grip_ <= 0) {
            LetGo(true); needs.playfulness = std::max(needs.playfulness - .05f, 0.f); needs.happiness = std::min(needs.happiness + .04f, 1.f); needs.energy = std::max(needs.energy - .02f, 0.f); bond = std::min(bond + .002f, 1.f); Start("waiting for a throw", 3);
            Do([this](float u, float) { if (u == 0) { m_.pose = MakePose(PoseId::Crouch, style_.legScale); m_.pose.shiftX -= .05f * style_.legScale; m_.pose.ears = -.3f; m_.poseTime = .12f; if (!s_.quiet && R() < .45f * traits.vocal) Cue(Sound::Bark, .30f); } m_.hasLook = true; m_.lookAt = props[int(toy)].pos; return u > .35f; }); if (R() < .4f * traits.playful) Hop(); WaitForThrow(); return false; }
        const float e = std::min(pull_, 1.f), s = style_.legScale, bx = tugTo_.x - m_.position.x, face = std::fabs(bx) < .30f * size_ ? dir() : bx > 0 ? 1.f : -1.f; const bool thrash = pull_ > .2f && std::fmod(t + from, every) < .75f; const float w = thrash ? std::min(e * 1.6f, 1.f) : 0;
        Pose q = MakePose(PoseId::Stand, s); q.height = 1 - .20f * e; q.shiftX = -.085f * s * e; for (int i = 0; i < 4; ++i) { q.foot[i].x += (i < 2 ? .075f : .045f) * s * e; q.foot[i].y += (i & 1 ? -.012f : .012f) * e; q.foot[i].pitch += (i < 2 ? .30f : .22f) * e; }
        const float low = Clamp01(-(neck_ + .3f) / 1.4f); q.pitch = -.30f * low; q.headPitch = .62f * low; q.look = Lerp(1, .15f, low); q.neckPitch = neck_ - .10f * e * (1 - low);   // the head follows the hand up and down
         q.ears = e > .3f ? -.55f : .5f; q.lids = .16f * e; q.jaw = .30f; q.headYaw = std::sin(t * 20) * .45f * w; q.headRoll = std::sin(t * 20 + 1.1f) * .28f * w; q.spineYaw = -std::sin(t * 20 - .6f) * .10f * w; q.tailPitch = .25f; m_.pose = q; m_.poseTime = t < .3f ? .20f : .08f;
        m_.wag = .75f; m_.wagSpeed = 1.3f; m_.excitement = .8f; m_.hasLook = true; userLook_ = far < .06f * size_; m_.lookAt = tugTo_ + Vec3{0, -.20f, 0}; turning_ = true; faceTo_ = face > 0 ? -.15f : -kPi + .15f;
        const bool square = std::fabs(Wrap(faceTo_ - m_.heading)) < .6f; tugWalk_ = !square ? 0 : pull_ > .95f ? (pull_ - .95f) * .9f * size_ : steady_ > .15f && steady_ < .30f && !thrash ? -.22f * size_ * std::max(0.f, std::sin(t * 2.4f)) : 0;   // dragged along, or backing up
        soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = R(1.2f, 2.3f); if (pull_ > .2f) Cue(k == int(PropKind::Squeaky) && R() < .5f ? Sound::Squeak : Sound::Growl, .16f + .10f * e); } return false; });
}
void Brain::TugWon() {   // the user let go first: a victory shake, a little lap of honour, then an invitation to go again
    needs.happiness = std::min(needs.happiness + .06f, 1.f); needs.playfulness = std::max(needs.playfulness - .03f, 0.f); bond = std::min(bond + .002f, 1.f); Start("keeping the toy", 2); if (toy == PropKind::Rope || toy == PropKind::Plush || R() < .5f) ShakeOff();
    const float side = RoomSide(), x = std::clamp(m_.position.x + side * R(.6f, 1.3f) * size_, s_.left + .5f * size_, s_.right - .5f * size_); Go(x, traits.trot); FaceUser(); Hold(PoseId::Bow, 1.4f, 2.4f, [this](float, float) { m_.poseTime = .22f; m_.wag = 1; m_.wagSpeed = 1.3f; userLook_ = m_.hasLook = true; });
    Hold(PoseId::Stand, 6, 10, [this](float t, float) { m_.wag = .7f; m_.hasLook = true; userLook_ = std::sin(t * 1.1f) > -.5f; if (!userLook_) lookX_ = 1.2f * dir(); }); Do([this](float t, float) { if (t == 0) { m_.pose = MakePose(PoseId::HeadLow, style_.legScale); m_.poseTime = .30f; } if (t > .42f) LetGo(false); return t > .7f; }); PlayBow();
}
void Brain::Fetch() {
    const int k = int(toy); const float home = m_.position.x; const float react = asleep_ ? .8f : R(.12f, .30f);
    Do([=, this](float t, float) { auto& p = props[k]; m_.pose = MakePose(PoseId::Crouch, style_.legScale); m_.poseTime = .15f; m_.hasLook = true; m_.lookAt = p.pos; m_.wag = 1; m_.pose.ears = 1; turning_ = true; faceTo_ = p.pos.x > m_.position.x ? 0 : kPi - .01f; return t > react; });
    Do([=, this](float t, float) {
        auto& p = props[k]; turning_ = false; if (!p.active || p.grabbed) return true; if (t == 0) { m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.poseTime = .2f; } m_.hasLook = true; m_.lookAt = p.pos; m_.excitement = 1; m_.wag = .5f; const Vec3 mouth = body_->mouth(); const float dx = p.pos.x - m_.position.x, d = dx > 0 ? 1.f : -1.f, lead = std::clamp(p.vel.x * .25f, -.6f, .6f), far = std::fabs(dx + lead);
        if (jump_ < 0 && p.pos.z > .45f * size_ && p.pos.z < 1.05f * size_ && std::fabs(p.pos.x - mouth.x) < .45f * size_ && p.vel.z < .6f) { jump_ = 0; jumpHigh_ = std::clamp(p.pos.z - .45f * size_, .08f, .42f); jumpTime_ = .46f; m_.pose.jaw = .8f; }
        if (Length(p.pos - mouth) < .13f * size_ && p.pos.z > .15f) { p.held = true; holding_ = k; m_.pose.jaw = 0; if (Sound::Squeak == Sound::Squeak && toy == PropKind::Squeaky) Cue(Sound::Squeak, .3f); return true; }   // caught in the air
        const bool there = Reach(std::clamp(p.pos.x + lead - d * reachX_, s_.left - .4f, s_.right + .4f), p.pos.y, far > 1.0f ? traits.run : traits.trot * .8f); return (there && std::fabs(p.vel.x) < .25f && p.pos.z < p.radius + .06f) || t > 14; });
    Do([=, this](float t, float) { auto& p = props[k]; going_ = false; if (!p.active || p.grabbed || p.held) return true; if (t == 0) { m_.pose = MakePose(PoseId::HeadLow, style_.legScale); m_.poseTime = .24f; } m_.pose.jaw = t > .30f && t < .5f ? .5f : 0; if (t > .5f) { p.held = true; holding_ = k; if (toy == PropKind::Squeaky) Cue(Sound::Squeak, .3f); } return false; });
    const bool tease = R() > traits.fetches; if (tease) { const float a = std::clamp(home + R(-1.6f, 1.6f), s_.left + .6f, s_.right - .6f), b = std::clamp(home + R(-1.6f, 1.6f), s_.left + .6f, s_.right - .6f); Go(a, traits.run * .8f); Hold(PoseId::Bow, .9f, 1.5f, [this](float, float) { m_.wag = 1; userLook_ = m_.hasLook = true; m_.poseTime = .2f; }); Go(b, traits.run * .8f); if (toy == PropKind::Rope || toy == PropKind::Plush) ShakeOff(); }
    Do([=, this](float t, float) { m_.pose = MakePose(PoseId::Stand, style_.legScale); m_.pose.neckPitch = .12f; m_.wag = .8f; const float x = std::clamp(s_.cursorHere ? s_.cursor.x : home, s_.left + .7f, s_.right - .7f); return Reach(x, 0, traits.trot * 1.2f) || t > 12; });
    FaceUser(); Do([=, this](float t, float) { going_ = false; if (t == 0) { m_.pose = MakePose(PoseId::HeadLow, style_.legScale); m_.poseTime = .28f; } if (t > .42f && holding_ >= 0) { props[holding_].held = false; props[holding_].vel = {dir() * .25f, 0, 0}; holding_ = -1; needs.playfulness = std::max(needs.playfulness - .04f, 0.f); needs.happiness = std::min(needs.happiness + .04f, 1.f); needs.energy = std::max(needs.energy - .03f, 0.f); bond = std::min(bond + .002f, 1.f); } return t > .7f; });
    Do([this](float, float) { priority_ = 2; return true; }); PlayBow(); Hold(R() < .5f ? PoseId::Sit : PoseId::Stand, 8, 14, [this](float t, float) { m_.wag = .8f; m_.pant = 1; m_.hasLook = true; userLook_ = std::sin(t * 1.3f) > -.2f; if (!userLook_) m_.lookAt = props[int(toy)].pos; });
}

// ---------------------------------------------------------------- snowballs
bool Brain::SnowInAir() const { return volleys_ > 0 || std::any_of(snow.begin(), snow.end(), [](const Snow& b) { return b.size >= 0; }); }
int Brain::SnowOnCoat() const { return int(std::count_if(snow.begin(), snow.end(), [](const Snow& b) { return b.bone >= 0; })); }
void Brain::Volley(int count, bool water) { volleyWater_ = water; volleys_ = std::min(volleys_ + count, 60); }
void Brain::ThrowSnowball(int size) {
    if (size < 0 || size >= kSnowSizes) size = std::min(int(R() * kSnowSizes), kSnowSizes - 1); static const float radius[] = {.020f, .036f, .058f, .090f}; Snow q; q.size = size; Launch(q, radius[size]);
}
void Brain::ThrowBalloon(int size) {
    if (size < 0 || size >= kBalloonSizes) size = std::min(int(R() * kBalloonSizes), kBalloonSizes - 1); static const float radius[] = {.042f, .060f, .088f}; Snow q; q.kind = Thrown::Balloon; q.size = size + 1; q.tint = std::min(int(R() * kBalloonTints), kBalloonTints - 1); Launch(q, radius[size]);
}
void Brain::Launch(Snow q, float radius) {
    if (away_) Call(); game_ = q.kind == Thrown::Balloon ? "playing in the water" : "playing in the snow"; const float body = std::min(size_, 1.f);
    // It comes from the pointer, or from the side with more room if the pointer is away or too close.
    Vec3 from; if (s_.cursorHere && std::fabs(s_.cursor.x - m_.position.x) > .55f * body) from = {s_.cursor.x, -.25f, std::clamp(s_.cursor.z, .25f, 1.5f)}; else { const float side = R() < .75f ? RoomSide() : -RoomSide(); from = {std::clamp(m_.position.x + side * R(1.2f, 1.8f), s_.left - .1f, s_.right + .1f), -.25f, R(.5f, 1.1f)}; }
    const auto& b = body_->id(); const int bone = R() < .30f ? b.head : R() < .6f ? b.chest : b.spine2; Vec3 at = body_->BonePos(bone) + Vec3{R(-.05f, .05f), 0, R(-.03f, .05f)} * body; at.x = Lerp(at.x, m_.position.x, .4f); const float time = std::clamp(Length(at - from) / 4.5f, .30f, .80f); at.x += std::cos(m_.heading) * m_.speed * time;
    q.aim = bone; q.flight = time; q.radius = radius * (.6f + .4f * body); q.pos = from; q.vel = (at - from) * (1 / time) + Vec3{0, 0, 4.5f * time}; q.spin = {R(-6, 6), R(-9, 9), 0}; q.life = 30; if (snow.size() >= size_t(kMaxSnow)) snow.erase(snow.begin()); snow.push_back(q);
    if (!asleep_ && priority_ < 4 && (doing_ != game_ || snowAfter_ || steps_.empty())) SnowGame();
}
void Brain::SnowGame() {
    Start(game_, 3); snowAfter_ = false; snowCatch_ = R() < std::clamp(.32f * traits.playful, .15f, .5f);
    Do([this](float t, float) {
        const Snow* b = nullptr; float near = 1e9f; for (const auto& q : snow) if (q.size >= 0) { const float d = Length(q.pos - body_->BonePos(body_->id().head)); if (d < near) { near = d; b = &q; } }
        m_.pose = MakePose(PoseId::Crouch, style_.legScale); m_.pose.height = .88f; m_.poseTime = .20f; m_.wag = .8f; m_.excitement = .7f; m_.hasLook = true;
        if (b) { m_.lookAt = b->pos; turning_ = std::fabs(b->pos.x - m_.position.x) > .25f * size_; faceTo_ = b->pos.x > m_.position.x ? -.25f : -kPi + .25f; if (snowCatch_ && b->size < 2 && b->kind == Thrown::Ice) { m_.pose.jaw = near < .8f * size_ ? .75f : 0; if (near < .55f * size_ && b->pos.z > .4f * size_ && jump_ < 0) { jump_ = 0; jumpHigh_ = .10f * size_; jumpTime_ = .34f; } } } else { turning_ = false; userLook_ = true; }
        if ((SnowInAir() || t < .45f || flinch_ > .1f) && t < 12) return false; turning_ = false; SnowAfter(); return true; });
}
void Brain::SnowAfter() {   // snow and water off the coat first, then it wants more
    snowAfter_ = true; const bool soaked = wetness() > .2f; if (SnowOnCoat() > 0 || soaked) ShakeOff(); if (soaked && needs.energy > .3f && R() < .3f) { Zoomies(); return; }   // many dogs tear about after a soaking
    const float r = R(), p = traits.playful;
    if (r < .30f) { FaceUser(); Hold(PoseId::HeadLow, 1.6f, 2.6f, [this](float t, float dt) { m_.lap = t > .4f ? 1.f : 0.f; soundTimer_ -= dt; if (soundTimer_ < 0) { soundTimer_ = .32f; Cue(t < .4f ? Sound::Sniff : Sound::Lap, .14f); } }); Do([this](float, float) { m_.lap = 0; return true; }); HappyWag(); }
    else if (r < .30f + .12f * p && needs.energy > .3f) { const float a = std::clamp(m_.position.x + RoomSide() * 1.3f * size_, s_.left + .5f * size_, s_.right - .5f * size_), b = m_.position.x; Go(a, traits.run * .8f); Go(b, traits.run * .8f); PlayBow(); }
    else if (r < .85f) PlayBow(); else HappyWag();
}
void Brain::Burst(Vec3 at, Vec3 vel, float r, int bone, Vec3 center, float radius) {
    const int n = 9 + int(r * 210); const Vec3 out = Normalize(at - center);
    for (int i = 0; i < n; ++i) {
        Snow c; const float fine = R(); c.radius = r * (.07f + .27f * fine * fine); c.rot = Normalize(Quat::Axis({R(-1, 1), R(-1, 1), R(-1, 1)}, R(0, 3)));
        if (bone >= 0 && i % 2 == 0) { const Vec3 d = Normalize(out + Vec3{R(-1, 1), R(-1, .4f), R(-1, 1)} * std::min(r / radius * 1.3f, .8f)); c.bone = bone; c.pos = center + d * radius * R(.90f, 1.0f); c.local = body_->BoneRot(bone).Inv().Rotate(c.pos - body_->BonePos(bone)); c.life = R(16, 32); }
        else { c.pos = at + Vec3{R(-1, 1), R(-1, 1), R(-1, 1)} * r * .6f; c.vel = (bone >= 0 ? out * 1.1f : Vec3{}) + Vec3{vel.x * (bone >= 0 ? .05f : .16f) + R(-.7f, .7f), R(-.5f, .3f), R(.2f, 1.5f)}; c.life = R(6, 13); }
        lumps_.push_back(c); }
}
void Brain::SnowHit(const Snow& b, int bone, Vec3 center, float radius) {
    if (b.kind == Thrown::Balloon) { ++balloonHits; Splash(b, Normalize(b.pos - center)); } else { ++snowHits; Cue(Sound::Snow, .14f + .07f * float(b.size)); Burst(b.pos, b.vel, b.radius, bone, center, radius); }
    game_ = b.kind == Thrown::Balloon ? "playing in the water" : "playing in the snow"; flinch_ = 1; flinchSize_ = b.size; flinchTo_ = b.vel.x > 0 ? 1.f : -1.f; push_ = flinchTo_ * .16f * float(b.size) * size_; needs.playfulness = std::max(needs.playfulness - .004f, 0.f); needs.happiness = std::min(needs.happiness + .006f, 1.f); needs.attention = std::max(needs.attention - .05f, 0.f);
    if (asleep_) { Start("waking up", 2); asleep_ = false; WakeUp(true); ShakeOff(); HappyWag(); return; }
    if (b.size == 3 && priority_ < 4) {   // a giant one bowls it over: down in the snow for a moment, then up again
        Start(game_, 3); snowAfter_ = false; Hold(PoseId::Lie, .8f, 1.3f, [this](float t, float) { m_.poseTime = .22f; m_.pose.ears = -.4f; m_.pose.roll = flinchTo_ * dir() * .12f; m_.blink = t < .5f ? .8f : 0; userLook_ = m_.hasLook = t > .5f; m_.wag = t > .5f ? .7f : 0; });
        Do([this](float t, float) { if (SnowInAir() && t < 6) return false; SnowAfter(); return true; }); }
}
float Brain::wetness() const { return wet_.empty() ? 0.f : *std::max_element(wet_.begin(), wet_.end()); }
void Brain::Drip(Vec3 at, Vec3 vel, float radius) { Snow c; c.kind = Thrown::Drop; c.pos = at; c.vel = vel; c.radius = radius; c.life = 3; lumps_.push_back(c); }
void Brain::Splash(const Snow& b, Vec3 out) {
    Cue(Sound::Splash, .20f + .07f * float(b.size)); const float r = b.radius; const int n = 30 + int(r * 460);
    for (int i = 0; i < n; ++i) { const Vec3 d = Normalize(Vec3{R(-1, 1), R(-1, .6f), R(-1, 1)}); const float fine = R(); Drip(b.pos + d * r * .7f, out * R(.2f, 1.5f) + d * R(.4f, 1.9f) + Vec3{b.vel.x * .12f, 0, R(.1f, 1.2f)}, r * (.032f + .095f * fine * fine)); }
    for (int i = 0; i < 5; ++i) { Snow c; c.kind = Thrown::Scrap; c.tint = b.tint; c.pos = b.pos; c.radius = r * R(.30f, .55f); c.rot = Normalize(Quat::Axis({R(-1, 1), R(-1, 1), R(-1, 1)}, R(0, 3))); c.spin = {R(-9, 9), R(-9, 9), R(-9, 9)}; c.vel = out * R(.2f, .9f) + Vec3{R(-.8f, .8f), R(-.5f, .2f), R(.5f, 1.6f)}; c.life = R(7, 12); lumps_.push_back(c); }
    // The coat soaks up the most where the balloon burst, and less further away.
    if (away_) return; wet_.resize(asset_->rest.size()); const float reach = (.12f + r * 1.3f) * std::clamp(size_, .6f, 1.4f); for (size_t i = 0; i < wet_.size(); ++i) { const float d = Length(body_->BonePos(int(i)) - b.pos) / reach; wet_[i] = std::min(wet_[i] + (.70f + r * 6) * std::exp(-d * d), 1.f); }
}
void Brain::WetStep(float dt) {   // shaking throws most of the water off, the rest drips and dries
    const float w = wetness(); if (w <= 0) return; const bool shaking = m_.shake > .2f; const float keep = std::exp(-dt * (shaking ? 1.5f : .022f)); for (float& x : wet_) { x *= keep; if (x < .012f) x = 0; } if (away_) return;
    const auto& b = body_->id(); const int from[] = {b.head, b.neck1, b.chest, b.spine2, b.pelvis}; const float k = size_;
    for (float n = dt * (shaking ? 260.f : 5.f) * w; R() < n; n -= 1) { const int i = from[std::min(int(R() * 5), 4)]; if (R() > wet(size_t(i))) continue; const Vec3 at = body_->BonePos(i);
        if (shaking) { const Vec3 d = Normalize(Vec3{R(-1, 1), R(-1, .5f), R(-.5f, 1)}); Drip(at + d * .11f * k, d * R(.9f, 2.4f) + Vec3{0, 0, R(.2f, .9f)}, R(.0018f, .0052f)); } else Drip(at + Vec3{R(-.05f, .05f), -.04f, -.13f} * k, {}, R(.002f, .0038f)); }
}
void Brain::SnowStep(float dt, const Animator& body) {
    if (volleys_ > 0 && (volley_ -= dt) <= 0) { volley_ = R(.14f, .30f); --volleys_; if (volleyWater_) ThrowBalloon(-1); else ThrowSnowball(-1); }
    WetStep(dt);
    flinch_ = std::max(flinch_ - dt * 2.4f, 0.f); if (std::fabs(push_) > .01f) { m_.position.x = std::clamp(m_.position.x + push_ * dt, std::min(m_.position.x, s_.left + .2f), std::max(m_.position.x, s_.right - .2f)); push_ *= std::exp(-dt * 5); }
    if (snow.empty() && lumps_.empty()) return; const auto& b = body.id(); const auto& R0 = asset_->rest; const float h = Length(R0[size_t(b.eye[0])] - R0[size_t(b.head)]) / .1295f, k = Length(R0[size_t(b.chest)] - R0[size_t(b.pelvis)]) / .295f; struct Part { int bone; Vec3 off; float r; };
    const Part parts[] = {{b.head, {.045f * h, 0, .035f * h}, .088f * h}, {b.head, {.150f * h, 0, -.015f * h}, .054f * h}, {b.neck1, {.05f * k, 0, -.02f * k}, .108f * k}, {b.chest, {.08f * k, 0, -.02f * k}, .142f * k}, {b.spine2, {0, 0, -.02f * k}, .132f * k}, {b.pelvis, {0, 0, -.02f * k}, .126f * k}};
    for (size_t i = 0; i < snow.size();) {
        Snow q = snow[i]; q.age += dt; bool gone = q.age >= q.life || q.pos.x < s_.left - .8f || q.pos.x > s_.right + .8f;
        if (q.bone >= 0) {
            if (away_) gone = true; const Quat t = body.BoneRot(q.bone); q.pos = body.BonePos(q.bone) + t.Rotate(q.local);
            if (m_.shake > .2f && R() < dt * 5) { q.bone = -1; const Vec3 d = Normalize(t.Rotate(q.local)); q.vel = d * R(.8f, 1.8f) + Vec3{R(-.6f, .6f), R(-.4f, .2f), R(.3f, 1.2f)}; q.age = 0; q.life = R(5, 10); } }
        else if (q.size >= 0) {
            const int sub = 1 + int(dt / .006f); const float s = dt / float(sub); const float w = Length(q.spin); if (w > .01f) q.rot = Normalize(Quat::Axis(q.spin, w * dt) * q.rot);
            if (const float left = q.flight - q.age; q.aim >= 0 && left > .06f && !away_) { const Vec3 want = (body.BonePos(q.aim) - q.pos) * (1 / left) + Vec3{0, 0, 4.5f * left}; q.vel += (want - q.vel) * std::min(dt * 7, 1.f); }   // a good arm: it bends a little toward a dog that ducks or hops
            for (int n = 0; n < sub && !gone; ++n) {
                q.vel.z -= 9 * s; q.pos += q.vel * s; if (q.pos.z < q.radius) { if (q.kind == Thrown::Balloon) Splash(q, {0, 0, 1}); else { Cue(Sound::Snow, .06f + .04f * float(q.size)); Burst(q.pos, q.vel, q.radius, -1, {}, 1); } gone = true; break; } if (away_) continue;
                if (snowCatch_ && q.size < 2 && q.kind == Thrown::Ice && m_.pose.jaw > .5f && Length(q.pos - body.mouth()) < .08f * size_ + q.radius) { Cue(Sound::Crunch, .22f); Burst(q.pos, {}, q.radius * .7f, -1, {}, 1); needs.happiness = std::min(needs.happiness + .02f, 1.f); ++snowHits; gone = true; break; }   // caught in its teeth
                for (const Part& p : parts) { const Vec3 c = body.PointOn(p.bone, R0[size_t(p.bone)] + p.off); if (Length(q.pos - c) < p.r + q.radius * .6f) { SnowHit(q, p.bone, c, p.r); gone = true; break; } } } }
        else if (q.kind != Thrown::Ice) { if (q.pos.z > .002f || q.vel.z > 0) { q.vel.z -= 9 * dt; q.pos += q.vel * dt; if (const float w = Length(q.spin); w > .01f) q.rot = Normalize(Quat::Axis(q.spin, w * dt) * q.rot); if (q.pos.z <= .002f) { q.pos.z = .002f; q.vel = q.spin = {}; if (q.kind == Thrown::Drop) { q.age = 0; q.life = R(1.6f, 4.5f); } } } }   // drops spread where they land, then dry
        else if (q.pos.z > q.radius * .55f || q.vel.z > 0) { q.vel.z -= 9 * dt; q.pos += q.vel * dt; if (q.pos.z <= q.radius * .55f) { q.pos.z = q.radius * .55f; q.vel = {}; } }
        snow[i] = q; if (gone) snow.erase(snow.begin() + long(i)); else ++i; }
    snow.insert(snow.end(), lumps_.begin(), lumps_.end()); lumps_.clear(); while (snow.size() > size_t(kMaxSnow)) snow.erase(snow.begin());   // the oldest melt early
}

// ---------------------------------------------------------------- choosing what to do
bool Brain::Perform(const char* name) { for (auto& c : choices_) if (!strcmp(c.name, name)) { Start(c.name, 0); (this->*c.build)(); return true; } return false; }
void Brain::Choose() {
    if (!treats.empty() && !away_) { if (holding_ >= 0) LetGo(false); Start("having a treat", 4); treatsDone_ = headDown_ = false; EatNext(true); return; }   // any left over from before
    if ((SnowOnCoat() > 3 || wetness() > .35f) && !away_) { Start("shaking", 0); ShakeOff(); return; }
    Start("resting", 0); if (!s_.randomOn) { doing_ = "waiting"; Hold(PoseId::Sit, 8, 14, [this](float t, float) { m_.hasLook = true; lookX_ = std::sin(t * .4f) * 1.4f; }); return; }
    const float h = s_.hour, morning = h >= 6 && h < 11, night = h >= 22 || h < 6, evening = h >= 18 && h < 22, act = std::clamp(s_.activity, .2f, 2.f) * (morning ? 1.25f : evening ? .75f : night ? .45f : 1.f), tired = Clamp01(needs.sleepiness * .7f + (1 - needs.energy) * .5f); float total = 0; std::vector<float> w(choices_.size());
    for (size_t i = 0; i < choices_.size(); ++i) {
        const std::string n = choices_[i].name; float v = clock_ < choices_[i].ready || n == last_ ? 0 : choices_[i].weight; auto is = [&](std::initializer_list<const char*> l) { for (auto* q : l) if (n == q) return true; return false; };
        if (is({"zoomies", "spinning", "dancing", "hopping", "play bowing", "chasing the cursor", "bringing a toy"})) v *= act * act * (1.4f - tired * 1.3f) * (.4f + needs.playfulness);
        if (is({"strolling", "exploring", "sniffing", "looking over the edge", "scratching at a window", "leaning on a window", "peeking round a window"})) v *= act * (1.3f - tired);
        if (is({"lying down", "yawning"})) v *= (.5f + 1.6f * tired) / std::max(act, .4f); if (n == "napping") v *= (tired > .35f ? .3f + 5 * tired * tired : .08f) * (night ? 3.f : evening ? 1.5f : 1.f) / std::max(act, .5f);
        if (n == "stretching" && morning) v *= 2; if (is({"looking at you", "asking for attention", "wagging"})) v *= .5f + needs.attention + .4f * bond; if (n == "asking for attention" && needs.attention < .5f) v = 0; if (n == "barking" && (s_.quiet || night)) v = 0;
        if (is({"watching the cursor", "chasing the cursor"}) && (!s_.cursorOn || !s_.cursorHere)) v = 0; if (n.find("window") != std::string::npos && (!s_.windowsOn || s_.windows.empty())) v = 0; w[i] = std::max(v, 0.f); total += w[i];
    }
    float r = R() * total; size_t pick = 0; for (size_t i = 0; i < w.size(); ++i) { if (w[i] <= 0) continue; pick = i; if ((r -= w[i]) <= 0) break; } auto& c = choices_[pick]; last_ = c.name; doing_ = c.name; c.ready = clock_ + c.cooldown * R(.7f, 1.5f) / std::clamp(s_.frequency, .4f, 2.5f); (this->*c.build)();
}

// ---------------------------------------------------------------- per-frame work
void Brain::Locomotion(float dt) {
    float want = 0, turn = 0; auto& p = m_.position; const auto roundTo = [this](float to) {   // the short way, or for a big turn the way that shows the face, without dithering when the target is straight behind
        const float dh = Wrap(to - m_.heading), size = std::fabs(dh); if (size <= 2.0f) return dh; if (std::fabs(Wrap(to - kUser)) > 1.9f) return size > 2.6f && std::fabs(m_.turnRate) > .05f ? (m_.turnRate > 0 ? size : -size) : dh; return Wrap(m_.heading - kUser) > 0 ? -size : size; };
    if (going_) { const Vec3 d = goal_ - p; const float dist = Length(d), h = std::atan2(d.y, d.x), dh = Wrap(h - m_.heading); if (dist > .045f) { const float q = roundTo(h);
            turn = std::clamp(q * 5, -1.f, 1.f) * (goSpeed_ > 2 ? 6.5f : 3.6f); if (dist < .15f) turn *= std::clamp(dist / .15f, .3f, 1.f); want = std::min(goSpeed_, std::sqrt(2 * 3.5f * dist) * .8f + .04f) * std::clamp(std::cos(dh) * 1.3f - .1f, 0.f, 1.f); } }
    else if (turning_) { const float dh = Wrap(faceTo_ - m_.heading); const float q = roundTo(faceTo_); turn = std::clamp(q * 5, -3.2f, 3.2f); if (std::fabs(dh) < .02f) turn = 0; }
    if (tug_) want = tugWalk_; const float tired = 1 - .25f * needs.sleepiness; m_.speed = Toward(m_.speed, want * tired, dt * (want > m_.speed ? 5.f : 8.f)); if (going_ || turning_ || std::fabs(m_.turnRate) < 5) m_.turnRate = Toward(m_.turnRate, turn, dt * 30);
    if (going_ || turning_) m_.heading = Wrap(m_.heading + m_.turnRate * dt); else m_.turnRate = Toward(m_.turnRate, 0, dt * 30); p.x += std::cos(m_.heading) * m_.speed * dt; p.y = std::clamp(p.y + std::sin(m_.heading) * m_.speed * dt, -.22f, .30f); if (tug_) p.x = std::clamp(p.x, s_.left + .15f * size_, s_.right - .15f * size_);
    if (jump_ >= 0) { jump_ += dt; const float u = jump_ / jumpTime_; if (u >= 1) { jump_ = -1; m_.air = 0; m_.airPitch = 0; Cue(Sound::Step, .25f); } else { m_.air = 4 * jumpHigh_ * u * (1 - u); m_.airPitch = .30f * std::cos(u * kPi); } }
}

void Brain::Physics(float dt) {
    auto step = [&](Prop& p, int i) {
        if (!p.active) return; const bool bowl = i >= int(PropKind::FoodBowl); p.age += dt; if (bowl) { const bool done = p.age > 1000; p.fade = Toward(p.fade, done && p.age > 1004 ? 0.f : 1.f, dt * 2.2f); if (done && p.age > 1005 && p.fade <= 0) p.active = false; if (!done && p.age > 90) p.age = 1000; return; }
        if (p.grabbed && catchUp_ > 0) { catchUp_ -= dt; p.pos = catchUp_ > 0 ? Lerp(p.pos, tugTo_, 1 - std::exp(-dt * 20)) : tugTo_; }   // just pulled free: springs to the hand
        if (p.held || p.grabbed) return; const bool disc = i == int(PropKind::Frisbee), ball = i == 0 || i == 1 || i == 5; const float bounce = i == 1 ? .78f : i == 0 ? .66f : i == 5 ? .45f : .22f; const int sub = 1 + int(dt / .009f); const float h = dt / float(sub);
        for (int s = 0; s < sub; ++s) {
            const bool air = p.pos.z > p.radius + .002f; p.vel.z -= (disc && air && std::fabs(p.vel.x) > .8f ? 3.0f : 9.0f) * h; if (air) p.vel.x *= 1 - (disc ? .25f : .12f) * h; p.pos += p.vel * h;
            if (p.pos.z < p.radius) { p.pos.z = p.radius; if (p.vel.z < -.45f) { Cue(toy == PropKind::Squeaky && i == 5 ? Sound::Squeak : Sound::Bounce, std::min(-p.vel.z * .07f, .3f)); p.vel.z *= -bounce; } else p.vel.z = 0; p.vel.x *= ball ? .97f : .7f; }
            if (p.vel.z == 0 || !air) { const float f = (ball ? .55f : 3.5f) * h; p.vel.x = Toward(p.vel.x, 0, f); p.vel.y = Toward(p.vel.y, 0, f); }
            if (p.pos.x < s_.left + p.radius) { p.pos.x = s_.left + p.radius; p.vel.x = std::fabs(p.vel.x) * .6f; } if (p.pos.x > s_.right - p.radius) { p.pos.x = s_.right - p.radius; p.vel.x = -std::fabs(p.vel.x) * .6f; }
        }
        if (ball) p.spin = {-p.vel.y / p.radius, p.vel.x / p.radius, 0}; else if (p.pos.z <= p.radius + .003f) { p.spin = p.spin * std::max(0.f, 1 - 9 * dt); const Vec3 up = p.rot.Rotate({0, 0, 1}); p.rot = Normalize(Slerp({}, FromTo(up, {0, 0, up.z < 0 ? -1.f : 1.f}), std::min(1.f, dt * 10)) * p.rot); }
        const float w = Length(p.spin); if (w > .01f) p.rot = Normalize(Quat::Axis(p.spin, w * dt) * p.rot);
        if (i < kToyCount && p.age > 300 && priority_ < 3) p.active = false;
    };
    for (int i = 0; i < int(PropKind::Count); ++i) step(props[i], i); for (auto& t : treats) step(t, int(t.kind));
    for (size_t i = 0; i < treats.size(); ++i) for (size_t j = i + 1; j < treats.size(); ++j) {   // treats lie side by side, not inside each other
        auto &a = treats[i], &b = treats[j]; if (a.pos.z > .05f || b.pos.z > .05f) continue; float dx = b.pos.x - a.pos.x, dy = b.pos.y - a.pos.y; const float need = (a.radius + b.radius) * 1.1f, d = std::hypot(dx, dy); if (d >= need) continue; if (d < 1e-4f) { dx = 1e-3f; dy = 1e-3f * float(1 + i % 3); }
        const float l = std::hypot(dx, dy), m = (need - d) * .5f * std::min(1.f, dt * 14) / l; a.pos.x -= dx * m; a.pos.y -= dy * m; b.pos.x += dx * m; b.pos.y += dy * m; }
}

void Brain::Carry(const Animator& body) { if (holding_ < 0) return; auto& p = props[holding_]; if (!p.active) { holding_ = -1; return; } p.pos = body.mouth(); p.vel = {}; p.age = 0; p.rot = Normalize(body.BoneRot(body.id().head) * Quat::Axis({0, 0, 1}, holding_ == int(PropKind::Frisbee) ? 0 : kPi / 2)); if (m_.pose.jaw < .22f && m_.pose.height > 0) m_.pose.jaw = holding_ == int(PropKind::Frisbee) ? .14f : .34f;
    if (tugEase_ > 0) {   // a tugged toy points at the hand, held by its near end
        static const float reach[] = {.012f, .012f, .085f, .035f, .085f, .014f, .045f}; p.pos += tugDir_ * (reach[holding_] * tugEase_ * std::min(1.f, .3f + pull_)); if (holding_ == int(PropKind::Rope) || holding_ == int(PropKind::BoneToy) || holding_ == int(PropKind::Frisbee)) p.rot = Normalize(Slerp(p.rot, FromTo({1, 0, 0}, tugDir_), tugEase_)); }
}

void Brain::UpdateNeeds(float dt) {   // slow drifts over tens of minutes, always settling at comfortable levels
    const float hr = dt / 3600, move = std::fabs(m_.speed); auto to = [&](float& v, float target, float rate) { v = Toward(v, target, rate * hr); };
    to(needs.hunger, .6f, .15f); to(needs.thirst, .6f, .2f); to(needs.attention, .8f, .6f); to(needs.happiness, .65f, .25f); to(needs.affection, .5f, .2f); to(needs.playfulness, .85f, .7f);
    if (asleep_) { to(needs.energy, 1, 3.0f); to(needs.sleepiness, 0, 3.5f); } else { to(needs.energy, .15f, .45f + move * 2.5f); to(needs.sleepiness, 1, (s_.hour >= 21 || s_.hour < 6 ? 1.3f : .75f) + move); }
}

void Brain::Update(const Senses& s, float dt, const Animator& body) {
    s_ = s; body_ = &body; clock_ += dt; if (flinched_) { m_.pose = held_; m_.poseTime = heldTime_; m_.blink = heldBlink_; flinched_ = false; }
    petQuiet_ += dt; petHeat_ = std::max(petHeat_ - dt * .07f, 0.f); UpdateNeeds(dt); if (steps_.empty()) Choose();
    if (!steps_.empty()) { const size_t before = steps_.size(); (void)before; Tick f = steps_.front().run; const float t = t_; t_ += dt; if (f(t, dt) && !steps_.empty()) { steps_.pop_front(); t_ = 0; m_.shake = m_.scratch = m_.chew = m_.pant = m_.blink = 0; if (steps_.empty()) m_.lap = 0; } }
    if (userLook_) m_.lookAt = m_.position + Vec3{0, -3.2f, .85f}; else if (m_.hasLook && lookX_ != 0) m_.lookAt = m_.position + Vec3{lookX_, -1.6f, .55f * size_}; lookX_ = 0;
    // The eyes notice a cursor passing close by, whatever else is going on.
    if (!asleep_ && s_.cursorOn && s_.cursorHere && priority_ < 3 && !going_) { const Vec3 h = body.BonePos(body.id().head); const float dx = s_.cursor.x - h.x, dz = s_.cursor.z - h.z; if (dx * dx + dz * dz < .36f * size_ * size_) noticed_ = std::min(noticed_ + dt * 2, 1.f); else noticed_ = std::max(noticed_ - dt, 0.f); if (noticed_ > .5f) { m_.hasLook = true; m_.lookAt = s_.cursor + Vec3{0, -.45f, 0}; } }
    if (m_.position.z < 0) {   // below the bottom edge; anything that interrupts brings the dog back up
        if (!sunk_) m_.position.z = std::min(m_.position.z + dt * 2.6f * size_, 0.f);
        hasMask = m_.position.z < -.004f; mask = {-1e3f, 1e3f, -1e3f, 0, 0};
    }
    Locomotion(dt); if (!away_ && !going_ && steps_.size() > 0 && priority_ == 0 && !hasMask) m_.position.x = std::clamp(m_.position.x, s_.left - 1.3f * size_, s_.right + 1.3f * size_); tugEase_ = Toward(tugEase_, tug_ ? 1.f : 0.f, dt * 7); Physics(dt); Carry(body); SnowStep(dt, body);
    if (flinch_ > 0 && !asleep_ && !away_) {   // a snowball landed: a quick wince on top of whatever it is doing
        held_ = m_.pose; heldTime_ = m_.poseTime; heldBlink_ = m_.blink; flinched_ = true; const float f = flinch_, big = 1 + .45f * float(flinchSize_), away = flinchTo_ * dir();
        m_.pose.roll += away * .05f * f * big; m_.pose.height -= .045f * f * big; m_.pose.headRoll += away * .22f * f; m_.pose.neckPitch -= .10f * f * big; m_.pose.headPitch -= .10f * f; m_.pose.ears = Lerp(m_.pose.ears, -.8f, f); m_.blink = std::max(m_.blink, std::min(f * 1.6f, 1.f)); m_.poseTime = .09f; }
   
    if (!asleep_ && m_.speed > .1f) for (int i = 0; i < 4; ++i) if (body.footLanded(i)) { Cue(Sound::Step, m_.speed > 2 ? .13f : .07f); if (i == 0 && m_.speed > 1 && R() < .35f) Cue(Sound::Jingle, .10f); }
}
}
