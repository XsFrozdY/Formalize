// Help bubbles: one themed popup window drawn with Direct2D.
#include "Ui/Panel.h"
#include "Core/Trace.h"
#include "Ui/Theme.h"

namespace fz::tooltip {

namespace {
bool g_enabled = true;
HWND g_wnd = nullptr;
ID2D1HwndRenderTarget* g_rt = nullptr;
std::wstring g_title, g_text;
std::string g_pending, g_shown;
POINT g_at{};
DWORD g_lastHide = 0;
const UINT_PTR kTimer = 77;

LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    FZ_TRACE();
    if (m == WM_PAINT) {
        PAINTSTRUCT ps; BeginPaint(h, &ps);
        RECT rc; GetClientRect(h, &rc);
        float s = GetDpiForWindow(h) / 96.f;
        if (!g_rt) {
            D2D1_RENDER_TARGET_PROPERTIES p = D2D1::RenderTargetProperties();
            p.dpiX = p.dpiY = 96.f * s;
            gfx::Factory()->CreateHwndRenderTarget(p, D2D1::HwndRenderTargetProperties(h, D2D1::SizeU(rc.right, rc.bottom)), &g_rt);
        } else g_rt->Resize(D2D1::SizeU(rc.right, rc.bottom));
        if (g_rt) {
            g_rt->BeginDraw();
            Gfx g(g_rt);
            const Theme& t = T();
            Rect r{ 0, 0, rc.right / s, rc.bottom / s };
            g.Clear(t.panel2);
            g.DrawRect(r, t.accent, 1.f);
            float y = 7;
            if (!g_title.empty()) { g.Text(g_title, { 10, y, r.r - 10, y + 18 }, 12.5f, t.text, Align::Left, true, false); y += 20; }
            g.Text(g_text, { 10, y, r.r - 10, r.b - 6 }, 12.f, t.muted, Align::Left, false, false, true);
            if (g_rt->EndDraw() == (HRESULT)D2DERR_RECREATE_TARGET) SafeRelease(g_rt);
        }
        EndPaint(h, &ps);
        return 0;
    }
    if (m == WM_TIMER && w == kTimer) {
        KillTimer(h, kTimer);
        if (!g_pending.empty()) {
            g_shown = g_pending;
            // Size the bubble to its text.
            ID2D1Factory1* f = gfx::Factory(); (void)f;
            IDWriteTextLayout* lay = nullptr;
            float width = 280;
            gfx::Write()->CreateTextLayout(g_text.c_str(), (UINT32)g_text.size(), TextFormat(12.f, false, Align::Left, true), width - 20, 1000, &lay);
            float th = 16;
            if (lay) { DWRITE_TEXT_METRICS mt{}; lay->GetMetrics(&mt); th = mt.height; lay->Release(); }
            float hgt = th + 14 + (g_title.empty() ? 0 : 20);
            float s = GetDpiForWindow(h) / 96.f;
            if (s <= 0) s = 1;
            HMONITOR mon = MonitorFromPoint(g_at, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(mon, &mi);
            int W = (int)(width * s), Hh = (int)(hgt * s);
            int x = std::min((int)g_at.x, (int)mi.rcWork.right - W - 4);
            int y = g_at.y + Hh > mi.rcWork.bottom ? g_at.y - Hh - 40 : g_at.y;
            SetWindowPos(h, HWND_TOPMOST, x, y, W, Hh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            InvalidateRect(h, nullptr, FALSE);
        }
        return 0;
    }
    if (m == WM_DPICHANGED) { SafeRelease(g_rt); return 0; }
    return DefWindowProcW(h, m, w, l);
}

void Ensure() {
    FZ_TRACE();
    if (g_wnd) return;
    WNDCLASSEXW wc{ sizeof wc };
    wc.lpfnWndProc = Proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"FormalizeBubble";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
    g_wnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT, L"FormalizeBubble", L"",
                            WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
}
} // namespace

void SetEnabled(bool on) { g_enabled = on; if (!on) Hide(); }
bool Enabled() { return g_enabled; }

void Hover(const std::string& id, const std::wstring& title, const std::wstring& text, POINT at) {
    FZ_TRACE();
    if (!g_enabled) return;
    if (id == g_pending) return;
    Ensure();
    bool quick = !g_shown.empty() || GetTickCount() - g_lastHide < 400;   // moving between buttons
    g_pending = id;
    g_title = title;
    g_text = text;
    g_at = at;
    SetTimer(g_wnd, kTimer, quick ? 1 : 500, nullptr);
}

void Leave(const std::string& id) {
    FZ_TRACE();
    if (id != g_pending) return;
    Hide();
}

void Hide() {
    FZ_TRACE();
    if (!g_wnd) return;
    KillTimer(g_wnd, kTimer);
    if (!g_shown.empty()) g_lastHide = GetTickCount();
    g_pending.clear();
    g_shown.clear();
    ShowWindow(g_wnd, SW_HIDE);
}

} // namespace fz::tooltip
