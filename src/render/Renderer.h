#pragma once
#include "platform/Gpu.h"
#include "render/Props.h"

namespace dog {
struct Quality {
    float furShare = .6f;      // share of the strands drawn
    float supersample = 1.5f;  // per axis, on top of 4x MSAA
    int shadowSize = 1024;
    bool fineStrands = true;   // all points per strand, or half of them
};

struct FrameInput {
    const BoneMatrix* bones = nullptr;
    int boneCount = 0;
    Vec3 center;                           // the dog's position on the floor
    float left = -1, right = 1, bottom = -.2f, top = 1;  // visible area in metres, at depth 0
    float pixelsPerMetre = 500;
    float time = 0, wind = .002f, floorShadow = 1;
    Vec3 feet[4]; float footHeight[4] = {};
    uint32_t propMask = 0;                 // which prop meshes to draw; their bones start at kFirstPropBone
    int treats[kTreatMeshes] = {};         // how many of each treat; their bones start at kFirstTreatBone
    int snow = 0;                          // lumps of snow; their bones start at kFirstSnowBone
    int wet[kWetKinds] = {};               // balloons, drops, scraps; their bones start at kWetBone
    struct Blob { float x, y, radius, strength; } blobs[12] = {};
    float tint[4] = {1, 1, 1, 0}, ripple = 0;
    float mask[4] = {};                    // pixels hidden behind a window: left, top, right, bottom
    Quality quality;
};

class Renderer {
public:
    HRESULT Create(Gpu& gpu);
    HRESULT SetDog(const DogAsset& dog);
    // Draws one frame. The result is premultiplied BGRA8, width() x height().
    HRESULT Render(const FrameInput& in);
    ID3D11Texture2D* image() const { return final_.Get(); }
    UINT width() const { return w_; }
    UINT height() const { return h_; }
    float gpuMs() const { return gpuMs_; }   // smoothed GPU time of recent frames, 0 until known

private:
    void GiveBack(); void Upload(ID3D11Buffer* buffer, const void* data, size_t bytes); HRESULT Targets(UINT w, UINT h, float ss, int shadow);
    HRESULT Buffer(const void* data, UINT bytes, UINT stride, UINT bind, UINT misc, ComPtr<ID3D11Buffer>& out);
    struct Timer { ComPtr<ID3D11Query> span, begin, end; bool busy = false; } timer_[4]; float gpuMs_ = 0;
    Gpu* gpu_ = nullptr;
    UINT w_ = 0, h_ = 0, sw_ = 0, sh_ = 0, indexCount_ = 0, strandCount_ = 0, points_ = 0;
    int shadowSize_ = 0;
    UINT furStride_[2] = {};
    PropRange ranges_[kPropMeshes];
    ComPtr<ID3D11Buffer> propVB_, propIB_;
    Vec3 boxMin_, boxSize_;
    ComPtr<ID3D11ComputeShader> skinCS_;
    ComPtr<ID3D11VertexShader> furVS_, furShadowVS_, meshVS_, meshShadowVS_, floorVS_, fullVS_;
    ComPtr<ID3D11PixelShader> furPS_, meshPS_, floorPS_, downPS_;
    ComPtr<ID3D11InputLayout> layout_;
    ComPtr<ID3D11Buffer> frameCB_, groomCB_, downCB_, bones_, vb_, ib_, strands_, points8_, skinned_, furIB_[2];
    ComPtr<ID3D11ShaderResourceView> bonesV_, strandsV_, pointsV_, skinnedV_, shadowV_, sceneV_;
    ComPtr<ID3D11UnorderedAccessView> skinnedU_;
    ComPtr<ID3D11Texture2D> msaa_, scene_, final_;
    ComPtr<ID3D11RenderTargetView> msaaT_, finalT_;
    ComPtr<ID3D11DepthStencilView> depthT_, shadowT_;
    ComPtr<ID3D11RasterizerState> raster_, rasterShadow_;
    ComPtr<ID3D11BlendState> over_;
    ComPtr<ID3D11DepthStencilState> depthOn_, depthRead_;
    ComPtr<ID3D11SamplerState> linear_, clamped_;
};
}
