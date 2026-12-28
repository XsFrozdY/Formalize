// The self-test's part for the status bar (FZ_TEST_ONLY=status): the frame rate is the real one, "Idle" when nothing
// is redrawn and then costs nothing, every part explains itself, and nothing overlaps in the smallest window.
#include "SelfTestKit.h"
#include "Core/FrameMeter.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Tools/Modes.h"
#include "Ui/CanvasPanel.h"
#include <cmath>

namespace fz::selftest::kit {

namespace {

void Pump(double ms) {
    FZ_TRACE();
    for (const ULONGLONG until = GetTickCount64() + (ULONGLONG)ms; GetTickCount64() < until; Sleep(1)) {
        MSG m;
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (m.message == WM_TIMER && m.wParam == 79) continue;   /* the self-test's own next step waits */ TranslateMessage(&m); DispatchMessageW(&m); }
    }
}

std::wstring Shown() {
    FZ_TRACE();
    RedrawWindow(S.win->status.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    return SelfTestAccess::Frames(S.win->status);
}

} // namespace

void AddStatusSteps() {
    FZ_TRACE();
    S.steps.push_back([] {
        FrameMeter m;
        bool ok = m.Rate(0) < 0;
        for (int i = 0; i < 90; ++i) m.Mark(1000 + i * 1000.0 / 60);
        const double end = 1000 + 89 * 1000.0 / 60, sixty = m.Rate(end + 5);
        ok = ok && std::fabs(sixty - 60) < 0.5 && m.Rate(end + 500) < 0;
        m.Mark(end + 5000);
        ok = ok && m.Rate(end + 5001) < 0;   // one paint after a pause is not "0 FPS"
        for (int i = 1; i < 30; ++i) m.Mark(end + 5000 + i * 50);
        const double twenty = m.Rate(end + 5000 + 29 * 50);
        Check(ok && std::fabs(twenty - 20) < 0.5, "Status bar: the frame rate is averaged over a second, and a pause is Idle, never a low number", FormatNumber(sixty, 2) + " / " + FormatNumber(twenty, 2));
    });
    S.steps.push_back([] {
        CanvasPanel& c = S.win->canvas;
        // Nothing moves: Idle, and neither the canvas nor the status bar is painted for it.
        app().EnterMode(modes::Mode::Edit);
        Pump(900);
        const std::wstring still = Shown();
        ValidateRect(S.win->status.hwnd(), nullptr);
        bool painted = false;
        for (int i = 0; i < 20; ++i) { Pump(1); S.win->status.Watch(); painted = painted || GetUpdateRect(S.win->status.hwnd(), nullptr, FALSE); Sleep(30); }
        // Redrawn as fast as it goes for a while: the number is what was really drawn.
        LARGE_INTEGER f, a, b;
        QueryPerformanceFrequency(&f);
        QueryPerformanceCounter(&a);
        int n = 0;
        double ms = 0;
        while (ms < 1300) {
            RedrawWindow(c.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            ++n;
            Sleep(20);
            S.win->status.Watch();
            QueryPerformanceCounter(&b);
            ms = (double)(b.QuadPart - a.QuadPart) * 1000 / (double)f.QuadPart;
        }
        const double real = n * 1000 / ms;
        const std::wstring moving = Shown();
        const double said = std::atof(Narrow(moving).c_str());
        Check(still == L"Idle" && !painted, "Status bar: Idle while nothing is redrawn, and the counter itself redraws nothing", Narrow(still));
        Check(moving.find(L" FPS") != std::wstring::npos && std::fabs(said - real) <= std::max(4.0, real * 0.15), "Status bar: shows how often the canvas is really redrawn", Narrow(moving) + " / " + FormatNumber(real, 1));

        // Every part has its own bubble, and in the smallest window nothing lies on anything else.
        RECT was; GetWindowRect(S.win->hwnd(), &was);
        const double s = S.win->status.Scale();
        std::string bad;
        for (int w : { (int)(900 * s), (int)(was.right - was.left) }) {
            SetWindowPos(S.win->hwnd(), nullptr, 0, 0, w, (int)(620 * s), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
            app().status = L"A long message about what happened last, long enough to reach the other texts if it could, and then some";
            app().doc.Create(Level::UI, nullptr, -1, "Status"); app().Changed("Status test");
            RedrawWindow(S.win->status.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            double right = 1e9;
            int parts = 0;
            for (const char* id : { "zoom", "tool", "frames" })
                for (auto& h : S.win->status.ui.Hits()) if (h.id == id) {
                    ++parts;
                    if (h.tip.size() < 40 || h.r.r > right || h.r.l < 420) bad += std::string(id) + " at " + std::to_string(w) + "; ";
                    right = h.r.l;
                }
            if (parts != 3) bad += std::to_string(parts) + " parts; ";
            for (const TextRun& t : S.win->status.words.runs) for (const TextRun& u : S.win->status.words.runs)
                if (&t != &u && t.ink.l < u.ink.l && std::min(t.ink.r, t.r.r) > u.ink.l + 0.5) bad += "\"" + Narrow(t.text).substr(0, 20) + "\" over \"" + Narrow(u.text).substr(0, 20) + "\"; ";
            Shot(w < 1000 * s ? "status_narrow" : "status_wide", S.win->hwnd());
        }
        SetWindowPos(S.win->hwnd(), nullptr, 0, 0, was.right - was.left, was.bottom - was.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        Check(bad.empty(), "Status bar: frame rate, tool and zoom each explain themselves and nothing overlaps in the smallest window", bad);
        app().hist.Reset();
    });
}

} // namespace fz::selftest::kit
