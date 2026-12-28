// Self-test steps (--selftest) for the timeline (checklist 1.13): H:M:S;ms times, the eight
// keyframe interpolations, no fixed end (as long as what is in it), Loop and Endless between start
// and end points, right-click cycling a keyframe's mode, and the value / speed graph editor.
#include "SelfTestKit.h"
#include "Anim/Keyframes.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Export/Export.h"
#include "Export/GameSupport.h"
#include "Ui/Dialogs.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <cmath>

namespace fz::selftest::kit {

void AddTimelineSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;

    // Times are H:M:S;ms both ways (milliseconds, not frames).
    st.push_back([] {
        double a = -1, b = -1, c = -1;
        bool ok = anim::FormatTime(3723250) == L"1:02:03;250" && anim::FormatTime(0) == L"0:00:00;000" &&
                  anim::ParseTime(L"0:00:01;250", a) && a == 1250 && anim::ParseTime(L"1:30", b) && b == 90000 &&
                  anim::ParseTime(L"2;5", c) && c == 2005;
        Check(ok, "Timeline: times read and write as H:M:S;ms", Narrow(anim::FormatTime(3723250)));
    });

    // The eight interpolations, at the middle of a 0 -> 100 key pair; right-click order wraps.
    st.push_back([] {
        using I = anim::Interp;
        auto mid = [](I m) { return anim::Evaluate({ { 0, 0, m }, { 1000, 100, I::Linear } }, 500, 0); };
        auto same = [](double x, double y) { return std::fabs(x - y) < 1e-6; };
        std::vector<anim::Key> three = { { 0, 0, I::AutoBezier }, { 1000, 100, I::Linear }, { 2000, 300, I::Linear } };
        double ab = anim::Evaluate(three, 500, 0);
        three[0].mode = I::Continuous;
        double co = anim::Evaluate(three, 500, 0);
        bool values = same(mid(I::Linear), 50) && same(mid(I::EaseIn), 25) && same(mid(I::EaseOut), 75) && same(mid(I::EaseInOut), 50) &&
                      same(mid(I::Hold), 0) && same(mid(I::Bezier), 50) && same(mid(I::AutoBezier), 50) && ab > 0 && ab < 50 && co < ab;
        I m = I::Linear;
        int steps = 0;
        do { m = anim::NextInterp(m); ++steps; } while (m != I::Linear && steps < 20);
        Check(values && steps == 8, "Timeline: linear, ease in/out, hold, bezier, auto-bezier and continuous keyframes",
              "auto-bezier " + FormatNumber(ab, 2) + ", continuous " + FormatNumber(co, 2) + ", cycle " + std::to_string(steps));
    });

    // No fixed end: an item's timeline is as long as the keys in it and in everything it holds;
    // Loop and Endless repeat start..end, Once and Continuous run on.
    st.push_back([] {
        Node* bar = ByName("Health Bar");
        if (!bar || !bar->parent) { Check(false, "Timeline: Health Bar in the test project"); return; }
        // (a Widget of its own: the preset's may hold longer animations)
        Node* widget = app().doc.Create(Level::Widget, app().doc.roots[0].get(), -1, "Timeline Test");
        const std::string madeId = widget->id;
        bar = app().doc.Create(Level::Component, widget, -1, "Timeline Bar");
        bar->shape = std::make_unique<Shape>(*ByName("Health Bar")->shape);
        widget->PutProp("anim.x", "0:0:0;3000:40:0");
        double own = anim::Length(widget);
        bar->PutProp("anim.y", "0:0:0;5000:10:0");
        double withChild = anim::Length(widget);
        widget->PutProp("anim.mode", "loop");
        widget->PutProp("anim.start", "1000");
        widget->PutProp("anim.end", "2000");
        double loop = anim::LocalTime(widget, 2500);
        widget->PutProp("anim.mode", "endless");
        double endless = anim::LocalTime(widget, 3700);
        widget->PutProp("anim.mode", "once");
        double once = anim::LocalTime(widget, 2500);
        app().doc.Remove(app().doc.Find(madeId));
        Check(own == 3000 && withChild == 5000 && loop == 1500 && endless == 1700 && once == 2500,
              "Timeline: no fixed end; Loop and Endless repeat between start and end",
              FormatNumber(own, 0) + " " + FormatNumber(withChild, 0) + " " + FormatNumber(loop, 0) + " " + FormatNumber(endless, 0));
    });

    // The export window lists which effects and animations play in game, and only those are exported.
    st.push_back([&] {
        Node* back = Plate();
        if (!back) back = ByName("Name Text");
        if (!back) { Check(false, "Timeline: a Visual Component in the test project"); return; }
        const std::string bid = back->id;
        Node* pulse = app().doc.Create(Level::Effect, back, -1, "Test Pulse");
        pulse->PutProp("effect.kind", "pulse");
        Node* blur = app().doc.Create(Level::Effect, back, -1, "Test Blur");
        blur->PutProp("effect.kind", "blur.box");
        Node* odd = app().doc.Create(Level::Effect, back, -1, "Test Proc");
        odd->PutProp("effect.kind", "flash");
        odd->PutProp("anim.trigger", "event");
        odd->PutProp("anim.event", "moonrise");   // not something the game tells addons
        Node* screen = app().doc.Create(Level::Effect, back, -1, "Test Screen");
        screen->PutProp("effect.kind", "flash");
        screen->PutProp("effect.region", "unbound");
        screen->PutProp("effect.color", "#FF0000");
        back->PutProp("anim.x", "0:0:0;500:20:0");
        back->PutProp("anim.trigger", "event");
        back->PutProp("anim.event", "casting");
        back->PutProp("anim.spell", "Fireball");
        Node* holder = back->parent;
        const std::string holderName = holder ? holder->name : "";
        if (holder) {
            holder->PutProp("anim.y", "0:0:0;400:8:0");
            holder->PutProp("anim.trigger", "command");
            holder->PutProp("anim.command", "Big Wave!");
        }
        // the whole UI moves too, and one Effect waits for rules of its own
        Node* top = holder;
        while (top && top->parent && top->level != Level::UI) top = top->parent;
        if (top && top->level == Level::UI) top->PutProp("anim.scale", "0:80:0;300:100:0");
        const bool hasTop = top && top->level == Level::UI;
        Node* rules = app().doc.Create(Level::Effect, back, -1, "Test Rules");
        rules->PutProp("effect.kind", "fade");
        rules->PutProp("anim.trigger", "logic");
        rules->PutProp("anim.logic", "if~target~casting~Fire: ball~loop~1000~combat;and~player~combat~~looptime~2500~combat");
        app().Changed("Test effects");
        std::wstring list;
        for (auto& l : gamesupport::List(app().doc)) list += l + L"\n";
        const std::wstring wow = paths::Join(S.folder, L"FakeWoW Björn");
        const std::string keepFolder = settings::Str("export.wowFolder");
        settings::Set("export.wowFolder", Narrow(wow));
        dialogs::g_testText = L"Self Test Effects";
        dialogs::g_testConfirm = 1;
        dialogs::g_testInfo = true;
        dialogs::g_testLastPrompt.clear();
        dialogs::RunExport(w.hwnd());
        dialogs::g_testInfo = false;
        dialogs::g_testConfirm = -1;
        settings::Set("export.wowFolder", keepFolder);
        std::wstring prompt = dialogs::g_testLastPrompt;
        std::string written;
        paths::ReadFile(paths::Join(wow, L"Game\\interface\\ADDONS\\Formalize_Addon\\Slots\\designs\\Self_Test_Effects.lua"), written);
        app().Undo();
        bool listed = list.find(L"\u2714 Test Pulse (pulse)") != std::wstring::npos && list.find(L"\u2714 Test Blur (blur.box)") != std::wstring::npos &&
                      list.find(L"\u2718 Test Proc (flash): the trigger \"moonrise\"") != std::wstring::npos &&
                      list.find(L"\u2714 Test Screen (flash): the screen flashes") != std::wstring::npos &&
                      list.find(L"On Event: Casting Fireball") != std::wstring::npos &&
                      (!holder || list.find(L"on /flz play bigwave") != std::wstring::npos);
        bool shown = prompt.find(L"In game:") != std::wstring::npos && prompt.find(L"Test Pulse") != std::wstring::npos;
        bool exported = written.find("kind = \"pulse\"") != std::string::npos && written.find("kind = \"steps\"") != std::string::npos &&
                        written.find("moonrise") == std::string::npos &&
                        written.find("unbound = true, color = \"#FF0000\"") != std::string::npos &&
                        written.find("trigger = \"event\", event = \"casting\", spell = \"Fireball\"") != std::string::npos &&
                        (holderName.empty() || written.find("event = \"command:bigwave\"") != std::string::npos);
        const bool ruled = written.find("trigger = \"logic\", logic = { { \"if\", \"target\", \"casting\", \"Fire  ball\", \"loop\", 1000, \"combat\" }, { \"and\", \"player\", \"combat\", \"\", \"looptime\", 2500, \"combat\" }, }") != std::string::npos;
        Check(ruled, "Logic: rules are exported for the addon", written.substr(std::min(written.size(), written.find("logic")), 300));
        Check(!hasTop || written.find("groups = { { anim = { mode") != std::string::npos, "Timeline: a UI's own animation is exported to all of its Widgets");
        Check(listed && shown && exported && app().doc.Find(bid), "Timeline: the export window lists what plays in game; only that is exported (Bound and Unbound, event and command triggers)",
              std::string(listed ? "" : "list: " + Narrow(list).substr(0, 900) + "; ") + (shown ? "" : "not in the export window; ") + (exported ? "" : "export: wrong effects"));
    });

    // Right-click a keyframe on the timeline: its mode moves on (one undo step); the graph editor opens and closes.
    st.push_back([&] {
        Node* bar = ByName("Health Bar");
        if (!bar) { Check(false, "Timeline: Health Bar in the test project"); return; }
        const std::string id = bar->id;
        app().selected = { id };
        app().Refresh();
        anim::Write(bar, "x", { { 0, 0, anim::Interp::Linear }, { 1000, 50, anim::Interp::Linear } });
        app().Changed("Test keys");
        RedrawWindow(w.timeline.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Vec2 k = w.timeline.KeyPoint(0, 0);
        Mouse(w.timeline, WM_RBUTTONDOWN, k, MK_RBUTTON);
        Mouse(w.timeline, WM_RBUTTONUP, k);
        auto keys = anim::Read(app().doc.Find(id), "x");
        bool cycled = keys.size() == 2 && keys[0].mode == anim::Interp::EaseIn;
        app().Undo();
        auto back = anim::Read(app().doc.Find(id), "x");
        bool undone = back.size() == 2 && back[0].mode == anim::Interp::Linear;
        bool opened = ClickButton(w.timeline, "graph") && w.timeline.GraphShown();
        Shot("timeline_graph", w.timeline.hwnd());
        bool closed = ClickButton(w.timeline, "graph") && !w.timeline.GraphShown();
        app().Undo();   // the test keys
        Check(cycled && undone && opened && closed, "Timeline: right-click cycles a keyframe's mode (undoable); the graph editor opens",
              std::string(cycled ? "" : "not cycled; ") + (undone ? "" : "not undone; ") + (opened ? "" : "graph not opened; ") + (closed ? "" : "graph not closed"));
    });
}

} // namespace fz::selftest::kit
