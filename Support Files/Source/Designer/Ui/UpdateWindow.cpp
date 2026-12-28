#include "Ui/UpdateWindow.h"
#include "Core/Tls.h"
#include "App.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Render/ImageOut.h"
#include "Store/Update.h"
#include "Ui/Dialogs.h"
#include "Ui/Panel.h"
#include "Ui/StorePages/StorePages.h"
#include "Ui/Theme.h"
#include "Ui/WindowFrame.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <thread>

namespace fz::update {

namespace {
struct Look { Plan plan; std::string error; bool ok = false; std::atomic<bool> done{ false }; };
std::shared_ptr<Look> g_look;       // the one running or last finished
bool g_available = false, g_asked = false;
HWND g_main = nullptr;
const UINT_PTR kPoll = 9071, kLater = 9072;

void Start(const std::wstring& args) {
    FZ_TRACE();
    std::wstring cmd = L"\"" + paths::ExePath() + L"\"" + args;
    STARTUPINFOW si{ sizeof si };
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}

void Answer(HWND owner, const Look& l) {
    FZ_TRACE();
    if (!l.ok) { dialogs::Info(owner, L"Update", L"There is nothing to update from right now: " + Widen(l.error) + L"."); return; }
    if (l.plan.parts.empty()) {
        const std::string t = InstalledTime();
        dialogs::Info(owner, L"Update", L"The Designer, the addon and the store are up to date." + (t.empty() ? L"" : L"\n\nReleased " + When(t) + L"."));
        return;
    }
    std::wstring say = L"New since " + When(l.plan.time) + L":\n";
    for (auto& p : l.plan.parts) say += L"\n\u2022 " + p.name + L"   " + Bytes((double)p.bytes);
    if (!dialogs::Confirm(owner, L"Update", say + L"\n\nThe Designer closes, updates and opens again. Update now?")) return;
    if (!app().ConfirmDiscard()) return;
    app().hist.MarkSaved();
    Start(L" --update " + std::to_wstring(GetCurrentProcessId()) + (app().filePath.empty() ? L"" : L" \"" + app().filePath + L"\""));
    PostMessageW(g_main, WM_CLOSE, 0, 0);
}

void Begin(HWND main) {
    FZ_TRACE();
    if (tls::Locked()) return;
    if (!g_look || g_look->done) {
        g_look = std::make_shared<Look>();
        std::thread([l = g_look] { l->ok = Check(l->plan, l->error); l->done = true; }).detach();
    }
    SetTimer(main, kPoll, 100, [](HWND h, UINT, UINT_PTR id, DWORD) {
        if (!g_look || !g_look->done) return;
        KillTimer(h, id);
        g_available = g_look->ok && !g_look->plan.parts.empty();
        const bool asked = g_asked;
        g_asked = false;
        app().Refresh();
        if (asked) { app().SetStatus(L""); const auto l = g_look; Answer(h, *l); }
    });
}

// ------------------------------------------------------------------ the window
// Sections, top to bottom, each in a box of its own: what this is | a box per part | the total (2 or 3 parts) |
// how it stands and the button.
class UpdatePanel : public Panel {
public:
    UpdatePanel() : Panel(L"Updating", "updating", false) { reading_ = true; showHeader_ = false; }
    static constexpr double W = 520, Pad = 16, HeadH = 62, PartH = 76, FootH = 58;
    static double Need(int parts) { FZ_TRACE(); return Pad + HeadH + 12 + parts * (PartH + 10) + (parts > 1 ? PartH + 10 : 0) + 2 + FootH + Pad; }
    std::mutex lock;
    Plan plan;
    std::wstring say = L"Waiting for the Designer to close\u2026";
    bool failed = false, finished = false;
    std::atomic<bool> stop{ false };
    std::function<void()> close;
    void Draw(Gfx& g, const Rect& c) { FZ_TRACE(); Paint(g, c); }
protected:
    void Paint(Gfx& g, const Rect& c) override {
        FZ_TRACE();
        const Theme& t = T();
        std::lock_guard<std::mutex> l(lock);
        g.FillRect(c, t.bg);
        double y = c.t + Pad;
        const double x0 = c.l + Pad, x1 = c.r - Pad;
        auto box = [&](double h) { Rect r{ x0, y, x1, y + h }; g.FillRound(r, 6, t.panel); g.DrawRound(r, 6, t.border); y += h; return r; };
        // 1. what this is
        const Rect head = box(HeadH);
        g.Icon("designer_app", { head.l + 12, head.t + 11, head.l + 52, head.t + 51 });
        g.Text(L"Updating", { head.l + 64, head.t + 9, head.r - 12, head.t + 33 }, 17.f, t.text, Align::Left, true);
        g.Text(plan.time.empty() ? L"Looking for what is new" : L"To the release of " + When(plan.time), { head.l + 64, head.t + 33, head.r - 12, head.t + 52 }, 12.f, t.muted);
        y += 12;
        // 2. a bar for every part that is being updated
        long long all = 0, done = 0;
        double speed = 0;
        auto bar = [&](const std::wstring& name, const std::wstring& what, long long have, long long of, double sp, bool total) {
            const Rect r = box(PartH);
            y += 10;
            const double f = of > 0 ? std::clamp((double)have / (double)of, 0.0, 1.0) : 0;
            g.Text(name, { r.l + 14, r.t + 8, r.l + 170, r.t + 28 }, 13.5f, t.text, Align::Left, true);
            g.Text(std::to_wstring((int)std::floor(f * 100)) + L" %", { r.r - 80, r.t + 8, r.r - 14, r.t + 28 }, 13.f, t.text, Align::Right, true);
            const Rect track{ r.l + 14, r.t + 33, r.r - 14, r.t + 45 };
            g.FillRound(track, 6, t.panel2);
            if (f > 0) g.FillRound({ track.l, track.t, track.l + std::max(12.0, track.W() * f), track.b }, 6, f >= 1 ? t.ok : total ? t.accent.Mix(t.text, 0.25f) : t.accent);
            g.Text(what, { r.l + 14, r.t + 50, r.r - 230, r.t + 68 }, 11.5f, t.muted);
            g.Text(Bytes((double)have) + L" of " + Bytes((double)of) + (sp > 0 ? L"  \u2022  " + Bytes(sp) + L"/s" : L""), { r.r - 230, r.t + 50, r.r - 14, r.t + 68 }, 11.5f, t.muted, Align::Right);
        };
        for (auto& p : plan.parts) { bar(p.name, p.now, p.done, p.bytes, p.speed, false); all += p.bytes; done += p.done; speed += p.speed; }
        if (plan.parts.size() > 1) bar(L"Total Progress", std::to_wstring(plan.parts.size()) + L" parts", done, all, speed, true);
        // 3. how it stands
        y = c.b - Pad - FootH;
        const Rect foot = box(FootH);
        const bool button = failed || !finished;
        g.Text(say, { foot.l + 14, foot.t + 6, foot.r - (button ? 176 : 14), foot.b - 6 }, 12.f, failed ? t.danger : t.text, Align::Left, false, true, true);
        if (button) ui.Button(g, { foot.r - 164, foot.t + 14, foot.r - 14, foot.b - 14 }, failed ? L"Open the Designer" : L"Cancel", [this] { if (failed) { if (close) close(); } else stop = true; }, failed);
    }
    LRESULT Message(UINT m, WPARAM, LPARAM, bool& handled) override {
        FZ_TRACE();
        if (m == WM_CLOSE) { if (failed || finished) { if (close) close(); } else stop = true; handled = true; }
        return 0;
    }
};

void Fit(HWND h, int parts) {
    FZ_TRACE();
    const float sc = GetDpiForSystem() / 96.f;
    RECT want{ 0, 0, (LONG)std::lround(UpdatePanel::W * sc), (LONG)std::lround(UpdatePanel::Need(parts) * sc) }, area{};
    AdjustWindowRectExForDpi(&want, (DWORD)GetWindowLongPtrW(h, GWL_STYLE), FALSE, (DWORD)GetWindowLongPtrW(h, GWL_EXSTYLE), GetDpiForSystem());
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    const int w = want.right - want.left, hh = want.bottom - want.top;
    SetWindowPos(h, HWND_TOP, area.left + (area.right - area.left - w) / 2, area.top + (area.bottom - area.top - hh) / 2, w, hh, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
}
} // namespace

bool Available() { FZ_TRACE(); return g_available; }

void Ask(HWND owner) {
    FZ_TRACE();
    g_main = GetAncestor(owner, GA_ROOT);
    g_asked = true;
    app().SetStatus(L"Looking for updates\u2026");
    Begin(g_main);
}

void LookLater(HWND main) {
    FZ_TRACE();
    g_main = main;
    SetTimer(main, kLater, 4000, [](HWND h, UINT, UINT_PTR id, DWORD) { KillTimer(h, id); Begin(h); });
}

int RunWindow(unsigned long designer, const std::wstring& project) {
    FZ_TRACE();
    UpdatePanel w;
    HWND h = w.Create(GetDesktopWindow());
    if (!h) return 1;
    ShowWindow(h, SW_HIDE);
    SetParent(h, nullptr);
    SetWindowLongPtrW(h, GWL_STYLE, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN);
    SetWindowLongPtrW(h, GWL_EXSTYLE, GetWindowLongPtrW(h, GWL_EXSTYLE) | WS_EX_APPWINDOW);
    SetWindowTextW(h, L"Updating \u2014 Formalize");
    frame::Apply(h);
    Fit(h, 1);
    std::atomic<bool> over{ false };
    int shown = 1;
    w.close = [&] { over = true; };
    auto sayNow = [&](const std::wstring& s) { { std::lock_guard<std::mutex> l(w.lock); w.say = s; } InvalidateRect(h, nullptr, FALSE); };
    std::atomic<bool> done{ false };
    bool ok = false;
    std::thread work([&] {
        std::string err;
        if (HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, designer)) {
            for (int i = 0; i < 600 && WaitForSingleObject(p, 100) == WAIT_TIMEOUT && !w.stop; ++i) {}
            const bool still = WaitForSingleObject(p, 0) == WAIT_TIMEOUT;
            CloseHandle(p);
            if (still) err = "The Designer is still open. Nothing was changed.";
        }
        Plan plan;
        if (err.empty()) {
            sayNow(L"Looking for what is new\u2026");
            if (!Check(plan, err, &w.stop)) err = "Nothing was changed: " + err + ".";
        }
        if (err.empty() && !plan.parts.empty()) {
            DWORD last = 0;
            auto show = [&](bool force) {
                const DWORD now = GetTickCount();
                if (!force && now - last < 33) return;
                last = now;
                { std::lock_guard<std::mutex> l(w.lock); w.plan = plan; }
                InvalidateRect(h, nullptr, FALSE);
            };
            sayNow(L"The new files are fetched and checked, then put in place together.");
            show(true);
            ok = Apply(plan, [&] { show(false); }, err, &w.stop);
            show(true);
        } else ok = err.empty();
        {
            std::lock_guard<std::mutex> l(w.lock);
            w.failed = !ok;
            w.finished = ok;
            w.say = ok ? L"Done. The Designer opens again\u2026" : Widen(err);
        }
        InvalidateRect(h, nullptr, FALSE);
        if (ok) { Sleep(1200); over = true; }
        done = true;
        PostMessageW(h, WM_NULL, 0, 0);
    });
    SetTimer(h, 1, 50, nullptr);
    MSG m;
    while (!over && GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
        int n = 0;
        { std::lock_guard<std::mutex> l(w.lock); n = (int)w.plan.parts.size(); }
        if (n > 0 && n != shown) { shown = n; Fit(h, n); }
    }
    w.stop = true;
    work.join();
    ShowWindow(h, SW_HIDE);
    Start(std::wstring(ok ? L" --updated" : L" --not-updated") + (project.empty() ? L"" : L" \"" + project + L"\""));
    return 0;
}

int Picture(const std::wstring& png, int parts, bool failed) {
    FZ_TRACE();
    UpdatePanel w;
    w.plan.time = "2026-12-23T18:00:00Z";
    const Part all[] = { { "designer", L"Designer", {}, 11200000, 7600000, 5400000, L"Formalize Designer.exe" }, { "addon", L"Addon", {}, 910000, 910000, 0, L"Ready" }, { "store", L"Store", {}, 4300000, 0, 0, L"Waiting" } };
    for (int i = 0; i < parts; ++i) w.plan.parts.push_back(all[i]);
    w.failed = failed;
    w.say = failed ? L"Formalize Designer.exe couldn't be fetched (the connection was lost). Nothing was changed." : L"The new files are fetched and checked, then put in place together.";
    const int hh = (int)UpdatePanel::Need(parts);
    return imageout::SavePng(png, (int)UpdatePanel::W, hh, [&](ID2D1RenderTarget* rt) { Gfx g(rt); w.Draw(g, { 0, 0, UpdatePanel::W, (double)hh }); }) ? 0 : 1;
}

} // namespace fz::update
