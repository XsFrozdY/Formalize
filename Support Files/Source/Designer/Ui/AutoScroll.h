// Scrolling with the wheel button (Mouse 3), like a web browser: click it and move the mouse, or hold it
// and drag; the further from the ring, the faster. Any click, the wheel or Esc ends it. Used by every
// window with long pages: Handle() goes first in the window's Message().
#pragma once
#include "Core/Trace.h"
#include "Render/Gfx.h"
#include "Ui/Panel.h"
#include "Ui/Theme.h"
#include <cmath>
#include <functional>
#include <windowsx.h>

namespace fz {

class AutoScroll {
public:
    bool On() const { return on_; }
    // How many units a second the page moves with the mouse this far from the ring (none close to it).
    static double Speed(double away) {
        FZ_TRACE();
        const double d = std::fabs(away) - 10;
        return d <= 0 ? 0 : (away < 0 ? -1 : 1) * std::min(6000.0, d * 6 + d * d * 0.05);
    }
    void Stop(Panel& p) {
        FZ_TRACE();
        if (!on_) return;
        on_ = false;
        KillTimer(p.hwnd(), kTimer);
        if (GetCapture() == p.hwnd()) ReleaseCapture();
        p.Invalidate();
    }
    // by: moves the page (positive = down). Returns true when the message was for the scrolling.
    bool Handle(Panel& p, UINT m, WPARAM wp, LPARAM lp, const std::function<void(double)>& by) {
        FZ_TRACE();
        const auto at = [&] { return Vec2{ GET_X_LPARAM(lp) / p.Scale(), GET_Y_LPARAM(lp) / p.Scale() }; };
        switch (m) {
        case WM_MBUTTONDOWN:
            if (on_) { Stop(p); return true; }
            if (p.Editing()) p.EndEdit(true);
            on_ = held_ = true;
            from_ = now_ = at();
            SetFocus(p.hwnd());
            SetCapture(p.hwnd());
            SetTimer(p.hwnd(), kTimer, 15, nullptr);
            last_ = GetTickCount64();
            p.Invalidate();
            return true;
        case WM_MBUTTONUP:
            if (!on_) return false;
            if (held_ && std::fabs(now_.y - from_.y) > 10) Stop(p);   // held and dragged: letting go ends it
            held_ = false;
            return true;
        case WM_MOUSEMOVE:
            if (!on_) return false;
            now_ = at();
            return true;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_XBUTTONDOWN: case WM_MOUSEWHEEL:
            if (!on_) return false;
            Stop(p);
            return true;
        case WM_KEYDOWN:
            if (!on_ || wp != VK_ESCAPE) return false;
            Stop(p);
            return true;
        case WM_KILLFOCUS: case WM_CAPTURECHANGED:
            if (on_ && (m == WM_KILLFOCUS || (HWND)lp != p.hwnd())) Stop(p);
            return false;
        case WM_SETCURSOR:
            if (!on_ || LOWORD(lp) != HTCLIENT) return false;
            SetCursor(LoadCursorW(nullptr, IDC_SIZENS));
            return true;
        case WM_TIMER:
            if (wp != kTimer) return false;
            if (on_) {
                const ULONGLONG t = GetTickCount64();
                const double v = Speed(now_.y - from_.y);
                if (v != 0) { by(v * std::min(0.1, (double)(t - last_) / 1000.0)); p.Invalidate(); }
                last_ = t;
            }
            return true;
        }
        return false;
    }
    void Paint(Gfx& g) const {   // the ring it scrolls from, with an arrow up and one down
        FZ_TRACE();
        if (!on_) return;
        const Theme& t = T();
        g.FillCircle(from_, 15, t.panel);
        g.FillRound({ from_.x - 15, from_.y - 15, from_.x + 15, from_.y + 15 }, 15, t.panel2);
        g.DrawRound({ from_.x - 15, from_.y - 15, from_.x + 15, from_.y + 15 }, 15, t.accent, 1.5f);
        g.FillCircle(from_, 2, t.text);
        for (double s : { -1.0, 1.0 }) {
            g.Line({ from_.x - 4, from_.y + s * 6 }, { from_.x, from_.y + s * 10 }, t.text, 1.6f);
            g.Line({ from_.x + 4, from_.y + s * 6 }, { from_.x, from_.y + s * 10 }, t.text, 1.6f);
        }
    }
private:
    static constexpr UINT_PTR kTimer = 0xA5C;
    bool on_ = false, held_ = false;
    Vec2 from_, now_;
    ULONGLONG last_ = 0;
};

} // namespace fz
