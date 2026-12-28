#pragma once
#include "platform/Gpu.h"
#include <dcomp.h>

namespace dog {
// A transparent, click-through window covering one monitor. Images are placed on
// it as composition surfaces, so only the area being drawn costs anything.
class Overlay {
public:
    ~Overlay() { Destroy(); }
    HRESULT Create(Gpu& gpu, HMONITOR monitor, bool topmost);
    void Destroy();

    // Shows a premultiplied BGRA8 texture with its top-left at (x, y), in physical
    // pixels relative to the monitor. Pixels and position reach the screen together.
    HRESULT Present(ID3D11Texture2D* image, UINT width, UINT height, float x, float y);
    HRESULT Hide();

    // While interactive, the window takes mouse input; otherwise clicks pass through.
    void SetInteractive(bool on);
    void SetTopmost(bool on);

    HWND hwnd() const { return hwnd_; }
    RECT bounds() const { return bounds_; }

    // Receives mouse and touch messages while interactive. Return true if handled.
    using MessageFn = bool (*)(void* user, UINT msg, WPARAM w, LPARAM l, LRESULT& result);
    MessageFn onMessage = nullptr;
    void* user = nullptr;

private:
    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM);
    Gpu* gpu_ = nullptr;
    HWND hwnd_ = nullptr;
    RECT bounds_{};
    bool interactive_ = false, shown_ = false;
    UINT surfaceW_ = 0, surfaceH_ = 0;
    ComPtr<IDCompositionDevice> comp_;
    ComPtr<IDCompositionTarget> target_;
    ComPtr<IDCompositionVisual> visual_;
    ComPtr<IDCompositionSurface> surface_;
};
}
