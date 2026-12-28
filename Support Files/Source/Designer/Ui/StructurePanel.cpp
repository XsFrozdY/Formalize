#include "Ui/StructurePanel.h"
#include "Tools/Modes.h"
#include "App.h"
#include "Ui/Theme.h"
#include "Ui/PopupMenu.h"
#include "Ui/PropertiesPanel.h"
#include "Ui/Cursors.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>

namespace fz {

namespace {
const double kBottom = 38;     // New / Remove row
const double kIndent = 16;
std::string LevelIcon(const Node* n) {
    FZ_TRACE();
    switch (n->level) {
    case Level::UI: return "presets";
    case Level::Window: return "element";
    case Level::Widget: return "select";
    case Level::Component: return n->Prop("role") == "text" ? "text" : n->action ? "pathing" : n->Blank() ? "trigger" : "draw";
    case Level::Effect: return n->support ? "stack" : "vfx";
    }
    return "select";
}
} // namespace

StructurePanel::StructurePanel() : Panel(L"Structure", "structure", true) { readable_ = false; }

Rect StructurePanel::ListRect() const {
    FZ_TRACE();
    Rect c = Content();
    c.b -= kBottom;
    return c;
}

void StructurePanel::BuildRows() {
    FZ_TRACE();
    rows_.clear();
    std::function<void(Node*, int)> add = [&](Node* n, int d) {
        rows_.push_back({ n, d, {} });
        if (!n->folded) for (auto& c : n->children) add(c.get(), d + 1);
    };
    for (auto& r : app().doc.roots) add(r.get(), 0);
    Rect L = ListRect();
    // (a free row at the end of a long list: dropping there = top level)
    double maxScroll = std::max(0.0, (rows_.size() + 1) * rowH_ - L.H());
    if (rows_.size() * rowH_ <= L.H()) maxScroll = 0;
    scroll_ = std::clamp(scroll_, 0.0, maxScroll);
    for (size_t i = 0; i < rows_.size(); ++i) {
        double y = L.t + i * rowH_ - scroll_;
        rows_[i].r = { L.l, y, L.r - 8, y + rowH_ };
    }
}

int StructurePanel::RowAt(Vec2 p) const {
    FZ_TRACE();
    if (!ListRect().Contains(p)) return -1;
    for (size_t i = 0; i < rows_.size(); ++i) if (rows_[i].r.Contains(p)) return (int)i;
    return -1;
}

void StructurePanel::ScrollTo(int row) {
    FZ_TRACE();
    Rect L = ListRect();
    double top = row * rowH_;
    if (top < scroll_) scroll_ = top;
    else if (top + rowH_ > scroll_ + L.H()) scroll_ = top + rowH_ - L.H();
}

bool StructurePanel::Locked() const { return !modes::Allowed("panels", modes::Now()); }

void StructurePanel::Paint(Gfx& g, const Rect& content) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(content, t.panel);

    // Selecting on the canvas scrolls the row into view.
    Node* prim = app().Primary();
    if (prim && prim->id != lastPrimary_) {
        for (Node* p = prim->parent; p; p = p->parent) p->folded = false;
        BuildRows();
        for (size_t i = 0; i < rows_.size(); ++i) if (rows_[i].node == prim) ScrollTo((int)i);
    }
    lastPrimary_ = prim ? prim->id : "";
    BuildRows();

    Rect L = ListRect();
    g.PushClip(L);
    if (rows_.empty()) {
        g.Text(L"Nothing here yet.\nPress New to add a UI, or draw on the canvas.", L.Inset(12), 12.5f, t.muted, Align::Left, false, false, true);
    }
    Node* dropHolder = nullptr; int dropIndex = -1, dropRow = -1; Drop dk = Drop::None;
    if (dragging_) DropTarget(mouse_, dropHolder, dropIndex, dk, dropRow);

    for (size_t i = 0; i < rows_.size(); ++i) {
        const Row& row = rows_[i];
        if (row.r.b < L.t || row.r.t > L.b) continue;
        Node* n = row.node;
        bool sel = app().IsSelected(n);
        bool hot = !dragging_ && row.r.Contains(ui.Mouse());
        if (sel) g.FillRect(row.r, t.accentDim);
        else if (hot) g.FillRect(row.r, t.panel2);
        if (dragging_ && (int)i == dropRow && dk == Drop::Inside) g.DrawRect(row.r.Inset(1), t.accent, 1.5f);

        double x = row.r.l + 6 + row.depth * kIndent;
        double cy = (row.r.t + row.r.b) / 2;
        // Fold arrow with a count of what's inside.
        if (!n->children.empty()) {
            Rect fr{ x, cy - 7, x + 14, cy + 7 };
            g.Icon(n->folded ? "chevron_right" : "chevron_down", fr, 0.8f);
        }
        x += 16;
        // Eye
        Rect er{ x, cy - 8, x + 16, cy + 8 };
        g.Icon(n->visible ? "eye" : "eye_off", er, n->visible ? 0.9f : 0.45f);
        x += 22;
        g.Icon(LevelIcon(n), { x, cy - 7, x + 14, cy + 7 }, 0.7f);
        x += 19;
        // Stack level badge on the right.
        std::wstring stack = L"S" + std::to_wstring(n->stack);
        float sw = g.TextWidth(stack, 10.5f) + 10;
        Rect sb{ row.r.r - sw - 4, cy - 8, row.r.r - 4, cy + 8 };
        g.FillRound(sb, 4, t.panel2);
        g.Text(stack, sb, 10.5f, t.muted, Align::Center);
        double right = sb.l - 4;
        if (!n->children.empty()) {
            std::wstring cnt = std::to_wstring(n->CountDescendants());
            float cw = g.TextWidth(cnt, 10.5f) + 6;
            g.Text(cnt, { right - cw, row.r.t, right, row.r.b }, 10.5f, t.muted, Align::Right);
            right -= cw + 4;
        }
        Color nc = EffectivelyVisible(n) ? t.text : t.muted;
        g.Text(Widen(n->name), { x, row.r.t, right, row.r.b }, 12.5f, nc, Align::Left, n->IsContainer() && n->level == Level::UI);
    }
    // Drop line
    if (dragging_ && dk != Drop::None && dk != Drop::Inside) {
        double y;
        if (dk == Drop::Top || dropRow < 0) y = rows_.empty() ? L.t : rows_.back().r.b;
        else y = dk == Drop::Before ? rows_[dropRow].r.t : rows_[dropRow].r.b;
        g.Line({ L.l + 4, y }, { L.r - 12, y }, t.accent, 2.f);
    }
    g.PopClip();

    // Scroll bar
    double total = rows_.size() * rowH_;
    if (total > L.H()) {
        total += rowH_;   // (the free one)
        double h = std::max(24.0, L.H() * L.H() / total);
        double y = L.t + (L.H() - h) * (scroll_ / (total - L.H()));
        g.FillRound({ L.r - 6, y, L.r - 2, y + h }, 2, t.border);
    }

    // New / Remove
    Rect bar{ content.l, content.b - kBottom, content.r, content.b };
    g.FillRect(bar, t.header);
    double half = (bar.W() - 18) / 2;
    Rect nb{ bar.l + 6, bar.t + 6, bar.l + 6 + half, bar.b - 6 };
    Rect rb{ nb.r + 6, nb.t, bar.r - 6, nb.b };
    ui.Button(g, nb, L"New", [this, nb] { ShowNewMenu(ToScreen(nb)); }, true, true,
              L"Adds the level below the selected item (a UI when nothing is selected). Pick another level from the menu.");
    ui.Button(g, rb, L"Remove", [] { app().DeleteSelection(); }, false, !app().selected.empty(),
              L"Removes the selected item and everything inside it, after asking.");
}

void StructurePanel::ShowNewMenu(const Rect& anchor) {
    FZ_TRACE();
    Node* p = app().Primary();
    Level def = p ? (p->level == Level::Effect ? Level::Effect : ChildLevelOf(p->level)) : Level::UI;
    std::vector<MenuItem> items;
    items.push_back(MenuItem::Header(L"New"));
    const Level all[] = { Level::UI, Level::Window, Level::Widget, Level::Component, Level::Effect };
    for (Level l : all) {
        MenuItem m;
        m.label = Widen(LevelName(l));
        if (l == Level::Component) m.label = L"Visual Component";
        if (l == Level::Effect) m.label = L"Effect";
        m.value = LevelKey(l);
        m.checked = l == def;
        items.push_back(m);
        if (l == Level::Component) { MenuItem a; a.label = L"Action Component (bar)"; a.value = "component.action"; items.push_back(a);
                                       MenuItem b; b.label = L"Blank Action (no picture)"; b.value = "component.blank"; items.push_back(b); }
        if (l == Level::Effect) { MenuItem s; s.label = L"Support Effect"; s.value = "effect.support"; items.push_back(s); }
    }
    std::string pick;
    if (ShowMenu(hwnd(), anchor, items, pick)) MakeNew(pick);
}

void StructurePanel::MakeNew(const std::string& pick) {
    FZ_TRACE();
    app().Guard("New item", [&] {
        bool action = pick == "component.action", blank = pick == "component.blank", support = pick == "effect.support";
        Level l = action || blank ? Level::Component : support ? Level::Effect : LevelFromKey(pick, Level::UI);
        Node* n = app().NewItem(l, app().Primary());
        if (!n) return;
        if (action) { n->action = true; n->name = app().doc.UniqueName(n->parent, "Action Component", n); }
        if (blank) { PropertiesPanel::Set(n, "@action", "2"); n->name = app().doc.UniqueName(n->parent, "Blank Action", n); }
        if (support) { n->support = true; n->name = app().doc.UniqueName(n->parent, "Support Effect", n); }
        app().Select(n);
        app().Changed("New " + n->name);
    });
}

void StructurePanel::DropTarget(Vec2 p, Node*& holder, int& index, Drop& kind, int& row) const {
    FZ_TRACE();
    holder = nullptr; index = -1; kind = Drop::None; row = -1;
    Node* moving = app().doc.Find(pressId_);
    if (!moving) return;
    Rect L = ListRect();
    int i = -1;
    for (size_t k = 0; k < rows_.size(); ++k) if (rows_[k].r.Contains(p)) i = (int)k;
    if (i < 0) {
        if (p.y >= (rows_.empty() ? L.t : rows_.back().r.b) && moving->IsContainer()) { kind = Drop::Top; index = -1; }
        return;
    }
    Node* over = rows_[i].node;
    if (over == moving || moving->IsAncestorOf(over)) return;          // nothing can go inside itself
    row = i;
    double f = (p.y - rows_[i].r.t) / rowH_;
    Node* parent = over->parent;
    bool siblingOk = parent ? CanHold(parent->level, moving->level) : moving->IsContainer();
    if (f < 1.0 / 3.0 && siblingOk) { kind = Drop::Before; holder = parent; index = over->IndexInParent(); return; }
    if (CanHold(over->level, moving->level)) { kind = Drop::Inside; holder = over; index = -1; return; }
    if (siblingOk) { kind = Drop::After; holder = parent; index = over->IndexInParent() + 1; return; }
    row = -1;
}

void StructurePanel::MouseDown(Vec2 p, int b, int mods) {
    FZ_TRACE();
    BuildRows();
    Rect L = ListRect();
    double total = rows_.size() * rowH_;
    if (total > L.H()) total += rowH_;
    if (b == 0 && total > L.H() && p.x >= L.r - 8 && L.Contains(p)) { scrollDrag_ = true; mouse_ = p; return; }
    int i = RowAt(p);
    if (i < 0) { if (b == 0) app().SelectNone(); return; }   // any empty spot of the panel
    Node* n = rows_[i].node;
    double x = rows_[i].r.l + 6 + rows_[i].depth * kIndent;
    if (b == 0 && !n->children.empty() && p.x >= x && p.x < x + 16) { n->folded = !n->folded; Invalidate(); return; }
    if (b == 0 && p.x >= x + 16 && p.x < x + 36) {
        n->visible = !n->visible;
        app().Changed(n->visible ? "Show " + n->name : "Hide " + n->name);
        return;
    }
    if (b == 1) {
        if (!app().IsSelected(n)) app().Select(n);
        ContextMenu(n, p);
        return;
    }
    if (b != 0) return;
    if (HasMod(mods, Mods::Ctrl)) {
        if (app().IsSelected(n)) {
            std::vector<Node*> keep;
            for (Node* s : app().Selection()) if (s != n) keep.push_back(s);
            app().SetSelection(keep);
        } else app().Select(n, true);
    } else if (!app().IsSelected(n)) app().Select(n);
    else app().ShowSelected();
    app().doc.Touch(n);
    pressing_ = true;
    dragging_ = false;
    pressAt_ = p;
    pressId_ = n->id;
    mouse_ = p;
}

void StructurePanel::MouseMove(Vec2 p, int) {
    FZ_TRACE();
    if (scrollDrag_) {
        Rect L = ListRect();
        double total = rows_.size() * rowH_;
        if (total > L.H()) total += rowH_;
        scroll_ += (p.y - mouse_.y) * total / std::max(1.0, L.H());
        mouse_ = p;
        Invalidate();
        return;
    }
    mouse_ = p;
    if (pressing_ && !dragging_ && Dist(p, pressAt_) > 5) dragging_ = true;
    if (dragging_) {
        Rect L = ListRect();
        if (p.y < L.t + 10) scroll_ -= 6;
        if (p.y > L.b - 10) scroll_ += 6;
        Invalidate();
    }
}

void StructurePanel::MouseUp(Vec2 p, int b, int) {
    FZ_TRACE();
    scrollDrag_ = false;
    if (b != 0 || !pressing_) return;
    pressing_ = false;
    if (!dragging_) return;
    dragging_ = false;
    Node* holder; int index, row; Drop kind;
    DropTarget(p, holder, index, kind, row);
    Node* n = app().doc.Find(pressId_);
    if (!n || kind == Drop::None) { Invalidate(); return; }
    app().Guard("Move in tree", [&] {
        if (app().doc.Move(n, kind == Drop::Top ? nullptr : holder, index)) {
            n->name = app().doc.UniqueName(n->parent, n->name, n);
            app().Changed("Move " + n->name);
        }
    });
}

void StructurePanel::MouseWheel(Vec2, int delta, int) {
    FZ_TRACE();
    scroll_ -= delta / 120.0 * rowH_ * 3;
    Invalidate();
}

void StructurePanel::Rename(Node* n) {
    FZ_TRACE();
    BuildRows();
    for (size_t i = 0; i < rows_.size(); ++i) {
        if (rows_[i].node != n) continue;
        ScrollTo((int)i);
        BuildRows();
        Rect r = rows_[i].r;
        r.l += 6 + rows_[i].depth * kIndent + 57;
        std::string id = n->id;
        BeginEdit(r, Widen(n->name), [id](const std::wstring& v, bool ok) {
            Node* t = app().doc.Find(id);
            std::string nv = Trim(Narrow(v));
            if (!t || !ok || nv.empty() || nv == t->name) return;
            t->name = app().doc.UniqueName(t->parent, nv, t);
            app().Changed("Rename " + t->name);
        });
        return;
    }
}

void StructurePanel::DoubleClick(Vec2 p, int) {
    FZ_TRACE();
    BuildRows();
    int i = RowAt(p);
    if (i < 0) return;
    double x = rows_[i].r.l + 6 + rows_[i].depth * kIndent + 36;
    if (p.x >= x) Rename(rows_[i].node);
}

bool StructurePanel::Key(UINT vk, int mods, bool down) {
    FZ_TRACE();
    if (!down) return false;
    if (vk == VK_ESCAPE && dragging_) { dragging_ = pressing_ = false; Invalidate(); return true; }
    Node* n = app().Primary();
    if (vk == VK_F2 && n) { Rename(n); return true; }
    if (vk == VK_DELETE && n) { app().DeleteSelection(); return true; }
    if ((vk == VK_UP || vk == VK_DOWN) && !HasMod(mods, Mods::Ctrl)) {
        BuildRows();
        int cur = -1;
        for (size_t i = 0; i < rows_.size(); ++i) if (rows_[i].node == n) cur = (int)i;
        int nx = std::clamp(cur + (vk == VK_UP ? -1 : 1), 0, (int)rows_.size() - 1);
        if (!rows_.empty()) { app().Select(rows_[nx].node); ScrollTo(nx); }
        return true;
    }
    if ((vk == VK_LEFT || vk == VK_RIGHT) && n && !n->children.empty()) { n->folded = vk == VK_LEFT; Invalidate(); return true; }
    return false;
}

HCURSOR StructurePanel::Cursor(Vec2) {
    FZ_TRACE();
    if (dragging_) {
        Node* h; int idx, row; Drop k;
        DropTarget(mouse_, h, idx, k, row);
        return cursors::Get(k == Drop::None ? CursorKind::No : CursorKind::Move);
    }
    return nullptr;
}

void StructurePanel::ContextMenu(Node* n, Vec2 p) {
    FZ_TRACE();
    std::vector<MenuItem> items;
    items.push_back(MenuItem::Header(Widen(n->name) + L"  (" + Widen(n->KindLabel()) + L")"));
    auto add = [&](const wchar_t* l, const char* v, const wchar_t* hint = L"") { MenuItem m; m.label = l; m.value = v; m.hint = hint; items.push_back(m); };
    add(L"Rename", "rename", L"F2");
    add(L"Copy", "copy", L"Ctrl+C");
    if (app().CanPaste()) add(L"Paste", "paste", L"Ctrl+V");
    add(n->visible ? L"Hide" : L"Show", "eye");
    items.push_back(MenuItem::Sep());
    add(L"Raise Stack level", "stack.up");
    add(L"Lower Stack level", "stack.down");
    items.push_back(MenuItem::Sep());
    add(L"Remove", "remove", L"Del");
    Rect s = ToScreen({ p.x, p.y, p.x, p.y });
    std::string pick;
    if (!ShowMenu(hwnd(), s, items, pick)) return;
    if (pick == "rename") Rename(n);
    else if (pick == "copy") app().Copy();
    else if (pick == "paste") app().Paste(false);
    else if (pick == "eye") { n->visible = !n->visible; app().Changed("Show / hide"); }
    else if (pick == "stack.up") { n->stack = std::min(n->stack + 1, 1000000000); app().Changed("Stack level"); }
    else if (pick == "stack.down") { n->stack = std::max(n->stack - 1, 0); app().Changed("Stack level"); }
    else if (pick == "remove") app().DeleteSelection();
}

} // namespace fz
