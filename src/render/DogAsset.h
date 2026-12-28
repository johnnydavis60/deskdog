#pragma once
#include "render/Math.h"
#include <cstdint>
#include <string>
#include <vector>

namespace dog {
struct Vertex { Vec3 pos, normal; uint8_t color[4]; uint8_t bone[4]; uint8_t weight[4]; };
struct Strand { uint8_t bone[4], weight[4], root[3], width, tip[3], random; int8_t normal[4]; };
static_assert(sizeof(Vertex) == 36 && sizeof(Strand) == 20);

// One breed: skeleton, skin and groom, as written by tools/blender/export_dog.py.
struct DogAsset {
    std::vector<std::string> boneName;
    std::vector<int> parent;
    std::vector<Vec3> rest;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<Strand> strands;       // stored in random order
    std::vector<uint16_t> points;      // xyz, quantised to the box below
    uint32_t pointsPerStrand = 0;
    Vec3 boxMin, boxSize;

    bool Load(const std::wstring& path, std::string& error);
    int Find(const char* name) const;
};
}
