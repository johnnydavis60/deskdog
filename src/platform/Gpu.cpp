#include "platform/Gpu.h"
#include <dxgi1_6.h>

namespace dog {
HRESULT Gpu::Create(bool preferDiscrete) {
    device.Reset(); context.Reset(); dxgi.Reset();

    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory6> factory;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        if (preferDiscrete)
            factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));
        else
            factory->EnumAdapters(0, &adapter);  // adapter 0 owns the primary desktop
    }

    const D3D_FEATURE_LEVEL want[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    auto make = [&](IDXGIAdapter* a, D3D_DRIVER_TYPE type) {
        return D3D11CreateDevice(a, type, nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT, want, 2,
            D3D11_SDK_VERSION, &device, nullptr, &context);
    };
    HRESULT hr = make(adapter.Get(), adapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE);
    if (FAILED(hr)) hr = make(nullptr, D3D_DRIVER_TYPE_WARP);
    if (FAILED(hr)) return hr;
    if (FAILED(hr = device.As(&dxgi))) return hr;

    ComPtr<IDXGIAdapter> used;
    DXGI_ADAPTER_DESC desc{};
    if (SUCCEEDED(dxgi->GetAdapter(&used)) && SUCCEEDED(used->GetDesc(&desc))) adapterName = desc.Description;
    return S_OK;
}
}
