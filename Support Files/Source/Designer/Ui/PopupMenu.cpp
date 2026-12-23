#include "Ui/PopupMenu.h"
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include "Ui/Theme.h"
#include <windowsx.h>
#include <algorithm>
#include <memory>

namespace fz {

void AddByPath(std::vector<MenuItem>& into, const std::wstring& path, const std::string& value, bool checked) {
    FZ_TRACE();
    // Split on "/" that has no space on either side.
    std::vector<std::wstring> parts;
    std::wstring cur;
    for (size_t i = 0; i < path.size(); ++i) {
        wchar_t c = path[i];
        bool sep = c == L'/' && !(i > 0 && path[i - 1] == L' ' && i + 1 < path.size() && path[i + 1] == L' ');
        if (sep) { parts.push_back(cur); cur.clear(); } else cur += c;
    }
    parts.push_back(cur);
    std::vector<MenuItem>* level = &into;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        MenuItem* found = nullptr;
        for (auto& m : *level) if (!m.sub.empty() && m.label == parts[i]) { found = &m; break; }
        if (!found) {
            MenuItem m; m.label = parts[i];
            level->push_back(m);
            found = &level->back();
            found->sub.reserve(8);
        }
        if (checked) found->checked = true;
        level = &found->sub;
    }
    MenuItem leaf;
    leaf.label = parts.back();
    leaf.value = value;
    leaf.checked = checked;
    level->push_back(leaf);
}

namespace {

constexpr float kRow = 24.f, kSep = 9.f, kHead = 22.f, kPad = 4.f;

struct MenuLevel {
    HWND hwnd = nullptr;
    const std::vector<MenuItem>* items = nullptr;
    int hover = -1;
    int openSub = -1;
    float scale = 1;
    float scroll = 0;
    float contentH = 0, viewH = 0;
    ID2D1HwndRenderTarget* rt = nullptr;
    std::vector<Rect> rows;    // DIPs, without scroll
};

std::vector<std::unique_ptr<MenuLevel>>* g_levels = nullptr;

float ItemH(const MenuItem& m) { return m.separator ? kSep : m.header ? kHead : kRow; }

void PaintLevel(MenuLevel& L) {
    FZ_TRACE();
    RECT rc; GetClientRect(L.hwnd, &rc);
    if (!L.rt) {
        D2D1_RENDER_TARGET_PROPERTIES p = D2D1::RenderTargetProperties();
        p.dpiX = p.dpiY = 96.f * L.scale;
        gfx::Factory()->CreateHwndRenderTarget(p, D2D1::HwndRenderTargetProperties(L.hwnd, D2D1::SizeU(rc.right, rc.bottom)), &L.rt);
        if (!L.rt) return;
    }
    const Theme& t = T();
    L.rt->BeginDraw();
    {
        Gfx g(L.rt);
        Rect all{ 0, 0, rc.right / L.scale, rc.bottom / L.scale };
        g.Clear(t.panel);
        g.PushClip({ 0, 0, all.r, all.b });
        for (size_t i = 0; i < L.items->size(); ++i) {
            const MenuItem& m = (*L.items)[i];
            Rect r = L.rows[i];
            r.t -= L.scroll; r.b -= L.scroll;
            if (r.b < 0 || r.t > all.b) continue;
            if (m.separator) { g.Line({ r.l + 8, r.Center().y }, { r.r - 8, r.Center().y }, t.border); continue; }
            if (m.header) { g.Text(m.label, { r.l + 10, r.t, r.r - 10, r.b }, 11.5f, t.accentHot, Align::Left, true); continue; }
            bool hot = (int)i == L.hover || (int)i == L.openSub;
            if (hot && m.enabled) g.FillRound({ r.l + 2, r.t + 1, r.r - 2, r.b - 1 }, 3, t.accentDim);
            Color tc = m.enabled ? t.text : t.muted;
            if (m.checked) g.FillCircle({ r.l + 11, r.Center().y }, 3.f, t.accentHot);
            g.Text(m.label, { r.l + 22, r.t, r.r - 28, r.b }, 12.5f, tc);
            if (!m.hint.empty()) g.Text(m.hint, { r.l + 22, r.t, r.r - (m.sub.empty() ? 10 : 24), r.b }, 11.f, t.muted, Align::Right);
            if (!m.sub.empty()) {
                Vec2 c{ r.r - 13, r.Center().y };
                g.Line(c + Vec2(-2, -4), c + Vec2(2, 0), tc, 1.5f);
                g.Line(c + Vec2(2, 0), c + Vec2(-2, 4), tc, 1.5f);
            }
        }
        g.PopClip();
        if (L.contentH > L.viewH + 0.5f) {
            float frac = L.viewH / L.contentH;
            float th = (float)all.b * frac, ty = (float)(L.scroll / L.contentH * all.b);
            g.FillRound({ all.r - 5, ty + 2, all.r - 2, ty + th - 2 }, 1.5f, t.border);
        }
        g.DrawRect(all, t.border);
    }
    if (L.rt->EndDraw() == (HRESULT)D2DERR_RECREATE_TARGET) SafeRelease(L.rt);
}

LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    FZ_TRACE();
    if (m == WM_PAINT && g_levels) {
        PAINTSTRUCT ps; BeginPaint(h, &ps);
        for (auto& L : *g_levels) if (L->hwnd == h) PaintLevel(*L);
        EndPaint(h, &ps);
        return 0;
    }
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProcW(h, m, w, l);
}

void Register() {
    FZ_TRACE();
    static bool done = false;
    if (done) return;
    WNDCLASSEXW wc{ sizeof wc };
    wc.style = CS_DROPSHADOW;
    wc.lpfnWndProc = Proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"FormalizeMenu";
    RegisterClassExW(&wc);
    done = true;
}

// Opens a level next to `anchor` (screen pixels). `side`: true = to the right of anchor.
MenuLevel* Open(HWND owner, const std::vector<MenuItem>& items, const Rect& anchor, bool side, double minWidthPx) {
    FZ_TRACE();
    auto L = std::make_unique<MenuLevel>();
    L->items = &items;
    POINT ap{ (LONG)anchor.l, (LONG)anchor.t };
    HMONITOR mon = MonitorFromPoint(ap, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(mon, &mi);
    UINT dpiX = 96, dpiY = 96;
    using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
    static auto fn = (GetDpiForMonitorFn)(void*)GetProcAddress(LoadLibraryW(L"shcore.dll"), "GetDpiForMonitor");
    if (fn) fn(mon, 0, &dpiX, &dpiY);
    L->scale = dpiX / 96.f;
    // Measure
    float width = 140, y = kPad;
    for (auto& m : items) {
        float tw = 0;
        if (!m.separator) {
            IDWriteTextLayout* lay = nullptr;
            gfx::Write()->CreateTextLayout(m.label.c_str(), (UINT32)m.label.size(), TextFormat(12.5f, m.header, Align::Left, false), 2000, 30, &lay);
            if (lay) { DWRITE_TEXT_METRICS mt{}; lay->GetMetrics(&mt); tw = mt.width; lay->Release(); }
            if (!m.hint.empty()) tw += 30 + 7.f * (float)m.hint.size();
        }
        width = std::max(width, tw + 22 + 36);
        L->rows.push_back({ 0, y, 0, y + ItemH(m) });
        y += ItemH(m);
    }
    y += kPad;
    width = std::max(width, (float)(minWidthPx / L->scale));
    width = std::min(width, 520.f);
    for (auto& r : L->rows) r.r = width;
    L->contentH = y;
    float maxH = (float)((mi.rcWork.bottom - mi.rcWork.top) / L->scale) - 8;
    L->viewH = std::min(y, maxH);
    int W = (int)(width * L->scale), H = (int)(L->viewH * L->scale);
    int x, top;
    if (side) {
        x = (int)anchor.r - 2;
        if (x + W > mi.rcWork.right) x = (int)anchor.l - W + 2;
        top = (int)anchor.t - (int)(kPad * L->scale);
    } else {
        x = (int)anchor.l;
        top = (int)anchor.b + 2;
        if (top + H > mi.rcWork.bottom) top = (int)anchor.t - H - 2;
        if (x + W > mi.rcWork.right) x = mi.rcWork.right - W;
    }
    if (top + H > mi.rcWork.bottom) top = mi.rcWork.bottom - H;
    if (top < mi.rcWork.top) top = mi.rcWork.top;
    if (x < mi.rcWork.left) x = mi.rcWork.left;
    Register();
    L->hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE, L"FormalizeMenu", L"", WS_POPUP,
                              x, top, W, H, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    ShowWindow(L->hwnd, SW_SHOWNOACTIVATE);
    MenuLevel* raw = L.get();
    g_levels->push_back(std::move(L));
    InvalidateRect(raw->hwnd, nullptr, FALSE);
    return raw;
}

void CloseFrom(size_t depth) {
    FZ_TRACE();
    while (g_levels->size() > depth) {
        auto& L = g_levels->back();
        SafeRelease(L->rt);
        DestroyWindow(L->hwnd);
        g_levels->pop_back();
    }
    if (!g_levels->empty()) g_levels->back()->openSub = -1;
}

int RowAt(MenuLevel& L, POINT screen) {
    FZ_TRACE();
    POINT p = screen;
    ScreenToClient(L.hwnd, &p);
    RECT rc; GetClientRect(L.hwnd, &rc);
    if (p.x < 0 || p.y < 0 || p.x >= rc.right || p.y >= rc.bottom) return -2;   // outside
    float y = p.y / L.scale + L.scroll;
    for (size_t i = 0; i < L.rows.size(); ++i)
        if (y >= L.rows[i].t && y < L.rows[i].b) return (int)i;
    return -1;
}

Rect RowScreen(MenuLevel& L, int i) {
    FZ_TRACE();
    POINT a{ 0, (LONG)((L.rows[(size_t)i].t - L.scroll) * L.scale) };
    RECT rc; GetClientRect(L.hwnd, &rc);
    POINT b{ rc.right, (LONG)((L.rows[(size_t)i].b - L.scroll) * L.scale) };
    ClientToScreen(L.hwnd, &a);
    ClientToScreen(L.hwnd, &b);
    return { (double)a.x, (double)a.y, (double)b.x, (double)b.y };
}

bool Selectable(const MenuItem& m) { return !m.separator && !m.header && m.enabled; }

} // namespace

bool ShowMenu(HWND owner, const Rect& anchor, const std::vector<MenuItem>& items, std::string& picked, double minWidthPx) {
    FZ_TRACE();
    if (items.empty()) return false;
    if (!g_menuTestPick.empty()) { g_menuTestSeen = items; picked = g_menuTestPick; g_menuTestPick.clear(); return true; }
    std::vector<std::unique_ptr<MenuLevel>> levels;
    auto* saved = g_levels;
    g_levels = &levels;
    Open(owner, items, anchor, false, minWidthPx);
    HWND cap = levels[0]->hwnd;
    SetCapture(cap);
    bool result = false, done = false;
    MSG msg;
    while (!done && GetMessageW(&msg, nullptr, 0, 0)) {
        if (GetCapture() != cap) { done = true; break; }
        switch (msg.message) {
        case WM_MOUSEMOVE: {
            POINT s; GetCursorPos(&s);
            for (size_t d = levels.size(); d-- > 0;) {
                MenuLevel& L = *levels[d];
                int r = RowAt(L, s);
                if (r == -2) continue;
                if (r != L.hover) {
                    L.hover = r;
                    if (r >= 0 && !(*L.items)[(size_t)r].sub.empty() && (*L.items)[(size_t)r].enabled) {
                        if (L.openSub != r) {
                            CloseFrom(d + 1);
                            L.openSub = r;
                            Open(owner, (*L.items)[(size_t)r].sub, RowScreen(L, r), true, 0);
                        }
                    } else if (r >= 0) {
                        CloseFrom(d + 1);
                    }
                    InvalidateRect(L.hwnd, nullptr, FALSE);
                }
                break;
            }
            continue;
        }
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: {
            POINT s; GetCursorPos(&s);
            bool inside = false;
            for (auto& L : levels) if (RowAt(*L, s) != -2) inside = true;
            if (!inside) done = true;
            continue;
        }
        case WM_LBUTTONUP: {
            POINT s; GetCursorPos(&s);
            for (size_t d = levels.size(); d-- > 0;) {
                MenuLevel& L = *levels[d];
                int r = RowAt(L, s);
                if (r == -2) continue;
                if (r >= 0) {
                    const MenuItem& m = (*L.items)[(size_t)r];
                    if (Selectable(m) && m.sub.empty()) { picked = m.value; result = true; done = true; }
                }
                break;
            }
            continue;
        }
        case WM_MOUSEWHEEL: {
            POINT s; GetCursorPos(&s);
            for (size_t d = levels.size(); d-- > 0;) {
                MenuLevel& L = *levels[d];
                if (RowAt(L, s) == -2) continue;
                L.scroll = std::clamp(L.scroll - GET_WHEEL_DELTA_WPARAM(msg.wParam) / 120.f * kRow * 3, 0.f, std::max(0.f, L.contentH - L.viewH));
                CloseFrom(d + 1);
                InvalidateRect(L.hwnd, nullptr, FALSE);
                break;
            }
            continue;
        }
        case WM_KEYDOWN: {
            MenuLevel& L = *levels.back();
            int n = (int)L.items->size();
            if (msg.wParam == VK_ESCAPE) { if (levels.size() > 1) CloseFrom(levels.size() - 1); else done = true; }
            else if (msg.wParam == VK_DOWN || msg.wParam == VK_UP) {
                int dir = msg.wParam == VK_DOWN ? 1 : -1;
                int i = L.hover;
                for (int k = 0; k < n; ++k) {
                    i = (i + dir + n) % n;
                    if (Selectable((*L.items)[(size_t)i])) break;
                }
                L.hover = i;
                InvalidateRect(L.hwnd, nullptr, FALSE);
            } else if (msg.wParam == VK_RIGHT && L.hover >= 0 && !(*L.items)[(size_t)L.hover].sub.empty()) {
                L.openSub = L.hover;
                MenuLevel* child = Open(owner, (*L.items)[(size_t)L.hover].sub, RowScreen(L, L.hover), true, 0);
                child->hover = 0;
            } else if (msg.wParam == VK_LEFT && levels.size() > 1) {
                CloseFrom(levels.size() - 1);
            } else if (msg.wParam == VK_RETURN && L.hover >= 0) {
                const MenuItem& m = (*L.items)[(size_t)L.hover];
                if (Selectable(m) && m.sub.empty()) { picked = m.value; result = true; done = true; }
            }
            continue;
        }
        case WM_SYSKEYDOWN: done = true; continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (GetCapture() == cap) ReleaseCapture();
    CloseFrom(0);
    g_levels = saved;
    return result;
}

} // namespace fz
