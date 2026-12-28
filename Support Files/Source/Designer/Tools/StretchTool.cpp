// Stretch (checklist 1.3): resize a shape or bar; with a Window selected, a click
// inside stretches all its shapes at once. Per-line stretch modes: click lines of
// the selected shape (Shift = several) and pick a mode from the menu at the pointer:
// Static, Horizontal, Vertical, Both (Exclusive), Both (Non-Exclusive).
// Used in game when a window or frame changes size.
#include "Tools/Tool.h"
#include "Core/Trace.h"
#include "Tools/ToolHelpers.h"
#include "Tools/BarPath.h"
#include "Ui/CanvasPanel.h"
#include "Ui/PopupMenu.h"
#include "Ui/Theme.h"
#include "Core/Text.h"
#include <algorithm>

namespace fz {

namespace {
const char* kModes[] = { "static", "horizontal", "vertical", "both.exclusive", "both.nonexclusive" };
const wchar_t* kModeLabels[] = { L"Static", L"Horizontal", L"Vertical", L"Both (Exclusive)", L"Both (Non-Exclusive)" };

// Line modes are kept on the Component as "stretch.lines" = "seg=mode;seg=mode".
std::map<int, std::string> ReadModes(const Node* n) {
    FZ_TRACE();
    std::map<int, std::string> m;
    for (auto& part : Split(n->Prop("stretch.lines"), ';')) {
        auto kv = Split(part, '=');
        if (kv.size() == 2 && !kv[0].empty()) m[std::atoi(kv[0].c_str())] = kv[1];
    }
    return m;
}
void WriteModes(Node* n, const std::map<int, std::string>& m) {
    FZ_TRACE();
    std::string out;
    for (auto& kv : m) { if (!out.empty()) out += ";"; out += std::to_string(kv.first) + "=" + kv.second; }
    n->PutProp("stretch.lines", out);
}
Color ModeColor(const std::string& m) {
    FZ_TRACE();
    if (m == "horizontal") return Color::Rgb(0x4FA3FF);
    if (m == "vertical") return Color::Rgb(0x3FBF9F);
    if (m == "both.exclusive") return Color::Rgb(0xE0A33A);
    if (m == "both.nonexclusive") return Color::Rgb(0xC46BE0);
    return Color::Rgb(0x8695A7);
}
} // namespace

class StretchTool : public Tool {
    bool dragging_ = false;
    int handle_ = -1;
    Rect startBox_{};
    ShapeSnapshot snap_;
    std::vector<Node*> nodes_;
    std::vector<int> lines_;

    static Vec2 HandlePos(const Rect& b, int i) {
        switch (i) {
        case 0: return { b.l, b.t }; case 1: return { (b.l + b.r) / 2, b.t }; case 2: return { b.r, b.t };
        case 3: return { b.r, (b.t + b.b) / 2 }; case 4: return { b.r, b.b }; case 5: return { (b.l + b.r) / 2, b.b };
        case 6: return { b.l, b.b }; default: return { b.l, (b.t + b.b) / 2 };
        }
    }

    std::vector<Node*> Targets() const {
        Node* p = app().Primary();
        if (!p) return {};
        return ShapeNodes({ p });     // a Window or Widget stretches everything inside it
    }

    Rect Box(CanvasPanel& c) const { Node* p = app().Primary(); return p ? c.NodeBounds(p) : Rect{}; }

    int HandleAt(CanvasPanel& c, Vec2 s) const {
        Rect b = Box(c);
        if (b.W() <= 0 && b.H() <= 0) return -1;
        // The nearest handle wins (on a small or thin box they sit close together).
        int best = -1; double bestD = 7.0001;
        for (int i = 0; i < 8; ++i) {
            double d = Dist(c.ToScreen(HandlePos(b, i)), s);
            if (d < bestD) { bestD = d; best = i; }
        }
        return best;
    }

public:
    std::wstring Hint() override {
    FZ_TRACE();
        return L"Stretch: drag a handle to resize. Click a line (Shift = several) to choose how it stretches in game. With a Window selected, everything in it stretches together.";
    }
    bool Busy() const override { return dragging_; }

    void Down(CanvasPanel& c, const ToolInput& in) override {
        if (in.button != 0) return;
        int h = HandleAt(c, in.screen);
        if (h >= 0) {
            nodes_ = Targets();
            snap_.Take(nodes_);
            startBox_ = Box(c);
            handle_ = h;
            dragging_ = true;
            return;
        }
        Node* p = app().Primary();
        if (p && p->level == Level::Component && p->shape && p->shape->points.size() >= 2) {
            OutlinePos op;
            if (NearestOnOutline(*p->shape, in.raw, op) <= c.PxToWorld(6)) {
                if (!HasMod(in.mods, Mods::Shift)) lines_.clear();
                if (std::find(lines_.begin(), lines_.end(), op.segment) == lines_.end()) lines_.push_back(op.segment);
                c.Invalidate();
                std::vector<MenuItem> items;
                items.push_back(MenuItem::Header(std::to_wstring(lines_.size()) + L" line(s): stretch in game"));
                auto modes = ReadModes(p);
                std::string cur = modes.count(op.segment) ? modes[op.segment] : "static";
                for (int i = 0; i < 5; ++i) { MenuItem m; m.label = kModeLabels[i]; m.value = kModes[i]; m.checked = cur == kModes[i]; items.push_back(m); }
                POINT sp; GetCursorPos(&sp);
                std::string pick;
                if (ShowMenu(c.hwnd(), { (double)sp.x, (double)sp.y, (double)sp.x, (double)sp.y }, items, pick)) {
                    for (int s : lines_) modes[s] = pick;
                    WriteModes(p, modes);
                    app().Changed("Line stretch");
                    lines_.clear();
                }
                return;
            }
        }
        Node* hit = c.ComponentAt(in.raw);
        if (hit) {
            // Inside a selected Window: keep the Window selected so it all stretches together.
            bool inside = p && p->IsAncestorOf(hit);
            if (!inside) app().Select(hit); else app().ShowSelected();
        }
    }

    void Move(CanvasPanel& c, const ToolInput& in) override {
        if (!dragging_) return;
        Rect to = startBox_;
        Vec2 p = c.Snap(in.raw, in.mods);
        switch (handle_) {
        case 0: to.l = p.x; to.t = p.y; break; case 1: to.t = p.y; break; case 2: to.r = p.x; to.t = p.y; break;
        case 3: to.r = p.x; break; case 4: to.r = p.x; to.b = p.y; break; case 5: to.b = p.y; break;
        case 6: to.l = p.x; to.b = p.y; break; case 7: to.l = p.x; break;
        }
        if (to.W() < 1) to.r = to.l + 1;
        if (to.H() < 1) to.b = to.t + 1;
        for (Node* n : nodes_) if (auto s = snap_.Of(n)) { *n->shape = *s; n->shape->Transform(startBox_, to); RebuildBarPath(n); }
        c.Invalidate();
    }

    void Up(CanvasPanel&, const ToolInput&) override {
        if (dragging_) app().Changed("Stretch");
        dragging_ = false;
        nodes_.clear();
    }

    void DrawOverlay(CanvasPanel& c, Gfx& g) override {
        const Theme& t = T();
        Node* p = app().Primary();
        if (!p) return;
        if (p->level == Level::Component && p->shape) {
            auto modes = ReadModes(p);
            for (int s = 0; s < p->shape->SegmentCount(); ++s) {
                bool picked = std::find(lines_.begin(), lines_.end(), s) != lines_.end();
                auto it = modes.find(s);
                if (it == modes.end() && !picked) continue;
                Color col = picked ? t.selection : ModeColor(it->second);
                Vec2 prev = c.ToScreen(p->shape->SegmentPoint(s, 0));
                for (int k = 1; k <= 16; ++k) {
                    Vec2 q = c.ToScreen(p->shape->SegmentPoint(s, k / 16.0));
                    g.Line(prev, q, col, 3.f, Gfx::RoundCaps());
                    prev = q;
                }
            }
        }
        Rect b = Box(c);
        if (b.W() <= 0 && b.H() <= 0) return;
        for (int i = 0; i < 8; ++i) {
            Vec2 q = c.ToScreen(HandlePos(b, i));
            g.FillCircle(q, 4.5f, t.panel);
            g.DrawCircle(q, 4.5f, t.warn, 1.4f);
        }
    }

    CursorKind Cursor(CanvasPanel& c, const ToolInput& in) override {
        int h = dragging_ ? handle_ : HandleAt(c, in.screen);
        switch (h) {
        case 0: case 4: return CursorKind::ResizeNWSE;
        case 2: case 6: return CursorKind::ResizeNESW;
        case 1: case 5: return CursorKind::ResizeNS;
        case 3: case 7: return CursorKind::ResizeEW;
        }
        return CursorKind::Stretch;
    }
};

std::unique_ptr<Tool> MakeStretchTool() { return std::make_unique<StretchTool>(); }

} // namespace fz
