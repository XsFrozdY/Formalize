// The Store window: the Verified badge (what it takes, where you stand, asking for it) and everything that
// is written to someone: messages, feature requests and reports.
#include "Ui/StorePages/StorePages.h"

namespace fz {

double StorePanel::PaintBadge(Gfx& g, const Rect& r) {
    FZ_TRACE();
    const Theme& t = T();
    const std::string me = store::SignedInAs();
    const bool have = store::badge::Has(badges_, me) || Verified(me);
    double y = r.t;
    DrawBadge(g, r.l, y + 14, 24);
    g.Text(L"Verified Badge", { r.l + 34, y, r.r, y + 28 }, 18.f, t.text, Align::Left, true);
    y += 36;
    const std::wstring what = L"The badge stands beside your name and on your entries. It says the store knows your work. It changes nothing else: what you upload "
                              L"is checked like everyone's, and only Formalize's author gives the badge or takes it back.";
    double h = g.TextHeight(what, (float)r.W(), 12.f);
    g.Text(what, { r.l, y, r.r, y + h + 2 }, 12.f, t.muted, Align::Left, false, false, true);
    y += h + 16;
    if (have) {
        const Rect box{ r.l, y, r.r, y + 40 };
        g.FillRound(box, 5, t.ok.WithAlpha(0.14f));
        g.DrawRound(box, 5, t.ok);
        g.Text(L"You have the Verified badge.", box.Inset(14, 0), 13.f, t.text, Align::Left, true);
        return box.b + 16 - r.t;
    }
    // where the user stands (the store checks the same list again)
    store::badge::Facts f;
    const std::string now = NowIso();
    auto day = [](const std::string& iso) {   // days since 1970, near enough to count with
        std::tm tm{};
        if (iso.size() < 10 || std::sscanf(iso.c_str(), "%4d-%2d-%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday) != 3) return 0LL;
        tm.tm_year -= 1900; tm.tm_mon -= 1;
        return (long long)_mkgmtime(&tm) / 86400;
    };
    for (auto& e : index_) {
        if (e.login != me || e.storeMade) continue;
        ++f.uploads;
        f.likes += e.likes;
        if (day(e.created) > 0) f.days = std::max(f.days, (int)(day(now) - day(e.created)));
    }
    f.about = !me_.Get("profile").Get("name").Str().empty() && !me_.Get("profile").Get("note").Str().empty();
    f.banned = bans_.Get("logins").Get(me).IsObject() || !myBannedEntries_.empty();
    f.renaming = renames_.Get("logins").Get(me).IsObject();
    for (auto& kv : renames_.Get("entries").Members()) if (kv.second.Get("login").Str() == me) f.renaming = true;
    const auto list = store::badge::Check(f, badges_);
    g.Text(L"What it takes", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
    y += 28;
    for (auto& c : list) {
        const Rect row{ r.l, y, r.r, y + 30 };
        g.FillRound(row, 4, t.panel);
        g.Text(c.met ? L"\u2713" : L"\u2717", { row.l + 10, row.t, row.l + 30, row.b }, 14.f, c.met ? t.ok : t.danger, Align::Left, true);
        g.Text(Widen(c.text), { row.l + 36, row.t, row.r - 120, row.b }, 12.5f, t.text);
        if (c.need > 1) g.Text(std::to_wstring(c.have) + L" of " + std::to_wstring(c.need), { row.r - 110, row.t, row.r - 12, row.b }, 12.f, c.met ? t.ok : t.muted, Align::Right);
        y += 34;
    }
    y += 8;
    const bool asked = me_.Get("badge").Get("state").Str() == "asked", ready = store::badge::AllMet(list);
    if (me_.Get("badge").Get("state").Str() == "refused" && !me_.Get("badge").Get("reason").Str().empty()) {
        g.Text(L"Last time it was refused: " + Widen(me_.Get("badge").Get("reason").Str()), { r.l, y, r.r, y + 20 }, 12.f, t.warn);
        y += 26;
    }
    ui.Button(g, { r.l, y, r.l + 240, y + 30 }, asked ? L"Asked; waiting for an answer" : L"Ask for the Verified badge", [this] {
        AskBadge(AskPublic(L"Verified Badge", L"What do you make, and why should you have the badge?"));
    }, true, ready && !asked, ready ? L"" : L"Everything on the list has to be there first.");
    return y + 44 - r.t;
}

void StorePanel::AskBadge(const std::wstring& why) {
    FZ_TRACE();
    if (why.empty()) return;
    store::OutboxItem o;
    o.kind = "verify";
    o.fields["text"] = Narrow(why);
    Json b = Json::Object();
    b.Set("state", "asked");
    me_.Set("badge", b);   // shown at once; the store confirms later
    QueueAndSend(this, o, "Your request was sent to Formalize's author.");
    Invalidate();
}

// ------------------------------------------------------------------ messages

std::wstring StorePanel::AskPublic(const std::wstring& title, const std::wstring& prompt) {
    FZ_TRACE();
    return dialogs::AskText(hwnd(), title, std::wstring(kPublic) + L"\n\n" + prompt, L"");
}

void StorePanel::Write(const std::string& entry, const std::string& login, const char* type, int answers) {
    FZ_TRACE();
    const bool request = std::string(type) == "request";
    const std::wstring text = AskPublic(request ? L"Ask for a feature" : answers ? L"Answer" : L"Write a message",
                                        request ? L"What should " + Widen(login) + L" add or change?" : L"To " + Widen(login) + L":");
    if (text.empty()) return;
    store::OutboxItem o;
    o.kind = "report";
    o.fields["type"] = type;
    if (!entry.empty() && !answers) o.fields["entry"] = entry; else o.fields["user"] = login;
    if (answers) o.fields["answers"] = std::to_string(answers);
    o.fields["reason"] = Narrow(text);
    QueueAndSend(this, o, request ? "Request sent." : "Message sent.");
    Invalidate();
}

void StorePanel::Flag(const std::string& entry, const char* what, const std::string& number, const std::wstring& reason) {
    FZ_TRACE();
    store::OutboxItem o;
    o.kind = "report";
    if (!entry.empty()) o.fields["entry"] = entry;
    o.fields[what] = number;
    o.fields["reason"] = Narrow(reason);
    QueueAndSend(this, o, "Reported. Thank you.");
    Invalidate();
}

void StorePanel::MessageButtons(Gfx& g, const Rect& r, const Json& m, bool inbox) {
    FZ_TRACE();
    if (!inbox) return;
    double x = r.l;
    auto button = [&](const std::wstring& label, std::function<void()> fn, const std::wstring& tip) {
        const double w = g.TextWidth(label, 12.f, true) + 24;
        ui.Button(g, { x, r.t, x + w, r.b }, label, std::move(fn), false, true, tip);
        x += w + 8;
    };
    const int n = m.Get("id").AsInt();
    const std::string from = m.Get("from").Str(), entry = m.Get("entry").Str();
    if (!m.Get("official").AsBool(false)) button(L"Answer", [this, from, n] { Write("", from, "message", n); }, kPublic);
    if (m.Get("kind").Str() == "feature request" && m.Get("state").Str().empty())
        button(L"The Designer can't do this yet", [this, n] {
            const std::wstring why = AskPublic(L"The Designer can't do this yet", L"What is missing in the Designer?");
            if (why.empty()) return;
            store::OutboxItem o;
            o.kind = "report";
            o.fields["type"] = "cant";
            o.fields["message"] = std::to_string(n);
            o.fields["reason"] = Narrow(why);
            QueueAndSend(this, o, "Sent to Formalize's author.");
        }, L"Sends the request on to Formalize's author. You get a message when an update of the Designer can do it.");
    if (!m.Get("official").AsBool(false)) button(L"\u2691 Report", [this, n] {
        const std::wstring why = AskPublic(L"Report this message", L"What is wrong with it? (needed)");
        if (!why.empty()) Flag("", "message", std::to_string(n), why);
    }, L"Reports this message to Formalize's author.");
}

} // namespace fz
