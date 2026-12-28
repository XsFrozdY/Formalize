// Immediate-mode controls drawn with Direct2D inside a panel: every paint
// registers clickable regions, and mouse input is matched against them.
#pragma once
#include "Render/Gfx.h"
#include <functional>
#include <string>
#include <vector>
#include <windows.h>

namespace fz {

struct Hit {
    Rect r;
    std::string id;
    std::wstring tip, tipTitle;                 // help bubble
    std::function<void()> click;                // left button released inside
    std::function<void()> rclick;
    std::function<void()> dblclick;
    std::function<void(Vec2, bool)> drag;       // (mouse, finished) while pressed
    bool enabled = true;
    HCURSOR cursor = nullptr;
};

class Panel;

class UiCtx {
public:
    explicit UiCtx(Panel* owner) : owner_(owner) {}
    void Begin() { hits_.clear(); }
    Hit& Add(const Rect& r, const std::string& id);
    const Hit* At(Vec2 p) const;
    bool Hot(const Rect& r) const;              // mouse over it (and nothing pressed elsewhere)
    bool Pressed(const std::string& id) const { return pressedId_ == id; }

    // Controls
    // For what goes online: ui.Online().Button(...) is switched off, and says why, while TLS 1.2 is missing (Core/Tls.h).
    UiCtx& Online() { online_ = true; return *this; }
    void Button(Gfx& g, const Rect& r, const std::wstring& label, std::function<void()> onClick,
                bool primary = false, bool enabled = true, const std::wstring& tip = L"");
    void IconButton(Gfx& g, const Rect& r, const std::string& icon, const std::wstring& name,
                    std::function<void()> onClick, bool active, bool enabled, const std::wstring& tip);
    void Checkbox(Gfx& g, const Rect& r, const std::wstring& label, bool value, std::function<void(bool)> onChange,
                  const std::wstring& tip = L"");
    void Slider(Gfx& g, const Rect& r, const std::wstring& label, double value, double lo, double hi, double step,
                const std::wstring& unit, std::function<void(double, bool)> onChange, const std::wstring& tip = L"");
    // A number: drag its box left or right to change it (Shift = 10 times faster, Ctrl = 10 times
    // finer), or click it and type. `id` is the hit's; the label is drawn by the caller.
    void NumberBox(Gfx& g, const Rect& box, const std::string& id, const std::wstring& name, double value, double lo, double hi,
                   double step, const std::wstring& unit, std::function<void(double, bool)> onChange, const std::wstring& tip = L"");
    // A keyframe diamond: full = a keyframe at the playhead, outlined = keyframes elsewhere, faint = none.
    void Diamond(Gfx& g, const Rect& r, const std::string& id, bool here, bool any, std::function<void()> onClick, const std::wstring& tip);
    // 0-360 degrees, 0 is up: drag round it.
    void Knob(Gfx& g, const Rect& r, const std::string& id, double deg, std::function<void(double, bool)> onChange, const std::wstring& tip);
    void Dropdown(Gfx& g, const Rect& r, const std::wstring& label, const std::wstring& value,
                  std::function<void(const Rect& screenRect)> onOpen, const std::wstring& tip = L"");
    void TextField(Gfx& g, const Rect& r, const std::wstring& label, const std::wstring& value,
                   std::function<void(const std::wstring&)> onCommit, bool multiline = false,
                   const std::wstring& placeholder = L"(click to type)", const std::wstring& tip = L"");
    void ColorField(Gfx& g, const Rect& r, const std::wstring& label, Color c, std::function<void(Color)> onPick);
    void Heading(Gfx& g, const Rect& r, const std::wstring& text);

    // Input, called by the panel.
    bool Down(Vec2 p, int button);
    bool Up(Vec2 p, int button);
    bool Move(Vec2 p);
    bool Dbl(Vec2 p);
    void Cancel() { pressedId_.clear(); pressed_ = Hit{}; }   // the press became something else
    void Leave() { mouse_ = { -1e9, -1e9 }; }
    Vec2 Mouse() const { return mouse_; }
    bool Dragging() const { return !pressedId_.empty(); }
    const std::vector<Hit>& Hits() const { return hits_; }

private:
    Panel* owner_;
    bool online_ = false;
    bool Shut();                                // takes the mark off; true: locked
    std::vector<Hit> hits_;
    Vec2 mouse_{ -1e9, -1e9 };
    std::string pressedId_;
    Hit pressed_;
    Vec2 downAt_{};
    double lastX_ = 0, scrub_ = 0;   // a number being dragged: where the pointer was, the value so far
    bool scrubbing_ = false;
};

} // namespace fz
