// What Tutorial Mode says and asks for, step by step (Ui/Tutorial.h).
#include "Ui/Tutorial.h"
#include "Tools/Modes.h"
#include "Anim/Keyframes.h"
#include "App.h"
#include "Core/Shortcuts.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Data/UploadRules.h"
#include "Tools/BarPath.h"
#include "Tools/Tool.h"
#include "Ui/MainWindow.h"
#include <algorithm>
#include <cmath>

namespace fz::tutorial {

namespace {
std::string g_made;      // the Component the tutorial works on
std::string g_before;    // how something was when a task began
size_t g_count = 0;

Node* Made() {
    FZ_TRACE();
    Node* n = app().doc.Find(g_made);
    return n && n->level == Level::Component ? n : nullptr;
}
int Count(const std::function<bool(const Node&)>& f) { FZ_TRACE(); int c = 0; app().doc.Walk([&](Node* n) { if (f(*n)) ++c; }); return c; }
std::string Now(const Node* n) { FZ_TRACE(); return n ? n->ToJson().Dump(false) : ""; }
void Pick(ToolId t) { FZ_TRACE(); if (!modes::Allowed(t, modes::Now())) app().EnterMode(modes::Mode::Edit); if (app().tool != t) app().SetTool(t); }
void ShowSettings() { FZ_TRACE(); Window()->props.showOptions = false; }

// A Component drawn by the tutorial when a task was skipped: open (2 points), or closed.
void Need(bool closed, bool action = false) {
    FZ_TRACE();
    ShowSettings();
    Node* n = Made();
    if (!n) {   // the last one drawn, if any
        app().doc.Walk([&](Node* k) { if (k->level == Level::Component && k->shape && k->shape->points.size() >= 2) n = k; });
        if (n) g_made = n->id;
    }
    const Rect a = Area();
    bool changed = false;
    if (!n) {
        n = app().doc.Create(Level::Component, app().EnsureComponentHolder(), -1, "Visual Component");
        n->shape = std::make_unique<Shape>();
        g_made = n->id;
    }
    if (!n->shape) n->shape = std::make_unique<Shape>();
    auto add = [&](double x, double y) { PathPoint p; p.p = { std::round((a.l + a.W() * x) / 10) * 10, std::round((a.t + a.H() * y) / 10) * 10 }; n->shape->points.push_back(p); changed = true; };
    if (n->shape->points.size() < 2) { n->shape->points.clear(); add(0.10, 0.45); add(0.55, 0.20); }
    if (closed && !n->shape->closed) {
        if (n->shape->points.size() < 3) { add(0.90, 0.45); add(0.55, 0.62); }
        n->shape->closed = true;
        n->shape->fillOn = true;
        changed = true;
    }
    if (action && !n->action) { n->action = true; if (n->Prop("bar.source").empty()) n->PutProp("bar.source", "uf.player.health"); changed = true; }
    if (changed) { n->shape->EnsureIds(); app().Changed("Tutorial"); }
    app().Select(n);
}

void NeedPath() {
    FZ_TRACE();
    Need(true, true);
    Node* n = Made();
    if (!n || !n->shape->barPath.empty()) return;
    n->shape->pathStart = OutlinePos{ 0, 0.0 };
    n->shape->pathEnd = OutlinePos{ (int)n->shape->points.size() / 2, 0.0 };
    n->shape->barPath = MakeBarPath(*n->shape, n->shape->pathStart, n->shape->pathEnd);
    app().Changed("Tutorial");
}

Node* TextBeside() {
    FZ_TRACE();
    Node* t = app().doc.Create(Level::Component, app().EnsureComponentHolder(), -1, "Text");
    t->PutProp("role", "text"); t->PutProp("text.value", "{uf.player.name}"); t->PutProp("text.size", "14");
    t->shape = std::make_unique<Shape>();
    const Vec2 p{ Area().l, Area().b + 10 };
    for (const Vec2& q : { p, Vec2{ p.x + 200, p.y }, Vec2{ p.x + 200, p.y + 28 }, Vec2{ p.x, p.y + 28 } }) { PathPoint k; k.p = q; t->shape->points.push_back(k); }
    t->shape->closed = true;
    t->shape->fillOn = t->shape->strokeOn = false;
    app().Changed("Tutorial");
    return t;
}

std::function<void()> Closed() { FZ_TRACE(); return [] { Need(true); }; }
std::function<void()> Bar() { FZ_TRACE(); return [] { NeedPath(); }; }
std::wstring Key(const char* id) { FZ_TRACE(); const std::string k = shortcuts::Key(id); return k.empty() ? L"" : L" Its key is " + Widen(k) + L"."; }

// Which clicks the canvas takes during a task; every other card has it locked.
bool In(const Rect& r, Vec2 p, double more = 0) { return p.x >= r.l - more && p.x <= r.r + more && p.y >= r.t - more && p.y <= r.b + more; }
bool NearPoint(const ToolInput& in, bool line) {   // a point (or, with line, a handle or the outline) of the shape
    FZ_TRACE();
    Node* n = Made();
    if (!n || !n->shape) return false;
    const double px = 1 / std::max(0.01, Window()->canvas.zoom);
    for (auto& p : n->shape->points) {
        if (Dist(p.p, in.raw) <= 12 * px) return true;
        if (line && (Dist(p.p + p.in, in.raw) <= 12 * px || Dist(p.p + p.out, in.raw) <= 12 * px)) return true;
    }
    OutlinePos at;
    return line && NearestOnOutline(*n->shape, in.raw, at) <= 12 * px;
}
std::function<bool(const ToolInput&)> With(ToolId t) { FZ_TRACE(); return [t](const ToolInput&) { return app().tool == t; }; }
bool Drawing(const ToolInput& in) { FZ_TRACE(); return app().tool == ToolId::Draw && in.button == 0 && (In(Area(), in.raw, 10) || NearPoint(in, false)); }
void Press(int button, Vec2 at) {   // a click of the tool that is chosen
    FZ_TRACE();
    ToolInput in;
    in.world = in.raw = at;
    in.screen = Window()->canvas.ToScreen(at);
    in.button = button;
    app().ActiveTool()->Down(Window()->canvas, in);
    app().ActiveTool()->Up(Window()->canvas, in);
}

// What a Widget needs before the store takes it, in the store's own words.
std::wstring Needs(const char* widget) {
    FZ_TRACE();
    std::wstring s;
    for (auto& w : rules::Rules().Get("widgets").Items())
        if (w.Get("name").Str() == widget) for (auto& r : w.Get("requires").Items()) s += (s.empty() ? L"" : L", ") + Widen(r.Get("label").Str());
    return s;
}
std::wstring UiNeeds() {
    FZ_TRACE();
    std::wstring s;
    for (auto& w : rules::Rules().Get("ui").Get("requires_widgets").Items()) {
        std::string n = w.Str();
        if (n.size() > 7 && n.compare(n.size() - 7, 7, " Widget") == 0) n.resize(n.size() - 7);
        s += (s.empty() ? L"" : L", ") + Widen(n);
    }
    return s;
}
int WindowKinds() {
    FZ_TRACE();
    const std::string every = rules::Rules().Get("ui").Get("requires_every_type_of").Str();
    for (auto& w : rules::Rules().Get("widgets").Items()) if (w.Get("name").Str() == every) return (int)w.Get("types").Items().size();
    return 0;
}
} // namespace

std::vector<Step> Steps() {
    FZ_TRACE();
    g_made.clear();
    std::vector<Step> s;

    s.push_back({ L"Navigate", {
        { L"This is the Navigation tool. Use it to move the canvas around: pick it, then drag the canvas.", "icon:navigate",
          [] { const Vec2 o = Window()->canvas.offset; return app().tool == ToolId::Navigate && Now(nullptr).empty() && std::to_string((int)o.x) + "," + std::to_string((int)o.y) != g_before && !Window()->canvas.Panning(); },
          L"Good. You don't actually need it if your scroll wheel also works as a button: hold it and drag, with any tool. Rolling the wheel zooms. You can change all the keys in the Options menu, so let's go there next.",
          [] { const Vec2 o = Window()->canvas.offset; g_before = std::to_string((int)o.x) + "," + std::to_string((int)o.y); } },
    } });

    s.push_back({ L"Options", {
        { L"This is where you can change aspects of the Designer. Click the cogwheel.", "icon:options", [] { return Window()->props.showOptions; }, L"" },
        { L"Look: the Designer's colours. Dark, Light, Vivid, Muted, Faded, or Custom with an accent of your own.", "row:opt.theme", nullptr, L"", [] { Window()->props.showOptions = true; } },
        { L"Grid: points and shapes snap to steps this wide and high. Link keeps both the same, and the marks you see pull a little harder: the tolerance says from how far. Hold Shift to place something freely.", "row:opt.snap", nullptr, L"", [] { Window()->props.showOptions = true; } },
        { L"Editing: \u201CHide others while editing\u201D leaves only what you work on. Help bubbles explain a button after half a second.", "row:opt.solo", nullptr, L"", [] { Window()->props.showOptions = true; } },
        { L"Shortcuts: click a key, then press the one you want instead. Esc keeps the old one, Backspace leaves it without a key.", "row:opt.keys", nullptr, L"", [] { Window()->props.showOptions = true; } },
        { L"Below are the plugins, the file icons for Windows, and the log of anything that went wrong. Take your time; Okay goes on.", "row:opt.plugins", nullptr, L"", [] { Window()->props.showOptions = true; } },
    } });

    s.push_back({ L"Draw", {
        { L"This is the Draw tool. Place 2 points anywhere on the canvas grid within the marked area: click once for each." + Key("draw"), "area",
          [] {
              Node* n = nullptr;
              app().doc.Walk([&](Node* k) { if (k->level == Level::Component && k->shape && k->shape->points.size() >= 2) n = k; });
              if (!n || (GetKeyState(VK_LBUTTON) & 0x8000)) return false;
              g_made = n->id;
              if (Tool* t = app().ActiveTool(); t && t->Busy()) t->Key(Window()->canvas, VK_RETURN, 0, true);   // the line stands for now
              app().Select(n);
              return true;
          },
          L"Good, you have just created a \u201CStroke\u201D. This is a line you can use to decorate things.", [] { ShowSettings(); app().SelectNone(); Pick(ToolId::Draw); }, Drawing, [] { Need(false); } },
        { L"Right-click one of the two points. Every right-click gives it the next point type.", "area",
          [] { return Now(Made()) != g_before; },
          L"That was the first of them. The types, in their order:\n\u2022 Corner: straight in, straight out.\n\u2022 Smooth: both handles stay in one line, so the curve flows through.\n\u2022 One handle: bends on one side, straight on the other.\n\u2022 Exclusive curve: a curve of its own, its neighbours stay as they are.\n\u2022 Non-exclusive curve: each handle bends its own side.",
          [] { Need(false); Pick(ToolId::Draw); g_before = Now(Made()); },
          [](const ToolInput& in) { return app().tool == ToolId::Draw && in.button == 1 && NearPoint(in, false); }, [] { Need(false); Pick(ToolId::Draw); Press(1, Made()->shape->points[1].p); } },
        { L"More about points: drag one to move it, or its handles to bend the line. Shift+click picks several. Click the line to add one, press Delete to remove one. Alt+click switches between corner and smooth, Ctrl only moves.", "area", nullptr, L"", [] { Need(false); Pick(ToolId::Draw); },
          [](const ToolInput& in) { return app().tool == ToolId::Draw && (NearPoint(in, true) || app().ActiveTool()->Busy()); } },
        { L"A Stroke's settings are on the right. The line has a colour, a width and ends: rounded, flat, squared or pointed.", "row:@stroke.width", nullptr, L"", [] { Need(false); } },
        { L"Now let's make this into something functional. Click somewhere else 2 more times and then click your first point, connecting the whole thing together.", "area",
          [] { Node* n = Made(); return n && n->shape && n->shape->closed && !(GetKeyState(VK_LBUTTON) & 0x8000); },
          L"Good, this is now a Region. It's just a static \u201Cpicture\u201D right now.",
          [] {   // goes on drawing from its last point
              Need(false);
              Pick(ToolId::Draw);
              Node* n = Made();
              if (!n || n->shape->closed) return;
              Press(0, n->shape->points.back().p);
          }, Drawing, [] { Need(true); } },
        { L"What every item has: a name, Shown, and a stack level. A higher level lies on top.", "row:@stack", nullptr, L"", Closed() },
        { L"Transform: position, size, scale, rotation and opacity. The anchor is the spot it scales and turns about. Drag a number sideways or type it. The diamond beside it sets a keyframe; more on that at the timeline.", "row:x", nullptr, L"", Closed() },
        { L"Shape: \u201CMake shape\u201D swaps the outline for a rectangle, an oval, a polygon with any number of sides and more. Fill it with one colour or a gradient, and give it a line. Generators make waves and splines, and \u201CCopy shape to\u201D gives another Component this outline.", "row:@shape.kind", nullptr, L"", Closed() },
        { L"Look: how it mixes with what is behind it, a drop shadow, and a glow outside or inside. They all follow your shape.", "row:blend", nullptr, L"", Closed() },
        { L"\u201CThis Component is\u201D says what it does in game: a portrait, a button, the minimap, an aura list, a text and many more. Its own settings then appear below it.", "row:role", nullptr, L"", Closed() },
        { L"Now set Kind to \u201CAction Component (bar)\u201D.", "row:@action", [] { Node* n = Made(); return n && n->action; },
          L"Good. An Action Region is a bar: it fills and empties with something in the game.", Closed(), nullptr, [] { Need(true, true); } },
        { L"\u201CBar shows\u201D is what fills it: health, a resource, a cast, XP, reputation, threat, for you or any other unit. \u201CPreview fill\u201D is only for looking at it here.", "row:bar.source", nullptr, L"", [] { Need(true, true); } },
        { L"What follows depends on what it shows. A health bar has incoming heals, shields and a low-health glow; a cast bar its lag; an XP bar 20 marks, every fifth one in gold. \u201CEases to a new value\u201D lets it glide instead of jump.", "row:bar.ease", nullptr, L"", [] { Need(true, true); } },
    } });

    s.push_back({ L"Pathing", {
        { L"This is the Pathing tool. Click on a line or a point where you want your bar to start (lowest amount of HP, for example), and then on another line or point where you want it to end (highest amount of HP). It does not have to be left to right: up to down, corner to corner, it's all up to you." + Key("pathing"), "icon:pathing",
          [] { Node* n = Made(); return n && n->shape && !n->shape->barPath.empty() && Now(n) != g_before; },
          L"Congratulations, you've made your first bar. Now let's make it so that it can grow according to the settings that you have access to in game.",
          [] { Need(true, true); Pick(ToolId::Pathing); g_before = Now(Made()); }, With(ToolId::Pathing), [] { NeedPath(); } },
        { L"A click on a point starts it at that point; a click on a line at the middle of that line. The bar follows both sides of your shape on the way, so it stays full from edge to edge round every bend. Do it again whenever you like: the new path takes the old one's place.", "area", nullptr, L"", Bar(), With(ToolId::Pathing) },
    } });

    s.push_back({ L"Stretch", {
        { L"This is the Stretch tool. Drag one of the 8 handles round your bar to make it larger or smaller." + Key("stretch"), "icon:stretch",
          [] { return Now(Made()) != g_before && !(GetKeyState(VK_LBUTTON) & 0x8000); },
          L"Good. That changed the design itself. The next part is about what happens in game.", [] { NeedPath(); Pick(ToolId::Stretch); g_before = Now(Made()); }, With(ToolId::Stretch) },
        { L"Now click one of the lines and choose how it behaves when a player makes the bar longer or higher in game. Shift+click takes several lines at once.", "area",
          [] { Node* n = Made(); return n && !n->Prop("stretch.lines").empty() && n->Prop("stretch.lines") != g_before; },
          L"Good. The choices are:\n\u2022 Static: never changes, for corners and tips.\n\u2022 Horizontal: only gets longer.\n\u2022 Vertical: only gets higher.\n\u2022 Both (Exclusive): both ways, on its own.\n\u2022 Both (Non-Exclusive): both ways, together with its neighbours.",
          [] { NeedPath(); Pick(ToolId::Stretch); Node* n = Made(); g_before = n ? n->Prop("stretch.lines") : ""; }, With(ToolId::Stretch) },
        { L"With a Widget or a whole Window selected, everything in it stretches together.", "panel:canvas", nullptr, L"", [] { NeedPath(); Pick(ToolId::Stretch); }, With(ToolId::Stretch) },
    } });

    s.push_back({ L"Select", {
        { L"This is the Select tool. Drag your bar somewhere else." + Key("select"), "icon:select",
          [] { return Now(Made()) != g_before && !(GetKeyState(VK_LBUTTON) & 0x8000); },
          L"Good. Drag a corner or a side to resize, or just outside a corner to turn it. Hold Shift while turning for steps of 15 degrees.", [] { NeedPath(); Pick(ToolId::Select); g_before = Now(Made()); }, With(ToolId::Select) },
        { L"Drag over an empty spot to take several at once, or add them with Shift+click. The arrow keys nudge. A click on an empty spot, on the canvas or between the buttons, lets everything go.", "panel:canvas", nullptr, L"", [] { NeedPath(); Pick(ToolId::Select); }, With(ToolId::Select) },
    } });

    s.push_back({ L"Text", {
        { L"This is the Text tool. Click on the canvas beside your bar and type something. Text belongs beside a bar, never on it." + Key("text"), "icon:text",
          [] { return Count([](const Node& n) { return n.Prop("role") == "text"; }) > (int)g_count; },
          L"Good. Double-click a text to change it, drag it to move it.",
          [] { ShowSettings(); app().SelectNone(); Pick(ToolId::Text); g_count = (size_t)Count([](const Node& n) { return n.Prop("role") == "text"; }); },
          [](const ToolInput& in) { Node* n = Made(); return app().tool == ToolId::Text && !(n && In(n->shape->Bounds(), in.raw)); }, [] { TextBeside(); } },
        { L"A text can show live values. \u201CShows\u201D sets it to one of them, \u201C+ Add value\u201D puts one into what you wrote: health, names, guild, level, cast time and hundreds more.", "row:text.shows", nullptr, L"",
          [] { ShowSettings(); Node* t = nullptr; app().doc.Walk([&](Node* n) { if (n->Prop("role") == "text") t = n; }); if (!t) t = TextBeside(); app().Select(t); } },
        { L"Characters have two names in WoW Forever and both show: Player Name Both. Here you can choose only the first or only the second. Size, alignment, colour and edge are right above.", "row:text.name", nullptr, L"" },
    } });

    s.push_back({ L"Elements", {
        { L"Elements are ready-made parts: bars, frames, buttons, windows, even whole UIs. Open the menu and choose one.", "icon:element",
          [] { return Count([](const Node&) { return true; }) > (int)g_count; },
          L"Good. It is made of the same Components as yours, so everything in it can be changed. The last entries of the menu save your own selection as an Element.",
          [] { ShowSettings(); g_count = (size_t)Count([](const Node&) { return true; }); } },
    } });

    s.push_back({ L"VFX", {
        { L"VFX brings a Component to life. Your bar is selected: open the menu and add an effect, Sparkles for example.", "icon:vfx",
          [] { return Count([](const Node& n) { return n.level == Level::Effect; }) > (int)g_count; },
          L"Good. A Component can hold as many effects as you like, one above the other.",
          [] { NeedPath(); g_count = (size_t)Count([](const Node& n) { return n.level == Level::Effect; }); } },
        { L"Every effect has settings of its own on the right: how many, how large, how fast, their colours. On a bar you choose whether it works on the fill, the background or both, and it can be kept inside the shape.", "panel:props", nullptr, L"",
          [] { ShowSettings(); Node* e = nullptr; app().doc.Walk([&](Node* n) { if (n->level == Level::Effect) e = n; }); if (e) app().Select(e); } },
        { L"\u201CPlays\u201D is when it happens: always, during, on or after an event such as low health, being hit or gaining XP, until something happens, by a command, or by rules of your own.", "row:anim.trigger", nullptr, L"" },
    } });

    s.push_back({ L"Timeline", {
        { L"The timeline animates anything that has a diamond. Click into it to move the playhead, then click the diamond beside Position X on the right to set a keyframe.", "row:x",
          [] { Node* n = Made(); if (!n) return false; for (const char* c : { "x", "y", "w", "h", "scale", "rotation", "opacity" }) if (!anim::Read(n, c).empty()) return true; return false; },
          L"Good, that is a keyframe. Move the playhead, change the number, and a second one appears; between the two it moves by itself.", Bar() },
        { L"Each selected item has rows here, even each of its points. Drag keyframes along the time, right-click one for how it speeds up and slows down, press Delete to remove it and Space to play. Loop, Once, Continuous and Endless say how it repeats.", "panel:timeline", nullptr, L"", Bar() },
    } });

    s.push_back({ L"Structure", {
        { L"Everything you make is listed here. A UI holds Windows and Widgets, a Widget holds Components, a Component holds Effects. Drag a row to put it elsewhere; the eye hides it; a right-click renames, copies, removes and moves it up or down.", "panel:tree", nullptr, L"", Bar() },
        { L"A Widget is one frame in game: its frame type says which, such as Player Frame or Quest Tracker. Blizzard's own frame of that type then steps aside.", "row:@frameType", nullptr, L"", [] { NeedPath(); Node* n = Made(); if (n && n->parent) app().Select(n->parent); } },
        { L"\u201CShown\u201D says when players see it. Below, it is anchored to the screen or to another Widget, so it stays where it belongs on every monitor. Players can still move, scale and turn it in game.", "row:shown", nullptr, L"" },
        { L"A UI can hold several layouts of the same Widgets, such as Blizzard, Stacked Narrow and Stacked Wide. Players switch between them in game from a drop-down list.", "panel:tree", nullptr, L"" },
    } });

    s.push_back({ L"Preview and Live", {
        { L"Above the canvas are the screen's shape and size, and three ways of looking. Switch to Preview now.", "panel:canvas", [] { return !app().opt.codeMode; },
          L"Good. Preview shows sample values and no outlines, close to how it looks in game. You can still move, turn, scale and write here; the letters under each tool say where it works. The list beside it plays a fight, a quiet moment or everything at once.", [] { ShowSettings(); app().EnterMode(modes::Mode::Edit); } },
        { L"Live goes one further: it exports your design in the background and runs the real addon on it, so you see what players will see.", "panel:canvas", nullptr, L"" },
    } });

    s.push_back({ L"Project", {
        { L"New, Save, Save As and Load. A project is one .fpf file. Undo and Redo go back and forth, and Copy and Paste work between projects too.", "icon:save", nullptr, L"", [] { app().EnterMode(modes::Mode::Edit); } },
        { L"Check design looks for what won't work: bars without a path, overlapping parts, names used twice. Then it tests the addon as it was last exported.", "icon:check", nullptr, L"" },
        { L"Export writes your design into WoW Forever, and installs or updates the addon with it. In game type /reload, then /flz for the settings. The folder is found or asked for once.", "icon:export", nullptr, L"" },
        { L"If something goes wrong in game, Import from game brings the addon's report here and outlines the part it is about.", "icon:import_game", nullptr, L"" },
    } });

    s.push_back({ L"Presets and Store", {
        { L"Presets: the Online Store first, then what you downloaded, your own, and last what Formalize came with.", "icon:presets", nullptr, L"" },
        { L"The Store has everybody's UIs, Widgets and Components. On an entry's page \u201CAdd to UI Builder\u201D collects parts, and the UI Builder puts them together as a UI of your own. Its Home has news, guides, a wiki and every change to Formalize.", "icon:store", nullptr, L"" },
        { L"Share packs your project for the Store. It has to pass a few requirements first, and those are the last thing to know.", "icon:share", nullptr, L"" },
        { L"This button updates the Designer, the addon and the store together. A dot on it says there is something new.", "icon:update", nullptr, L"" },
    } });

    s.push_back({ L"Uploading a Widget", {
        { L"A Widget needs everything its kind has to show. A Player Frame, for example: " + Needs("Player Frame Widget") + L".", "", nullptr, L"" },
        { L"Others need less. A Meter: " + Needs("Meter Widget") + L". A Quest Widget: " + Needs("Quest Widget") + L". Check design and Share both name exactly what is still missing in yours.", "icon:check", nullptr, L"" },
        { L"Also: a frame type, a name, a Pack for what you share together, and Components that are drawn here. Pictures, code that reaches outside the game and other people's work are refused. Texts that show live values are uploaded without your sample words.", "", nullptr, L"" },
    } });

    s.push_back({ L"Uploading a UI", {
        { L"A UI replaces everything, so it needs all of these: " + UiNeeds() + L".", "", nullptr, L"" },
        { L"And a background for every one of the " + std::to_wstring(WindowKinds()) + L" kinds of Window, from the bags to the settings, so that nothing of Blizzard's old look is left standing. Parts from the Store count too: the UI Builder shows what is still needed.", "", nullptr, L"" },
        { L"Then sign in with GitHub in the Store, press Share, and send it. The Store checks it again on its own and tells you under My Stuff.\n\nThat's everything. Have fun making it yours!", "icon:share", nullptr, L"" },
    } });
    return s;
}

} // namespace fz::tutorial
