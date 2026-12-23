#include "Ui/Tutorial.h"
#include "App.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Tools/Tool.h"
#include "Ui/Dialogs.h"
#include "Ui/MainWindow.h"
#include "Ui/PopupMenu.h"
#include "Ui/Theme.h"
#include "Ui/WindowFrame.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace fz::tutorial {

namespace {
MainWindow* g_win = nullptr;
std::vector<Step> g_steps;
State g_now;
Rect g_area;
ULONGLONG g_until = 0;
HWND g_ring = nullptr;
int g_beat = 0;

const Card* Current() {
    FZ_TRACE();
    if (g_now.step >= (int)g_steps.size()) return nullptr;
    auto& s = g_steps[(size_t)g_now.step];
    return g_now.card < (int)s.cards.size() ? &s.cards[(size_t)g_now.card] : nullptr;
}
bool Task() { FZ_TRACE(); const Card* c = Current(); return c && c->done && !g_now.good; }

// ------------------------------------------------------------------ the window
// Sections, top to bottom: which step | what to do | (waiting: how long) | the buttons.
class Guide : public Panel {
public:
    Guide() : Panel(L"Tutorial", "tutorial", false) { showHeader_ = false; }
    static constexpr double W = 430, Pad = 14, HeadH = 44, BtnH = 30;
    std::wstring Words() const {
        FZ_TRACE();
        const Card* c = Current();
        return !c ? L"" : g_now.good ? c->good : c->text;
    }
    double TextH() const { FZ_TRACE(); return std::max(40.0, std::ceil((double)gfx::MeasureTextHeight(Words(), (float)(W - 2 * Pad), 13.f))); }
    double Need() const { FZ_TRACE(); return HeadH + Pad + ((Task() || g_now.good) ? 24 : 0) + TextH() + Pad + (g_now.waiting ? BtnH + Pad * 2 : 0) + Pad + BtnH + Pad; }
    void Fit() {
        FZ_TRACE();
        RECT now{}, want{ 0, 0, (LONG)std::lround(W * Scale()), (LONG)std::lround(Need() * Scale()) };
        AdjustWindowRectExForDpi(&want, (DWORD)GetWindowLongPtrW(hwnd(), GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(hwnd(), GWL_EXSTYLE), GetDpiForWindow(hwnd()));
        GetWindowRect(hwnd(), &now);
        const int w = want.right - want.left, h = want.bottom - want.top;
        // it grows upwards: its lower edge stays where the player left it
        SetWindowPos(hwnd(), nullptr, now.left, now.bottom - h, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
        Invalidate();
    }
protected:
    void Paint(Gfx& g, const Rect& c) override {
        FZ_TRACE();
        const Theme& t = T();
        g.FillRect(c, t.panel);
        if (!Current()) return;
        const Step& s = g_steps[(size_t)g_now.step];
        // 1. which step
        const Rect head{ c.l, c.t, c.r, c.t + HeadH };
        g.FillRect(head, t.header);
        g.Text(s.title, { head.l + Pad, head.t + 4, head.r - 130, head.b - 8 }, 14.5f, t.text, Align::Left, true);
        g.Text(L"Step " + std::to_wstring(g_now.step + 1) + L" of " + std::to_wstring(g_steps.size()), { head.r - 130, head.t + 4, head.r - Pad, head.b - 8 }, 11.5f, t.muted, Align::Right);
        const double f = (g_now.step + (double)g_now.card / std::max<size_t>(1, s.cards.size())) / std::max<size_t>(1, g_steps.size());
        g.FillRect({ head.l, head.b - 4, head.r, head.b }, t.panel2);
        g.FillRect({ head.l, head.b - 4, head.l + head.W() * f, head.b }, t.accent);
        // 2. what to do
        double y = head.b + Pad;
        if (g_now.good) { g.Text(L"\u2713  Task complete", { c.l + Pad, y - 2, c.r - Pad, y + 18 }, 12.f, t.ok, Align::Left, true); y += 24; }
        else if (Task()) { g.Text(L"\u25B8  Try it", { c.l + Pad, y - 2, c.r - Pad, y + 18 }, 12.f, t.accent, Align::Left, true); y += 24; }
        g.Text(Words(), { c.l + Pad, y, c.r - Pad, y + TextH() }, 13.f, t.text, Align::Left, false, false, true);
        y += TextH() + Pad;
        // 3. waiting
        if (g_now.waiting) {
            g.Line({ c.l, y + 0.5 }, { c.r, y + 0.5 }, t.border);
            y += Pad;
            const Rect ok{ c.l + Pad, y, c.l + Pad + 110, y + BtnH };
            ui.Button(g, ok, L"Okay", [] { Okay(); }, true);
            const Rect box{ ok.r + 10, y, c.r - Pad, y + BtnH };
            if (g_until) {
                const int left = (int)std::ceil(g_now.left);
                wchar_t v[48];
                swprintf(v, 48, L"Goes on in %d:%02d", left / 60, left % 60);
                g.FillRound(box, 4, t.panel2);
                g.Text(v, box, 13.f, t.text, Align::Center, true);
            } else ui.Dropdown(g, box, L"Wait for", L"Choose\u2026", [this](const Rect& at) {
                std::vector<MenuItem> items;
                for (int sec = 15; sec <= 180; sec += 15) {
                    MenuItem m;
                    wchar_t v[32];
                    if (sec < 60) swprintf(v, 32, L"%d s", sec); else if (sec % 60) swprintf(v, 32, L"%d:%02d m", sec / 60, sec % 60); else swprintf(v, 32, L"%d m", sec / 60);
                    m.label = v; m.value = std::to_string(sec);
                    items.push_back(m);
                }
                std::string pick;
                if (ShowMenu(hwnd(), at, items, pick, at.W()) && !pick.empty() && Running()) Wait(std::atoi(pick.c_str()));
            });
            y += BtnH + Pad;
        }
        // 4. the buttons
        g.Line({ c.l, y + 0.5 }, { c.r, y + 0.5 }, t.border);
        y += Pad;
        double x = c.r - Pad;
        auto button = [&](const wchar_t* label, double w, std::function<void()> fn, bool main, const wchar_t* tip) {
            ui.Button(g, { x - w, y, x, y + BtnH }, label, std::move(fn), main, true, tip);
            x -= w + 8;
        };
        if (!g_now.waiting && !Task()) {
            button(L"Okay", 64, [] { Okay(); }, true, L"Goes on.");
            button(L"Wait", 56, [] { Wait(0); }, false, L"Takes a moment to look around first.");
        }
        button(L"Skip Step", 84, [] { SkipStep(); }, false, L"Goes to the next step.");
        button(L"Skip", 56, [] { Skip(); }, false, L"Goes to the next button or task.");
        ui.Button(g, { c.l + Pad, y, c.l + Pad + 106, y + BtnH }, L"End Tutorial", [] { End(); });
    }
    LRESULT Message(UINT m, WPARAM w, LPARAM, bool& handled) override {
        FZ_TRACE();
        if (m == WM_TIMER && w == 1) { Tick(); handled = true; }
        if (m == WM_CLOSE) { End(); handled = true; }
        return 0;
    }
};
std::unique_ptr<Guide> g_guide;

// ------------------------------------------------------------------ the ring
LRESULT CALLBACK RingProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    FZ_TRACE();
    if (m == WM_NCHITTEST) return HTTRANSPARENT;
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        const Color c = T().accent.Mix(Color::Rgb(0xFFFFFF), 0.25f);
        HBRUSH b = CreateSolidBrush(RGB((int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255)));
        FillRect(dc, &ps.rcPaint, b);
        DeleteObject(b);
        EndPaint(h, &ps);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// Where the current card points, in screen pixels.
bool Target(Rect& out) {
    FZ_TRACE();
    const Card* c = Current();
    if (!c || !g_win || c->at.empty()) return false;
    const std::string& at = c->at;
    if (at.rfind("icon:", 0) == 0) {
        for (Panel* p : { (Panel*)&g_win->toolbar, (Panel*)&g_win->top })
            for (auto& h : p->ui.Hits()) if (h.id == at) { out = p->ToScreen(h.r); return true; }
        return false;
    }
    if (at.rfind("row:", 0) == 0) { Rect r; if (!g_win->props.RowRect(at.substr(4), r)) return false; out = g_win->props.ToScreen(r); return true; }
    if (at == "area") { const Vec2 a = g_win->canvas.ToScreen(Vec2{ g_area.l, g_area.t }), b = g_win->canvas.ToScreen(Vec2{ g_area.r, g_area.b }); out = ((Panel&)g_win->canvas).ToScreen(Rect{ a.x, a.y, b.x, b.y }); return true; }
    Panel* p = at == "panel:tree" ? (Panel*)&g_win->tree : at == "panel:timeline" ? (Panel*)&g_win->timeline : at == "panel:props" ? (Panel*)&g_win->props : at == "panel:canvas" ? (Panel*)&g_win->canvas : nullptr;
    if (!p) return false;
    out = p->ToScreen(p->Client());
    return true;
}

void MoveRing() {
    FZ_TRACE();
    if (!g_ring || !g_win) return;
    Rect r;
    if (!Target(r) || g_now.good || IsIconic(g_win->hwnd())) { ShowWindow(g_ring, SW_HIDE); return; }
    const int line = 4, gap = r.W() < 80 ? 4 : 0;
    const int x = (int)r.l - gap - line, y = (int)r.t - gap - line, w = (int)r.W() + 2 * (gap + line), h = (int)r.H() + 2 * (gap + line);
    RECT was{};
    GetWindowRect(g_ring, &was);
    if (was.left != x || was.top != y || was.right - was.left != w || was.bottom - was.top != h || !IsWindowVisible(g_ring)) {
        HRGN out = CreateRoundRectRgn(0, 0, w + 1, h + 1, 14, 14), in = CreateRoundRectRgn(line, line, w - line + 1, h - line + 1, 9, 9);
        CombineRgn(out, out, in, RGN_DIFF);
        DeleteObject(in);
        SetWindowRgn(g_ring, out, TRUE);
        SetWindowPos(g_ring, HWND_TOP, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (g_guide && g_guide->hwnd()) SetWindowPos(g_guide->hwnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    SetLayeredWindowAttributes(g_ring, 0, (BYTE)(165 + 90 * std::sin(++g_beat * 0.22)), LWA_ALPHA);
}

void Enter() {
    FZ_TRACE();
    g_now.good = g_now.waiting = false;
    g_now.left = 0;
    g_until = 0;
    if (g_now.step >= (int)g_steps.size()) { End(); return; }
    if (const Card* c = Current()) {
        if (c->begin) c->begin();
        if (c->at.rfind("row:", 0) == 0) g_win->props.Reveal(c->at.substr(4));
    }
    app().Refresh();
    if (g_guide && g_guide->hwnd()) g_guide->Fit();
    MoveRing();
}

void Next() {
    FZ_TRACE();
    if (++g_now.card >= (int)g_steps[(size_t)g_now.step].cards.size()) { ++g_now.step; g_now.card = 0; }
    Enter();
}
} // namespace

void Attach(MainWindow* w) { FZ_TRACE(); g_win = w; }
MainWindow* Window() { FZ_TRACE(); return g_win; }
Rect Area() { FZ_TRACE(); return g_area; }
bool Running() { FZ_TRACE(); return !g_steps.empty(); }
State Now() { FZ_TRACE(); return g_now; }

void Ask() {
    FZ_TRACE();
    if (Running()) { if (g_guide) SetForegroundWindow(g_guide->hwnd()); return; }
    if (!g_win || !dialogs::Confirm(g_win->hwnd(), L"Tutorial", L"Do you want to take the tutorial?")) return;
    if (app().New()) Start();   // it has a project of its own (what you had open is asked about first)
}

void Start() {
    FZ_TRACE();
    if (!g_win || Running()) return;
    // the marked part: the upper right of what the canvas shows, clear of the tutorial's window
    g_win->canvas.ResetView();
    const Rect c = g_win->canvas.Client();
    const Vec2 a = g_win->canvas.ToWorld({ c.l + c.W() * 0.36, c.t + c.H() * 0.16 }), b = g_win->canvas.ToWorld({ c.r - c.W() * 0.10, c.t + c.H() * 0.60 });
    g_area = { std::round(a.x / 10) * 10, std::round(a.y / 10) * 10, std::round(b.x / 10) * 10, std::round(b.y / 10) * 10 };
    g_steps = Steps();
    g_now = {};
    if (!g_ring) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = RingProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"FormalizeTutorialRing";
        RegisterClassW(&wc);
        g_ring = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, wc.lpszClassName, L"", WS_POPUP, 0, 0, 10, 10, g_win->hwnd(), nullptr, wc.hInstance, nullptr);
    }
    if (!g_guide) {
        g_guide = std::make_unique<Guide>();
        HWND h = g_guide->Create(g_win->hwnd());
        ShowWindow(h, SW_HIDE);
        SetParent(h, nullptr);
        SetWindowLongPtrW(h, GWL_STYLE, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN);
        SetWindowLongPtrW(h, GWLP_HWNDPARENT, (LONG_PTR)g_win->hwnd());
        SetWindowTextW(h, L"Formalize Designer \u2014 Tutorial");
        frame::Apply(h);
        g_guide->onUnhandledKey = [](UINT vk, int mods) { return g_win->Shortcut(vk, mods); };
    }
    // its place: the canvas's lower left corner
    const Rect s = ((Panel&)g_win->canvas).ToScreen(c);
    SetWindowPos(g_guide->hwnd(), HWND_TOP, (int)s.l + 16, (int)s.b - 16 - 300, 460, 300, SWP_FRAMECHANGED | SWP_NOACTIVATE);
    Enter();
    ShowWindow(g_guide->hwnd(), SW_SHOWNOACTIVATE);
    SetTimer(g_guide->hwnd(), 1, 50, nullptr);
}

void End() {
    FZ_TRACE();
    if (!Running()) return;
    if (g_guide) { KillTimer(g_guide->hwnd(), 1); ShowWindow(g_guide->hwnd(), SW_HIDE); }
    if (g_ring) ShowWindow(g_ring, SW_HIDE);
    g_steps.clear();
    g_now = {};
    g_until = 0;
    if (g_win) g_win->props.showOptions = false;
    app().SetStatus(L"The tutorial is over. What you made is still here; the button right of the ? starts it again.");
}

bool IsTask() { FZ_TRACE(); return Task(); }
bool TargetShown() { FZ_TRACE(); Rect r; const Card* c = Current(); return !c || c->at.empty() || Target(r); }
HWND GuideWindow() { FZ_TRACE(); return g_guide ? g_guide->hwnd() : nullptr; }

void Okay() {
    FZ_TRACE();
    if (!Running()) return;
    if (g_now.waiting) { g_now.waiting = false; g_until = 0; }
    Next();
}

void Skip() { FZ_TRACE(); if (Running()) Next(); }

void SkipStep() {
    FZ_TRACE();
    if (!Running()) return;
    ++g_now.step;
    g_now.card = 0;
    Enter();
}

void Wait(int seconds) {
    FZ_TRACE();
    if (!Running()) return;
    g_now.waiting = true;
    g_until = seconds > 0 ? GetTickCount64() + (ULONGLONG)seconds * 1000 : 0;
    g_now.left = seconds;
    g_guide->Fit();
}

void Tick() {
    FZ_TRACE();
    if (!Running() || !g_guide) return;
    if (g_until) {   // the time is up: back to Okay and Wait
        const ULONGLONG now = GetTickCount64();
        g_now.left = now >= g_until ? 0 : (g_until - now) / 1000.0;
        if (now >= g_until) { g_until = 0; g_now.waiting = false; g_guide->Fit(); }
        g_guide->Invalidate();
    }
    if (const Card* c = Current(); c && c->done && !g_now.good && c->done()) {
        if (c->good.empty()) Next();
        else { g_now.good = true; g_guide->Fit(); }
    }
    MoveRing();
}

} // namespace fz::tutorial
