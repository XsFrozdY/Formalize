// The Store window: the Verified badge (what it takes, where you stand) and everything that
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
    // where the user stands: the store counts, this only shows it
    store::badge::Facts f = store::standing::FromJson(me_.Get("progress"));
    const int fresh = store::pages::NotCountedYet(me, f.newsAll);   // opened, and on its way to the store
    f.news += fresh;
    f.points += fresh * store::badge::kNewsPoints;
    const auto list = store::badge::Check(f, badges_);
    g.Text(L"What it takes", { r.l, y, r.r, y + 22 }, 14.f, t.text, Align::Left, true);
    y += 28;
    for (auto& c : list) {
        const std::wstring now = Widen(c.now), text = Widen(c.text);
        const double nw = g.TextWidth(now, 12.f, true) + 24, th = g.TextHeight(text, (float)(r.W() - 48 - nw), 12.5f);
        const Rect row{ r.l, y, r.r, y + std::max(30.0, th + 12) };
        g.FillRound(row, 4, t.panel);
        g.Text(c.met ? L"\u2713" : L"\u2717", { row.l + 10, row.t, row.l + 30, row.b }, 14.f, c.met ? t.ok : t.danger, Align::Left, true);
        g.Text(text, { row.l + 36, row.t + (row.H() - th) / 2 - 1, row.r - nw, row.b }, 12.5f, t.text, Align::Left, false, false, true);
        g.Text(now, { row.r - nw, row.t, row.r - 12, row.b }, 12.f, c.met ? t.ok : t.muted, Align::Right, true);
        y = row.b + 4;
    }
    y += 8;
    // the bonus stands apart: it isn't needed
    const std::wstring bonus = Widen(store::badge::Bonus(f) + " " + store::badge::BonusRule());
    h = g.TextHeight(bonus, (float)r.W() - 24, 12.f);
    const Rect extra{ r.l, y, r.r, y + h + 34 };
    g.FillRound(extra, 4, t.accent.WithAlpha(0.10f));
    g.DrawRound(extra, 4, t.accent.WithAlpha(0.5f));
    g.Text(L"Bonus", { extra.l + 12, extra.t + 6, extra.r - 12, extra.t + 24 }, 12.5f, t.accent, Align::Left, true);
    g.Text(bonus, { extra.l + 12, extra.t + 25, extra.r - 12, extra.b - 4 }, 12.f, t.text, Align::Left, false, false, true);
    y = extra.b + 12;
    const std::wstring rest = store::badge::AllMet(list) ? L"You have all of it. Formalize's author sees your name now and decides."
                                                         : L"There is nothing to ask for: once all of it is there, Formalize's author sees your name and decides. Your own votes never count. A ban or a restriction starts all of it again from zero.";
    h = g.TextHeight(rest, (float)r.W(), 12.f);
    g.Text(rest, { r.l, y, r.r, y + h + 2 }, 12.f, t.muted, Align::Left, false, false, true);
    y += h + 12;
    if (me_.Get("badge").Get("state").Str() == "dismissed") {
        const std::wstring why = L"You were dismissed because:\n" + Widen(me_.Get("badge").Get("reason").Str());
        h = g.TextHeight(why, (float)r.W() - 24, 12.f);
        const Rect box{ r.l, y, r.r, y + h + 16 };
        g.FillRound(box, 4, t.warn.WithAlpha(0.12f));
        g.DrawRound(box, 4, t.warn);
        g.Text(why, box.Inset(12, 8), 12.f, t.text, Align::Left, false, false, true);
        y = box.b + 12;
    }
    return y - r.t;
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
