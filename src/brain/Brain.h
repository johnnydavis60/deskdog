#pragma once
#include "anim/Animator.h"
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace dog {
enum class Sound { Step, Bark, Whine, Pant, Sniff, Crunch, Lap, Squeak, Jingle, Snore, Yawn, Shake, Bounce, Scratch, Sigh, Growl, Snow, Splash, Count };
struct SoundCue { Sound id; float volume, x; };

enum class PropKind { TennisBall, RubberBall, Frisbee, Plush, Rope, Squeaky, BoneToy, Biscuit, Training, BoneTreat, Meat, FoodBowl, WaterBowl, Count };
constexpr int kToyCount = 7, kTreatCount = 4;
const char* PropName(PropKind k);
struct Prop {
    bool active = false, held = false, grabbed = false;   // held by the dog; grabbed by the user
    Vec3 pos, vel, spin; Quat rot; float radius = .033f, fill = 1, age = 0, fade = 1; int food = 0;
};

struct Treat : Prop { PropKind kind = PropKind::Biscuit; int id = 0; };
constexpr int kMaxTreats = 200;   // on the floor at once; past that the oldest makes room

// A snowball in flight, or a lump of snow from one that burst: on the floor, or stuck to the coat until it is shaken off or melts.
// Water balloons fly the same way; they burst into drops and scraps of rubber.
enum class Thrown : uint8_t { Ice, Balloon, Drop, Scrap };
struct Snow { Thrown kind = Thrown::Ice; int tint = 0; Vec3 pos, vel, spin; Quat rot; float radius = .03f, age = 0, life = 10; int size = -1, bone = -1, aim = -1; float flight = 0; Vec3 local; float melt() const { return std::min(1.f, (life - age) * .5f); } };
constexpr int kSnowSizes = 4, kMaxSnow = 400;   // small, medium, large, giant
constexpr int kBalloonSizes = 3, kBalloonTints = 6;

enum class Touch { None, Head, Nose, Chest, Back, Belly, Paw, Tail };

struct WindowBox { float left, right, bottom, top; unsigned long long id; };   // in metres on the stage

struct Senses {
    float left = 0, right = 4;                 // visible stage, in metres
    Vec3 cursor; bool cursorHere = false; float cursorSpeed = 0;
    float hour = 12;
    bool cursorOn = true, windowsOn = true, randomOn = true, quiet = false;
    float activity = 1, frequency = 1;         // user settings, 1 is normal
    std::vector<WindowBox> windows;            // front to back
};

// All 0..1. They nudge behaviour and recover by themselves: this is a companion, not a chore.
struct Needs { float happiness = .75f, energy = .8f, hunger = .2f, thirst = .2f, affection = .6f, playfulness = .6f, sleepiness = .2f, attention = .3f; };

// Weights around 1. Fixed per breed, then shifted slowly by how the user treats the dog.
struct Traits {
    float playful = 1, cuddly = 1, vocal = 1, energetic = 1, curious = 1, independent = 1;
    float fetches = .9f;                       // chance of bringing a toy straight back
    float spins = 0, dances = 0, hops = 0, tilts = 1, shakes = 1, daydreams = .3f, bringsToys = 1;
    float walk = .55f, trot = 1.4f, run = 3.1f;
};

class Brain {
public:
    void Init(const DogAsset& asset, const Traits& traits, const MotionStyle& style, unsigned seed);
    void Update(const Senses& s, float dt, const Animator& body);
    const MotionInput& motion() const { return m_; }

    // Things the user does
    void Pet(Touch where, float strength, Vec3 at);
    void ThrowTreat(PropKind kind);
    void GiveFood(float portion, int food = 0);                   // 0 kibble, 1 salmon, 2 chicken
    void GiveWater();
    void ThrowToy(PropKind kind, float direction, float power);   // direction -1..1, 0 lets the dog's surroundings decide
    // If the dog has the toy in its mouth, grabbing it starts a tug: it may let go, hold on, or win if the user lets go first.
    void GrabToy(); void MoveToy(Vec3 to); void ReleaseToy(Vec3 velocity);
    const Prop& toyInPlay() const { return props[holding_ >= 0 ? holding_ : int(toy)]; }
    bool tugging() const { return tug_; } float grip() const { return tug_ ? grip_ : 0; } float pull() const { return pull_; }
    void ThrowSnowball(int size);                                 // 0 small to 3 giant, anything else picks one
    void ThrowBalloon(int size);                                  // 0 small to 2 large, anything else picks one
    float wet(size_t bone) const { return bone < wet_.size() ? wet_[bone] : 0; }   // how soaked the coat is there, 0 to 1
    float wetness() const;                                        // the wettest spot
    void Volley(int count, bool water = false);                                       // mixed sizes, one after another
    void Call();                                                  // come back and say hello
    void Sleep();
    bool Perform(const char* name);                               // start one behaviour by name, for tests

    bool asleep() const { return asleep_; }
    bool away() const { return away_; }
    const char* doing() const { return doing_.c_str(); }
    Prop props[int(PropKind::Count)];                             // one of each toy and bowl
    std::vector<Treat> treats;                                    // any number, eaten one after another
    std::vector<Snow> snow; int snowHits = 0, balloonHits = 0;              // balls in the air and lumps of snow
    PropKind toy = PropKind::TennisBall;
    Needs needs; Traits traits; float bond = 0;                   // bond grows with kind attention
    std::vector<SoundCue> cues;                                   // drained by the app each frame
    bool hasMask = false; WindowBox mask{};                       // stand behind this window
    bool wantsOtherMonitor = false;                               // set while away, if it would like to come back elsewhere
    void Place(float x, float heading) { m_.position = {x, 0, 0}; m_.heading = heading; }

private:
    using Tick = std::function<bool(float t, float dt)>;          // returns true when the step is finished
    struct Step { Tick run; };
    struct Choice { const char* name; float weight, cooldown; void (Brain::*build)(); float ready = 0; };
    void Choose();
    void Do(Tick f) { steps_.push_back({std::move(f)}); }
    void Start(const char* name, int priority) { steps_.clear(); t_ = 0; doing_ = name; priority_ = priority; hasMask = false; sunk_ = false; tug_ = false; tugWalk_ = 0; Neutral(); }
    void Neutral();
    // Reusable steps
    void Go(float x, float speed, float y = 0); void Face(float heading); void FaceUser();
    void Hold(PoseId p, float lo, float hi, std::function<void(float, float)> also = {});
    void WakeUp(bool gently);
    // Behaviours
    void SitLook(); void Observe(); void LieDown(); void Stroll(); void WatchUser(); void TiltHead(); void SniffAround(); void ScratchEar(); void LickPaw(); void Stretch(); void Yawn();
    void ShakeOff(); void HappyWag(); void PantAbout(); void WatchCursor(); void EdgeLook(); void Zoomies(); void AskAttention(); void Nap(); void LeaveScreen(); void Spin(); void Dance(); void Hop();
    void BarkOnce(); void PlayBow(); void BringToy(); void Daydream(); void WindowScratch(); void WindowPaws(); void WindowPeek(); void WindowSit(); void WindowOver(); void ChinRest(); void ChaseCursor(); void RollOver();
    // Longer sequences
    void Fetch(); void EatNext(bool look); int NextTreat(); Treat* FindTreat(int id); void WaitForThrow(); void Tug(); void TugWon(); void LetGo(bool toUser);
    void Launch(Snow q, float radius); void Splash(const Snow& ball, Vec3 out); void WetStep(float dt); void Drip(Vec3 at, Vec3 vel, float radius); void SnowGame(); void SnowAfter(); void SnowStep(float dt, const Animator& body); void SnowHit(const Snow& ball, int bone, Vec3 center, float radius); void Burst(Vec3 at, Vec3 vel, float r, int bone, Vec3 center, float radius); bool SnowInAir() const; int SnowOnCoat() const; void EatBowl(); void Drink(); void SleepFor(float seconds, bool curl);
    void Physics(float dt); void Locomotion(float dt); void Carry(const Animator& body); void UpdateNeeds(float dt);
    bool Reach(float x, float y, float speed);
    void Cue(Sound s, float v) { cues.push_back({s, v, m_.position.x}); }
    float R() { seed_ = seed_ * 1664525u + 1013904223u; return float(seed_ >> 8) / 16777216.f; }
    float R(float a, float b) { return a + (b - a) * R(); }
    float dir() const { return std::cos(m_.heading) >= 0 ? 1.f : -1.f; }
    float RoomSide(); const WindowBox* FindWindow(float zLo, float zHi, bool side); float CallSpot() const;

    MotionInput m_; Senses s_; const Animator* body_ = nullptr; const DogAsset* asset_ = nullptr; MotionStyle style_;
    std::deque<Step> steps_; float t_ = 0, dur_ = 0, clock_ = 0, rest_ = 0; int priority_ = 0; std::string doing_ = "idle", last_, before_;
    bool going_ = false, asleep_ = false, away_ = false, userLook_ = false, dropWait_ = false, sunk_ = false; Vec3 goal_; float goSpeed_ = 0, faceTo_ = 0, lookX_ = 0; bool turning_ = false;
    int holding_ = -1; float petHeat_ = 0, petQuiet_ = 0, stepTimer_ = 0, soundTimer_ = 0, jump_ = -1, jumpHigh_ = .3f, jumpTime_ = .45f, reachX_ = .5f, reachZ_ = .1f, size_ = 1, noticed_ = 0; Touch petAt_ = Touch::None; Vec3 petPos_;
    int treat_ = -1, bite_ = -1, treatId_ = 0; float side_ = 1; bool arrived_ = false, treatsDone_ = false, headDown_ = false;
    bool tug_ = false; float grip_ = 1, hold_ = 1, pull_ = 0, tugSpeed_ = 0, tugWalk_ = 0, tugEase_ = 0, steady_ = 0, neck_ = 0, catchUp_ = 0; Vec3 tugTo_, tugLast_, tugDir_{1, 0, 0};
    float volley_ = 0, flinch_ = 0, flinchTo_ = 1, push_ = 0, heldTime_ = .4f, heldBlink_ = 0; int volleys_ = 0, flinchSize_ = 0; bool snowAfter_ = false, snowCatch_ = false, flinched_ = false; Pose held_; std::vector<Snow> lumps_; std::vector<float> wet_; const char* game_ = "playing in the snow"; bool volleyWater_ = false;
    std::vector<Choice> choices_; unsigned seed_ = 1; WindowBox target_{};
};
}
