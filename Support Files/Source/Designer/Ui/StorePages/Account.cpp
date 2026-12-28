// The Store window: your own account.
#include "Core/Clock.h"
#include "Ui/StorePages/StorePages.h"

namespace fz {

void StorePanel::PaintAccount(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    std::string me = store::SignedInAs();
    if (me.empty()) { g.Text(L"Not logged in.", { r.l, r.t, r.r, r.t + 22 }, 13.f, t.muted); contentH_ = 40; return; }
    int received = 0;
    for (auto& e : index_) if (e.login == me) received += e.likes;
    const int inbox = (int)me_.Get("inbox").size(), mentions = (int)me_.Get("mentions").size();
    // the left menu; a red star marks what's new since you last looked
    static const char* kTabs[] = { "Settings", "About", "Account", "Inbox", "Sent", "Outbox", "Your Likes", "Others' Likes", "Your Comments", "Mentions", "Verified Badge" };
    double y = r.t;
    for (const char* tab : kTabs) {
        std::string tb = tab;
        bool on = accountTab_ == tb;
        Rect row{ r.l, y, r.l + 200, y + 26 };
        if (on || ui.Hot(row)) g.FillRound(row, 3, on ? t.selection : t.panel2);
        g.Text(Widen(tb), { row.l + 8, row.t, row.r - 24, row.b }, 13.f, on ? t.text : t.muted, Align::Left, tb == "Settings");
        bool fresh = (tb == "Inbox" && inbox > Seen("inbox")) || (tb == "Others' Likes" && received > Seen("others_likes")) ||
                     (tb == "Mentions" && mentions > Seen("mentions"));
        if (fresh) g.Text(L"\u2605", { row.r - 20, row.t + 2, row.r, row.b }, 12.f, t.danger, Align::Left, true);
        ui.Add(row, "acct:" + tb).click = [this, tb] { accountTab_ = tb; scroll_ = 0; Invalidate(); };
        y += 28;
    }
    g.Line({ r.l + 212, r.t }, { r.l + 212, r.t + 600 }, t.border);
    Rect b{ r.l + 228, r.t, r.r, r.b };
    double by = b.t;
    auto msgList = [&](const Json& list, const wchar_t* empty, bool inbox) {
        // Inbox, Sent and Outbox carry reports and requests between users; they are not a private chat
        g.Text(kPublic, { b.l, by, b.r, by + 36 }, 11.f, t.warn, Align::Left, false, false, true);
        by += 40;
        if (list.size() == 0) { g.Text(empty, { b.l, by, b.r, by + 22 }, 12.f, t.muted); by += 26; }
        for (size_t i = list.size(); i-- > 0;) {
            const Json& m = list[i];
            // the same report format as the Designer's and the addon's (0.7)
            std::string kind = m.Get("kind").Str("message");
            if (!kind.empty()) kind[0] = (char)std::toupper((unsigned char)kind[0]);
            std::string full = report::StoreFormat(kind, m.Get("name").Str(), m.Get("entry").Str(), m.Get("from").Str(), m.Get("time").Str(), "",
                                                   m.Get("element").Str(), m.Get("element_id").Str(), "");
            auto nl = full.find('\n');
            g.Text(Widen(full.substr(0, nl)), { b.l, by, b.r, by + 18 }, 11.f, t.muted, Align::Left, true);
            Mark(g, m.Get("from").Str(), b.l + g.TextWidth(Widen(full.substr(0, nl)), 11.f, true) + 5, by + 9, 13);
            by += 20;
            by += store::safetext::Draw(&g, store::safetext::Parse(m.Get("text").Str()), b.l + 8, by, b.W() - 8, t.text, t.accent, &links_) + 4;
            if (nl != std::string::npos) {   // the design element
                std::wstring rest = Widen(full.substr(nl + 1));
                double h = g.TextHeight(rest, (float)(b.W() - 8), 11.f);
                g.Text(rest, { b.l + 8, by, b.r, by + h + 2 }, 11.f, t.muted, Align::Left, false, false, true);
                by += h + 4;
            }
            if (!m.Get("attached").Str().empty()) {
                std::wstring att = L"Attached report:\n" + Widen(m.Get("attached").Str());
                double h = g.TextHeight(att, (float)(b.W() - 20), 11.f);
                Rect ar{ b.l + 8, by, b.r, by + h + 10 };
                g.FillRound(ar, 3, t.panel2);
                g.Text(att, ar.Inset(6, 5), 11.f, t.text, Align::Left, false, false, true);
                by = ar.b + 4;
            }
            if (!m.Get("state").Str().empty()) { g.Text(L"\u23F3 It " + Widen(m.Get("state").Str()) + L". Formalize's author knows about it.", { b.l + 8, by, b.r, by + 18 }, 11.f, t.accent); by += 20; }
            if (m.Get("id").AsInt() > 0) { MessageButtons(g, { b.l + 8, by, b.r, by + 24 }, m, inbox); by += 30; }
            by += 10;
        }
    };
    auto entryLine = [&](const std::string& id, const std::wstring& extra) {
        const store::Entry* e = Find(id);
        Rect row{ b.l, by, b.r, by + 24 };
        g.Text((e ? Widen(e->name) : Widen(id) + L" (no longer in the store)") + extra, row, 12.f, ui.Hot(row) && e ? t.accent : t.text);
        if (e) ui.Add(row, "aentry:" + id + std::to_string((int)by)).click = [this, id] { OpenEntry(id); };
        by += 26;
    };
    // A name change the store's admin asked for comes first.
    std::vector<std::string> renameAsk;
    if (renames_.Get("logins").Get(me).IsObject()) renameAsk.push_back("");
    for (auto& e : index_) if (e.login == me && renames_.Get("entries").Get(e.id).IsObject()) renameAsk.push_back(e.id);
    for (auto& kv : renames_.Get("entries").Members())
        if (std::find(renameAsk.begin(), renameAsk.end(), kv.first) == renameAsk.end() && kv.second.Get("login").Str() == me) renameAsk.push_back(kv.first);
    for (auto& id : renameAsk) {
        const Json& why = id.empty() ? renames_.Get("logins").Get(me) : renames_.Get("entries").Get(id);
        Rect box{ b.l, by, b.r, by + 92 };
        g.FillRound(box, 4, t.danger.WithAlpha(0.15f));
        g.DrawRound(box, 4, t.danger, 1.f);
        g.Text(id.empty() ? L"The store's admin asks you to change your name. Until then you can browse and download, nothing else."
                          : L"The store's admin asks you to rename your entry " + Widen(id) + L". It is hidden until then.",
               { box.l + 10, box.t + 6, box.r - 10, box.t + 26 }, 12.f, t.text, Align::Left, true);
        g.Text(L"Reason: " + Widen(why.Get("reason").Str("not given")), { box.l + 10, box.t + 26, box.r - 10, box.t + 44 }, 11.f, t.muted);
        std::wstring& draft = renameDraft_[id];
        ui.TextField(g, { box.l + 10, box.t + 54, std::min(box.r - 150, box.l + 420), box.t + 80 }, L"New name", draft,
                     [this, id](const std::wstring& v) { renameDraft_[id] = v; Invalidate(); });
        ui.Online().Button(g, { box.r - 140, box.t + 54, box.r - 10, box.t + 80 }, L"Send", [this, id] { SendRename(id, renameDraft_[id]); }, true);
        by = box.b + 12;
    }
    const std::string& tab = accountTab_;
    if (tab == "Settings") {
        g.Text(L"Your About page (everything is optional and public)", { b.l, by, b.r, by + 22 }, 14.f, t.text, Align::Left, true);
        by += 30;
        static const std::pair<const char*, const wchar_t*> kFields[] = { { "name", L"Name" }, { "age", L"Age" }, { "country", L"Country" },
                                                                          { "languages", L"Language(s)" }, { "note", L"Note" } };
        for (auto& f : kFields) {
            std::string k = f.first;
            if (!profileDraft_.count(k)) profileDraft_[k] = Widen(me_.Get("profile").Get(k).Str());
            ui.TextField(g, { b.l, by, std::min(b.r, b.l + 520), by + 26 }, f.second, profileDraft_[k], [this, k](const std::wstring& v) { profileDraft_[k] = v; Invalidate(); });
            by += 32;
        }
        ui.Online().Button(g, { b.l, by + 4, b.l + 220, by + 30 }, L"Save to your About page", [this] { SaveProfile(); }, true);
        by += 40;
    } else if (tab == "About") {
        by += PaintAbout(g, b, me_, me);
    } else if (tab == "Account") {
        g.Text(Widen(me), { b.l, by, b.r, by + 26 }, 18.f, t.text, Align::Left, true);
        by += 30;
        upload::InstallIdentity id;
        std::string err;
        std::wstring idText = store::DevState() ? L"Dev state: this build has no Designer ID of its own."
                            : (upload::LoadOrCreateIdentity("", id, err) ? L"Designer ID: " + Widen(id.installId) : L"Designer ID: not made yet");
        g.Text(idText, { b.l, by, b.r, by + 20 }, 12.f, t.muted);
        by += 22;
        g.Text(L"Formalize only keeps your GitHub login name; never your e-mail address.", { b.l, by, b.r, by + 20 }, 11.f, t.muted);
        by += 30;
        const Json& myBan = bans_.Get("logins").Get(me);
        if (myBan.IsObject() && store::standing::InForce(myBan, clock::Utc())) {
            std::wstring until = myBan.Get("until").Str().empty() ? L"for good" : L"until " + When(myBan.Get("until").Str());
            g.Text(L"\u26A0 Your account is banned " + until + L": no likes, comments, reports or uploads.", { b.l, by, b.r, by + 20 }, 12.f, t.danger, Align::Left, true);
            by += 26;
            if (myBan.Get("appeal").AsBool(false))
                ui.Online().Button(g, { b.l, by, b.l + 160, by + 26 }, L"Appeal", [this] {
                    std::wstring why = dialogs::AskText(hwnd(), L"Appeal", L"Why should the ban be lifted?", L"");
                    if (!why.empty()) Appeal("", why);
                }, true);
            else g.Text(L"This ban can't be appealed.", { b.l, by, b.r, by + 20 }, 12.f, t.muted);
            by += 34;
        }
        if (const auto taken = store::standing::Restricted(bans_, me, clock::Utc()); !taken.empty()) {
            const std::string until = bans_.Get("restricted").Get(me).Get("until").Str();
            std::wstring what;
            for (auto& x : taken) what += (what.empty() ? L"" : L", ") + Widen(store::standing::RightName(x));
            g.Text(L"\u26A0 Restricted " + (until.empty() ? std::wstring(L"for now") : L"until " + When(until)) + L": " + what + L".", { b.l, by, b.r, by + 20 }, 12.f, t.danger, Align::Left, true);
            by += 26;
            if (until.empty()) {
                ui.Online().Button(g, { b.l, by, b.l + 160, by + 26 }, L"Appeal", [this] {
                    std::wstring why = dialogs::AskText(hwnd(), L"Appeal", L"Why should the restriction be lifted?", L"");
                    if (!why.empty()) Appeal("", why);
                }, true);
                by += 34;
            }
        }
        for (auto& id2 : myBannedEntries_) {
            const Json& eb = bans_.Get("entries").Get(id2);
            g.Text(L"\u26A0 Your entry " + Widen(id2) + L" was taken out of the store.", { b.l, by, b.r - 180, by + 24 }, 12.f, t.danger);
            if (eb.Get("appeal").AsBool(false))
                ui.Online().Button(g, { b.r - 170, by, b.r, by + 24 }, L"Appeal", [this, id2] {
                    std::wstring why = dialogs::AskText(hwnd(), L"Appeal", L"Why should this entry come back?", L"");
                    if (!why.empty()) Appeal(id2, why);
                });
            by += 30;
        }
        ui.Button(g, { b.l, by + 6, b.l + 120, by + 32 }, L"Log out", [this] { store::SignOut(); Go(Page::Generated); });
        by += 44;
    } else if (tab == "Inbox") {
        SetSeen("inbox", inbox);
        msgList(me_.Get("inbox"), L"Nothing in your Inbox.", true);
    } else if (tab == "Sent") {
        msgList(me_.Get("sent"), L"Nothing sent yet.", false);
    } else if (tab == "Outbox") {
        g.Text(std::wstring(kPublic) + L" What you send waits here until the store has it.", { b.l, by, b.r, by + 36 }, 11.f, t.warn, Align::Left, false, false, true);
        by += 40;
        auto box = store::Outbox();
        if (box.empty()) { g.Text(L"Your Outbox is empty.", { b.l, by, b.r, by + 20 }, 12.f, t.muted); by += 24; }
        for (auto& o : box) {
            std::string what = o.fields.count("name") ? o.fields.at("name") : o.fields.count("entry") ? o.fields.at("entry") : "";
            g.Text(Widen(o.kind + " " + what) + L"  \u2022  " + Widen(o.state) + (o.note.empty() ? L"" : L"  \u2022  " + Widen(o.note)), { b.l, by, b.r, by + 22 }, 12.f, t.text);
            by += 24;
        }
    } else if (tab == "Your Likes") {
        for (auto& id2 : me_.Get("likes_given").Items()) entryLine(id2.Str(), L"");
        if (me_.Get("likes_given").size() == 0) { g.Text(L"You haven't liked anything yet.", { b.l, by, b.r, by + 20 }, 12.f, t.muted); by += 24; }
    } else if (tab == "Others' Likes") {
        SetSeen("others_likes", received);
        bool any = false;
        for (auto& e : index_) if (e.login == me) { entryLine(e.id, L"   \u2665 " + std::to_wstring(e.likes)); any = true; }
        if (!any) { g.Text(L"Upload something first.", { b.l, by, b.r, by + 20 }, 12.f, t.muted); by += 24; }
    } else if (tab == "Your Comments") {
        const Json& list = me_.Get("comments_given");
        for (size_t i = list.size(); i-- > 0;) entryLine(list[i].Get("entry").Str(), L"   \u2022 " + When(list[i].Get("time").Str()) + L"   " + Widen(list[i].Get("text").Str()));
        if (list.size() == 0) { g.Text(L"No comments yet.", { b.l, by, b.r, by + 20 }, 12.f, t.muted); by += 24; }
    } else if (tab == "Mentions") {
        SetSeen("mentions", mentions);
        const Json& list = me_.Get("mentions");
        for (size_t i = list.size(); i-- > 0;) entryLine(list[i].Get("entry").Str(), L"   \u2022 by " + Widen(list[i].Get("by").Str()) + L", " + When(list[i].Get("time").Str()));
        if (list.size() == 0) { g.Text(L"Nobody has mentioned you yet.", { b.l, by, b.r, by + 20 }, 12.f, t.muted); by += 24; }
    }
    else if (tab == "Verified Badge") by += PaintBadge(g, { b.l, by, b.r, b.b });
    contentH_ = std::max(y, by) - r.t + scroll_ + 20;
}

void StorePanel::LoadAccount() {
    FZ_TRACE();
    std::string me = store::SignedInAs();
    if (me.empty()) return;
    auto mine = std::make_shared<Json>(), bans = std::make_shared<Json>(), renames = std::make_shared<Json>(), badges = std::make_shared<Json>();
    auto banned = std::make_shared<std::vector<std::string>>();
    auto got = std::make_shared<bool>(false);
    store::pages::Run([me, mine, bans, banned, renames, badges, got] {
        std::string err;
        store::FetchJson("store/verified.json", *badges, err);
        store::FetchJson("store/renames.json", *renames, err);
        *got = store::FetchJson("store/users/" + me + ".json", *mine, err);
        store::FetchJson("store/bans.json", *bans, err);
        // which banned entries are mine (their files stay for review)
        int n = 0;
        for (auto& kv : bans->Get("entries").Members()) {
            if (++n > 20) break;
            Json m;
            if (store::FetchJson("store/entries/" + kv.first + "/meta.json", m, err) && m.Get("login").Str() == me) banned->push_back(kv.first);
        }
    }, [this, me, mine, bans, banned, renames, badges, got] {
        if (!*got) { status_ = "Your account couldn't be read from the store; it shows what was known before."; Invalidate(); return; }
        badges_ = badges->IsObject() ? *badges : Json::Object();
        renames_ = renames->IsObject() ? *renames : Json::Object();
        me_ = mine->IsObject() ? *mine : Json::Object();
        bans_ = bans->IsObject() ? *bans : Json::Object();
        myBannedEntries_ = *banned;
        profileDraft_.clear();
        clock_.AskOnce(*this, me, me_.Get("profile").Get("country").Str());
        Visited(store::pages::OpenedAgain(me, store::standing::FromJson(me_.Get("progress")).newsAll), "");
        Invalidate();
    });
}

void StorePanel::Appeal(const std::string& entry, const std::wstring& text) {
    FZ_TRACE();
    store::OutboxItem o;
    o.kind = "appeal";
    if (entry.empty()) o.fields["user"] = store::SignedInAs(); else o.fields["entry"] = entry;
    o.fields["text"] = Narrow(text);
    store::Queue(o);
    auto log = std::make_shared<std::string>();
    store::pages::Run([log] { store::SendDue(*log); }, [this] { status_ = "Appeal sent to the store's admin."; Invalidate(); });
}

void StorePanel::SendRename(const std::string& entry, const std::wstring& name) {
    FZ_TRACE();
    if (name.size() < 2) { status_ = "A name is 2 to 40 characters."; Invalidate(); return; }
    store::OutboxItem o;
    o.kind = "rename";
    o.fields["name"] = Narrow(name);
    if (!entry.empty()) o.fields["entry"] = entry;
    store::Queue(o);
    auto log = std::make_shared<std::string>();
    store::pages::Run([log] { store::SendDue(*log); }, [this, log] { status_ = log->empty() ? "Sent; the new name shows once the store has it." : *log; Invalidate(); });
}

void StorePanel::SaveProfile() {
    FZ_TRACE();
    store::OutboxItem o;
    o.kind = "profile";
    for (auto& kv : profileDraft_) o.fields[kv.first] = Narrow(kv.second);
    store::Queue(o);
    auto log = std::make_shared<std::string>();
    store::pages::Run([log] { store::SendDue(*log); }, [this, log] { status_ = log->empty() ? "Sent; your About page changes once the store has it." : *log; Invalidate(); });
}

} // namespace fz
