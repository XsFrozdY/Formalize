// The store window's UI Builder page (checklist 1.12, Store/UiBuilder.h): every part a complete UI needs, each
// filled with a Widget or Window somebody uploaded, then saved as a UI of your own or shared as a UI pack.
#include "App.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Store/UiBuilder.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include "Ui/StorePanel.h"
#include "Ui/Theme.h"
#include <algorithm>
#include <cmath>

namespace fz {

namespace b = store::builder;

void StorePanel::PaintBuilder(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    const auto slots = b::Slots();
    const auto chosen = b::Choices();
    int have = 0;
    for (auto& s : slots) have += b::Of(chosen, s.key) ? 1 : 0;
    const bool full = have > 0 && have == (int)slots.size();

    // 1. what this is, and what can be done with it
    const Rect top{ r.l, r.t, r.r, r.t + 132 };
    g.FillRound(top, 6, t.panel);
    g.DrawRound(top, 6, t.border);
    g.Text(L"Build a UI from the store", { top.l + 14, top.t + 10, top.r - 14, top.t + 32 }, 15.f, t.text, Align::Left, true);
    g.Text(L"Everything you add with \u201CAdd to UI Builder\u201D on a Widget's, Window's or Component's page in the store is listed here.",
           { top.l + 14, top.t + 32, top.r - 14, top.t + 66 }, 12.f, t.muted, Align::Left, false, false, true);
    const Rect track{ top.l + 14, top.t + 72, top.r - 300, top.t + 82 };
    g.FillRound(track, 5, t.panel2);
    if (have && !slots.empty()) g.FillRound({ track.l, track.t, track.l + std::max(10.0, track.W() * have / (double)slots.size()), track.b }, 5, full ? t.ok : t.accent);
    g.Text(std::to_wstring(have) + L" of " + std::to_wstring(slots.size()) + L" needed", { track.r + 10, track.t - 6, top.r - 150, track.b + 6 }, 12.f, t.text, Align::Left, true);
    ui.Button(g, { top.r - 136, track.t - 9, top.r - 14, track.b + 9 }, L"What's needed\u2026", [this] {
        const auto now = b::Choices();
        std::wstring say;
        for (const char* group : { "Widgets", "Windows" }) {
            std::wstring open;
            for (auto& s : b::Slots()) if (s.group == group && !b::Of(now, s.key)) open += (open.empty() ? L"" : L", ") + Widen(s.label);
            if (!open.empty()) say += (say.empty() ? L"" : L"\n\n") + Widen(group) + L": " + open;
        }
        dialogs::Info(hwnd(), L"UI Builder", say.empty() ? L"Everything a UI needs is on the list." : L"A UI can be saved and shared once these are added too:\n\n" + say);
    });
    const double by = top.t + 94;
    ui.TextField(g, { top.l + 14, by, top.r - 430, by + 26 }, L"Name", buildName_, [this](const std::wstring& s) { buildName_ = s; Invalidate(); }, false, L"");
    ui.Button(g, { top.r - 420, by, top.r - 300, by + 26 }, L"Save as a UI", [this] { FinishBuild(false); }, true, full);
    ui.Online().Button(g, { top.r - 292, by, top.r - 136, by + 26 }, L"Share as a UI Pack", [this] { FinishBuild(true); }, false, full && !store::SignedInAs().empty());
    ui.Button(g, { top.r - 128, by, top.r - 14, by + 26 }, L"Clear the list", [this] {
        if (dialogs::Confirm(hwnd(), L"UI Builder", L"Take every part off the list?")) { b::Clear(""); Invalidate(); }
    }, false, !chosen.empty());

    // 2. only what was added, a box for each kind
    double y = top.b + 14;
    struct Line { const b::Choice* c; const b::Slot* s; };
    std::vector<Line> kinds[3];
    for (auto& c : chosen) {
        const b::Slot* s = nullptr;
        for (auto& x : slots) if (x.key == c.slot) s = &x;
        kinds[c.slot.rfind("component:", 0) == 0 ? 2 : s && s->group == "Windows" ? 1 : 0].push_back({ &c, s });
    }
    if (chosen.empty()) {
        const Rect box{ r.l, y, r.r, y + 104 };
        g.FillRound(box, 6, t.panel);
        g.DrawRound(box, 6, t.border);
        g.Text(L"Nothing added yet", { box.l + 14, box.t + 12, box.r - 14, box.t + 34 }, 14.f, t.text, Align::Center, true);
        g.Text(L"Open a Widget or Component in the store and press \u201CAdd to UI Builder\u201D.", { box.l + 14, box.t + 34, box.r - 14, box.t + 54 }, 12.f, t.muted, Align::Center);
        const double mid = box.Center().x;
        ui.Button(g, { mid - 154, box.t + 64, mid - 4, box.t + 90 }, L"Browse the store", [this] { section_ = "All"; Go(Page::Generated); }, true);
        ui.Button(g, { mid + 4, box.t + 64, mid + 154, box.t + 90 }, L"Browse Components", [this] { section_ = "Components"; Go(Page::Generated); });
        y = box.b + 14;
    }
    for (int k = 0; k < 3; ++k) {
        if (kinds[k].empty()) continue;
        const Rect box{ r.l, y, r.r, y + 38 + kinds[k].size() * 30 + 6 };
        g.FillRound(box, 6, t.panel);
        g.DrawRound(box, 6, t.border);
        g.Text(k == 0 ? L"Widgets" : k == 1 ? L"Windows" : L"Components", { box.l + 14, box.t + 8, box.r - 120, box.t + 30 }, 14.f, t.text, Align::Left, true);
        g.Text(std::to_wstring(kinds[k].size()) + L" added", { box.r - 120, box.t + 8, box.r - 14, box.t + 30 }, 12.f, t.muted, Align::Right);
        double ry = box.t + 36;
        for (auto& line : kinds[k]) {
            g.Line({ box.l + 1, ry + 0.5 }, { box.r - 1, ry + 0.5 }, t.border);
            const std::string key = line.c->slot;
            const double mid = box.l + 14 + (box.W() - 38) * 0.34;
            g.Text(Widen(line.c->name), { box.l + 14, ry, mid, ry + 30 }, 12.f, t.text, Align::Left, true);
            const Prog p = Live(line.c->entry);
            std::wstring say = L"by " + Widen(line.c->by);
            if (line.s) say += L"  \u2022  as the " + Widen(line.s->label);
            if (p.busy) say += L"  \u2022  downloading " + std::to_wstring((int)std::lround(p.pct)) + L" %";
            else if (p.failed) say += L"  \u2022  " + p.status;
            g.Text(say, { mid + 8, ry, box.r - 170, ry + 30 }, 12.f, p.failed ? t.danger : t.muted);
            if (line.s && b::Offers(*line.s, index_).size() > 1) {
                const Rect pick{ box.r - 160, ry + 4, box.r - 52, ry + 26 };
                ui.Button(g, pick, L"Change\u2026", [this, key, pick] { ChoosePart(key, ToScreen(pick)); });
            }
            ui.Button(g, { box.r - 44, ry + 4, box.r - 14, ry + 26 }, L"\u00D7", [this, key] { b::Clear(key); Invalidate(); }, false, true, L"Takes it off the list");
            ry += 30;
        }
        y = box.b + 14;
    }
    contentH_ = y - r.t + 20;
}

void StorePanel::AddToBuilder(const store::Entry& e, const std::string& part, const std::string& name, const std::string& type, bool component) {
    FZ_TRACE();
    if (b::Added(e.id, part)) { b::Remove(e.id, part); status_ = name + " is off the UI Builder's list."; Invalidate(); return; }
    b::Add({ "", e.id, part, name, e.author }, type, component);
    status_ = name + " is in the UI Builder.";
    // its package comes along at once, so saving never has to wait
    if (!paths::Exists(paths::Support(L"Downloads\\" + Widen(e.id) + L"\\design.fpf"))) Install(e.id);
    Invalidate();
}

void StorePanel::ChoosePart(const std::string& slot, const Rect& at) {
    FZ_TRACE();
    for (auto& s : b::Slots()) {
        if (s.key != slot) continue;
        const auto offers = b::Offers(s, index_);
        const auto chosen = b::Choices();
        const b::Choice* now = b::Of(chosen, slot);
        std::vector<MenuItem> items;
        for (size_t k = 0; k < offers.size(); ++k) {
            MenuItem m;
            m.label = Widen(offers[k].name);
            m.hint = L"by " + Widen(offers[k].by) + L" (" + Widen(offers[k].entry) + L")";
            m.value = std::to_string(k);
            m.checked = now && now->entry == offers[k].entry && now->part == offers[k].part;
            items.push_back(m);
        }
        std::string pick;
        if (items.empty() || !ShowMenu(hwnd(), at, items, pick) || pick.empty()) return;
        const b::Choice c = offers[(size_t)std::stoul(pick)];
        b::Choose(c);
        // its package comes along at once, so saving never has to wait
        if (!paths::Exists(paths::Support(L"Downloads\\" + Widen(c.entry) + L"\\design.fpf"))) Install(c.entry);
        Invalidate();
        return;
    }
}

void StorePanel::FinishBuild(bool share) {
    FZ_TRACE();
    if (const auto missing = b::Missing(); !missing.empty()) {
        for (auto& e : missing) Install(e);
        status_ = "Downloading " + std::to_string(missing.size()) + (missing.size() == 1 ? " package" : " packages") + " the UI needs. Try again in a moment.";
        Invalidate();
        return;
    }
    std::string err;
    const std::wstring dir = b::Make(buildName_, err);
    if (dir.empty()) { dialogs::Info(hwnd(), L"UI Builder", L"This UI can't be made yet:\n\n" + Widen(err)); return; }
    if (share) { UploadPackage(dir); return; }
    // It opens as a new project; the package stays in Shared as it is.
    if (!app().ConfirmDiscard()) { status_ = "Saved as " + Narrow(buildName_) + " under Presets, Your own."; Invalidate(); return; }
    if (app().Load(paths::Join(dir, L"design.fpf"))) {
        app().filePath.clear();
        app().hist.Reset();
        if (app().onTitle) app().onTitle();
        app().Refresh();
    }
    status_ = "Saved as " + Narrow(buildName_) + ": it is open in the Designer, and under Presets, Your own.";
    Invalidate();
}

} // namespace fz
