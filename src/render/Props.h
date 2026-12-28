#pragma once
#include "render/DogAsset.h"

namespace dog {
// Toys, treats and bowls. Each is one rigid piece whose bone is kFirstPropBone + its index.
constexpr int kFirstPropBone = 64, kPropMeshes = 21;   // 13 kinds, kibble, the water surface, salmon, chicken, snow, balloon, water drop, scrap of rubber
constexpr int kTreatMesh = 7, kTreatMeshes = 4, kFirstTreatBone = 128, kTreatSlots = 200;   // treats are drawn many at a time: treat n of mesh k uses bone 128 + n * 4 + k
constexpr int kSnowMesh = 17, kFirstSnowBone = kFirstTreatBone + kTreatSlots * kTreatMeshes, kSnowSlots = 400; constexpr float kSnowRadius = .05f;   // so is snow
// Balloons, drops and scraps: first mesh, first bone and room for each. dog.hlsl repeats the bone numbers.
constexpr int kWetMesh = 18, kWetKinds = 3, kWetBone[] = {kFirstSnowBone + kSnowSlots, kFirstSnowBone + kSnowSlots + 64, kFirstSnowBone + kSnowSlots + 464}, kWetSlots[] = {64, 400, 120}, kWetBones = 584; constexpr float kWetRadius[] = {.05f, .01f, .05f};
static_assert(kWetBone[0] == 1328 && kWetBone[1] == 1392 && kWetBone[2] == 1792);
struct PropRange { uint32_t first = 0, count = 0; };
void BuildProps(std::vector<Vertex>& v, std::vector<uint32_t>& i, PropRange (&ranges)[kPropMeshes]);
}
