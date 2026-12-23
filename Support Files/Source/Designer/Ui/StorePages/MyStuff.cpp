// The Store window: what is installed and uploaded.
#include "Ui/StorePages/StorePages.h"

namespace fz {

void StorePanel::Bar(Gfx& g, const Rect& r, const Prog& p, bool upload) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRound(r, 3, t.panel2);
    double f = std::clamp(p.pct / 100.0, 0.0, 1.0);
    // downloads: accent, done green; uploads: red while sending, a different green when done
    Color fill = p.failed ? t.danger : upload ? (f >= 1 ? t.ok.Mix(Color{ 0.2f, 0.9f, 0.8f, 1 }, 0.4f) : t.danger) : (f >= 1 ? t.ok : t.accent);
    if (f > 0) g.FillRound({ r.l, r.t, r.l + r.W() * f, r.b }, 3, fill);
    wchar_t pct[64];
    swprintf(pct, 64, L"%.0f %%", p.pct);
    std::wstring speed = p.busy && p.speed > 0 ? L"   " + Bytes(p.speed) + L"/s" : L"";
    g.Text(std::wstring(pct) + speed + L"   " + p.status, { r.l + 8, r.t, r.r - 8, r.b }, 11.f, t.text);
}

void StorePanel::PaintMyStuff(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    double x = r.l;
    auto btn = [&](const wchar_t* label, std::function<void()> fn, bool on = true) {
        double w = g.TextWidth(label, 12.f, true) + 24;
        ui.Button(g, { x, r.t, x + w, r.t + 26 }, label, fn, false, on);
        x += w + 8;
    };
    btn(L"Update All", [this] { UpdateItems(true); });
    btn(L"Update Selected", [this] { UpdateItems(false); });
    btn(L"Delete All", [this] { DeleteItems(true); });
    btn(L"Delete Selected", [this] { DeleteItems(false); });
    btn(L"Upload a package\u2026", [this] {
        std::vector<MenuItem> items;
        std::error_code ec;
        for (auto& d : std::filesystem::directory_iterator(paths::Support(L"Shared"), ec))
            if (d.is_directory() && paths::Exists(paths::Join(d.path().wstring(), L"design.fpf"))) {
                MenuItem m; m.label = d.path().filename().wstring(); m.value = Narrow(d.path().wstring()); items.push_back(m);
            }
        if (items.empty()) { status_ = "Nothing shared yet: use Share in the toolbar first."; Invalidate(); return; }
        std::string pick;
        POINT pt; GetCursorPos(&pt);
        if (ShowMenu(hwnd(), { (double)pt.x, (double)pt.y, (double)pt.x + 1, (double)pt.y + 1 }, items, pick)) UploadPackage(Widen(pick));
    }, !store::SignedInAs().empty());
    double y = r.t + 40;
    g.Text(L"Installed", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
    y += 26;
    auto inst = store::InstalledList();
    // in progress by %, idle by name
    std::sort(inst.begin(), inst.end(), [&](const store::Installed& a, const store::Installed& b) {
        bool ba = progress_.count(a.id) && progress_[a.id].busy, bb = progress_.count(b.id) && progress_[b.id].busy;
        if (ba != bb) return ba;
        if (ba) return progress_[a.id].pct > progress_[b.id].pct;
        return Lower(Widen(a.name)) < Lower(Widen(b.name));
    });
    if (inst.empty()) { g.Text(L"Nothing installed yet. Pick an entry under Generated and Download it.", { r.l, y, r.r, y + 20 }, 12.f, t.muted); y += 26; }
    for (auto& i : inst) {
        Rect row{ r.l, y, r.r, y + 30 };
        g.FillRound(row, 4, t.panel);
        std::string id = i.id;
        ui.Checkbox(g, { row.l + 6, row.t + 5, row.l + 26, row.t + 25 }, L"", ticked_[id], [this, id](bool v) { ticked_[id] = v; Invalidate(); });
        g.Text(Widen(i.name) + L"  v" + std::to_wstring(i.version) + L"  \u2022 " + Widen(i.section), { row.l + 34, row.t, row.l + 360, row.b }, 12.f, t.text);
        Prog p = Live(id);
        if (!p.busy && !p.failed) {
            const store::Entry* e = Find(id);
            bool update = e && e->sha512 != i.sha512;
            p.pct = update ? 0 : 100;
            p.status = update ? L"Update Available \u2014 Unstarted" : L"Up To Date";
            if (update) p.speed = 0;
        }
        Bar(g, { row.l + 370, row.t + 6, row.r - 8, row.b - 6 }, p, false);
        y += 34;
    }
    y += 10;
    // In game: what the installed registry says is in each WoW folder (exports and the addon)
    g.Text(L"In game", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
    y += 26;
    auto inGame = installed::List("design");
    auto addons = installed::List("addon");
    if (inGame.empty() && addons.empty()) { g.Text(L"Nothing exported yet.", { r.l, y, r.r, y + 20 }, 12.f, t.muted); y += 24; }
    for (auto& a : addons) {
        Rect row{ r.l, y, r.r, y + 28 };
        g.FillRound(row, 3, t.panel2);
        g.Text(L"Formalize Addon " + Widen(a.version) + L"  \u2022  " + Widen(a.wow), { row.l + 10, row.t, row.r - 10, row.b }, 12.f, t.text);
        y += 32;
    }
    for (auto& d : inGame) {
        Rect row{ r.l, y, r.r, y + 28 };
        g.FillRound(row, 3, t.panel2);
        g.Text(Widen(d.name) + L"  \u2022  exported " + When(d.when) + L"  \u2022  " + Widen(d.wow), { row.l + 10, row.t, row.r - 180, row.b }, 12.f, t.text);
        installed::Item item = d;
        ui.Button(g, { row.r - 170, row.t + 2, row.r - 4, row.b - 2 }, L"Remove from game", [this, item] {
            if (!dialogs::Confirm(hwnd(), L"Remove from game", L"Take '" + Widen(item.name) + L"' out of " + Widen(item.wow) + L"?\n\nYour project file stays as it is.")) return;
            std::wstring report;
            bool ok = exporter::RemoveFromGame(item.id, item.folder, report);
            status_ = Narrow(report);
            (void)ok;
            Invalidate();
        });
        y += 32;
    }
    y += 10;
    g.Text(L"Uploads", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
    y += 26;
    auto box = store::Outbox();
    if (box.empty()) { g.Text(L"Nothing sent yet.", { r.l, y, r.r, y + 20 }, 12.f, t.muted); y += 24; }
    for (auto& o : box) {
        Rect row{ r.l, y, r.r, y + 30 };
        g.FillRound(row, 4, t.panel);
        std::string what = o.fields.count("name") ? o.fields.at("name") : o.fields.count("entry") ? o.fields.at("entry") : "";
        g.Text(Widen(o.kind + " " + what), { row.l + 10, row.t, row.l + 360, row.b }, 12.f, t.text);
        Prog p;
        p.failed = o.state == "rejected";
        p.pct = o.state == "waiting" ? 0 : o.state == "sent" ? 50 : 100;
        p.status = o.state == "waiting" ? L"Unstarted" + (o.note.empty() ? L"" : L" \u2014 " + Widen(o.note))
                 : o.state == "sent" ? L"Uploading \u2014 " + Widen(o.note)
                 : o.state == "accepted" ? L"Complete \u2014 " + Widen(o.note) : L"Rejected \u2014 " + Widen(o.note);
        Bar(g, { row.l + 370, row.t + 6, row.r - 8, row.b - 6 }, p, true);
        y += 34;
    }
    contentH_ = y - r.t + scroll_ + 20;
}

StorePanel::Prog StorePanel::Live(const std::string& id) {
    FZ_TRACE();
    Prog p = progress_.count(id) ? progress_[id] : Prog{};
    auto l = live_.find(id);
    if (p.busy && l != live_.end()) { p.pct = l->second->first; p.speed = l->second->second; }   // the bar follows the download
    return p;
}

void StorePanel::Install(const std::string& id) {
    FZ_TRACE();
    const store::Entry* e = Find(id);
    if (!e || (progress_.count(id) && progress_[id].busy)) return;
    store::Entry copy = *e;
    progress_[id] = Prog{ 0, 0, L"Downloading", true, false };
    auto err = std::make_shared<std::string>();
    auto ok = std::make_shared<bool>(false);
    auto prog = std::make_shared<std::pair<double, double>>(0, 0);
    live_[id] = prog;
    HWND h = hwnd();
    store::pages::Run([copy, err, ok, prog, h] {
        *ok = store::Download(copy, *err, [prog, h](const net::Progress& p) {
            prog->first = p.total > 0 ? 100.0 * p.done / p.total : 0;
            prog->second = p.bytesPerSecond;
            if (h) InvalidateRect(h, nullptr, FALSE);
        });
    }, [this, id, err, ok] {
        Prog& p = progress_[id];
        p.busy = false;
        p.failed = !*ok;
        p.pct = *ok ? 100 : 0;
        if (*ok && !store::SignedInAs().empty()) { store::OutboxItem d; d.kind = "download"; d.fields["entry"] = id; store::Queue(d); }
        p.status = *ok ? L"Complete" : Widen(*err);
        status_ = *ok ? "Installed." : *err;
        Invalidate();
    });
}

void StorePanel::UpdateItems(bool all) {
    FZ_TRACE();
    for (auto& i : store::InstalledList()) {
        if (!all && !ticked_[i.id]) continue;
        const store::Entry* e = Find(i.id);
        if (e && e->sha512 != i.sha512) Install(i.id);
    }
}

void StorePanel::DeleteItems(bool all) {
    FZ_TRACE();
    int n = 0;
    for (auto& i : store::InstalledList()) {
        if (!all && !ticked_[i.id]) continue;
        if (store::RemoveInstalled(i.id)) ++n;
        progress_.erase(i.id);
        ticked_.erase(i.id);
    }
    status_ = "Removed " + std::to_string(n) + " local copy(ies). The store's entries stay.";
    Invalidate();
}

} // namespace fz
