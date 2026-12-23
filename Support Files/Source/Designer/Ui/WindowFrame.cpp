#include "Ui/WindowFrame.h"
#include "Ui/Theme.h"
#include "Core/Trace.h"
#include <dwmapi.h>

namespace fz::frame {
namespace {
HHOOK g_hook = nullptr;
const wchar_t* kStamp = L"FormalizeFrame";

COLORREF Ref(const Color& c) {
    auto b = [](float v) { return (BYTE)(v < 0 ? 0 : v > 1 ? 255 : (int)(v * 255.f + 0.5f)); };
    return RGB(b(c.r), b(c.g), b(c.b));
}
float Luma(const Color& c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }

LRESULT CALLBACK CbtProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HCBT_ACTIVATE) Apply((HWND)wp);
    return CallNextHookEx(g_hook, code, wp, lp);
}
BOOL CALLBACK EachWindow(HWND h, LPARAM) { RemovePropW(h, kStamp); Apply(h); return TRUE; }
} // namespace

bool IsDark() { return Luma(T().header) < 0.5f; }

bool Applied(HWND h) { return h && GetPropW(h, kStamp) == (HANDLE)(ULONG_PTR)(Ref(T().header) + 1); }

void Apply(HWND h) {
    FZ_TRACE();
    if (!h || !IsWindow(h)) return;
    const LONG_PTR style = GetWindowLongPtrW(h, GWL_STYLE);
    if ((style & WS_CHILD) || (style & WS_CAPTION) != WS_CAPTION) return;
    // once per theme (the stamp is the theme's header colour)
    const COLORREF header = Ref(T().header);
    const HANDLE stamp = (HANDLE)(ULONG_PTR)(header + 1);
    if (GetPropW(h, kStamp) == stamp) return;
    SetPropW(h, kStamp, stamp);
    BOOL dark = IsDark() ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(h, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark)))
        DwmSetWindowAttribute(h, 19 /* the same, Windows 10 before 20H1 */, &dark, sizeof dark);
    // the frame is drawn again with the new colours
    if (IsWindowVisible(h)) {
        const bool active = GetActiveWindow() == h;
        SendMessageW(h, WM_NCACTIVATE, active ? FALSE : TRUE, 0);
        SendMessageW(h, WM_NCACTIVATE, active ? TRUE : FALSE, 0);
        SetWindowPos(h, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void ApplyAll() {
    FZ_TRACE();
    EnumThreadWindows(GetCurrentThreadId(), EachWindow, 0);
}

void Install() {
    FZ_TRACE();
    if (!g_hook) g_hook = SetWindowsHookExW(WH_CBT, CbtProc, nullptr, GetCurrentThreadId());
}

} // namespace fz::frame
