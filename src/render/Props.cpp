#include "render/Props.h"
#include <functional>

namespace dog {
namespace {
enum Mat : uint8_t { Horn = 3, Felt = 6, Rubber = 7, Glaze = 8, Water = 9, Crumb = 10, Cloth = 11, Ice = 12, Latex = 13, Splash = 14 };
struct Maker {
    std::vector<Vertex>& v; std::vector<uint32_t>& t; uint8_t bone = 0;
    static uint8_t B(float c) { return uint8_t(std::pow(Clamp01(c), 1 / 2.2f) * 255 + .5f); }
    // A grid of points from f(u, w); normals come from neighbouring points.
    void Surface(int a, int b, const std::function<Vec3(float, float)>& f, const std::function<Vec3(float, float)>& col, Mat m, Vec3 offset = {}, Quat q = {}) {
        const uint32_t base = uint32_t(v.size());
        for (int i = 0; i <= a; ++i) for (int j = 0; j <= b; ++j) {
            const float u = float(i) / a, w = float(j) / b, e = .002f; const Vec3 p = f(u, w), n = Normalize(Cross(f(std::min(u + e, 1.f), w) - f(std::max(u - e, 0.f), w), f(u, w + e) - f(u, w - e))), c = col(u, w); const Vec3 P = q.Rotate(p) + offset, N = q.Rotate(n);
            v.push_back({P, N, {B(c.x), B(c.y), B(c.z), m}, {bone, 0, 0, 0}, {255, 0, 0, 0}}); }
        for (int i = 0; i < a; ++i) for (int j = 0; j < b; ++j) { const uint32_t p = base + uint32_t(i * (b + 1) + j), r = p + uint32_t(b) + 1; for (uint32_t k : {p, r, p + 1, p + 1, r, r + 1}) t.push_back(k); }
    }
    void Ball(float r, Vec3 squash, const std::function<Vec3(float, float)>& col, Mat m, Vec3 at = {}, Quat q = {}, int n = 28) {
        Surface(n, n * 2, [=](float u, float w) { const float a = std::clamp(u, .004f, .996f) * kPi, b = w * 2 * kPi; return Vec3{std::sin(a) * std::cos(b) * r * squash.x, std::sin(a) * std::sin(b) * r * squash.y, std::cos(a) * r * squash.z}; }, col, m, at, q); }
    // A profile (radius, height) turned about the vertical axis.
    void Turn(std::vector<std::pair<float, float>> p, const std::function<Vec3(float, float)>& col, Mat m, Vec3 at = {}, bool upward = false) {   // upward: the profile runs up the outside, so turn the other way to face out
        const int n = int(p.size()) - 1; Surface(n * 6, 56, [=](float u, float w) { const float x = std::clamp(u, 0.f, 1.f) * n; const int i = std::min(int(x), n - 1); const float f = x - i; auto P = [&](int k) { return p[size_t(std::clamp(k, 0, n))]; };
            auto cr = [&](float a, float b, float c, float d) { return b + .5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a))); }; const float r = std::max(cr(P(i - 1).first, P(i).first, P(i + 1).first, P(i + 2).first), .0002f), h = cr(P(i - 1).second, P(i).second, P(i + 1).second, P(i + 2).second), a = w * 2 * kPi * (upward ? -1.f : 1.f); return Vec3{r * std::cos(a), r * std::sin(a), h}; }, col, m, at); }
    void Rod(Vec3 a, Vec3 b, float r, Vec3 c, Mat m) { const Vec3 d = b - a; const float l = Length(d); const Quat q = FromTo({0, 0, 1}, d); Surface(10, 18, [=](float u, float w) { const float k = std::sqrt(std::max(1 - std::pow(std::fabs(u * 2 - 1), 8.f), .001f)); return Vec3{r * k * std::cos(w * 2 * kPi), r * k * std::sin(w * 2 * kPi), u * l}; }, [=](float, float) { return c; }, m, a, q); }
    void Bone(float len, float r, Vec3 c, Mat m) { Rod({-len / 2, 0, 0}, {len / 2, 0, 0}, r, c, m); for (float s : {-1.f, 1.f}) for (float y : {-1.f, 1.f}) Ball(r * 1.45f, {1, 1, .92f}, [=](float, float) { return c; }, m, {s * len / 2, y * r * 1.05f, 0}, {}, 14); }
};
float Hash(int i) { const float s = std::sin(float(i) * 127.1f) * 43758.5453f; return s - std::floor(s); }
}

void BuildProps(std::vector<Vertex>& v, std::vector<uint32_t>& t, PropRange (&range)[kPropMeshes]) {
    Maker m{v, t}; auto flat = [](Vec3 c) { return [c](float, float) { return c; }; };
    for (int k = 0; k < kPropMeshes; ++k) {
        m.bone = uint8_t(kFirstPropBone + k); range[k].first = uint32_t(t.size());
        switch (k) {
        case 0: m.Ball(.033f, {1, 1, 1}, [](float u, float w) {   // tennis ball: the seam is a single wavy line
                const float a = u * kPi, b = w * 2 * kPi, x = std::sin(a) * std::cos(b), y = std::sin(a) * std::sin(b), z = std::cos(a), s = std::fabs(z - .62f * (x * x - y * y) * 1.45f); return s < .075f ? Vec3{.80f, .82f, .76f} : Vec3{.56f, .74f, .06f}; }, Felt, {}, {}, 60); break;
        case 1: m.Ball(.034f, {1, 1, 1}, [](float u, float) { return std::fabs(u - .5f) < .10f ? Vec3{.85f, .82f, .75f} : Vec3{.62f, .045f, .035f}; }, Rubber); break;
        case 2: m.Turn({{0, .006f}, {.06f, .006f}, {.10f, .005f}, {.112f, -.002f}, {.114f, -.012f}, {.110f, -.013f}, {.108f, -.004f}, {.098f, .001f}, {0, .002f}}, [](float u, float) { return u > .12f && u < .2f ? Vec3{.9f, .85f, .7f} : Vec3{.04f, .28f, .62f}; }, Rubber); break;
        case 3: { const Vec3 c{.42f, .27f, .17f}, l{.66f, .50f, .35f}, d{.02f, .015f, .012f};   // small plush bear
            m.Ball(.040f, {.95f, .80f, 1.05f}, flat(c), Cloth); m.Ball(.031f, {1, .95f, .95f}, flat(c), Cloth, {0, 0, .058f}); m.Ball(.014f, {1, .8f, .8f}, flat(l), Cloth, {0, -.026f, .052f}); m.Ball(.026f, {.9f, .4f, 1}, flat(l), Cloth, {0, -.022f, 0});
            for (float s : {-1.f, 1.f}) { m.Ball(.012f, {1, .5f, 1}, flat(c), Cloth, {s * .023f, 0, .083f}); m.Ball(.0035f, {1, 1, 1}, flat(d), Rubber, {s * .011f, -.027f, .064f}, {}, 10); m.Ball(.015f, {1, 1, 1.7f}, flat(c), Cloth, {s * .038f, -.006f, .010f}, Quat::Axis({0, 1, 0}, s * -.7f)); m.Ball(.017f, {1, 1.5f, 1}, flat(c), Cloth, {s * .022f, -.022f, -.034f}); } m.Ball(.0045f, {1.3f, 1, 1}, flat(d), Rubber, {0, -.038f, .056f}, {}, 10); break; }
        case 4: for (int s = 0; s < 3; ++s) { const Vec3 c = s == 0 ? Vec3{.72f, .68f, .58f} : s == 1 ? Vec3{.08f, .22f, .55f} : Vec3{.62f, .07f, .05f}; const float ph = s * 2 * kPi / 3;   // three twisted strands
                m.Surface(90, 10, [=](float u, float w) { const float x = (u - .5f) * .20f, a = u * 26 + ph, b = w * 2 * kPi, k = .0085f; return Vec3{x, .0088f * std::cos(a) + k * std::cos(b), .0088f * std::sin(a) + k * std::sin(b)}; }, flat(c), Cloth); } for (float s : {-1.f, 1.f}) { m.Ball(.022f, {.9f, 1, 1}, flat({.72f, .68f, .58f}), Cloth, {s * .075f, 0, 0}); m.Ball(.017f, {1.7f, .9f, .9f}, flat({.62f, .56f, .46f}), Cloth, {s * .108f, 0, 0}); } break;
        case 5: m.Surface(44, 72, [](float u, float w) { const float a = std::clamp(u, .004f, .996f) * kPi, b = w * 2 * kPi, r = .034f * (1 + .10f * std::pow(std::fabs(std::sin(a * 6) * std::sin(b * 6)), 3.f)); return Vec3{r * std::sin(a) * std::cos(b), r * std::sin(a) * std::sin(b), r * std::cos(a)}; }, flat({.85f, .32f, .04f}), Rubber); break;
        case 6: m.Bone(.115f, .0135f, {.80f, .74f, .62f}, Rubber); break;
        case 7: m.Surface(20, 40, [](float u, float w) { const float a = std::clamp(u, .01f, .99f) * kPi, b = w * 2 * kPi, s = std::pow(std::sin(a), .35f); return Vec3{.024f * s * std::cos(b) * (1 + .07f * std::cos(b * 2)), .015f * s * std::sin(b), .0065f * std::cos(a)}; }, flat({.46f, .25f, .10f}), Crumb); break;
        case 8: m.Ball(.0095f, {1, 1, .8f}, flat({.36f, .14f, .06f}), Crumb, {}, {}, 14); break;
        case 9: m.Bone(.050f, .0072f, {.55f, .33f, .15f}, Crumb); break;
        case 10: m.Surface(24, 40, [](float u, float w) { const float a = std::clamp(u, .01f, .99f) * kPi, b = w * 2 * kPi, s = std::pow(std::sin(a), .5f); return Vec3{.030f * s * std::cos(b) * (1 + .12f * std::sin(b * 3)), .019f * s * std::sin(b) * (1 + .1f * std::cos(b * 2)), .009f * std::cos(a)}; }, [](float, float w) { const float s = std::sin(w * 40); return s > .75f ? Vec3{.62f, .40f, .32f} : Vec3{.30f, .055f, .035f}; }, Glaze); break;
        case 11: case 12: { const Vec3 out = k == 11 ? Vec3{.09f, .20f, .27f} : Vec3{.72f, .74f, .74f}, in{.78f, .76f, .70f};   // glazed stoneware
            m.Turn({{0, 0}, {.088f, 0}, {.100f, .004f}, {.098f, .030f}, {.092f, .056f}, {.089f, .061f}, {.085f, .058f}, {.080f, .036f}, {.066f, .018f}, {0, .014f}}, [=](float u, float) { return u < .52f ? out : in; }, Glaze, {}, true); break; }
        case 13: for (int i = 0; i < 230; ++i) { const float a = Hash(i) * 2 * kPi, r = std::sqrt(Hash(i + 999)) * .068f, z = .018f + .032f * (1 - (r / .072f) * (r / .072f) * .5f) * std::pow(Hash(i + 555), .35f); const float c = .75f + .5f * Hash(i + 77);
                m.Ball(.0062f, {1, 1, .62f}, flat({.30f * c, .135f * c, .050f * c}), Crumb, {r * std::cos(a), r * std::sin(a), z}, Quat::Axis({Hash(i + 3) - .5f, Hash(i + 4) - .5f, .3f}, Hash(i + 5) * 3), 6); } break;
        case 14: m.Surface(20, 48, [](float u, float w) { const float r = std::max(u, .002f) * .0795f, a = w * 2 * kPi; return Vec3{r * std::cos(a), r * std::sin(a), .044f}; }, flat({.30f, .36f, .38f}), Water); break;
        case 15: case 16: for (int i = 0; i < 74; ++i) {   // salmon flakes, or shredded chicken over rice
                const float a = Hash(i + 40) * 2 * kPi, r = std::sqrt(Hash(i + 1200)) * .062f, z = .022f + .030f * (1 - (r / .072f) * (r / .072f) * .5f) * std::pow(Hash(i + 700), .4f), c = .80f + .4f * Hash(i + 90); const bool rice = k == 16 && i % 3 == 0;
                const Vec3 col = k == 15 ? Vec3{.70f * c, .27f * c, .16f * c} : rice ? Vec3{.80f, .76f, .66f} : Vec3{.72f * c, .56f * c, .37f * c}, shape = k == 15 ? Vec3{1.25f, .85f, .34f} : rice ? Vec3{.45f, .45f, .8f} : Vec3{2.0f, .5f, .45f};
                m.Ball(.0105f, shape, flat(col), Crumb, {r * std::cos(a), r * std::sin(a), z}, Quat::Axis({Hash(i + 3) - .5f, Hash(i + 4) - .5f, 1.f}, Hash(i + 5) * 6), 9); } break;
        case 17: m.Surface(12, 20, [](float u, float w) { const float a = std::clamp(u, .004f, .996f) * kPi, b = w * 2 * kPi, x = std::sin(a) * std::cos(b), y = std::sin(a) * std::sin(b), z = std::cos(a), r = kSnowRadius * (1 + .055f * std::sin(x * 7 + 1) * std::sin(y * 6 + 2) + .045f * std::sin(z * 9 + x * 5) + .025f * std::sin(x * 17 + z * 13) * std::sin(y * 15)); return Vec3{x * r, y * r, z * r}; }, flat({.84f, .88f, .93f}), Ice); break;   // packed snow, a little lumpy
        // The colours of these three come with each copy.
        case 18: m.Turn({{0, -.050f}, {.026f, -.044f}, {.043f, -.027f}, {.050f, -.003f}, {.046f, .020f}, {.034f, .038f}, {.017f, .051f}, {.006f, .058f}, {.0045f, .061f}, {.0085f, .065f}, {.0095f, .068f}, {0, .0665f}}, flat({1, 1, 1}), Latex, {}, true); break;   // knotted at the top
        case 19: m.Surface(8, 12, [](float u, float w) { const float a = std::clamp(u, .01f, .99f) * kPi, b = w * 2 * kPi; return Vec3{std::sin(a) * std::cos(b), std::sin(a) * std::sin(b), std::cos(a)} * .01f; }, flat({1, 1, 1}), Splash); break;
        case 20: m.Surface(8, 12, [](float u, float w) { const float a = std::clamp(u, .01f, .99f) * kPi, b = w * 2 * kPi, x = std::sin(a) * std::cos(b) * (1 + .25f * std::sin(b * 3)), y = std::sin(a) * std::sin(b) * .6f; return Vec3{x, y, std::cos(a) * .07f + x * x * .35f} * .05f; }, flat({1, 1, 1}), Latex); break;
        }
        range[k].count = uint32_t(t.size()) - range[k].first;
    }
}
}
