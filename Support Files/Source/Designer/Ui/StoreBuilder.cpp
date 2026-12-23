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

    // 1. what this is, and how far it is
    const Rect top{ r.l, r.t, r.r, r.t + 132 };
    g.FillRound(top, 6, t.panel);
    g.DrawRound(top, 6, t.border);
    g.Text(L"Build a UI from the store", { top.l + 14, top.t + 10, top.r - 14, top.t + 32 }, 15.f, t.text, Align::Left, true);
    g.Text(L"Choose a part for every line below, from anybody's uploads or your own uploaded ones. Once the list is full you can save it as a UI and share it.",
           { top.l + 14, top.t + 32, top.r - 14, top.t + 66 }, 12.f, t.muted, Align::Left, false, false, true);
    const Rect track{ top.l + 14, top.t + 72, top.r - 130, top.t + 82 };
    g.FillRound(track, 5, t.panel2);
    if (have && !slots.empty()) g.FillRound({ track.l, track.t, track.l + std::max(10.0, track.W() * have / (double)slots.size()), track.b }, 5, full ? t.ok : t.accent);
    g.Text(std::to_wstring(have) + L" of " + std::to_wstring(slots.size()), { track.r + 10, track.t - 6, top.r - 14, track.b + 6 }, 12.f, t.text, Align::Right, true);
    const double by = top.t + 94;
    ui.TextField(g, { top.l + 14, by, top.r - 430, by + 26 }, L"Name", buildName_, [this](const std::wstring& s) { buildName_ = s; Invalidate(); }, false, L"");
    ui.Button(g, { top.r - 420, by, top.r - 300, by + 26 }, L"Save as a UI", [this] { FinishBuild(false); }, true, full);
    ui.Button(g, { top.r - 292, by, top.r - 136, by + 26 }, L"Share as a UI Pack", [this] { FinishBuild(true); }, false, full && !store::SignedInAs().empty());
    ui.Button(g, { top.r - 128, by, top.r - 14, by + 26 }, L"Clear the list", [this] {
        if (dialogs::Confirm(hwnd(), L"UI Builder", L"Take every part off the list?")) { b::Clear(""); Invalidate(); }
    }, false, have > 0);

    // 2. the checklist, a box for the Widgets and one for the Windows
    double y = top.b + 14;
    for (const char* group : { "Widgets", "Windows" }) {
        std::vector<const b::Slot*> rows;
        int done = 0;
        for (auto& s : slots) if (s.group == group) { rows.push_back(&s); done += b::Of(chosen, s.key) ? 1 : 0; }
        if (rows.empty()) continue;
        const Rect box{ r.l, y, r.r, y + 38 + rows.size() * 30 + 6 };
        g.FillRound(box, 6, t.panel);
        g.DrawRound(box, 6, t.border);
        g.Text(Widen(group), { box.l + 14, box.t + 8, box.r - 120, box.t + 30 }, 14.f, t.text, Align::Left, true);
        g.Text(std::to_wstring(done) + L" of " + std::to_wstring(rows.size()), { box.r - 120, box.t + 8, box.r - 14, box.t + 30 }, 12.f, done == (int)rows.size() ? t.ok : t.muted, Align::Right);
        double ry = box.t + 36;
        for (const b::Slot* s : rows) {
            g.Line({ box.l + 1, ry + 0.5 }, { box.r - 1, ry + 0.5 }, t.border);
            const b::Choice* c = b::Of(chosen, s->key);
            const std::string key = s->key;
            const Rect mark{ box.l + 14, ry + 8, box.l + 28, ry + 22 };
            if (c) { g.FillRound(mark, 3, t.ok); g.Text(L"\u2713", mark, 11.f, Color::Rgb(0xFFFFFF), Align::Center, true); } else g.DrawRound(mark, 3, t.border);
            const double mid = box.l + 38 + (box.W() - 38) * 0.32;
            g.Text(Widen(s->label), { mark.r + 10, ry, mid, ry + 30 }, 12.f, t.text);
            if (c) {
                const Prog p = Live(c->entry);
                std::wstring say = Widen(c->name) + L"  \u2022  by " + Widen(c->by);
                if (p.busy) say += L"  \u2022  downloading " + std::to_wstring((int)std::lround(p.pct)) + L" %";
                else if (p.failed) say += L"  \u2022  " + p.status;
                g.Text(say, { mid + 8, ry, box.r - 170, ry + 30 }, 12.f, p.failed ? t.danger : t.muted);
                ui.Button(g, { box.r - 44, ry + 4, box.r - 14, ry + 26 }, L"\u00D7", [this, key] { b::Clear(key); Invalidate(); });
            } else {
                const size_t n = b::Offers(*s, index_).size();
                g.Text(n ? std::to_wstring(n) + L" in the store" : L"Nobody has uploaded one yet", { mid + 8, ry, box.r - 170, ry + 30 }, 12.f, t.muted);
            }
            const Rect pick{ box.r - 160, ry + 4, box.r - 52, ry + 26 };
            ui.Button(g, pick, c ? L"Change\u2026" : L"Choose\u2026", [this, key, pick] { ChoosePart(key, ToScreen(pick)); }, false, !b::Offers(*s, index_).empty());
            ry += 30;
        }
        y = box.b + 14;
    }
    contentH_ = y - r.t + 20;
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
