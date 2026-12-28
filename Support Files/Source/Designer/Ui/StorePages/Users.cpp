// The Store window: the people who upload, and one of them.
#include "Ui/StorePages/StorePages.h"

namespace fz {

void StorePanel::PaintUsers(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    Rect sec{ r.l, r.t, r.l + 240, r.t + 26 }, so{ sec.r + 10, r.t, sec.r + 200, r.t + 26 };
    ui.Dropdown(g, sec, L"Section", Widen(userSection_), [this](const Rect& at) {
        std::vector<MenuItem> items;
        for (auto& s : store::pages::SectionChoices()) { MenuItem m; m.label = Widen(s); m.value = s; m.checked = s == userSection_; items.push_back(m); }
        std::string pick;
        if (ShowMenu(hwnd(), at, items, pick)) { userSection_ = pick; Invalidate(); }
    });
    ui.Dropdown(g, so, L"Sort", Widen(userSort_), [this](const Rect& at) {
        std::vector<MenuItem> items;
        for (auto& s : store::pages::SortChoices()) { MenuItem m; m.label = Widen(s); m.value = s; m.checked = s == userSort_; items.push_back(m); }
        std::string pick;
        if (ShowMenu(hwnd(), at, items, pick)) { userSort_ = pick; Invalidate(); }
    });
    ui.TextField(g, { so.r + 10, r.t, std::max(so.r + 200, r.r), r.t + 26 }, L"Search users", userSearch_,
                 [this](const std::wstring& s) { userSearch_ = s; Invalidate(); }, false, L"(type a name)");
    double y = r.t + 40;
    for (auto& u : store::pages::Users(index_, userSearch_, userSection_, userSort_, NowIso())) {
        Rect row{ r.l, y, r.r, y + 30 };
        bool hot = ui.Hot(row);
        g.FillRound(row, 4, hot ? t.panel2 : t.panel);
        g.Text(Widen(u.login), { row.l + 10, row.t, row.l + 300, row.b }, 13.f, t.text, Align::Left, true);
        if (Verified(u.login)) DrawBadge(g, std::min(row.l + 284, row.l + 16 + g.TextWidth(Widen(u.login), 13.f, true)), row.Center().y, 14);
        g.Text(std::to_wstring(u.entries) + L" entries   \u2665 " + std::to_wstring(u.likes) + L"   \u270E " + std::to_wstring(u.comments),
               { row.l + 300, row.t, row.r - 10, row.b }, 12.f, t.muted);
        std::string login = u.login;
        ui.Add(row, "user:" + login).click = [this, login] { OpenUser(login); };
        y += 34;
    }
    contentH_ = y - r.t + scroll_ + 20;
}

void StorePanel::OpenUser(const std::string& login) {
    FZ_TRACE();
    user_ = login;
    other_ = Json::Object();
    auto j = std::make_shared<Json>();
    store::pages::Run([j, login] { std::string e; store::FetchJson("store/users/" + login + ".json", *j, e); },
                      [this, j, login] { if (user_ == login && j->IsObject()) other_ = *j; Invalidate(); });
    Go(Page::User);
}

void StorePanel::PaintUser(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    ui.Button(g, { r.l, r.t, r.l + 80, r.t + 26 }, L"\u2190 Users", [this] { Go(Page::Users); });
    g.Text(Widen(user_), { r.l + 96, r.t, r.r, r.t + 26 }, 18.f, t.text, Align::Left, true);
    if (Verified(user_)) {
        const double bx = r.l + 104 + g.TextWidth(Widen(user_), 18.f, true);
        DrawBadge(g, bx, r.t + 13, 18);
        g.Text(L"Verified", { bx + 24, r.t, bx + 100, r.t + 26 }, 12.f, t.muted);
    }
    const std::string me = store::SignedInAs();
    if (other_.Get("pardoned").AsBool(false)) {
        const double px = r.l + 104 + g.TextWidth(Widen(user_), 18.f, true) + (Verified(user_) ? 90 : 0);
        g.Text(Widen(user_) + L" has been pardoned", { px, r.t, r.r - 300, r.t + 26 }, 12.f, t.ok, Align::Left, true);
    }
    if (me != user_) {
        const std::string who = user_;
        ui.Online().Button(g, { r.r - 290, r.t, r.r - 150, r.t + 26 }, L"Write a message", [this, who] { Write("", who, "message"); }, false, !me.empty(),
                  me.empty() ? L"Log in to write to other users." : kPublic);
        ui.Online().Button(g, { r.r - 140, r.t, r.r, r.t + 26 }, L"Report this user", [this, who] {
            const std::wstring why = AskPublic(L"Report this user", L"Why are you reporting " + Widen(who) + L"? (needed)");
            if (!why.empty()) Flag("", "user", who, why);
        }, false, !me.empty(), me.empty() ? L"Log in to report." : L"");
    }
    double y = r.t + 40;
    int likes = 0, comments = 0;
    for (auto& e : index_) if (e.login == user_) { likes += e.likes; comments += e.comments; }
    // the user's tree: their entries by section, then Likes and Comments
    for (auto& sec : store::Sections()) {
        std::vector<const store::Entry*> mine;
        for (auto& e : index_) if (e.login == user_ && e.section == sec) mine.push_back(&e);
        if (mine.empty()) continue;
        g.Text(L"\u25BE " + Widen(sec), { r.l, y, r.r, y + 22 }, 13.f, t.text, Align::Left, true);
        y += 24;
        for (auto* e : mine) {
            Rect row{ r.l + 18, y, r.r, y + 24 };
            g.Text(Widen(e->name) + L"   v" + std::to_wstring(e->version), row, 12.f, ui.Hot(row) ? t.accent : t.text);
            std::string id = e->id;
            ui.Add(row, "uentry:" + id).click = [this, id] { OpenEntry(id); };
            y += 24;
        }
    }
    g.Text(L"\u25B8 Likes: " + std::to_wstring(likes) + L"     \u25B8 Comments: " + std::to_wstring(comments), { r.l, y + 6, r.r, y + 28 }, 13.f, t.muted);
    y += 44;
    y += PaintAbout(g, { r.l, y, r.r, r.b }, other_, user_);
    contentH_ = y - r.t + scroll_ + 40;
}

double StorePanel::PaintAbout(Gfx& g, Rect r, const Json& user, const std::string& login) {
    FZ_TRACE();
    const Theme& t = T();
    int uis = 0, widgets = 0, components = 0, received = 0;
    const store::Entry* most = nullptr;
    const store::Entry* viewed = nullptr;
    for (auto& e : index_) {
        if (e.login != login) continue;
        if (e.section == "UI") ++uis; else if (e.section == "Components") ++components; else ++widgets;
        received += e.likes;
        if (!most || e.downloads > most->downloads) most = &e;
        if (!viewed || e.views > viewed->views) viewed = &e;
    }
    double y = r.t;
    g.Text(L"About Your Interactions/Contributions", { r.l, y, r.l + 480, y + 24 }, 15.f, t.accent, Align::Left, true);
    auto line = [&](const std::wstring& k, const std::wstring& v, double& yy, double x, double w, Align a = Align::Left) {
        g.Text(k + L": " + v, { x, yy, x + w, yy + 22 }, 13.f, t.text, a);
        yy += 24;
    };
    double ly = y + 30;
    line(L"Uploaded UIs", std::to_wstring(uis), ly, r.l + 10, 470);
    line(L"Uploaded Widgets", std::to_wstring(widgets), ly, r.l + 10, 470);
    line(L"Uploaded Components", std::to_wstring(components), ly, r.l + 10, 470);
    auto linkLine = [&](const std::wstring& k, const store::Entry* e) {
        if (!e) { line(k, L"\u2014", ly, r.l + 10, 470); return; }
        g.Text(k + L": ", { r.l + 10, ly, r.l + 470, ly + 22 }, 13.f, t.text);
        double lx = r.l + 10 + g.TextWidth(k + L": ", 13.f) + 4;
        Rect lr{ lx, ly, r.l + 480, ly + 22 };
        g.Text(Widen(e->name), lr, 13.f, t.accent);
        std::string id = e->id;
        ui.Add(lr, "most:" + Narrow(k) + id).click = [this, id] { OpenEntry(id); };
        ly += 24;
    };
    linkLine(L"Most viewed", viewed);
    linkLine(L"Most downloaded", most);
    line(L"Comments", std::to_wstring(user.Get("comments_given").size()), ly, r.l + 10, 470);
    line(L"Mentions", std::to_wstring(user.Get("mentions").size()), ly, r.l + 10, 470);
    line(L"Your Likes", std::to_wstring(user.Get("likes_given").size()), ly, r.l + 10, 470);
    line(L"Others' Likes", std::to_wstring(received), ly, r.l + 10, 470);
    // About the user (all optional)
    const Json& p = user.Get("profile");
    double ry = y;
    Rect col{ r.r - 360, ry, r.r, ry + 24 };
    g.Text(L"About " + Widen(login), col, 15.f, t.accent, Align::Right, true);
    ry += 30;
    auto v = [&](const char* k) { std::string x = p.Get(k).Str(); return x.empty() ? std::wstring(L"N/A") : Widen(x); };
    line(L"Name", v("name"), ry, r.r - 360, 360, Align::Right);
    line(L"Age", v("age"), ry, r.r - 360, 360, Align::Right);
    line(L"Country", v("country"), ry, r.r - 360, 360, Align::Right);
    line(L"Language(s)", v("languages"), ry, r.r - 360, 360, Align::Right);
    g.Text(L"Note: " + v("note"), { r.r - 360, ry, r.r, ry + 66 }, 13.f, t.text, Align::Right, false, false, true);
    return std::max(ly, ry + 70) - r.t;
}

} // namespace fz
