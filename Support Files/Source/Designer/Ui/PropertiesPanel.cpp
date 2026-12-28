// The panel itself; its rows are in Ui/Rows, one file each.
#include "Ui/Rows/Rows.h"
#include "Core/Shortcuts.h"
#include "Tools/Modes.h"

namespace fz {

PropertiesPanel::PropertiesPanel() : Panel(L"Properties", "properties", true) {}

void PropertiesPanel::HeaderExtras(Gfx& g, Rect& r) {
    FZ_TRACE();
    // Properties / Options switch in the title row.
    Rect b{ r.r - 86, r.t + 4, r.r - 4, r.b - 4 };
    ui.Button(g, b, showOptions ? L"Properties" : L"Options", [this] { showOptions = !showOptions; scroll_ = 0; Invalidate(); },
              false, true, showOptions ? L"Shows the settings of what is selected." : L"Shows the program options.");
    r.r = b.l - 4;
}

bool PropertiesPanel::Locked() const { return !showOptions && !modes::Allowed("panels", modes::Now()); }

void PropertiesPanel::ShowSelected() {
    FZ_TRACE();
    if (!showOptions) return;
    if (Editing()) EndEdit(true);
    keyFor_.clear();
    showOptions = false;
    scroll_ = 0;
    Invalidate();
}

void PropertiesPanel::MouseWheel(Vec2, int delta, int) {
    FZ_TRACE();
    scroll_ -= delta / 120.0 * 60;
    Invalidate();
}

std::wstring PropertiesPanel::Explanation(const Node* n) const {
    FZ_TRACE();
    if (showOptions) return L"Options are saved in Support Files\\Settings and used every time the Designer starts.";
    if (!n) return L"Nothing is selected. Click something on the canvas or in Structure, or draw a shape. A UI holds Windows and Widgets; a Widget holds Components; a Component holds Effects.";
    switch (n->level) {
    case Level::UI: return L"A UI is the top level: it holds Windows and Widgets. Hiding or removing it covers everything inside it.";
    case Level::Window: return L"A Window holds Widgets (and other Windows). It is opened and closed in game.";
    case Level::Widget: return L"A Widget holds Components: it is one thing on the screen, like a unit frame or a bar.";
    case Level::Component: return n->action ? L"An Action Component is a bar: use Pathing to set where it fills from (green) and to (red)."
             : n->Blank() ? L"A Blank Action is a place to click with nothing to see. Its dashed outline shows in Edit only. Choose what a click does under \u201CButton\u201D."
                                           : L"A Visual Component is a shape, a text or a game part. Choose what it is above.";
    case Level::Effect: return n->support ? L"A Support Effect has its own shape that helps its Component (a glow ring, a spark)."
                                          : L"An Effect plays on its Component: a glow, a pulse, a flash.";
    }
    return L"";
}

bool PropertiesPanel::RowRect(const std::string& key, Rect& r) const {
    FZ_TRACE();
    const auto at = rows_.find(key);
    if (at == rows_.end()) return false;
    r = at->second;
    r.t = std::max(r.t, rowsArea_.t);
    r.b = std::min(r.b, rowsArea_.b);
    return r.b > r.t;
}

// A shortcut in the Options waits for its new key.
bool PropertiesPanel::Key(UINT vk, int mods, bool down) {
    FZ_TRACE();
    if (keyFor_.empty() || !down) return false;
    if (vk == VK_ESCAPE) { keyFor_.clear(); return true; }
    if (vk == VK_BACK) { shortcuts::Set(keyFor_, ""); keyFor_.clear(); app().Refresh(); return true; }
    const std::string k = shortcuts::Of(vk, mods);
    if (k.empty()) return true;   // Ctrl, Shift or Alt: the key itself comes next
    shortcuts::Set(keyFor_, k);
    keyFor_.clear();
    app().Refresh();
    return true;
}

void PropertiesPanel::Paint(Gfx& g, const Rect& content) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(content, t.panel);
    Node* n = showOptions ? nullptr : app().Primary();

    // Explanation at the bottom.
    std::wstring ex = Explanation(n);
    float exH = g.TextHeight(ex, (float)content.W() - 24, 11.5f) + 16;
    Rect exR{ content.l, content.b - exH, content.r, content.b };
    Rect area{ content.l, content.t, content.r, exR.t };

    double maxScroll = std::max(0.0, contentH_ - area.H());
    scroll_ = std::clamp(scroll_, 0.0, maxScroll);
    g.PushClip(area);
    double y = area.t + 8 - scroll_;
    rows_.clear();
    rowsArea_ = area;
    auto mark = [&](const std::string& key, double from) { if (!key.empty() && y > from) rows_.emplace(key, Rect{ area.l + 6, from, area.r - 8, y }); };
    if (showOptions) {
        g.Text(L"Options", { area.l + kPad, y, area.r - kPad, y + 24 }, 15.f, t.text, Align::Left, true);
        y += 28;
        for (auto& row : OptionRows()) { const double from = y; y += DrawOption(g, row, y, area); mark(row.key, from); }
    } else if (!n) {
        g.Text(L"Project", { area.l + kPad, y, area.r - kPad, y + 24 }, 15.f, t.text, Align::Left, true);
        y += 30;
        g.Text(Widen(app().doc.screen.Label()), { area.l + kPad, y, area.r - kPad, y + 20 }, 12.f, t.muted);
        y += 26;
        g.Text(L"Items: " + std::to_wstring([] { int c = 0; app().doc.Walk([&](Node*) { ++c; }); return c; }()),
               { area.l + kPad, y, area.r - kPad, y + 20 }, 12.f, t.muted);
        y += 26;
    } else {
        g.Text(Widen(n->name), { area.l + kPad, y, area.r - kPad, y + 22 }, 15.f, t.text, Align::Left, true);
        y += 22;
        g.Text(Widen(n->KindLabel()) + L"  \u00B7  " + Widen(n->id), { area.l + kPad, y, area.r - kPad, y + 18 }, 11.f, t.muted);
        y += 22;
        if (app().selected.size() > 1)
            g.Text(std::to_wstring(app().selected.size()) + L" items selected; showing the first.", { area.l + kPad, y, area.r - kPad, y + 18 }, 11.f, t.warn), y += 20;
        for (auto& row : PropertyRows()) {
            if (!When(n, row.when)) continue;
            const double from = y;
            y += DrawRow(g, row, n, y, area);
            mark(row.key, from);
        }
    }
    contentH_ = y + scroll_ - area.t + 12;
    if (auto at = rows_.find(reveal_); at != rows_.end()) {
        reveal_.clear();
        if (at->second.t < area.t + 8 || at->second.b > area.b - 8) { scroll_ += at->second.t - area.t - area.H() / 3; Invalidate(); }
    }
    g.PopClip();

    if (contentH_ > area.H()) {
        double h = std::max(24.0, area.H() * area.H() / contentH_);
        double sy = area.t + (area.H() - h) * (scroll_ / std::max(1.0, contentH_ - area.H()));
        g.FillRound({ area.r - 5, sy, area.r - 2, sy + h }, 1.5f, t.border);
    }
    g.FillRect(exR, t.header);
    g.Text(ex, exR.Inset(12, 8), 11.5f, t.muted, Align::Left, false, false, true);
}

} // namespace fz
