// Draws a breed offscreen in its rest pose, saves BMPs with alpha, and times the GPU.
// dogshot <file.dog> <output prefix> <pixels per metre> [discrete]
#include "render/Renderer.h"
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace dog;
static void Save(Gpu& g, ID3D11Texture2D* t, const std::string& path) {
    D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> s; g.device->CreateTexture2D(&d, nullptr, &s); g.context->CopyResource(s.Get(), t);
    D3D11_MAPPED_SUBRESOURCE m; if (FAILED(g.context->Map(s.Get(), 0, D3D11_MAP_READ, 0, &m))) return;
    FILE* f = nullptr; if (!fopen_s(&f, path.c_str(), "wb") && f) {   // raw: width, height, premultiplied BGRA
        fwrite(&d.Width, 4, 1, f); fwrite(&d.Height, 4, 1, f); for (UINT y = 0; y < d.Height; ++y) fwrite((char*)m.pData + y * m.RowPitch, 4, d.Width, f); fclose(f); }
    g.context->Unmap(s.Get(), 0);
}
int main(int argc, char** argv) {
    if (argc < 4) return 2;
    Gpu gpu; const bool discrete = argc > 4 && !strcmp(argv[4], "discrete");
    if (FAILED(gpu.Create(discrete))) return 1;
    DogAsset dog; std::string err; std::wstring path(argv[1], argv[1] + strlen(argv[1]));
    if (!dog.Load(path, err)) { printf("load: %s\n", err.c_str()); return 1; }
    Renderer r; HRESULT hr = r.Create(gpu); if (SUCCEEDED(hr)) hr = r.SetDog(dog); if (FAILED(hr)) { printf("renderer 0x%08lX\n", hr); return 1; }
    const float ppm = float(atof(argv[3]));
    // Close-ups are framed on the head, whatever the breed's size.
    const Vec3 h = dog.rest[dog.Find("head")], e = dog.rest[dog.Find("eye_L")]; const float u = (e.x - h.x) * 1.55f, m = h.x + (e.x - h.x) * 1.25f, z = e.z;
    struct View { const char* name; float yaw; float l, r, b, t, scale; Quality q; } views[] = {
        {"side", 0, -.80f, .80f, -.12f, .95f, 1, {}}, {"three", -.75f, -.75f, .75f, -.15f, .95f, 1, {}}, {"front", -1.45f, -.45f, .45f, -.15f, .95f, 1, {}},
        {"face", -.85f, 0, 0, 0, 0, 0, {1, 2, 2048, true}}, {"facefront", -1.5f, 0, 0, 0, 0, 0, {1, 2, 2048, true}}, {"faceside", 0, 0, 0, 0, 0, 0, {1, 2, 2048, true}}};
    for (auto& v : views) if (v.scale == 0) { const float x = m * std::cos(v.yaw); v.l = x - u; v.r = x + u; v.b = z - u; v.t = z + u; v.scale = 800 / (2 * u * ppm); }
    printf("%ls\n", gpu.adapterName.c_str());
    for (auto& v : views) {
        std::vector<BoneMatrix> b(dog.rest.size()); const Quat y = Quat::Axis({0, 0, 1}, v.yaw);
        for (auto& m : b) m = MakeBone(y, {}, {});
        FrameInput in; in.bones = b.data(); in.boneCount = int(b.size()); in.left = v.l; in.right = v.r; in.bottom = v.b; in.top = v.t; in.pixelsPerMetre = ppm * v.scale; in.quality = v.q;
        const char* feet[] = {"foot_f_L", "foot_f_R", "foot_h_L", "foot_h_R"}; for (int i = 0; i < 4; ++i) { int k = dog.Find(feet[i]); if (k >= 0) in.feet[i] = y.Rotate(dog.rest[k]); }
        if (FAILED(hr = r.Render(in))) { printf("render 0x%08lX\n", hr); return 1; }
        Save(gpu, r.image(), std::string(argv[2]) + v.name + ".raw");
    }
    struct Profile { const char* name; Quality q; } profiles[] = {{"battery", {.22f, 1, 512, false}}, {"balanced", {.45f, 1.25f, 1024, false}}, {"high", {.75f, 1.5f, 1024, true}}, {"ultra", {1, 2, 2048, true}}};
    std::vector<BoneMatrix> b(dog.rest.size()); for (auto& m : b) m = MakeBone(Quat::Axis({0, 0, 1}, -.4f), {}, {});
    FrameInput in; in.bones = b.data(); in.boneCount = int(b.size()); in.left = -.8f; in.right = .8f; in.bottom = -.12f; in.top = .95f; in.pixelsPerMetre = ppm;
    ComPtr<ID3D11Query> dj, t0, t1; D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; gpu.device->CreateQuery(&q, &dj); q.Query = D3D11_QUERY_TIMESTAMP; gpu.device->CreateQuery(&q, &t0); gpu.device->CreateQuery(&q, &t1);
    for (auto& p : profiles) {
        in.quality = p.q; for (int i = 0; i < 8; ++i) r.Render(in);
        const int n = 40; gpu.context->Begin(dj.Get()); gpu.context->End(t0.Get()); for (int i = 0; i < n; ++i) { in.time = i * .03f; r.Render(in); } gpu.context->End(t1.Get()); gpu.context->End(dj.Get());
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dd; UINT64 a, z; while (gpu.context->GetData(dj.Get(), &dd, sizeof dd, 0) != S_OK) Sleep(1);
        while (gpu.context->GetData(t0.Get(), &a, 8, 0) != S_OK) Sleep(1);
        while (gpu.context->GetData(t1.Get(), &z, 8, 0) != S_OK) Sleep(1);
        printf("  %-9s %6.2f ms per frame at %ux%u%s\n", p.name, 1000.0 * double(z - a) / double(dd.Frequency) / n, r.width(), r.height(), dd.Disjoint ? " (unreliable)" : "");
    }
    return 0;
}
