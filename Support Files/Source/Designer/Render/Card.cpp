#include "Render/Card.h"
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include <algorithm>

namespace fz::card {

namespace {
ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
std::wstring g_name;
unsigned g_turn = 1;
bool g_asked = false;
int g_losses = 0;

// Direct2D has to be able to draw on a picture of this device (Windows 7 without its update can't).
bool Draws() {
    FZ_TRACE();
    D3D11_TEXTURE2D_DESC d{};
    d.Width = d.Height = 16;
    d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D* t = nullptr;
    IDXGISurface* s = nullptr;
    ID2D1RenderTarget* rt = nullptr;
    const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    bool ok = SUCCEEDED(g_device->CreateTexture2D(&d, nullptr, &t)) && SUCCEEDED(t->QueryInterface(__uuidof(IDXGISurface), (void**)&s)) &&
              SUCCEEDED(gfx::Factory()->CreateDxgiSurfaceRenderTarget(s, &props, &rt)) && rt;
    if (ok) {
        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(0, 0, 0, 0));
        ok = SUCCEEDED(rt->EndDraw());
    }
    SafeRelease(rt);
    SafeRelease(s);
    SafeRelease(t);
    return ok;
}

void Release() {
    if (g_context) { g_context->ClearState(); g_context->Flush(); }
    SafeRelease(g_context);
    SafeRelease(g_device);
}

// The card behind the device: its name, and whether it is one (Windows' own stand-in is the processor).
bool Real() {
    FZ_TRACE();
    IDXGIDevice* dx = nullptr;
    IDXGIAdapter* a = nullptr;
    DXGI_ADAPTER_DESC d{};
    bool ok = SUCCEEDED(g_device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dx)) && SUCCEEDED(dx->GetAdapter(&a)) && SUCCEEDED(a->GetDesc(&d));
    SafeRelease(a);
    SafeRelease(dx);
    g_name = ok ? d.Description : L"";
    return ok && !(d.VendorId == 0x1414 && d.DeviceId == 0x8c);
}
} // namespace

bool On() {
    if (g_device) return true;
    if (g_asked || g_losses > 3) return false;   // (one that keeps failing is left alone)
    FZ_TRACE();
    g_asked = true;
    wchar_t no[4] = {};
    if (GetEnvironmentVariableW(L"FZ_NO_CARD", no, 4) && no[0] == L'1') return false;
    if (!gfx::Factory() || !gfx::Wic()) return false;   // the drawing of Windows XP and Vista
    const HMODULE m = LoadLibraryW(L"d3d11.dll");
    const auto make = m ? (PFN_D3D11_CREATE_DEVICE)(void*)GetProcAddress(m, "D3D11CreateDevice") : nullptr;
    if (!make) return false;
    const D3D_FEATURE_LEVEL want = D3D_FEATURE_LEVEL_11_0;
    D3D_FEATURE_LEVEL got{};
    if (FAILED(make(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED, &want, 1, D3D11_SDK_VERSION, &g_device, &got, &g_context)) ||
        !Real() || !Draws()) Release();
    return g_device != nullptr;
}

unsigned Turn() { return g_turn; }

void Lost() {
    if (!g_device) return;
    FZ_TRACE();
    ++g_turn;
    ++g_losses;
    Release();
    g_asked = false;
}

std::wstring Name() { return g_device ? g_name : L""; }
ID3D11Device* Device() { return g_device; }
ID3D11DeviceContext* Context() { return g_context; }
void End() { FZ_TRACE(); ++g_turn; Release(); g_asked = true; }

Window* Window::Make(HWND hwnd, float dpi) {
    FZ_TRACE();
    if (!On()) return nullptr;
    IDXGIDevice* dx = nullptr;
    IDXGIAdapter* a = nullptr;
    IDXGIFactory* f = nullptr;
    Window* w = new Window;
    w->hwnd_ = hwnd;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    DXGI_SWAP_CHAIN_DESC d{};
    d.BufferDesc.Width = (UINT)std::max(1L, rc.right);
    d.BufferDesc.Height = (UINT)std::max(1L, rc.bottom);
    d.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 1;
    d.OutputWindow = hwnd;
    d.Windowed = TRUE;
    d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const bool ok = SUCCEEDED(g_device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dx)) && SUCCEEDED(dx->GetAdapter(&a)) &&
                    SUCCEEDED(a->GetParent(__uuidof(IDXGIFactory), (void**)&f)) && SUCCEEDED(f->CreateSwapChain(g_device, &d, &w->chain_));
    if (ok) f->MakeWindowAssociation(hwnd, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
    SafeRelease(f);
    SafeRelease(a);
    SafeRelease(dx);
    if (ok && w->Open(dpi)) return w;
    delete w;
    return nullptr;
}

Window::~Window() {
    SafeRelease(rt_);
    SafeRelease(chain_);
}

bool Window::Open(float dpi) {
    FZ_TRACE();
    IDXGISurface* s = nullptr;
    const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), dpi, dpi);
    const bool ok = SUCCEEDED(chain_->GetBuffer(0, __uuidof(IDXGISurface), (void**)&s)) && SUCCEEDED(gfx::Factory()->CreateDxgiSurfaceRenderTarget(s, &props, &rt_));
    SafeRelease(s);
    return ok && rt_;
}

bool Window::Resize(UINT w, UINT h, float dpi) {
    FZ_TRACE();
    SafeRelease(rt_);
    return SUCCEEDED(chain_->ResizeBuffers(0, std::max(1u, w), std::max(1u, h), DXGI_FORMAT_UNKNOWN, 0)) && Open(dpi);
}

bool Window::Show(bool paced) {
    FZ_TRACE();
    // One window waits for the screen's next picture, the one that plays; were every panel to wait, they would wait for each other.
    static HWND waits = nullptr;
    static ULONGLONG since = 0;
    const ULONGLONG now = GetTickCount64();
    const bool wait = paced && (waits == hwnd_ || now - since > 100);
    if (wait) { waits = hwnd_; since = now; }
    const HRESULT hr = chain_->Present(wait ? 1 : 0, 0);
    return hr != DXGI_ERROR_DEVICE_REMOVED && hr != DXGI_ERROR_DEVICE_RESET && hr != DXGI_ERROR_DEVICE_HUNG && hr != DXGI_ERROR_DRIVER_INTERNAL_ERROR;
}

} // namespace fz::card
