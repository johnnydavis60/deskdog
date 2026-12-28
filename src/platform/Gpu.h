#pragma once
#include <windows.h>
#include <d3d11_1.h>
#include <dxgi1_3.h>
#include <wrl/client.h>
#include <string>

namespace dog {
using Microsoft::WRL::ComPtr;

// Owns the Direct3D device shared by the renderer and the overlay windows.
class Gpu {
public:
    // preferDiscrete=false uses the adapter that drives the desktop. That avoids
    // waking a laptop's discrete GPU and copying frames between adapters.
    HRESULT Create(bool preferDiscrete);
    bool Lost() const { return !device || FAILED(device->GetDeviceRemovedReason()); }

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGIDevice> dxgi;
    std::wstring adapterName;
};
}
