// Self-test steps (--selftest) for Component roles (checklist 1.8): every role's settings show
// in the right panel when a Component has that role, a text takes any role through its
// settings, and a portrait's outline follows its shape.
#include "SelfTestKit.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Ui/PropRows.h"
#include "Ui/PropertiesPanel.h"
#include "Lua/LuaCheck.h"
#include "Core/Paths.h"
#include "Data/Elements.h"
#include "Ui/PopupMenu.h"
#include <cmath>
#include <cstdio>

namespace fz::selftest::kit {

namespace {

bool HasLabel(Panel& p, const std::wstring& label) {
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    std::string want = Narrow(label);
    for (auto& h : p.ui.Hits()) {
        size_t c = h.id.find(':');
        if (c != std::string::npos && h.id.compare(c + 1, want.size(), want) == 0) return true;
    }
    return false;
}

// The values a row's condition asks for: roles, whether it is an Action Component, props.
struct Needs {
    std::vector<std::string> roles;
    bool action = false, skip = false;
    std::vector<std::pair<std::string, std::string>> props;
};
Needs Read(const char* when) {
    Needs n;
    for (const std::string& part : Split(when ? when : "", ';')) {
        if (part.empty()) continue;
        if (part[0] == '!') { n.skip = true; continue; }
        if (part == "action") { n.action = true; continue; }
        if (part == "xpbar") { n.action = true; n.props.push_back({ "bar.source", "uf.player.xp" }); continue; }
        if (part.rfind("src=", 0) == 0) {   // what the bar shows: the first of the alternatives
            const std::string v = part.substr(4, part.find('|') == std::string::npos ? std::string::npos : part.find('|') - 4);
            n.action = true;
            n.props.push_back({ "bar.source", v == "playerpower" ? "uf.player.power" : v == "cast" ? "uf.player.cast" : v == "threat" ? "uf.target.threat" : "uf.player." + v });
            continue;
        }
        if (part.rfind("prop:", 0) == 0) {
            const std::string first = part.substr(0, part.find('|'));   // one of the alternatives is enough
            size_t eq = first.find('=');
            if (eq != std::string::npos) n.props.push_back({ first.substr(5, eq - 5), first.substr(eq + 1) });
            continue;
        }
        for (const std::string& alt : Split(part, '|'))
            if (alt.rfind("role=", 0) == 0) n.roles.push_back(alt.substr(5));
    }
    return n;
}

} // namespace

void AddRoleSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;

    st.push_back([&] {
        int n0 = CountNodes();
        Node* ui = nullptr;
        app().doc.Walk([&](Node* n) { if (!ui && n->level == Level::UI) ui = n; });
        Node* wid = app().doc.Create(Level::Widget, ui, -1, "Role Test");
        Node* c = app().doc.Create(Level::Component, wid, -1, "Role Part");
        Shape s;
        for (Vec2 p : { Vec2{ 300, 700 }, Vec2{ 420, 700 }, Vec2{ 420, 740 }, Vec2{ 300, 740 } }) { PathPoint q; q.p = p; s.points.push_back(q); }
        s.closed = true;
        c->shape = std::make_unique<Shape>(s);
        const std::string id = c->id;
        app().Changed("Role test");
        bool keepOpt = w.props.showOptions;
        w.props.showOptions = false;
        app().SetSelection({ c });

        // Every row that belongs to a role shows when the Component has that role.
        std::string missing;
        int checked = 0;
        for (const PropRow& row : PropertyRows()) {
            if (row.kind == RowKind::Heading || !row.label || !*row.label) continue;
            Needs nd = Read(row.when);
            if (nd.skip || (nd.roles.empty() && !nd.action)) continue;
            if (nd.roles.empty()) nd.roles.push_back("bar");
            for (const std::string& role : nd.roles) {
                Node* n = app().doc.Find(id);
                n->props.clear();
                n->action = nd.action || role == "bar" || role == "template" || role == "timer" || role == "swing" || role == "profbar";
                n->PutProp("role", role);
                for (auto& pv : nd.props) n->PutProp(pv.first, pv.second);
                ++checked;
                if (!HasLabel(w.props, row.label)) missing += role + ":" + Narrow(row.label) + " ";
            }
        }
        Check(missing.empty() && checked > 60, "Every Component role shows its own settings in the right panel",
              std::to_string(checked) + " checked; " + missing);

        // A text can take any Component role through its settings, as if added from the Element menu.
        Node* n = app().doc.Find(id);
        n->props.clear(); n->action = false;
        n->PutProp("role", "text"); n->PutProp("text.value", "{uf.player.name}");
        bool textRows = HasLabel(w.props, L"+ Add value to the text") && HasLabel(w.props, L"Names shown as") && HasLabel(w.props, L"This Component is");
        n->PutProp("role", "minimap");
        bool becameMap = HasLabel(w.props, L"Map shape") && !HasLabel(w.props, L"Names shown as");
        Check(textRows && becameMap, "Plain text by default, but it can take on any Component role through its settings");

        // "Shows": one pick makes the text that value; "+ Add value" adds to what is there.
        n = app().doc.Find(id);
        n->props.clear();
        n->PutProp("role", "text"); n->PutProp("text.value", "Hello");
        std::string showsId;
        g_menuTestPick = "uf.player.level";
        RedrawWindow(w.props.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        for (auto& h : w.props.ui.Hits()) if (h.id.rfind("dd:Shows", 0) == 0) { showsId = h.id; Click(w.props, { (h.r.l + h.r.r) / 2, (h.r.t + h.r.b) / 2 }); break; }
        n = app().doc.Find(id);
        std::string shows = n ? n->Prop("text.value") : "";
        Check(shows == "{uf.player.level}", "Text: Shows sets the text to one live value", showsId.empty() ? "no Shows row" : shows);

        // A portrait's outline follows its shape (it is the mask in game too).
        n->props.clear();
        n->PutProp("role", "portrait");
        std::string kinds;
        for (const char* sh : { "circle", "circlesquare", "squircle", "square" }) {
            PropertiesPanel::Set(app().doc.Find(id), "portrait.shape", sh);
            kinds += app().doc.Find(id)->Prop("shape.kind") + ",";
        }
        Rect b = app().doc.Find(id)->shape->Bounds();
        Check(kinds == "oval,cs.dr,squircle,rectangle," && std::fabs(b.l - 300) < 0.5 && std::fabs(b.t - 700) < 0.5,
              "Portrait shapes circle, circle-square, squircle, square (the outline follows, the box is kept)", kinds);

        // Custom code: every blocked name is refused, naming its line.
        std::string notBlocked;
        for (const char* bad : { "loadstring(x)", "load(x)", "dofile(x)", "require(x)", "getfenv(1)", "setfenv(1, t)", "rawset(t, k, v)",
                                 "rawget(t, k)", "debug.traceback()", "io.open(f)", "os.time()", "_G.x = 1", "RunScript(s)",
                                 "SendAddonMessage(p, m)", "SendChatMessage(m)", "ChatThrottleLib:Send()", "local u = \"https://x.y\"",
                                 "local f = \"a.exe\"", "local f = \"b.dll\"", "local p = \"C:\\\\x\"" }) {
            std::string r = lua::CheckBlocked(std::string("local a = 1\n") + bad);
            if (r.rfind("Line 2:", 0) != 0) notBlocked += std::string(bad) + " ";
        }
        bool fine = lua::CheckBlocked("local loaded = 1\nlocal osc = loaded + 1").empty();
        Check(notBlocked.empty() && fine, "Custom Element: blocked names (and links, .exe, .dll, drive paths) refused, naming the line", notBlocked);

        // Style part: every part of the look of the controls can be picked.
        std::string styles;
        for (const PropRow& row : PropertyRows()) if (row.key && std::string(row.key) == "style.part") styles = row.spec;
        std::string lacking;
        for (const char* part : { "panel", "inset", "titlebar", "close", "button", "button.hover", "checkbox", "checkbox.tick", "slider.track",
                                  "slider.fill", "slider.knob", "dropdown", "dropdown.arrow", "menu", "menu.highlight", "tab", "tab.selected",
                                  "scrollbar.track", "scrollbar.thumb", "editbox", "slot", "slot.border", "tooltip", "row", "row.alt" })
            if (("," + styles + ",").find("," + std::string(part) + "=") == std::string::npos) lacking += std::string(part) + " ";
        Check(lacking.empty(), "Style part: all 25 parts, and Corners L,T,R,B", lacking);

        // Quick type buttons fill an empty Widget or Window from a template (a Window gets a Widget).
        {
            // (undo rebuilds every node: the UI is looked up again after each one)
            auto TheUi = [] { Node* u = nullptr; app().doc.Walk([&](Node* q) { if (!u && q->level == Level::UI) u = q; }); return u; };
            std::string bad;
            // the four buttons are shown for an empty Widget
            {
                const auto before = CountNodes();
                const bool keepOpt2 = w.props.showOptions;
                w.props.showOptions = false;
                Node* holder = app().doc.Create(Level::Widget, TheUi(), -1, "Quick Test");
                std::string hid = holder->id;
                app().Changed("Quick test");
                app().SetSelection({ app().doc.Find(hid) });
                SelfTestAccess::PropsScroll(w.props) = 0;
                RedrawWindow(w.props.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
                for (const char* btn : { "btn:Player frame", "btn:Settings window", "btn:Chat widget", "btn:Custom" }) {
                    bool seen = false;
                    for (auto& h : w.props.ui.Hits()) if (h.id.rfind(btn, 0) == 0) seen = true;
                    if (!seen) bad += std::string("(no ") + btn + ") ";
                }
                w.props.showOptions = keepOpt2;
                app().SelectNone();
                while (CountNodes() > before && app().hist.CanUndo()) app().Undo();
            }
            struct QT { Level lv; const char* type; const char* role; };
            for (QT q : { QT{ Level::Widget, "Player Frame", "bar" }, QT{ Level::Window, "Player Frame", "bar" },
                          QT{ Level::Widget, "Chat Widget", "chat" }, QT{ Level::Window, "Chat Widget", "chatinput" },
                          QT{ Level::Window, "Settings Window", "button" }, QT{ Level::Widget, "Settings Window", "button" },
                          QT{ Level::Widget, "Custom", "custom" },
                          QT{ Level::Widget, "Mini Map", "addonbox" }, QT{ Level::Window, "Mini Map", "mail" },
                          QT{ Level::Widget, "Mini Map", "minimap" } }) {
                const auto before = CountNodes();
                Node* holder = app().doc.Create(q.lv, TheUi(), -1, "Quick Test");
                std::string hid = holder->id;
                app().Changed("Quick test");
                ApplyQuickType(hid, q.type);
                bool found = false;
                Node* h2 = app().doc.Find(hid);
                if (h2) app().doc.Walk([&](Node* c) { if (h2->IsAncestorOf(c) && c->Prop("role") == q.role) found = true; });
                if (!found || !h2 || h2->frameType != q.type) bad += std::string(q.lv == Level::Window ? "Window " : "Widget ") + q.type + " ";
                while (CountNodes() > before && app().hist.CanUndo()) app().Undo();
                if (CountNodes() != before) bad += "(left " + std::to_string(CountNodes() - before) + ") ";
            }
            Node* hb = ByName("Health Bar");
            if (!hb || hb->id != "Cp000002") bad += "(Health Bar is now " + (hb ? hb->id : std::string("gone")) + ") ";
            Check(bad.empty(), "Quick type buttons (Player frame, Settings window, Chat widget, Mini map with addon box and mail, Custom) fill an empty Widget or Window", bad);
        }

        // The Update 1 roles as ready-made Widgets in the Element menu: each inserts a Widget whose
        // Component has its role (not a plain picture); one undo takes it out again.
        int ready = 0;
        std::string broken;
        // (in the Widgets folders; the timer and progress bars are "21 Swing Timer" to "29 Totem Time")
        const std::pair<const wchar_t*, const wchar_t*> cats[] = { { L"5 Widgets\\7 Information", L"*.fpf" },
            { L"5 Widgets\\8 Combat", L"*.fpf" }, { L"5 Widgets\\9 Buttons", L"*.fpf" }, { L"5 Widgets\\4 Bars", L"2? *.fpf" } };
        for (auto [cat, pattern] : cats) {
            const std::wstring dir = paths::Join(paths::Support(L"Presets\\Elements"), cat);
            WIN32_FIND_DATAW fd;
            HANDLE h = FindFirstFileW(paths::Join(dir, pattern).c_str(), &fd);
            if (h == INVALID_HANDLE_VALUE) { broken += Narrow(cat) + " (missing) "; continue; }
            do {
                const auto before = CountNodes();
                app().SelectNone();
                bool ok = elements::Insert(paths::Join(dir, fd.cFileName));
                Node* wd = app().Primary();
                bool roled = false;
                if (ok && wd && wd->level == Level::Widget)
                    for (auto& ch : wd->children) if (ch->level == Level::Component && !ch->Prop("role").empty() && ch->Prop("role") != "picture") roled = true;
                if (roled) ++ready; else broken += Narrow(fd.cFileName) + " ";
                while (CountNodes() > before && app().hist.CanUndo()) app().Undo();
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        Check(ready >= 34 && broken.empty(), "Update 1 roles: each is a ready-made Widget in the Element menu (" + std::to_string(ready) + ")", broken);

        w.props.showOptions = keepOpt;
        app().SelectNone();
        while (CountNodes() > n0 && app().hist.CanUndo()) app().Undo();
    });
}

} // namespace fz::selftest::kit
