#include "render/Renderer.h"
#include <dxgi1_3.h>
#include "SkinFurCS.h"
#include "FurVS.h"
#include "FurShadowVS.h"
#include "FurPS.h"
#include "MeshVS.h"
#include "MeshShadowVS.h"
#include "MeshPS.h"
#include "FloorVS.h"
#include "FloorPS.h"
#include "FullVS.h"
#include "DownPS.h"
#include <cstring>

namespace dog {
#define TRY(x) do { const HRESULT hr_ = (x); if (FAILED(hr_)) return hr_; } while (0)
namespace {
struct FrameCB {
    float viewProj[4][4], lightProj[4][4];
    float eye[4], keyDir[4], keyCol[4], skyCol[4], groundCol[4], rimDir[4], fur[4], misc[4], feet[4][4], blobs[12][4], tint[4];
};
struct GroomCB { float lo[4], size[4]; UINT count[4]; };
constexpr int kMaxBones = kFirstSnowBone + kSnowSlots + kWetBones;
constexpr float kDistance = 5.0f, kEyeHeight = 1.15f;   // a long lens, slightly above the dog
}

HRESULT Renderer::Buffer(const void* data, UINT bytes, UINT stride, UINT bind, UINT misc, ComPtr<ID3D11Buffer>& out) {
    D3D11_BUFFER_DESC d{(bytes + 15) & ~15u, data ? D3D11_USAGE_IMMUTABLE : bind & D3D11_BIND_UNORDERED_ACCESS ? D3D11_USAGE_DEFAULT : D3D11_USAGE_DYNAMIC, bind, 0, misc, stride};
    if (d.Usage == D3D11_USAGE_DYNAMIC) d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (data) d.ByteWidth = bytes;
    if (misc & D3D11_RESOURCE_MISC_BUFFER_STRUCTURED) d.ByteWidth = bytes;
    D3D11_SUBRESOURCE_DATA s{data, 0, 0};
    return gpu_->device->CreateBuffer(&d, data ? &s : nullptr, out.ReleaseAndGetAddressOf());
}

// For data that changes every frame. UpdateSubresource looks simpler, but Intel's driver keeps every copy it is given:
// about 2.7 KB a frame, which could reach half a gigabyte an hour at 60 frames a second.
void Renderer::Upload(ID3D11Buffer* b, const void* data, size_t bytes) {
    D3D11_MAPPED_SUBRESOURCE m; if (SUCCEEDED(gpu_->context->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, data, bytes); gpu_->context->Unmap(b, 0); }
}

HRESULT Renderer::Create(Gpu& gpu) {
    *this = Renderer(); gpu_ = &gpu; auto* d = gpu.device.Get();
#define VS(n, m) TRY(d->CreateVertexShader(g_##n, sizeof g_##n, nullptr, &m))
#define PS(n, m) TRY(d->CreatePixelShader(g_##n, sizeof g_##n, nullptr, &m))
    TRY(d->CreateComputeShader(g_SkinFurCS, sizeof g_SkinFurCS, nullptr, &skinCS_));
    VS(FurVS, furVS_); VS(FurShadowVS, furShadowVS_); VS(MeshVS, meshVS_); VS(MeshShadowVS, meshShadowVS_); VS(FloorVS, floorVS_); VS(FullVS, fullVS_);
    PS(FurPS, furPS_); PS(MeshPS, meshPS_); PS(FloorPS, floorPS_); PS(DownPS, downPS_);
    const D3D11_INPUT_ELEMENT_DESC il[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0}, {"BONES", 0, DXGI_FORMAT_R32_UINT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"WEIGHTS", 0, DXGI_FORMAT_R32_UINT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0}};
    TRY(d->CreateInputLayout(il, 5, g_MeshVS, sizeof g_MeshVS, &layout_));
    TRY(Buffer(nullptr, sizeof(FrameCB), 0, D3D11_BIND_CONSTANT_BUFFER, 0, frameCB_));
    TRY(Buffer(nullptr, sizeof(GroomCB), 0, D3D11_BIND_CONSTANT_BUFFER, 0, groomCB_));
    TRY(Buffer(nullptr, 32, 0, D3D11_BIND_CONSTANT_BUFFER, 0, downCB_));
    std::vector<Vertex> pv; std::vector<uint32_t> pi; BuildProps(pv, pi, ranges_);
    TRY(Buffer(pv.data(), UINT(pv.size() * sizeof(Vertex)), 0, D3D11_BIND_VERTEX_BUFFER, 0, propVB_)); TRY(Buffer(pi.data(), UINT(pi.size() * 4), 0, D3D11_BIND_INDEX_BUFFER, 0, propIB_));
    TRY(Buffer(nullptr, kMaxBones * sizeof(BoneMatrix), sizeof(BoneMatrix), D3D11_BIND_SHADER_RESOURCE, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, bones_));
    TRY(d->CreateShaderResourceView(bones_.Get(), nullptr, &bonesV_));
    D3D11_RASTERIZER_DESC r{D3D11_FILL_SOLID, D3D11_CULL_NONE, FALSE, 0, 0, 0, TRUE, FALSE, TRUE, FALSE};
    TRY(d->CreateRasterizerState(&r, &raster_));
    r.MultisampleEnable = FALSE; r.DepthBias = 200; r.SlopeScaledDepthBias = 1.5f;
    TRY(d->CreateRasterizerState(&r, &rasterShadow_));
    D3D11_BLEND_DESC b{}; b.RenderTarget[0] = {TRUE, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD, 15};
    TRY(d->CreateBlendState(&b, &over_));
    D3D11_DEPTH_STENCIL_DESC z{}; z.DepthEnable = TRUE; z.DepthFunc = D3D11_COMPARISON_LESS_EQUAL; z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    TRY(d->CreateDepthStencilState(&z, &depthOn_));
    z.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; TRY(d->CreateDepthStencilState(&z, &depthRead_));
    D3D11_SAMPLER_DESC s{}; s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_BORDER; s.MaxLOD = 1;
    s.BorderColor[0] = 1; TRY(d->CreateSamplerState(&s, &linear_));   // outside the shadow map counts as lit
    s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; TRY(d->CreateSamplerState(&s, &clamped_));
    for (auto& t : timer_) { D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT, 0}; TRY(d->CreateQuery(&q, &t.span)); q.Query = D3D11_QUERY_TIMESTAMP; TRY(d->CreateQuery(&q, &t.begin)); TRY(d->CreateQuery(&q, &t.end)); }
    return S_OK;
}

// Drivers keep released images and buffers for reuse, which can add hundreds of megabytes over a day. This hands them back.
void Renderer::GiveBack() {
    auto* c = gpu_->context.Get(); ID3D11ShaderResourceView* none[8] = {}; ID3D11UnorderedAccessView* noU[2] = {}; ID3D11Buffer* noB = nullptr; const UINT zero = 0;
    c->OMSetRenderTargets(0, nullptr, nullptr); c->PSSetShaderResources(0, 8, none); c->VSSetShaderResources(0, 8, none); c->CSSetShaderResources(0, 8, none); c->CSSetUnorderedAccessViews(0, 2, noU, nullptr);
    c->IASetVertexBuffers(0, 1, &noB, &zero, &zero); c->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0); c->Flush();
    ComPtr<IDXGIDevice3> x; if (SUCCEEDED(gpu_->device.As(&x))) x->Trim();
}
HRESULT Renderer::SetDog(const DogAsset& a) {
    auto* d = gpu_->device.Get();
    vb_.Reset(); ib_.Reset(); strands_.Reset(); strandsV_.Reset(); points8_.Reset(); pointsV_.Reset(); skinned_.Reset(); skinnedV_.Reset(); skinnedU_.Reset(); furIB_[0].Reset(); furIB_[1].Reset(); GiveBack();
    strandCount_ = UINT(a.strands.size()); points_ = a.pointsPerStrand; indexCount_ = UINT(a.indices.size());
    TRY(Buffer(a.vertices.data(), UINT(a.vertices.size() * sizeof(Vertex)), 0, D3D11_BIND_VERTEX_BUFFER, 0, vb_));
    TRY(Buffer(a.indices.data(), indexCount_ * 4, 0, D3D11_BIND_INDEX_BUFFER, 0, ib_));
    TRY(Buffer(a.strands.data(), strandCount_ * sizeof(Strand), sizeof(Strand), D3D11_BIND_SHADER_RESOURCE, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, strands_));
    TRY(d->CreateShaderResourceView(strands_.Get(), nullptr, strandsV_.ReleaseAndGetAddressOf()));
    std::vector<uint16_t> pts = a.points; pts.resize((pts.size() + 9) & ~size_t(7));
    TRY(Buffer(pts.data(), UINT(pts.size() * 2), 0, D3D11_BIND_SHADER_RESOURCE, D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS, points8_));
    D3D11_SHADER_RESOURCE_VIEW_DESC sv{}; sv.Format = DXGI_FORMAT_R32_TYPELESS; sv.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
    sv.BufferEx = {0, UINT(pts.size() / 2), D3D11_BUFFEREX_SRV_FLAG_RAW};
    TRY(d->CreateShaderResourceView(points8_.Get(), &sv, pointsV_.ReleaseAndGetAddressOf()));
    TRY(Buffer(nullptr, strandCount_ * points_ * 16, 16, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, skinned_));
    TRY(d->CreateShaderResourceView(skinned_.Get(), nullptr, skinnedV_.ReleaseAndGetAddressOf()));
    TRY(d->CreateUnorderedAccessView(skinned_.Get(), nullptr, skinnedU_.ReleaseAndGetAddressOf()));
    for (int lod = 0; lod < 2; ++lod) {   // triangle strips, using every point or about half of them
        std::vector<UINT> keep; for (UINT i = 0; i < points_; ++i) if (!lod || i == 0 || i == points_ - 1 || i % 2 == 0) keep.push_back(i);
        if (lod && keep.size() > 2 && keep[keep.size() - 2] == points_ - 2) keep.erase(keep.end() - 2);
        std::vector<UINT> ix; ix.reserve(size_t(strandCount_) * (keep.size() * 2 + 1));
        for (UINT s = 0; s < strandCount_; ++s) { for (UINT k : keep) { ix.push_back((s * points_ + k) * 2); ix.push_back((s * points_ + k) * 2 + 1); } ix.push_back(~0u); }
        furStride_[lod] = UINT(keep.size() * 2 + 1);
        TRY(Buffer(ix.data(), UINT(ix.size() * 4), 0, D3D11_BIND_INDEX_BUFFER, 0, furIB_[lod]));
    }
    GroomCB g{{a.boxMin.x, a.boxMin.y, a.boxMin.z, 0}, {a.boxSize.x, a.boxSize.y, a.boxSize.z, 0}, {strandCount_, points_, 0, 0}};
    boxMin_ = a.boxMin; boxSize_ = a.boxSize;
    Upload(groomCB_.Get(), &g, sizeof g);
    return S_OK;
}

HRESULT Renderer::Targets(UINT w, UINT h, float ss, int shadow) {
    auto* d = gpu_->device.Get();
    if (shadow != shadowSize_) {
        D3D11_TEXTURE2D_DESC t{UINT(shadow), UINT(shadow), 1, 1, DXGI_FORMAT_R32_TYPELESS, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE, 0, 0};
        ComPtr<ID3D11Texture2D> tex; TRY(d->CreateTexture2D(&t, nullptr, &tex));
        CD3D11_DEPTH_STENCIL_VIEW_DESC dv(D3D11_DSV_DIMENSION_TEXTURE2D, DXGI_FORMAT_D32_FLOAT); CD3D11_SHADER_RESOURCE_VIEW_DESC rv(D3D11_SRV_DIMENSION_TEXTURE2D, DXGI_FORMAT_R32_FLOAT);
        TRY(d->CreateDepthStencilView(tex.Get(), &dv, shadowT_.ReleaseAndGetAddressOf())); TRY(d->CreateShaderResourceView(tex.Get(), &rv, shadowV_.ReleaseAndGetAddressOf()));
        shadowSize_ = shadow;
    }
    const UINT sw = UINT(std::lround(w * ss)), sh = UINT(std::lround(h * ss));
    if (w == w_ && h == h_ && sw == sw_ && sh == sh_) return S_OK;
    w_ = h_ = 0; msaa_.Reset(); msaaT_.Reset(); depthT_.Reset(); scene_.Reset(); sceneV_.Reset(); final_.Reset(); finalT_.Reset(); GiveBack();   // let go before asking for more
    D3D11_TEXTURE2D_DESC t{sw, sh, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {4, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0};
    TRY(d->CreateTexture2D(&t, nullptr, msaa_.ReleaseAndGetAddressOf())); TRY(d->CreateRenderTargetView(msaa_.Get(), nullptr, msaaT_.ReleaseAndGetAddressOf()));
    t.Format = DXGI_FORMAT_D32_FLOAT; t.BindFlags = D3D11_BIND_DEPTH_STENCIL; ComPtr<ID3D11Texture2D> z;
    TRY(d->CreateTexture2D(&t, nullptr, &z)); TRY(d->CreateDepthStencilView(z.Get(), nullptr, depthT_.ReleaseAndGetAddressOf()));
    t.Format = DXGI_FORMAT_B8G8R8A8_UNORM; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    TRY(d->CreateTexture2D(&t, nullptr, scene_.ReleaseAndGetAddressOf())); TRY(d->CreateShaderResourceView(scene_.Get(), nullptr, sceneV_.ReleaseAndGetAddressOf()));
    t.Width = w; t.Height = h; t.BindFlags = D3D11_BIND_RENDER_TARGET;
    TRY(d->CreateTexture2D(&t, nullptr, final_.ReleaseAndGetAddressOf())); TRY(d->CreateRenderTargetView(final_.Get(), nullptr, finalT_.ReleaseAndGetAddressOf()));
    w_ = w; h_ = h; sw_ = sw; sh_ = sh;
    return S_OK;
}

HRESULT Renderer::Render(const FrameInput& in) {
    auto* c = gpu_->context.Get(); const Quality& q = in.quality;
    const UINT w = UINT(std::lround((in.right - in.left) * in.pixelsPerMetre)), h = UINT(std::lround((in.top - in.bottom) * in.pixelsPerMetre));
    if (!w || !h || w > 4096 || h > 4096 || !strandCount_ || in.boneCount > kMaxBones) return E_INVALIDARG;
    TRY(Targets(w, h, q.supersample, q.shadowSize));

    Timer* timer = nullptr;   // timings arrive a few frames late, without ever waiting for the GPU
    for (auto& t : timer_) {
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT s; UINT64 a = 0, b = 0; constexpr UINT nf = D3D11_ASYNC_GETDATA_DONOTFLUSH;
        if (t.busy && c->GetData(t.span.Get(), &s, sizeof s, nf) == S_OK && c->GetData(t.begin.Get(), &a, 8, nf) == S_OK && c->GetData(t.end.Get(), &b, 8, nf) == S_OK) { t.busy = false; if (!s.Disjoint && b > a) { const float ms = float(1000.0 * double(b - a) / double(s.Frequency)); if (ms < 200) gpuMs_ = gpuMs_ > 0 ? Lerp(gpuMs_, ms, .12f) : ms; } }
        if (!t.busy) timer = &t;
    }
    if (timer) { c->Begin(timer->span.Get()); c->End(timer->begin.Get()); }

    FrameCB f{};
    // Shifted lens: depth 0 maps exactly to screen pixels, and upright things stay upright.
    const float ex = in.center.x, n = kDistance - 2, fz = kDistance + 2, sx = 2 / (in.right - in.left), sz = 2 / (in.top - in.bottom);
    const float mx = (in.right + in.left) / 2, mz = (in.top + in.bottom) / 2, zf = fz / (fz - n);
    const float vp[4][4] = {{sx * kDistance, sx * (ex - mx), 0, -ex * sx * kDistance + kDistance * sx * (ex - mx)},
                            {0, sz * (kEyeHeight - mz), sz * kDistance, -kEyeHeight * sz * kDistance + kDistance * sz * (kEyeHeight - mz)},
                            {0, zf, 0, zf * kDistance - zf * n}, {0, 1, 0, kDistance}};
    memcpy(f.viewProj, vp, sizeof vp);
    const Vec3 key = Normalize(Vec3{-.48f, -.62f, 1.0f}), side = Normalize(Cross(key, {0, 0, 1})), up = Cross(side, key), at = in.center + Vec3{0, 0, .34f};
    const float half = 1 / .95f, range = 1 / 2.6f;
    const float lp[4][4] = {{side.x * half, side.y * half, side.z * half, -Dot(side, at) * half}, {up.x * half, up.y * half, up.z * half, -Dot(up, at) * half},
                            {-key.x * range, -key.y * range, -key.z * range, Dot(key, at) * range + .5f}, {0, 0, 0, 1}};
    memcpy(f.lightProj, lp, sizeof lp);
    auto set = [](float* d, float x, float y, float z, float a) { d[0] = x; d[1] = y; d[2] = z; d[3] = a; };
    const Vec3 rim = Normalize(Vec3{.55f, .75f, .45f});
    set(f.eye, ex, -kDistance, kEyeHeight, in.time); set(f.keyDir, key.x, key.y, key.z, std::min(in.center.z, 0.f)); set(f.keyCol, 2.35f, 2.20f, 1.98f, 0);
    set(f.skyCol, .62f, .68f, .78f, 0); set(f.groundCol, .30f, .27f, .24f, 0); set(f.rimDir, rim.x, rim.y, rim.z, 1.5f);
    const float share = std::clamp(q.furShare, .05f, 1.f);
    set(f.fur, .00052f * std::pow(share, -.55f), .62f / q.supersample, in.pixelsPerMetre, float(points_));
    set(f.misc, float(q.shadowSize), in.floorShadow, in.ripple, in.wind);
    for (int i = 0; i < 12; ++i) set(f.blobs[i], in.blobs[i].x, in.blobs[i].y, in.blobs[i].radius, in.blobs[i].strength);
    set(f.tint, in.tint[0], in.tint[1], in.tint[2], in.tint[3]);
    for (int i = 0; i < 4; ++i) set(f.feet[i], in.feet[i].x, in.feet[i].y, in.feet[i].z, in.footHeight[i]);
    Upload(frameCB_.Get(), &f, sizeof f);
    GroomCB g{{boxMin_.x, boxMin_.y, boxMin_.z, in.center.x}, {boxSize_.x, boxSize_.y, boxSize_.z, in.center.y}, {UINT(strandCount_ * share), points_, 0, 0}};
    Upload(groomCB_.Get(), &g, sizeof g);
    Upload(bones_.Get(), in.bones, size_t(in.boneCount) * sizeof(BoneMatrix));

    ID3D11Buffer* cb[] = {frameCB_.Get(), groomCB_.Get(), downCB_.Get()};
    ID3D11ShaderResourceView* none[6] = {};
    c->VSSetConstantBuffers(0, 3, cb); c->PSSetConstantBuffers(0, 3, cb); c->CSSetConstantBuffers(0, 3, cb);
    // Move the fur once; the shadow and colour passes both reuse it.
    ID3D11ShaderResourceView* cs[] = {bonesV_.Get(), strandsV_.Get(), pointsV_.Get()};
    c->VSSetShaderResources(0, 6, none); c->PSSetShaderResources(0, 6, none);
    c->CSSetShaderResources(0, 3, cs); c->CSSetUnorderedAccessViews(0, 1, skinnedU_.GetAddressOf(), nullptr); c->CSSetShader(skinCS_.Get(), nullptr, 0);
    c->Dispatch((g.count[0] + 63) / 64, 1, 1);
    ID3D11UnorderedAccessView* nou = nullptr; c->CSSetUnorderedAccessViews(0, 1, &nou, nullptr); c->CSSetShaderResources(0, 3, none);

    ID3D11ShaderResourceView* vs[] = {bonesV_.Get(), strandsV_.Get(), nullptr, skinnedV_.Get()};
    c->VSSetShaderResources(0, 4, vs); c->PSSetSamplers(1, 1, linear_.GetAddressOf()); c->PSSetSamplers(2, 1, clamped_.GetAddressOf());
    const UINT stride = sizeof(Vertex), zero = 0;
    auto mesh = [&](ID3D11VertexShader* v, ID3D11PixelShader* p) {
        c->IASetInputLayout(layout_.Get()); c->IASetVertexBuffers(0, 1, vb_.GetAddressOf(), &stride, &zero); c->IASetIndexBuffer(ib_.Get(), DXGI_FORMAT_R32_UINT, 0);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->VSSetShader(v, nullptr, 0); c->PSSetShader(p, nullptr, 0); c->DrawIndexed(indexCount_, 0, 0);
    };
    auto props = [&](ID3D11VertexShader* v, ID3D11PixelShader* p) {
        if (!in.propMask && !in.snow && !in.wet[0] && !in.wet[1] && !in.wet[2] && !std::any_of(in.treats, in.treats + kTreatMeshes, [](int n) { return n > 0; })) return;
        c->IASetInputLayout(layout_.Get()); c->IASetVertexBuffers(0, 1, propVB_.GetAddressOf(), &stride, &zero); c->IASetIndexBuffer(propIB_.Get(), DXGI_FORMAT_R32_UINT, 0);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->VSSetShader(v, nullptr, 0); c->PSSetShader(p, nullptr, 0);
        for (int k = 0; k < kPropMeshes; ++k) if (in.propMask >> k & 1) c->DrawIndexed(ranges_[k].count, ranges_[k].first, 0);
        for (int k = 0; k < kTreatMeshes; ++k) if (in.treats[k] > 0) { const PropRange& g = ranges_[kTreatMesh + k]; c->DrawIndexedInstanced(g.count, UINT(std::min(in.treats[k], kTreatSlots)), g.first, 0, 0); }
        if (in.snow > 0) c->DrawIndexedInstanced(ranges_[kSnowMesh].count, UINT(std::min(in.snow, kSnowSlots)), ranges_[kSnowMesh].first, 0, 0);
        for (int k = 0; k < kWetKinds; ++k) if (in.wet[k] > 0 && (p || k != 1)) c->DrawIndexedInstanced(ranges_[kWetMesh + k].count, UINT(std::min(in.wet[k], kWetSlots[k])), ranges_[kWetMesh + k].first, 0, 0);
    };
    auto fur = [&](ID3D11VertexShader* v, ID3D11PixelShader* p, int lod, UINT count) {
        c->IASetInputLayout(nullptr); c->IASetIndexBuffer(furIB_[lod].Get(), DXGI_FORMAT_R32_UINT, 0); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        c->VSSetShader(v, nullptr, 0); c->PSSetShader(p, nullptr, 0); c->DrawIndexed(furStride_[lod] * count, 0, 0);
    };
    const D3D11_VIEWPORT sv{0, 0, float(q.shadowSize), float(q.shadowSize), 0, 1}, mv{0, 0, float(sw_), float(sh_), 0, 1}, fv{0, 0, float(w_), float(h_), 0, 1};
    c->RSSetViewports(1, &sv); c->RSSetState(rasterShadow_.Get()); c->OMSetRenderTargets(0, nullptr, shadowT_.Get()); c->OMSetDepthStencilState(depthOn_.Get(), 0);
    c->ClearDepthStencilView(shadowT_.Get(), D3D11_CLEAR_DEPTH, 1, 0);
    mesh(meshShadowVS_.Get(), nullptr); props(meshShadowVS_.Get(), nullptr); fur(furShadowVS_.Get(), nullptr, 1, g.count[0] / 3);

    const float clear[4] = {};
    c->RSSetViewports(1, &mv); c->RSSetState(raster_.Get()); c->OMSetRenderTargets(1, msaaT_.GetAddressOf(), depthT_.Get());
    c->ClearRenderTargetView(msaaT_.Get(), clear); c->ClearDepthStencilView(depthT_.Get(), D3D11_CLEAR_DEPTH, 1, 0);
    c->PSSetShaderResources(4, 1, shadowV_.GetAddressOf());
    if (in.floorShadow > 0) {
        c->OMSetBlendState(over_.Get(), nullptr, ~0u); c->OMSetDepthStencilState(depthRead_.Get(), 0); c->IASetInputLayout(nullptr);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); c->VSSetShader(floorVS_.Get(), nullptr, 0); c->PSSetShader(floorPS_.Get(), nullptr, 0); c->Draw(4, 0);
        c->OMSetBlendState(nullptr, nullptr, ~0u); c->OMSetDepthStencilState(depthOn_.Get(), 0);
    }
    mesh(meshVS_.Get(), meshPS_.Get()); props(meshVS_.Get(), meshPS_.Get());
    fur(furVS_.Get(), furPS_.Get(), q.fineStrands ? 0 : 1, g.count[0]);

    c->ResolveSubresource(scene_.Get(), 0, msaa_.Get(), 0, DXGI_FORMAT_B8G8R8A8_UNORM);
    const float dn[8] = {1.f / w_, 1.f / h_, .25f / w_, .25f / h_, in.mask[0], in.mask[1], in.mask[2], in.mask[3]}; Upload(downCB_.Get(), dn, sizeof dn);
    c->OMSetRenderTargets(1, finalT_.GetAddressOf(), nullptr); c->RSSetViewports(1, &fv); c->PSSetShaderResources(5, 1, sceneV_.GetAddressOf());
    c->IASetInputLayout(nullptr); c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); c->VSSetShader(fullVS_.Get(), nullptr, 0); c->PSSetShader(downPS_.Get(), nullptr, 0); c->Draw(3, 0);
    c->OMSetRenderTargets(0, nullptr, nullptr); c->PSSetShaderResources(0, 6, none);
    if (timer) { c->End(timer->end.Get()); c->End(timer->span.Get()); timer->busy = true; }
    return S_OK;
}
}
