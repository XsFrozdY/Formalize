// Self-test: the logic trigger builder (checklist 1.13): the rules' truth table (the same one as
// Build/Test/lua/check_logic.lua), the file format, and building rules with the panel's own buttons.
#include "SelfTestKit.h"
#include "Anim/Logic.h"
#include "Anim/Trigger.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Export/GameSupport.h"

namespace fz::selftest::kit {

static std::string g_logic;   // the Effect the panel steps work on
static std::string g_kept;    // the project as it was

// The panel's own button, scrolled into view and clicked.
static bool ClickAdd() {
    Panel& p = S.win->props;
    for (int k = 0; k < 4; ++k) {
        RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        RECT rc; GetClientRect(p.hwnd(), &rc);
        const double h = rc.bottom * 96.0 / std::max(96u, GetDpiForWindow(p.hwnd()));
        for (auto& hit : p.ui.Hits()) if (hit.id.find("Add a rule") != std::string::npos) {
            if (hit.r.t > 60 && hit.r.b < h - 20) { Click(p, hit.r.Center()); return true; }
            SelfTestAccess::PropsScroll(S.win->props) = std::max(0.0, SelfTestAccess::PropsScroll(S.win->props) + hit.r.t - h * 0.7);
            break;
        }
    }
    return false;
}

void AddLogicSteps() {
    FZ_TRACE();
    S.steps.push_back([] {
        std::string miss;
        const char* table[] = { "if|1|1", "if|0|0", "if and|11|2", "if and|10|0", "if or|01|2", "if or|00|0", "if nand|11|0", "if nand|10|2", "if nor|00|2", "if nor|01|0", "if xor|10|2",
            "if xor|11|0", "if xnor|00|2", "if xnor|10|0", "if thenif|11|2", "if thenif|10|0", "if elseif else|100|1", "if elseif else|010|2", "if elseif else|000|3", "if elseif else|110|1",
            "if and elseif or else|10010|4", "if and elseif or else|10000|5", "if and elseif or else|11110|2", "if if|01|2", "if if|11|1", "if else if|000|2" };
        for (const char* line : table) {
            const std::vector<std::string> f = Split(line, '|');
            std::vector<logic::Stack> v;
            for (const std::string& w : Split(f[0], ' ')) { logic::Stack s; s.statement = w; v.push_back(s); }
            if (logic::Evaluate(v, [&](int i) { return f[1][(size_t)i] == '1'; }) + 1 != (int)ParseNumber(f[2], -1)) miss += std::string(line) + "; ";
        }
        Check(miss.empty(), "Logic: if, and, or, nand, nor, xor, xnor, then if, else if and else then pick the right rule", miss);
        logic::Stack s;
        s.trigger = "casting"; s.text = "Fire~ball;\"x\""; s.whom = "nobody"; s.duration = "looptime"; s.ms = 2500;
        const std::string w = logic::Write({ s, s });
        const auto back = logic::Read(w);
        Check(back.size() == 2 && back[0].statement == "if" && back[1].statement == "if" && back[0].whom == "player" && back[0].ms == 2500 && back[0].text.find_first_of("|~;\"") == std::string::npos && logic::Write(back) == w,
              "Logic: rules survive the file; unknown words and signs that don't belong are put right", w);
    });
    S.steps.push_back([] {
        auto& d = app().doc;
        g_kept = d.ToJson().Dump();
        S.win->props.showOptions = false;
        SelfTestAccess::PropsScroll(S.win->props) = 0;
        Node* ui = d.Create(Level::UI, nullptr, -1, "Logic UI");
        Node* wid = d.Create(Level::Widget, ui, -1, "W");
        Node* c = d.Create(Level::Component, wid, -1, "Plate");
        c->shape = std::make_unique<Shape>();
        for (const Vec2 p : { Vec2{ 300, 300 }, Vec2{ 420, 300 }, Vec2{ 460, 340 }, Vec2{ 300, 340 } }) { PathPoint q; q.p = p; c->shape->points.push_back(q); }
        c->shape->closed = true;
        Node* fx = d.Create(Level::Effect, c, -1, "Pulse");
        fx->PutProp("effect.kind", "pulse");
        fx->PutProp("anim.trigger", "logic");
        g_logic = fx->id;
        app().Select(fx);
        app().Changed("Logic test");
    });
    // the panel's own + button, seven times
    for (int k = 0; k < 7; ++k) S.steps.push_back([k] {
        const bool hit = ClickAdd();
        const Node* n = app().doc.Find(g_logic);
        const size_t have = n ? logic::Read(n->Prop("anim.logic")).size() : 0;
        if (k == 0 || k == 6) Check(hit && have == (size_t)k + 2, k ? "Logic: the + button adds rules without limit (8, past the warning)" : "Logic: the + button adds a rule", std::to_string(have));
        if (k == 6) Shot("logic_builder", S.win->props.hwnd());
    });
    S.steps.push_back([] {
        Node* n = app().doc.Find(g_logic);
        n->PutProp("anim.logic", "if~target~casting~Fireball~loop~1000~combat;elseif~player~combat~~looptrigger~1000~dead;else~player~combat~~oncestop~1500~combat");
        app().Changed("Logic test");
        const auto v = gamesupport::ForEffect(n);
        Check(v.plays && v.how.find(L"Fireball") != std::wstring::npos && v.how.find(L"Else if") != std::wstring::npos, "Logic: the list before export says what the rules are", Narrow(v.how));
        Shot("logic_rules", S.win->props.hwnd());
    });
    S.steps.push_back([] {
        Json j;
        std::string err;
        app().SelectNone();
        if (Json::Parse(g_kept, j)) app().doc.FromJson(j, err);
        app().hist.Reset();
        app().Refresh();
    });
}

} // namespace fz::selftest::kit
