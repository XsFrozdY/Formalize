#include "Ui/UiCtx.h"
#include "Core/Tls.h"
#include "Core/Trace.h"
#include "Ui/Panel.h"
#include "Ui/Theme.h"
#include "Ui/ColorPicker.h"
#include "Core/Text.h"
#include <algorithm>
#include <cmath>

namespace fz {

Hit& UiCtx::Add(const Rect& r, const std::string& id) {
    FZ_TRACE();
    hits_.push_back(Hit{});
    hits_.back().r = r;
    hits_.back().id = id;
    return hits_.back();
}

const Hit* UiCtx::At(Vec2 p) const {
    FZ_TRACE();
    for (size_t i = hits_.size(); i-- > 0;)
        if (hits_[i].r.Contains(p)) return &hits_[i];
    return nullptr;
}

bool UiCtx::Hot(const Rect& r) const { return r.Contains(mouse_) && (pressedId_.empty()); }

bool UiCtx::Down(Vec2 p, int button) {
    FZ_TRACE();
    mouse_ = p;
    const Hit* h = At(p);
    if (!h || !h->enabled) return h != nullptr;
    if (button == 1) { if (h->rclick) { h->rclick(); return true; } return false; }
    if (button != 0) return false;
    pressedId_ = h->id;
    pressed_ = *h;
    downAt_ = p;
    scrubbing_ = false;
    if (pressed_.drag) pressed_.drag(p, false);
    return true;
}

bool UiCtx::Move(Vec2 p) {
    FZ_TRACE();
    mouse_ = p;
    if (pressedId_.empty()) return false;
    if (pressed_.drag) pressed_.drag(p, false);
    return true;
}

bool UiCtx::Up(Vec2 p, int button) {
    FZ_TRACE();
    mouse_ = p;
    if (pressedId_.empty() || button != 0) return false;
    Hit h = pressed_;
    pressedId_.clear();
    pressed_ = Hit{};
    if (h.drag) h.drag(p, true);
    if (h.click && h.r.Contains(p)) h.click();
    return true;
}

bool UiCtx::Dbl(Vec2 p) {
    FZ_TRACE();
    const Hit* h = At(p);
    if (!h) return false;
    if (h->dblclick) { h->dblclick(); return true; }
    if (h->click) { Hit copy = *h; copy.click(); return true; }   // a fast second click still counts
    return true;
}

void UiCtx::Heading(Gfx& g, const Rect& r, const std::wstring& text) {
    FZ_TRACE();
    g.Text(text, r, 12.5f, T().accentHot, Align::Left, true);
}

void UiCtx::Button(Gfx& g, const Rect& r, const std::wstring& label, std::function<void()> onClick, bool primary,
                   bool enabled, const std::wstring& tip) {
    FZ_TRACE();
    const bool shut = Shut();
    if (shut) enabled = false;
    const Theme& t = T();
    std::string id = "btn:" + Narrow(label) + ":" + std::to_string((int)r.l) + "," + std::to_string((int)r.t);
    bool hot = enabled && Hot(r);
    bool down = Pressed(id);
    Color bg = primary ? (hot ? t.accentHot : t.accent) : (hot ? t.panel2.Mix(t.accent, 0.25f) : t.panel2);
    if (down) bg = bg.Mix(t.bg, 0.3f);
    if (!enabled) bg = t.panel2.Mix(t.panel, 0.5f);
    g.FillRound(r, 3, bg);
    g.DrawRound(r, 3, primary ? t.accent : t.border, 1);
    g.pick = false;
    g.Text(label, r, 12.5f, enabled ? (primary ? Color::Rgb(0xFFFFFF) : t.text) : t.muted, Align::Center);
    g.pick = true;
    Hit& h = Add(r, id);
    h.click = std::move(onClick);
    h.enabled = enabled;
    h.tip = shut ? tls::kNeeds : tip;
    h.tipTitle = label;
}

bool UiCtx::Shut() { const bool on = online_; online_ = false; return on && tls::Locked(); }

void UiCtx::IconButton(Gfx& g, const Rect& r, const std::string& icon, const std::wstring& name,
                       std::function<void()> onClick, bool active, bool enabled, const std::wstring& tipText) {
    FZ_TRACE();
    const bool shut = Shut();
    if (shut) enabled = false;
    const std::wstring tip = shut ? std::wstring(tls::kNeeds) : tipText;
    const Theme& t = T();
    std::string id = "icon:" + icon;
    bool hot = enabled && Hot(r);
    if (active) g.FillRound(r, 4, t.accent);
    else if (hot) g.FillRound(r, 4, t.panel2.Mix(t.accent, 0.3f));
    if (Pressed(id)) g.FillRound(r, 4, t.accentDim);
    Rect ir{ r.l + 3, r.t + 3, r.r - 3, r.b - 3 };
    if (!g.Icon(icon, ir, enabled ? 1.f : 0.35f)) {
        g.pick = false;
        g.Text(name, r, 10.5f, enabled ? t.text : t.muted, Align::Center);
        g.pick = true;
    }
    Hit& h = Add(r, id);
    h.click = std::move(onClick);
    h.enabled = enabled;
    h.tip = tip;
    h.tipTitle = name;
}

void UiCtx::Checkbox(Gfx& g, const Rect& r, const std::wstring& label, bool value, std::function<void(bool)> onChange,
                     const std::wstring& tip) {
    FZ_TRACE();
    const Theme& t = T();
    Rect box{ r.l, r.t + (r.H() - 14) / 2, r.l + 14, r.t + (r.H() - 14) / 2 + 14 };
    bool hot = Hot(r);
    g.FillRound(box, 2.5f, value ? t.accent : t.panel2);
    g.DrawRound(box, 2.5f, hot ? t.accentHot : (value ? t.accent : t.border), 1);
    if (value) {
        g.Line({ box.l + 3, box.t + 7.5 }, { box.l + 6, box.t + 10.5 }, Color::Rgb(0xFFFFFF), 1.8f, Gfx::RoundCaps());
        g.Line({ box.l + 6, box.t + 10.5 }, { box.l + 11, box.t + 3.5 }, Color::Rgb(0xFFFFFF), 1.8f, Gfx::RoundCaps());
    }
    g.Text(label, { box.r + 7, r.t, r.r, r.b }, 12.5f, t.text);
    Hit& h = Add(r, "chk:" + Narrow(label));
    h.click = [onChange, value] { if (onChange) onChange(!value); };
    h.tip = tip;
    h.tipTitle = label;
}

void UiCtx::Slider(Gfx& g, const Rect& r, const std::wstring& label, double value, double lo, double hi, double step,
                   const std::wstring& unit, std::function<void(double, bool)> onChange, const std::wstring& tip) {
    FZ_TRACE();
    // The label at the left, the number at the right; a long label gets two lines, never the number's room.
    const double bw = std::clamp(r.W() * 0.4, 64.0, 120.0), cy = r.Center().y;
    const Rect lab{ r.l, r.t, r.r - bw - 8, r.b };
    const bool wrap = g.TextWidth(label, 12.f) > lab.W();
    g.Text(label, lab, wrap ? 10.5f : 12.f, T().text, Align::Left, false, true, wrap);
    NumberBox(g, { r.r - bw, cy - 12, r.r, cy + 12 }, "sld:" + Narrow(label), label, value, lo, hi, step, unit, std::move(onChange), tip);
}

void UiCtx::NumberBox(Gfx& g, const Rect& box, const std::string& id, const std::wstring& name, double value, double lo, double hi,
                      double step, const std::wstring& unit, std::function<void(double, bool)> onChange, const std::wstring& tip) {
    FZ_TRACE();
    const Theme& t = T();
    const bool hot = Hot(box) || Pressed(id);
    const int dec = step >= 1 ? (std::fabs(value - std::round(value)) > 0.004 ? 2 : 0) : step < 0.01 ? 3 : 2;
    const std::wstring num = Widen(FormatNumber(value, dec));
    g.FillRound(box, 3, t.bg.Mix(t.panel2, 0.5f));
    if (hi - lo <= 100000) {   // how far along it is (ranges with ends worth showing)
        const double f = std::clamp((value - lo) / std::max(1e-9, hi - lo), 0.0, 1.0);
        if (f > 0.001) { g.PushClip({ box.l, box.t, box.l + box.W() * f, box.b }); g.FillRound(box, 3, t.accentDim); g.PopClip(); }
    }
    g.DrawRound(box, 3, hot ? t.accent : t.border, 1);
    g.Text(num + (unit.empty() || unit == L"\u00B0" || unit == L"%" ? unit : L" " + unit), { box.l + 9, box.t, box.r - 9, box.b }, 12.f, t.text, Align::Center);
    if (hot) {   // it can be dragged both ways
        const double y = box.Center().y;
        g.Line({ box.l + 6, y - 3 }, { box.l + 3, y }, t.muted, 1.2f); g.Line({ box.l + 3, y }, { box.l + 6, y + 3 }, t.muted, 1.2f);
        g.Line({ box.r - 6, y - 3 }, { box.r - 3, y }, t.muted, 1.2f); g.Line({ box.r - 3, y }, { box.r - 6, y + 3 }, t.muted, 1.2f);
    }
    Hit& h = Add(box, id);
    h.cursor = LoadCursorW(nullptr, IDC_SIZEWE);
    h.tip = (tip.empty() ? L"" : tip + L"\n") + L"Drag left or right to change it (Shift: faster, Ctrl: finer), or click it and type a number.";
    h.tipTitle = name;
    Panel* owner = owner_;
    auto type = [owner, box, num, lo, hi, onChange] {
        owner->BeginEdit(box, num, [lo, hi, onChange](const std::wstring& v, bool ok) {
            const std::string s = Trim(Narrow(v));
            const double nan = -1.2345e300, n = ParseNumber(s, nan);
            if (ok && n != nan && onChange) onChange(std::clamp(n, lo, hi), true);
        }, false);
    };
    h.dblclick = type;
    // Small ranges need more than a pixel a step, long ones no more than one step a pixel.
    const double steps = step > 0 ? (hi - lo) / step : 1000, perPx = (step > 0 ? step : 1) * (steps > 1e5 ? 0.25 : std::clamp(steps / 200, 0.06, 1.0));
    h.drag = [this, value, lo, hi, step, perPx, onChange, type](Vec2 p, bool done) {
        if (!scrubbing_) {
            if (std::fabs(p.x - downAt_.x) < 3) { if (done) type(); return; }
            scrubbing_ = true;
            lastX_ = downAt_.x;
            scrub_ = value;
        }
        const double speed = (GetKeyState(VK_SHIFT) & 0x8000) ? 10 : (GetKeyState(VK_CONTROL) & 0x8000) ? 0.1 : 1;
        scrub_ = std::clamp(scrub_ + (p.x - lastX_) * perPx * speed, lo, hi);
        lastX_ = p.x;
        double v = scrub_;
        if (step > 0 && v > lo && v < hi) v = std::round(v / step) * step;
        if (onChange) onChange(std::clamp(v, lo, hi), done);
    };
}

void UiCtx::Diamond(Gfx& g, const Rect& r, const std::string& id, bool here, bool any, std::function<void()> onClick, const std::wstring& tip) {
    FZ_TRACE();
    const Theme& t = T();
    const Vec2 c = r.Center();
    const double s = 5.5;
    const Color col = here ? t.accentHot : any ? t.text : t.muted;
    ID2D1PathGeometry* geo = nullptr;
    ID2D1GeometrySink* sk = nullptr;
    if (Hot(r)) g.FillRound(r, 3, t.panel2.Mix(t.accent, 0.3f));
    if (SUCCEEDED(gfx::Factory()->CreatePathGeometry(&geo)) && SUCCEEDED(geo->Open(&sk))) {
        sk->BeginFigure(gfx::P({ c.x, c.y - s }), D2D1_FIGURE_BEGIN_FILLED);
        sk->AddLine(gfx::P({ c.x + s, c.y })); sk->AddLine(gfx::P({ c.x, c.y + s })); sk->AddLine(gfx::P({ c.x - s, c.y }));
        sk->EndFigure(D2D1_FIGURE_END_CLOSED);
        sk->Close(); sk->Release();
        if (here) g.FillGeometry(geo, col);
        g.DrawGeometry(geo, col.WithAlpha(here || any ? 1.f : 0.6f), 1.3f);
    }
    SafeRelease(geo);
    Hit& h = Add(r, id);
    h.click = std::move(onClick);
    h.tip = tip;
    h.tipTitle = here ? L"Remove keyframe" : L"Add keyframe";
}

void UiCtx::Knob(Gfx& g, const Rect& r, const std::string& id, double deg, std::function<void(double, bool)> onChange, const std::wstring& tip) {
    FZ_TRACE();
    const Theme& t = T();
    const Vec2 c = r.Center();
    const double rad = std::min(r.W(), r.H()) / 2 - 1, a = deg * kPi / 180;
    const bool hot = Hot(r) || Pressed(id);
    g.FillCircle(c, (float)rad, t.panel2);
    g.DrawCircle(c, (float)rad, hot ? t.accent : t.border, 1.2f);
    g.Line(c, c + Vec2{ std::sin(a), -std::cos(a) } * (rad - 2), hot ? t.accentHot : t.text, 2.f, Gfx::RoundCaps());
    Hit& h = Add(r, id);
    h.tip = tip;
    h.drag = [c, onChange](Vec2 p, bool done) {
        if (Dist(p, c) < 1) return;
        double d = std::atan2(p.x - c.x, c.y - p.y) * 180 / kPi;
        if (d < 0) d += 360;
        if (GetKeyState(VK_SHIFT) & 0x8000) d = std::round(d / 15) * 15;
        if (onChange) onChange(std::round(d), done);
    };
}

void UiCtx::Dropdown(Gfx& g, const Rect& r, const std::wstring& label, const std::wstring& value,
                     std::function<void(const Rect&)> onOpen, const std::wstring& tip) {
    FZ_TRACE();
    const Theme& t = T();
    bool hot = Hot(r);
    g.FillRound(r, 3, hot ? t.panel2.Mix(t.accent, 0.18f) : t.panel2);
    g.DrawRound(r, 3, hot ? t.accent : t.border, 1);
    float lw = 0;
    if (!label.empty()) lw = g.Text(label + L":", { r.l + 7, r.t, r.r, r.b }, 11.5f, t.muted) + 6;
    g.Text(value, { r.l + 7 + lw, r.t, r.r - 20, r.b }, 12.5f, t.text, label.empty() ? Align::Left : Align::Center);
    Vec2 c{ r.r - 11, r.Center().y };
    g.Line(c + Vec2(-3.5, -1.5), c + Vec2(0, 2), t.muted, 1.5f);
    g.Line(c + Vec2(0, 2), c + Vec2(3.5, -1.5), t.muted, 1.5f);
    Hit& h = Add(r, "dd:" + Narrow(label) + std::to_string((int)r.t));
    Panel* owner = owner_;
    h.click = [owner, r, onOpen] { if (onOpen) onOpen(owner->ToScreen(r)); };
    h.tip = tip;
    h.tipTitle = label;
}

void UiCtx::TextField(Gfx& g, const Rect& r, const std::wstring& label, const std::wstring& value,
                      std::function<void(const std::wstring&)> onCommit, bool multiline, const std::wstring& placeholder,
                      const std::wstring& tip) {
    FZ_TRACE();
    const Theme& t = T();
    Rect box = r;
    if (!label.empty()) {
        float lw = std::min<float>((float)r.W() * 0.45f, g.TextWidth(label, 12.f) + 8);
        g.Text(label, { r.l, r.t, r.l + lw, multiline ? r.t + 22 : r.b }, 12.f, t.text, Align::Left, false, true);
        box.l += lw;
        if (multiline) { box.l = r.l; box.t += 22; }
    }
    bool hot = Hot(box);
    g.FillRound(box, 3, t.bg.Mix(t.panel2, 0.5f));
    g.DrawRound(box, 3, hot ? t.accent : t.border, 1);
    bool empty = value.empty();
    g.Text(empty ? placeholder : value, { box.l + 6, box.t + (multiline ? 4 : 0), box.r - 6, box.b - (multiline ? 4 : 0) }, 12.5f,
           empty ? t.muted : t.text, Align::Left, false, !multiline, multiline);
    Hit& h = Add(box, "txt:" + Narrow(label) + std::to_string((int)r.t));
    Panel* owner = owner_;
    h.click = [owner, box, value, onCommit, multiline] {
        owner->BeginEdit(box, value, [onCommit](const std::wstring& v, bool ok) { if (ok && onCommit) onCommit(v); }, multiline);
    };
    h.cursor = LoadCursorW(nullptr, IDC_IBEAM);
    h.tip = tip;
    h.tipTitle = label;
}

void UiCtx::ColorField(Gfx& g, const Rect& r, const std::wstring& label, Color c, std::function<void(Color)> onPick) {
    FZ_TRACE();
    const Theme& t = T();
    g.Text(label, { r.l, r.t, r.r - 70, r.b }, 12.f, t.text);
    Rect sw{ r.r - 64, r.t + 3, r.r, r.b - 3 };
    g.FillRound(sw, 3, c);
    g.DrawRound(sw, 3, Hot(sw) ? t.accent : t.border, 1);
    g.Text(Widen(c.ToHex()), sw, 10.5f, (c.r * 0.3f + c.g * 0.59f + c.b * 0.11f) > 0.55f ? Color::Rgb(0x111111) : Color::Rgb(0xFFFFFF), Align::Center);
    Hit& h = Add(r, "col:" + Narrow(label) + std::to_string((int)r.t));
    Panel* owner = owner_;
    h.click = [owner, c, onPick] {
        Color out = c;
        if (PickColor(owner->hwnd(), c, out) && onPick) onPick(out);
    };
}

} // namespace fz
