// The Store window: one entry: pictures, description, comments, buttons.
#include "Ui/StorePages/StorePages.h"
#include "Store/UiBuilder.h"

namespace fz {

void StorePanel::PaintEntry(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    const store::Entry* e = Find(entryId_);
    ui.Button(g, { r.l, r.t, r.l + 80, r.t + 26 }, L"\u2190 Back", [this] { Go(Page::Generated); });
    if (!e) { g.Text(L"This entry isn't in the store (any more).", { r.l, r.t + 40, r.r, r.t + 70 }, 13.f, t.muted); return; }
    Rect pic{ r.l, r.t + 40, r.l + 480, r.t + 40 + 270 };
    g.FillRect(pic, t.panel2);
    if (ID2D1Bitmap* b = Preview(g, e->id)) {
        D2D1_SIZE_F s = b->GetSize();
        double k = std::min(pic.W() / s.width, pic.H() / s.height), w = s.width * k, h = s.height * k;
        g.rt()->DrawBitmap(b, D2D1::RectF((float)(pic.Center().x - w / 2), (float)(pic.Center().y - h / 2), (float)(pic.Center().x + w / 2), (float)(pic.Center().y + h / 2)));
    } else g.Text(L"No preview", pic, 12.f, t.muted, Align::Center);
    double x = pic.r + 20, y = pic.t;
    g.Text(Widen(e->name), { x, y, r.r, y + 28 }, 20.f, t.text, Align::Left, true);
    {
        const std::wstring by = L"by " + Widen(e->author);
        const std::string who = e->login;
        double bx = x + g.TextWidth(by, 12.f) + 5;
        const Rect name{ x, y + 30, bx, y + 48 };
        g.Text(by, { x, y + 30, r.r, y + 48 }, 12.f, ui.Hot(name) ? t.accent : t.muted);
        ui.Add(name, "by:" + who).click = [this, who] { OpenUser(who); };
        if (e->verified) bx += DrawBadge(g, bx, y + 39, 14) + 4;
        g.Text(L" \u2022 " + Widen(e->section) + L" \u2022 version " + std::to_wstring(e->version), { bx, y + 30, r.r, y + 48 }, 12.f, t.muted);
    }
    g.Text(L"\u2665 " + std::to_wstring(e->likes) + L" likes   \u2193 " + std::to_wstring(e->downloads) + L" downloads   \u270E " + std::to_wstring(e->comments) +
               L" comments   " + std::to_wstring(e->views) + L" views   " + Bytes((double)e->bytes),
           { x, y + 50, r.r, y + 68 }, 12.f, t.muted);
    g.Text(L"Created " + When(e->created) + L"   Updated " + When(e->updated), { x, y + 68, r.r, y + 86 }, 11.f, t.muted);
    // Install / Update / Installed
    std::string id = e->id;
    auto inst = store::InstalledList();
    auto mine = std::find_if(inst.begin(), inst.end(), [&](const store::Installed& i) { return i.id == id; });
    std::wstring dl = mine == inst.end() ? L"Download" : mine->sha512 == e->sha512 ? L"Installed (download again)" : L"Update";
    Prog p = Live(id);
    ui.Button(g, { x, y + 96, x + 200, y + 124 }, p.busy ? L"Downloading\u2026" : dl, [this, id] { Install(id); }, true, !p.busy);
    if (p.busy || p.failed || p.pct > 0) Bar(g, { x + 210, y + 100, r.r, y + 120 }, p, false);
    // Like: white heart "Like this entry?" / green "You have liked this entry"
    std::string me = store::SignedInAs();
    bool liked = !me.empty() && std::find(likedBy_.begin(), likedBy_.end(), me) != likedBy_.end();
    Rect lb{ x, y + 134, x + 220, y + 162 };
    g.FillRound(lb, 4, liked ? t.ok.Mix(t.panel, 0.5f) : t.panel2);
    g.Text(liked ? L"\u2665  You have liked this entry" : L"\u2661  Like this entry?", lb, 12.f, liked ? t.ok : Color{ 1, 1, 1, 1 }, Align::Center);
    Hit& lh = ui.Add(lb, "like");
    lh.click = [this] { Like(); };
    lh.enabled = !me.empty();
    lh.tip = me.empty() ? L"Log in to like entries." : L"Likes and unlikes this entry.";
    // reports
    ui.Button(g, { x, y + 170, x + 220, y + 196 }, L"Report a bug / missing feature", [this] {
        std::wstring why = AskPublic(L"Report a bug", L"What's wrong or missing?");
        if (!why.empty()) ReportEntry(why, true);
    }, false, !me.empty());
    // to the uploader: a feature request (Formalize's author sees it too, in case the Designer can't do it yet), a few words
    if (me != e->login) {
        const std::string who = e->login;
        ui.Button(g, { x + 230, y + 134, x + 450, y + 162 }, L"Ask for a feature", [this, id, who] { Write(id, who, "request"); }, false, !me.empty(),
                  L"Goes to the uploader's Inbox. Formalize's author sees it too, in case the Designer can't do it yet.");
        ui.Button(g, { x + 230, y + 170, x + 450, y + 196 }, L"Write to the uploader", [this, id, who] { Write(id, who, "message"); }, false, !me.empty(), kPublic);
    }
    Rect rb{ x, y + 204, x + 220, y + 230 };
    Color tri = reported_ ? t.danger : Fade(t.warn, 0.55f);
    g.FillRound(rb, 4, t.panel2);
    g.Text(reported_ ? L"\u26A0  Entry reported" : L"\u26A0  Report this entry", rb, 12.f, tri, Align::Center, reported_);
    Hit& rh = ui.Add(rb, "report");
    rh.enabled = !me.empty() && !reported_;
    rh.click = [this] {
        std::wstring why = AskPublic(L"Report this entry", L"Why are you reporting it? (needed)");
        if (!why.empty()) ReportEntry(why, false);
    };
    // only the uploader can delete their own upload
    if (!me.empty() && me == e->login)
        ui.Button(g, { x + 230, y + 204, x + 330, y + 230 }, L"Delete", [this] { DeleteOwn(); });
    // Addition.md: every Component of the entry, each usable in your own Store-Made Package
    y = pic.b + 20;
    if (e->storeMade) {
        std::wstring from;
        for (auto& f : e->madeFrom) from += (from.empty() ? L"" : L", ") + Widen(f);
        g.Text(L"Store-Made Package: Components from " + from, { r.l, y, r.r, y + 18 }, 12.f, t.accent);
        y += 24;
    }
    // each part can go into the UI Builder from here, and only from here
    auto builder = [&](const Rect& at, const std::string& part, const std::string& name, const std::string& type, bool component) {
        const bool in = store::builder::Added(e->id, part);
        const store::Entry copy = *e;
        ui.Button(g, at, in ? L"In the UI Builder \u2713" : L"Add to UI Builder", [this, copy, part, name, type, component] { AddToBuilder(copy, part, name, type, component); }, in);
    };
    if (!e->frames.empty()) {
        g.Text(L"Widgets and Windows (" + std::to_wstring(e->frames.size()) + L")", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
        y += 28;
        for (auto& f : e->frames) {
            g.Text(Widen(f.name) + (f.type.empty() || f.type == f.name ? L"" : L"   \u2022 " + Widen(f.type)), { r.l, y, r.r - 170, y + 24 }, 12.f, t.text);
            builder({ r.r - 160, y, r.r, y + 24 }, f.id, f.name, f.type, false);
            y += 28;
        }
        y += 10;
    }
    if (!e->components.empty()) {
        const auto picks = store::Picks();
        g.Text(L"Components (" + std::to_wstring(e->components.size()) + L")", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
        ui.Button(g, { r.r - 260, y, r.r, y + 24 }, L"Make a Store-Made Package (" + std::to_wstring(picks.size()) + L" picked)\u2026",
                  [this] { MakeStoreMade(); }, false, !picks.empty());
        y += 28;
        for (auto& c : e->components) {
            const bool on = store::IsPicked(e->id, c.id);
            store::Pick k{ e->id, c.id, c.name };
            ui.Checkbox(g, { r.l, y + 2, r.r - 170, y + 22 }, Widen(c.name) + L"   \u2022 " + (c.kind == "action" ? L"Action" : L"Visual") + L" Component in " + Widen(c.in), on,
                        [this, k](bool) { store::TogglePick(k); Invalidate(); });
            builder({ r.r - 160, y, r.r, y + 24 }, c.id, c.name, "", true);
            y += 28;
        }
        y += 10;
    }
    // description and comments, as safe text
    g.Text(L"Description", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
    y += 26;
    y += store::safetext::Draw(&g, description_, r.l, y, r.W(), t.text, t.accent, &links_) + 10;
    g.Text(L"Comments", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
    ui.Button(g, { r.r - 140, y, r.r, y + 24 }, L"Add a comment", [this] {
        std::wstring s = AskPublic(L"Comment", L"Your comment:");
        if (!s.empty()) AddComment(s);
    }, false, !me.empty());
    y += 30;
    if (comments_.empty()) { g.Text(L"No comments yet.", { r.l, y, r.r, y + 20 }, 12.f, t.muted); y += 24; }
    for (auto& cm : comments_) {
        g.Text(Widen(cm.login) + L"  \u2022  " + When(cm.time), { r.l, y, r.r - 90, y + 18 }, 11.f, t.muted, Align::Left, true);
        if (cm.number > 0 && !me.empty() && cm.login != me) {
            const int n = cm.number;
            const Rect flag{ r.r - 80, y, r.r, y + 18 };
            g.Text(L"\u2691 Report", flag, 11.f, ui.Hot(flag) ? t.danger : t.muted, Align::Right);
            Hit& f = ui.Add(flag, "flag:" + std::to_string(n));
            f.tip = L"Reports this comment to Formalize's author.";
            f.click = [this, id, n] {
                const std::wstring why = AskPublic(L"Report this comment", L"What is wrong with it? (needed)");
                if (!why.empty()) Flag(id, "comment", std::to_string(n), why);
            };
        }
        y += 20;
        y += store::safetext::Draw(&g, cm.text, r.l + 8, y, r.W() - 8, t.text, t.accent, &links_) + 8;
    }
    contentH_ = y - r.t + scroll_ + 20;
}

void StorePanel::OpenEntry(const std::string& id) {
    FZ_TRACE();
    // a signed-in user's view is counted once (it waits in the outbox with others; see store::SendDue)
    if (!store::SignedInAs().empty()) { store::OutboxItem v; v.kind = "view"; v.fields["entry"] = id; store::Queue(v); }
    LoadEntry(id);
}

void StorePanel::LoadEntry(const std::string& id) {
    FZ_TRACE();
    entryId_ = id;
    reported_ = false;
    likedBy_.clear();
    comments_.clear();
    const store::Entry* e = Find(id);
    description_ = store::safetext::Parse(e ? e->description : "");
    Go(Page::Entry);
    // likes and comments come from the entry's own file
    auto meta = std::make_shared<std::string>();
    std::string url = store::FileUrl("store/entries/" + id + "/meta.json");
    store::pages::Run([meta, url] {
        net::Request r;
        r.url = url;
        r.maxBytes = 4 * 1024 * 1024;
        r.retries = 1;
        net::Response res = net::Send(r);
        if (res.Ok()) *meta = res.body;
    }, [this, meta, id] {
        if (id != entryId_) return;
        Json j;
        if (!Json::Parse(*meta, j)) return;
        likedBy_.clear();
        for (auto& l : j.Get("likes").Items()) likedBy_.push_back(l.Str());
        comments_.clear();
        for (auto& c : j.Get("comments").Items()) comments_.push_back({ c.Get("login").Str(), c.Get("time").Str(), store::safetext::Parse(c.Get("text").Str()), c.Get("issue").AsInt() });
        Invalidate();
    });
}

void StorePanel::Like() {
    FZ_TRACE();
    store::OutboxItem o;
    o.kind = "like";
    o.fields["entry"] = entryId_;
    std::string me = store::SignedInAs();
    auto it = std::find(likedBy_.begin(), likedBy_.end(), me);
    if (it == likedBy_.end()) likedBy_.push_back(me); else likedBy_.erase(it);   // shown at once; the store confirms later
    QueueAndSend(this, o, "Sent.");
    Invalidate();
}

void StorePanel::ReportEntry(const std::wstring& reason, bool bug) {
    FZ_TRACE();
    store::OutboxItem o;
    o.kind = "report";
    o.fields["entry"] = entryId_;
    o.fields["reason"] = Narrow(reason);
    if (bug) {
        o.fields["type"] = "bug";
        // the user's latest Formalize report (0.7 format) can go with it, so the uploader sees the failing function and element
        auto recent = report::Recent();
        if (!recent.empty() && dialogs::Confirm(hwnd(), L"Report a bug", L"Attach your latest Formalize report?\n\n" + Widen(recent.back().substr(0, 600)))) {
            o.fields["attached"] = recent.back().substr(0, 4000);
            // its design element, when it names one
            const std::string& r = recent.back();
            auto at = r.find("\nDesign element: ");
            if (at != std::string::npos) {
                std::string el = r.substr(at + 17, r.find('\n', at + 1) == std::string::npos ? std::string::npos : r.find('\n', at + 1) - at - 17);
                auto open = el.rfind(" (");
                if (open != std::string::npos && el.back() == ')') { o.fields["element_id"] = el.substr(open + 2, el.size() - open - 3); el.resize(open); }
                o.fields["element"] = el;
            }
        }
    }
    if (!bug) reported_ = true;
    QueueAndSend(this, o, bug ? "Bug report sent." : "Entry reported.");
    Invalidate();
}

void StorePanel::AddComment(const std::wstring& text) {
    FZ_TRACE();
    store::OutboxItem o;
    o.kind = "comment";
    o.fields["entry"] = entryId_;
    o.fields["text"] = Narrow(text);
    QueueAndSend(this, o, "Comment sent; it shows once the store has taken it.");
}

void StorePanel::DeleteOwn() {
    FZ_TRACE();
    if (!dialogs::Confirm(hwnd(), L"Delete", L"Delete your entry from the store? Downloads others made stay on their PCs.")) return;
    store::OutboxItem o;
    o.kind = "delete";
    o.fields["entry"] = entryId_;
    QueueAndSend(this, o, "Delete sent.");
}

} // namespace fz
