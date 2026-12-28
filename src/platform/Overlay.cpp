#include "platform/Overlay.h"

namespace dog {
static const wchar_t* kClass = L"DesktopDogOverlay";
static constexpr DWORD kBaseStyle =
    WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;

LRESULT CALLBACK Overlay::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;  // never steal focus from the user's work
    LRESULT r = 0;
    if (self && self->onMessage && self->onMessage(self->user, m, w, l, r)) return r;
    return DefWindowProcW(h, m, w, l);
}

HRESULT Overlay::Create(Gpu& gpu, HMONITOR monitor, bool topmost) {
    Destroy();
    gpu_ = &gpu;
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(monitor, &mi)) return E_INVALIDARG;
    bounds_ = mi.rcMonitor;

    static const ATOM atom = [] {
        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = Proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
        wc.lpszClassName = kClass;
        return RegisterClassExW(&wc);
    }();
    if (!atom) return HRESULT_FROM_WIN32(GetLastError());

    hwnd_ = CreateWindowExW(kBaseStyle | WS_EX_TRANSPARENT | (topmost ? WS_EX_TOPMOST : 0), kClass,
        L"Desktop Dog", WS_POPUP, bounds_.left, bounds_.top, bounds_.right - bounds_.left,
        bounds_.bottom - bounds_.top, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!hwnd_) return HRESULT_FROM_WIN32(GetLastError());
    SetWindowLongPtrW(hwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);

    HRESULT hr = DCompositionCreateDevice(gpu.dxgi.Get(), IID_PPV_ARGS(&comp_));
    if (SUCCEEDED(hr)) hr = comp_->CreateTargetForHwnd(hwnd_, TRUE, &target_);
    if (SUCCEEDED(hr)) hr = comp_->CreateVisual(&visual_);
    if (SUCCEEDED(hr)) hr = target_->SetRoot(visual_.Get());
    if (SUCCEEDED(hr)) hr = comp_->Commit();
    if (FAILED(hr)) { Destroy(); return hr; }
    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    return S_OK;
}

void Overlay::Destroy() {
    surface_.Reset(); visual_.Reset(); target_.Reset(); comp_.Reset();
    if (hwnd_) DestroyWindow(hwnd_);
    hwnd_ = nullptr; surfaceW_ = surfaceH_ = 0; interactive_ = shown_ = false;
}

HRESULT Overlay::Present(ID3D11Texture2D* image, UINT width, UINT height, float x, float y) {
    if (!visual_) return E_NOT_VALID_STATE;
    HRESULT hr = S_OK;
    if (!surface_ || width != surfaceW_ || height != surfaceH_) {
        surface_.Reset();
        hr = comp_->CreateSurface(width, height, DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_ALPHA_MODE_PREMULTIPLIED, &surface_);
        if (FAILED(hr)) return hr;
        surfaceW_ = width; surfaceH_ = height;
        shown_ = false;
    }
    ComPtr<ID3D11Texture2D> dest;
    POINT at{};
    if (FAILED(hr = surface_->BeginDraw(nullptr, IID_PPV_ARGS(&dest), &at))) return hr;
    const D3D11_BOX box{0, 0, 0, width, height, 1};
    gpu_->context->CopySubresourceRegion(dest.Get(), 0, at.x, at.y, 0, image, 0, &box);
    if (FAILED(hr = surface_->EndDraw())) return hr;
    visual_->SetOffsetX(x);
    visual_->SetOffsetY(y);
    if (!shown_) { visual_->SetContent(surface_.Get()); shown_ = true; }
    return comp_->Commit();
}

HRESULT Overlay::Hide() {
    if (!shown_) return S_OK;
    shown_ = false;
    visual_->SetContent(nullptr);
    return comp_->Commit();
}

void Overlay::SetInteractive(bool on) {
    if (on == interactive_ || !hwnd_) return;
    interactive_ = on;
    LONG_PTR s = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, on ? (s & ~WS_EX_TRANSPARENT) : (s | WS_EX_TRANSPARENT));
}

void Overlay::SetTopmost(bool on) {
    if (hwnd_) SetWindowPos(hwnd_, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
}
