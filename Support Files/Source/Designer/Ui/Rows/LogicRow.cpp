// A settings row: the logic trigger builder.
#include "Ui/Rows/Rows.h"

namespace fz {

double PropertiesPanel::LogicRow(Gfx& g, const PropRow&, Node* n, double y, const Rect& a) {
    FZ_TRACE();
    const Rect r{ a.l + kPad, y, a.r - kPad, y + 26 };
    const Theme& t = T();
    const std::string id = n->id;
    const double y0 = y;
    std::vector<logic::Stack> list = logic::Read(n->Prop("anim.logic"));
    if (list.empty()) list.push_back({});
    auto commit = [id](const char* what, std::function<void(std::vector<logic::Stack>&)> fn) {
        Node* t2 = app().doc.Find(id);
        if (!t2) return;
        std::vector<logic::Stack> v = logic::Read(t2->Prop("anim.logic"));
        if (v.empty()) v.push_back({});
        fn(v);
        t2->PutProp("anim.logic", logic::Write(v));
        app().Changed(what);
    };
    y += 8;
    const double in = 10, line = 32;
    for (size_t i = 0; i < list.size(); ++i) {
        const logic::Stack& s = list[i];
        const bool asks = s.statement != "else";   // Else then asks nothing: it plays when the others don't
        const int rows = 2 + (asks ? 2 + logic::WantsText(s.trigger) : 0) + logic::WantsTime(s.duration) + logic::WantsUntil(s.duration);
        const Rect box{ r.l, y, r.r, y + 34 + rows * line + 4 };
        g.FillRect(box, t.panel2.Mix(t.panel, 0.45f));
        g.DrawRect(box, t.border);
        const Rect head{ box.l, box.t, box.r, box.t + 26 };
        g.FillRect(head, t.panel2);
        g.Line({ head.l, head.b }, { head.r, head.b }, t.border);
        g.Text(L"Rule " + std::to_wstring(i + 1), { head.l + in, head.t, head.r - 40, head.b }, 12.f, t.text);
        ui.Button(g, { head.r - 26, head.t + 3, head.r - 4, head.b - 3 }, L"\u00D7", [commit, i] {
            commit("Remove rule", [i](std::vector<logic::Stack>& v) { if (v.size() > 1 && i < v.size()) v.erase(v.begin() + (long)i); });
        }, false, list.size() > 1, L"Removes this rule. At least one stays.");
        double at = head.b + 6;
        auto row = [&] { const Rect q{ box.l + in, at, box.r - in, at + 26 }; at += line; return q; };
        auto choose = [&](const std::wstring& label, const char* choices, const std::string& now, std::string logic::Stack::* field, const wchar_t* tip) {
            ui.Dropdown(g, row(), label, ChoiceLabel(choices, now), [this, commit, i, choices, now, field](const Rect& sr) {
                std::vector<MenuItem> items;
                for (auto& c : ParseChoices(choices)) { MenuItem m; m.label = c.second; m.value = c.first; m.checked = c.first == now; items.push_back(m); }
                std::string pick;
                if (ShowMenu(hwnd(), sr, items, pick, sr.W()) && !pick.empty())
                    commit("Change rule", [&](std::vector<logic::Stack>& v) { if (i < v.size()) v[i].*field = pick; });
            }, tip);
        };
        choose(L"Statement", logic::Statements(i == 0), s.statement, &logic::Stack::statement,
               L"And, Or, Nand, Nor, Xor and Xnor join this rule to the ones above it.\nThen if: only while what is above is true.\nElse if and Else then: when nothing above is.\nIf: begins a new chain.");
        if (asks) {
            choose(L"Whom", logic::Whoms(), s.whom, &logic::Stack::whom, L"Who the rule looks at.");
            choose(L"Trigger", logic::Triggers(), s.trigger, &logic::Stack::trigger, L"What has to be true of them.\nHealth, resource and buffs the game keeps secret in combat count as no.");
            if (logic::WantsText(s.trigger))
                ui.TextField(g, row(), logic::TextLabel(s.trigger), Widen(s.text), [commit, i](const std::wstring& v2) {
                    commit("Change rule", [&](std::vector<logic::Stack>& v) { if (i < v.size()) v[i].text = Narrow(v2); });
                });
        }
        choose(L"Duration", logic::Durations(), s.duration, &logic::Stack::duration,
               L"How long it plays when this rule is the one that is true. In a chain of And, Or ... the last rule's Duration counts.");
        if (logic::WantsTime(s.duration))
            ui.TextField(g, row(), s.duration == "oncestop" ? L"Stop at" : L"Until", anim::FormatTime(s.ms), [commit, i](const std::wstring& v2) {
                double ms;
                if (anim::ParseTime(v2, ms)) commit("Change rule", [&](std::vector<logic::Stack>& v) { if (i < v.size()) v[i].ms = ms; });
            }, false, L"0:00:01;000", L"A time as H:M:S;ms.");
        if (logic::WantsUntil(s.duration)) choose(L"Until", logic::Triggers(), s.until, &logic::Stack::until, L"It loops until this is true of the same Whom.");
        y = box.b + 6;
    }
    ui.Button(g, { r.l, y, r.r, y + 28 }, L"+  Add a rule", [commit] {
        commit("Add rule", [](std::vector<logic::Stack>& v) { logic::Stack s; s.statement = "and"; s.duration = v.back().duration; s.ms = v.back().ms; s.until = v.back().until; v.push_back(s); });
    }, false, true, L"Adds another Statement, Whom, Trigger and Duration. As many as you like.");
    y += 34;
    if ((int)list.size() > logic::kMany) {
        const Rect warn{ r.l, y, r.r, y + 40 };
        g.FillRect(warn, Color::Rgb(0xC98A1B).WithAlpha(0.18f));
        g.DrawRect(warn, Color::Rgb(0xC98A1B));
        g.Text(L"More than 5 rules can slow the game down.", { warn.l + in, warn.t, warn.r - in, warn.b }, 12.f, t.text);
        y += 46;
    }
    return y - y0;
}

} // namespace fz
