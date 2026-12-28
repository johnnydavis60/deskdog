#pragma once
#include <algorithm>
#include <cmath>

namespace dog {
constexpr float kPi = 3.14159265f;
struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3& operator+=(Vec3 b) { x += b.x; y += b.y; z += b.z; return *this; }
};
inline float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float Length(Vec3 a) { return std::sqrt(Dot(a, a)); }
inline Vec3 Normalize(Vec3 a) { float l = Length(a); return l > 1e-8f ? a * (1 / l) : Vec3{1, 0, 0}; }
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec3 Lerp(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
inline float Clamp01(float v) { return std::clamp(v, 0.f, 1.f); }
inline float Smooth(float v) { v = Clamp01(v); return v * v * (3 - 2 * v); }

struct Quat {
    float x = 0, y = 0, z = 0, w = 1;
    static Quat Axis(Vec3 a, float r) { a = Normalize(a); float s = std::sin(r / 2); return {a.x * s, a.y * s, a.z * s, std::cos(r / 2)}; }
    Quat operator*(Quat b) const {
        return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x,
                w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
    }
    Quat Inv() const { return {-x, -y, -z, w}; }
    Vec3 Rotate(Vec3 v) const { Vec3 q{x, y, z}, t = Cross(q, v) * 2; return v + t * w + Cross(q, t); }
};
inline Quat Normalize(Quat q) { float l = 1 / std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w); return {q.x * l, q.y * l, q.z * l, q.w * l}; }
inline Quat Slerp(Quat a, Quat b, float t) {
    float d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w, s = d < 0 ? -1.f : 1.f;
    return Normalize(Quat{Lerp(a.x, b.x * s, t), Lerp(a.y, b.y * s, t), Lerp(a.z, b.z * s, t), Lerp(a.w, b.w * s, t)});
}
// The shortest rotation taking direction a to direction b.
inline Quat FromTo(Vec3 a, Vec3 b) {
    a = Normalize(a); b = Normalize(b); float d = Dot(a, b);
    if (d < -.9999f) return Quat::Axis(std::fabs(a.z) < .9f ? Cross(a, {0, 0, 1}) : Cross(a, {0, 1, 0}), kPi);
    Vec3 c = Cross(a, b); return Normalize(Quat{c.x, c.y, c.z, 1 + d});
}
// Rotation and translation as three rows, plus the fur's lag for this bone.
struct BoneMatrix { float r[3][4]; float lag[4]; };
inline BoneMatrix MakeBone(Quat q, Vec3 pos, Vec3 rest, Vec3 lag = {}) {
    Vec3 x = q.Rotate({1, 0, 0}), y = q.Rotate({0, 1, 0}), z = q.Rotate({0, 0, 1}), t = pos - q.Rotate(rest);
    return {{{x.x, y.x, z.x, t.x}, {x.y, y.y, z.y, t.y}, {x.z, y.z, z.z, t.z}}, {lag.x, lag.y, lag.z, 0}};
}
}
