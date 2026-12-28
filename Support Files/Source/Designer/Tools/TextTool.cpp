// Text: click to place a text, type, drag to move (checklist 1.3). It becomes a
// Text Component, which can later take any Component role through its settings.
#include "Tools/Tool.h"
#include "Core/Trace.h"
#include "Tools/ToolHelpers.h"
#include "Ui/CanvasPanel.h"
#include "Core/Text.h"

namespace fz {

class TextTool : public Tool {
    std::string dragId_;
    Vec2 down_{};
    ShapeSnapshot snap_;
    bool moved_ = false;

    static bool IsText(const Node* n) { return n && n->level == Level::Component && n->Prop("role") == "text"; }

    void EditText(CanvasPanel& c, Node* n) {
        Rect b = n->shape->Bounds();
        const Vec2 by = c.PoseShift(n);
        b = { b.l + by.x, b.t + by.y, b.r + by.x, b.b + by.y };
        Vec2 a = c.ToScreen({ b.l, b.t }), z = c.ToScreen({ b.r, b.b });
        std::string id = n->id;
        c.BeginEdit({ a.x, a.y, std::max(z.x, a.x + 120), std::max(z.y, a.y + 24) }, Widen(n->Prop("text.value")),
                    [id](const std::wstring& v, bool ok) {
                        Node* t = app().doc.Find(id);
                        if (!t) return;
                        if (ok) { t->PutProp("text.value", Narrow(v)); app().Changed("Edit text"); }
                    });
    }

public:
    std::wstring Hint() override { return L"Text: click to place a text and type. Drag a text to move it. Double-click a text to edit it."; }
    bool Busy() const override { return !dragId_.empty(); }

    void Down(CanvasPanel& c, const ToolInput& in) override {
    FZ_TRACE();
        if (in.button != 0) return;
        Node* hit = c.ComponentAt(in.raw);
        if (IsText(hit)) {
            app().Select(hit);
            dragId_ = hit->id;
            down_ = in.raw;
            moved_ = false;
            snap_.Take({ hit });
            return;
        }
        // Place a new text: a Visual Component whose region is its text box.
        Node* holder = app().EnsureComponentHolder();
        Node* n = app().doc.Create(Level::Component, holder, -1, "Text");
        n->shape = std::make_unique<Shape>();
        Vec2 p = in.world;
        double w = 200, h = 28;
        Vec2 corners[4] = { p, { p.x + w, p.y }, { p.x + w, p.y + h }, { p.x, p.y + h } };
        for (auto& q : corners) { PathPoint pp; pp.p = q; n->shape->points.push_back(pp); }
        n->shape->closed = true;
        n->shape->fillOn = false;
        n->shape->strokeOn = false;
        n->PutProp("role", "text");
        n->PutProp("text.value", "Text");
        n->PutProp("text.size", "14");
        n->PutProp("text.align", "LEFT");
        n->PutProp("text.color", "#FFFFFF");
        n->PutProp("text.outline", "OUTLINE");
        app().Select(n);
        app().Changed("Add text");
        EditText(c, n);
    }

    void Move(CanvasPanel& c, const ToolInput& in) override {
        if (dragId_.empty()) return;
        Node* n = app().doc.Find(dragId_);
        const Shape* s = n ? snap_.Of(n) : nullptr;
        if (!s) return;
        Rect b = s->Bounds();
        Vec2 tl{ b.l, b.t };
        Vec2 d = c.Snap(tl + (in.raw - down_), in.mods) - tl;
        if (d.Len() > 0.01) moved_ = true;
        *n->shape = *s;
        n->shape->Translate(n->parent ? c.Unpose(n->parent, d) : d);
        c.Invalidate();
    }

    void Up(CanvasPanel&, const ToolInput&) override {
        if (!dragId_.empty() && moved_) app().Changed("Move text");
        dragId_.clear();
    }

    void DoubleClick(CanvasPanel& c, const ToolInput& in) override {
        Node* hit = c.ComponentAt(in.raw);
        if (IsText(hit)) EditText(c, hit);
    }

    CursorKind Cursor(CanvasPanel& c, const ToolInput& in) override {
        Node* hit = c.ComponentAt(in.raw);
        return IsText(hit) ? CursorKind::Move : CursorKind::Text;
    }
};

std::unique_ptr<Tool> MakeTextTool() { return std::make_unique<TextTool>(); }

} // namespace fz
