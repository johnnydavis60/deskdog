// Draws every pose, or a gait cycle, for review by eye. posesheet <file.dog> <prefix> <ppm> <poses|walk|trot|run|acts> [yaw] [coat 0-2]
#include "app/Breeds.h"
#include "render/Renderer.h"
#include <cstdio>
#include <cstring>
#include <functional>
using namespace dog;
static void Save(Gpu& g, ID3D11Texture2D* t, const std::string& path) {
    D3D11_TEXTURE2D_DESC d; t->GetDesc(&d); d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> s; g.device->CreateTexture2D(&d, nullptr, &s); g.context->CopyResource(s.Get(), t); D3D11_MAPPED_SUBRESOURCE m; if (FAILED(g.context->Map(s.Get(), 0, D3D11_MAP_READ, 0, &m))) return;
    FILE* f = nullptr; if (!fopen_s(&f, path.c_str(), "wb") && f) { fwrite(&d.Width, 4, 1, f); fwrite(&d.Height, 4, 1, f); for (UINT y = 0; y < d.Height; ++y) fwrite((char*)m.pData + y * m.RowPitch, 4, d.Width, f); fclose(f); } g.context->Unmap(s.Get(), 0);
}
int main(int argc, char** argv) {
    if (argc < 5) return 2;
    Gpu gpu; if (FAILED(gpu.Create(true))) return 1; DogAsset dog; std::string err; if (!dog.Load(std::wstring(argv[1], argv[1] + strlen(argv[1])), err)) { puts(err.c_str()); return 1; }
    Renderer r; if (FAILED(r.Create(gpu)) || FAILED(r.SetDog(dog))) return 1; Animator an; const Breed& breed = BreedOf(std::wstring(argv[1], argv[1] + strlen(argv[1]))); const MotionStyle st = breed.motion; const float ppm = float(atof(argv[3])), yaw = argc > 5 ? float(atof(argv[5])) : -.5f; const float* tint = breed.coats[argc > 6 ? atoi(argv[6]) % 3 : 0].tint;
    const std::string mode = argv[4]; int count = 0;
    auto shot = [&](const MotionInput& in) {
        FrameInput f; std::copy(tint, tint + 4, f.tint); f.bones = an.bones().data(); f.boneCount = int(an.bones().size()); f.center = in.position; f.left = in.position.x - .72f; f.right = in.position.x + .72f; f.bottom = -.14f; f.top = .98f; f.pixelsPerMetre = ppm; f.quality = {.8f, 1.5f, 1024, true};
        for (int i = 0; i < 4; ++i) { f.feet[i] = an.foot(i); f.footHeight[i] = an.footHeight(i); } if (FAILED(r.Render(f))) { puts("render failed"); exit(1); } char n[32]; sprintf_s(n, "%02d.raw", count++); Save(gpu, r.image(), std::string(argv[2]) + n); };
    if (mode == "poses") for (int i = 0; i < int(PoseId::Count); ++i) {
        an.Init(dog, st); MotionInput in; in.heading = yaw; in.pose = MakePose(PoseId(i), st.legScale); in.hasLook = true; in.lookAt = {.3f, -3, .8f}; an.Snap(in); for (int k = 0; k < 90; ++k) an.Update(in, 1 / 60.f); shot(in);
        float deep = 0; for (const Vertex& v : dog.vertices) { const std::string& bn = dog.boneName[v.bone[0]]; if (bn.rfind("foot", 0) == 0 || bn.rfind("tail", 0) == 0) continue; float z = 0; for (int w = 0; w < 4; ++w) { const auto& m = an.bones()[v.bone[w]].r[2]; z += float(v.weight[w]) / 255 * (m[0] * v.pos.x + m[1] * v.pos.y + m[2] * v.pos.z + m[3]); } deep = std::max(deep, -z); }
        if (deep > .02f) printf("SINKS %.0f mm: ", deep * 1000); float low = 1; for (int f = 0; f < 4; ++f) low = std::min(low, an.foot(f).z); printf("%-9s pelvis %.2f chest %.2f head %.2f lowest foot %.3f front paws %.3f %.3f\n", PoseName(PoseId(i)), an.BonePos(an.id().pelvis).z, an.BonePos(an.id().chest).z, an.BonePos(an.id().head).z, low, an.foot(0).z, an.foot(1).z);
    } else if (mode == "acts") {
        std::function<void(MotionInput&)> acts[] = {[](MotionInput& m) { m.pant = 1; }, [](MotionInput& m) { m.wag = 1; m.pant = .6f; }, [](MotionInput& m) { m.shake = 1; }, [](MotionInput& m) { m.pose = MakePose(PoseId::Scratch, 1); m.scratch = 1; }, [](MotionInput& m) { m.pose = MakePose(PoseId::HeadLow, 1); m.lap = 1; },
            [](MotionInput& m) { m.pose = MakePose(PoseId::Sit, 1); m.pose.lids = 1; m.blink = 1; m.wag = 1; }, [](MotionInput& m) { m.pose.headRoll = .45f; m.pose.ears = .8f; }, [](MotionInput& m) { m.air = .22f; m.airPitch = .25f; }, [](MotionInput& m) { m.pose = MakePose(PoseId::Sit, 1); m.pose.jaw = 1; m.pose.lids = .8f; m.pose.headPitch += .25f; m.pose.look = .2f; }};
        for (auto& a : acts) { an.Init(dog, st); MotionInput in; in.heading = yaw; in.hasLook = true; in.lookAt = {.3f, -3, .8f}; a(in); an.Snap(in); for (int k = 0; k < 97; ++k) an.Update(in, 1 / 60.f); shot(in); }
    } else {
        an.Init(dog, st); MotionInput in; in.heading = yaw; in.speed = mode == "walk" ? breed.traits.walk : mode == "trot" ? breed.traits.trot : breed.traits.run; an.Snap(in); float slip = 0; Vec3 was[4]; bool down[4] = {}; const float cyc = mode == "walk" ? .95f : mode == "trot" ? .52f : .42f;
        const int per = 120; int next = 0; for (int k = 0; k < 240; ++k) { const float dt = cyc * 2 / 240; in.position += Quat::Axis({0, 0, 1}, yaw).Rotate({in.speed * dt, 0, 0}); an.Update(in, dt);
            for (int f = 0; f < 4; ++f) { const bool g = an.planted(f); if (k > per && g && down[f]) slip = std::max(slip, Length(an.foot(f) - was[f]) / dt); was[f] = an.foot(f); down[f] = g; } if (k >= per && (k - per) % (per / 8) == 0 && next < 8) { shot(in); ++next; } }
        printf("%s: worst planted-foot slip %.3f m/s at %.2f m/s\n", mode.c_str(), slip, in.speed);
    }
    return 0;
}
