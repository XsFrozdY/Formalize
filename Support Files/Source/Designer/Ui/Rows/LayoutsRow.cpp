// A settings row: the UI's layouts.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::LayoutsRow(Gfx& g, const PropRow&, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    const Theme& t = T();
    const std::string id = n->id;
    const double y0 = y;
    const auto list = layouts::Of(n);
    const std::string active = layouts::Active(n);
    auto act = [id](const char* what, std::function<void(Node*)> fn) {
        app().Guard(what, [&] { if (Node* u = app().doc.Find(id)) { fn(u); app().Changed(what); } });
    };
    y += 8;
    ui.Heading(g, { r.l, y, r.r, y + 22 }, L"Layouts");
    y += 28;
    if (list.empty()) {
        g.Text(L"One arrangement. Add a layout to keep this one and make another.", { r.l, y, r.r, y + 20 }, 11.5f, t.muted);
        y += 24;
    }
    for (auto& e : list) {
        const Rect row{ r.l, y, r.r, y + 26 };
        const bool on = e.id == active;
        g.FillRect(row, on ? t.accent : ui.Hot(row) ? t.panel2.Mix(t.accent, 0.2f) : t.panel2);
        g.DrawRect(row, on ? t.accent : t.border);
        g.Text(Widen(e.name), { row.l + 10, row.t, row.r - 80, row.b }, 12.f, on ? Color::Rgb(0xFFFFFF) : t.text);
        if (on) g.Text(L"shown", { row.r - 76, row.t, row.r - 10, row.b }, 11.f, Color::Rgb(0xFFFFFF), Align::Right);
        Hit& h = ui.Add(row, "layout:" + e.name);
        const std::string to = e.id;
        h.click = [act, to] { act("Switch layout", [&](Node* u) { layouts::Switch(app().doc, u, to); }); };
        h.tipTitle = Widen(e.name);
        h.tip = L"Shows this layout. Every Widget goes to its place, size and visibility in it.";
        y += 29;
    }
    y += 3;
    const double w = (r.W() - 12) / 3;
    auto cell = [&](int i) { return Rect{ r.l + i * (w + 6), y, r.l + i * (w + 6) + w, y + 26 }; };
    ui.Button(g, cell(0), L"Add", [this, act] {
        const std::wstring name = dialogs::AskText(hwnd(), L"Add layout", L"The new layout's name. It starts as a copy of the one shown.", L"New layout");
        if (!Trim(Narrow(name)).empty()) act("Add layout", [&](Node* u) { layouts::Add(app().doc, u, Narrow(name)); });
    }, false, list.size() < 20, L"The first one you add keeps the arrangement drawn so far.");
    ui.Button(g, cell(1), L"Rename", [this, act, active, n] {
        const std::wstring name = dialogs::AskText(hwnd(), L"Rename layout", L"The layout's name, as players see it.", Widen(layouts::NameOf(n, active)));
        if (!Trim(Narrow(name)).empty()) act("Rename layout", [&](Node* u) { layouts::Rename(u, active, Narrow(name)); });
    }, false, !list.empty(), L"Renames the layout shown.");
    ui.Button(g, cell(2), L"Delete", [act, active] { act("Delete layout", [&](Node* u) { layouts::Remove(app().doc, u, active); }); },
              false, list.size() > 1, L"Deletes the layout shown; the first of the others is shown instead.");
    y += 32;
    ui.Dropdown(g, { r.l, y, r.r, y + 26 }, L"Arrange like", L"(choose)", [this, act](const Rect& s) {
        std::vector<MenuItem> items;
        for (auto& name : layouts::Ready()) { MenuItem m; m.label = Widen(name); m.value = name; items.push_back(m); }
        std::string pick;
        if (ShowMenu(hwnd(), s, items, pick, s.W()) && !pick.empty()) act("Arrange", [&](Node* u) {
            const int k = layouts::Arrange(app().doc, u, pick);
            app().status = std::to_wstring(k) + (k == 1 ? L" Widget placed." : L" Widgets placed.");
        });
    }, L"Puts every Widget where its frame type sits in a ready-made arrangement (in the layout shown). Move them on from there.");
    y += 34;
    return y - y0;
}

} // namespace fz
