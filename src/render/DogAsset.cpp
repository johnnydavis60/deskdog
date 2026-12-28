#include "render/DogAsset.h"
#include <cstdio>
#include <cstring>
#include <memory>

namespace dog {
int DogAsset::Find(const char* name) const {
    for (size_t i = 0; i < boneName.size(); ++i) if (boneName[i] == name) return int(i);
    return -1;
}

bool DogAsset::Load(const std::wstring& path, std::string& error) {
    FILE* raw = nullptr;
    if (_wfopen_s(&raw, path.c_str(), L"rb") || !raw) { error = "cannot open the dog file"; return false; }
    std::unique_ptr<FILE, int (*)(FILE*)> f(raw, fclose);
    auto read = [&](void* p, size_t n) { return fread(p, 1, n, f.get()) == n; };
    char magic[4]; uint32_t n[5];
    if (!read(magic, 4) || memcmp(magic, "DOG1", 4) || !read(n, sizeof n)) { error = "not a dog file"; return false; }
    if (n[0] == 0 || n[0] > 128 || n[1] > 1000000 || n[2] > 6000000 || n[3] > 1000000 || n[4] < 2 || n[4] > 32) { error = "dog file is damaged"; return false; }
    bool ok = read(&boxMin, 12) && read(&boxSize, 12);
    boneName.resize(n[0]); parent.resize(n[0]); rest.resize(n[0]);
    for (uint32_t i = 0; ok && i < n[0]; ++i) {
        char name[21] = {};
        ok = read(name, 20) && read(&parent[i], 4) && read(&rest[i], 12) && parent[i] < int(i);
        boneName[i] = name;
    }
    vertices.resize(n[1]); indices.resize(n[2]); strands.resize(n[3]); pointsPerStrand = n[4];
    points.resize(size_t(n[3]) * n[4] * 3);
    ok = ok && read(vertices.data(), vertices.size() * sizeof(Vertex)) && read(indices.data(), indices.size() * 4) &&
         read(strands.data(), strands.size() * sizeof(Strand)) && read(points.data(), points.size() * 2);
    for (uint32_t i : indices) ok = ok && i < n[1];
    if (!ok) error = "dog file is damaged";
    return ok;
}
}
