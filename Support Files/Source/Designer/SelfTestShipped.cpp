// Self-test steps (--selftest) for what a complete UI has to be, and for how the canvas, Structure and the
// timeline show one: every window replaced and drawn beside the page (Edit, Preview and Live), nothing round
// the middle of the screen, only the player's health bar ever flashing, frames of a sensible size, segments
// and keyframes in the timeline, a click on empty space deselecting everywhere.
#include "SelfTestKit.h"
#include "Anim/Keyframes.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Render/WindowPreview.h"
#include "Tools/Layouts.h"
#include "Tools/Transform.h"
#include "Ui/Theme.h"
#include <sstream>
#include <cmath>
#include <filesystem>
#include <set>

namespace fz::selftest::kit {

namespace {

bool Near(COLORREF c, const Color& t, int d = 14) {
    return std::abs(GetRValue(c) - (int)std::lround(t.r * 255)) <= d && std::abs(GetGValue(c) - (int)std::lround(t.g * 255)) <= d &&
           std::abs(GetBValue(c) - (int)std::lround(t.b * 255)) <= d;
}
void Draw(Panel& p) { RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW); }

// The box round the character that stays free, on a page of this size.
Rect Middle(double w, double h) {
    if (w < h) return { w / 2 - 170, h * 0.42, w / 2 + 170, h * 0.62 };
    const double k = h / 1080;
    return { w / 2 - 250 * k, h * 0.27, w / 2 + 250 * k, h * 0.62 };
}

std::string CheckUi(const Document& d, bool animated) {
    std::string out;
    std::set<std::string> types;
    int keyed = 0;
    d.Walk([&](Node* n) {
        types.insert(n->frameType);
        if (anim::HasOwnKeys(n)) ++keyed;
        const Node* bar = n->level == Level::Effect ? n->parent : n;
        if (!bar || bar->Prop("bar.source").find(".health") == std::string::npos || bar->Prop("bar.source") == "uf.player.health") return;
        if (n->level == Level::Effect && n->Prop("effect.kind") == "flash") out += bar->Prop("bar.source") + " flashes; ";
        if (n == bar && !n->Prop("anim.opacity").empty()) out += bar->Prop("bar.source") + " blinks; ";
    });
    std::string text, err;
    Json rules;
    if (!paths::ReadFile(paths::Support(L"Data\\upload_requirements.json"), text) || !Json::Parse(text, rules)) return "no requirements";
    for (auto& w : rules.Get("widgets").Items())
        if (w.Get("name").AsString() == "Window Widget") for (auto& q : w.Get("types").Items()) {
            const std::string& t = q.AsString();
            if (t == "Session Stats") continue;   // (a part of the Meter)
            if (!types.count(t)) out += "no " + t + "; ";
            if (t != "Settings Window" && t != "Bag Window" && !windowpreview::Known(t)) out += "nothing shown in " + t + "; ";
        }
    if (animated && keyed < 12) out += "only " + std::to_string(keyed) + " items with keyframes; ";
    Node* ui = d.roots.empty() ? nullptr : d.roots[0].get();
    if (!ui) return "empty";
    // (the Crescent stands on both sides of the character on purpose: only the character itself stays free there)
    const bool curved = ui->name.rfind("Crescent", 0) == 0;
    Rect mid = Middle(d.screen.width, d.screen.height);
    if (curved) { mid.l = d.screen.width / 2.0 - 120; mid.r = d.screen.width / 2.0 + 120; }
    for (auto& e : layouts::Of(ui)) for (Node* w : layouts::Widgets(d, ui)) {
        layouts::Place p, now;
        layouts::PlaceOf(ui, w, e.id, p);
        layouts::PlaceOf(ui, w, layouts::Active(ui), now);
        if (!p.shown) continue;
        const Rect b = transform::Box(w);
        const double k = p.scale / std::max(0.01, now.scale), bh = b.H() * k;
        const Rect all = layouts::Whole(w, { p.x, p.y, p.x + b.W() * k, p.y + bh }, p.scale);
        if (all.Intersects(mid)) out += e.name + ": " + w->name + " stands in the middle; ";
        if ((w->name == "Player Frame" || w->name == "Target Frame") && bh > 122 && !curved) out += e.name + ": " + w->name + " is " + FormatNumber(bh, 0) + " high; ";
    }
    return out;
}

std::string g_kept;
void Keep() { g_kept = app().doc.ToJson().Dump(false); }
void Back() {
    Json j;
    std::string err;
    S.win->canvas.SetLive(false);
    app().opt.codeMode = true;
    if (Json::Parse(g_kept, j)) app().doc.FromJson(j, err);
    app().SelectNone();
    app().hist.Reset();
    app().Refresh();
    S.win->canvas.ResetView();
}
bool Open(const wchar_t* name) {
    std::string text, err;
    Json j;
    if (!paths::ReadFile(paths::Join(paths::Support(L"Presets\\Store"), std::wstring(name) + L"\\design.fpf"), text) || !Json::Parse(text, j) || !app().doc.FromJson(j, err)) return false;
    app().SelectNone();
    app().hist.Reset();
    app().Refresh();
    S.win->canvas.OpeningView();
    return true;
}

} // namespace

void AddShippedSteps() {
    FZ_TRACE();
    // Every complete UI, by its file.
    S.steps.push_back([] {
        std::string bad;
        int seen = 0;
        std::error_code ec;
        for (auto& f : std::filesystem::directory_iterator(paths::Support(L"Presets\\Store"), ec)) {
            std::string text, err;
            Json j;
            Document d;
            if (!f.is_directory()) continue;
            const std::string name = Narrow(f.path().filename().wstring());
            if (!paths::ReadFile((f.path() / L"design.fpf").wstring(), text) || !Json::Parse(text, j) || !d.FromJson(j, err)) { bad += name + " can't be read\n"; continue; }
            ++seen;
            if (const std::string s = CheckUi(d, name.find("Animated") != std::string::npos); !s.empty()) bad += name + ": " + s + "\n";
        }
        std::string list;
        paths::ReadFile(paths::Support(L"Presets\\Store\\shipped_by_formalize.txt"), list);
        std::istringstream lines(list);
        int shipped = 0;   // (as many as the list says)
        for (std::string l; std::getline(lines, l);) shipped += l.size() > 1;
        Check(shipped > 0 && seen == shipped && bad.empty(), "Complete UIs: every window replaced, the middle of the screen free in every layout, only your own health flashes, small unit frames, keyframes in the animated ones",
              std::to_string(seen) + " UIs\n" + bad.substr(0, 1500));
    });
    // The Designer starts in Edit, whatever was on when it was closed.
    S.steps.push_back([] {
        const bool was = settings::Bool("mode.code", true);
        settings::Set("mode.code", Json(false));
        Options o;
        o.Load();
        settings::Set("mode.code", Json(was));
        Check(o.codeMode, "Canvas: the Designer always opens in Edit");
    });
    // Grid, page colour and label on an empty project, in Edit and in Preview.
    S.steps.push_back([] {
        Keep();
        CanvasPanel& c = S.win->canvas;
        app().doc.Clear();
        app().SelectNone();
        c.ResetView();
        std::string bad;
        const Theme& t = T();
        for (const bool code : { true, false }) {
            app().opt.codeMode = code;
            app().Refresh();
            Draw(c);
            const Rect r = SelfTestAccess::Page(c);
            int page = 0, grid = 0, outside = 0;
            // three marks of the grid, wherever the zoom puts them (CanvasPanel::DrawGrid)
            double step = app().opt.snapW > 0 ? app().opt.snapW : 10;
            while (step * c.zoom < 9) step *= 2;
            for (int k = 3; k < 6; ++k) for (int dx = -1; dx <= 1; ++dx) for (int dy = -1; dy <= 1; ++dy)
                if (const Vec2 m = W(step * k, step * k); !Near(PixelAt(c, { m.x + dx, m.y + dy }), t.page, 5)) ++grid;
            for (int i = 0; i < 24; ++i) {
                const COLORREF q = PixelAt(c, { r.l + 60 + i * 1.0, r.t + 61.0 });
                if (Near(q, t.page, 5)) ++page;
                if (Near(PixelAt(c, { r.l - 12 - (i % 8), r.t + 61.0 + i }), t.canvasBg, 5)) ++outside;
            }
            int label = 0;
            for (int i = 0; i < 90; ++i) if (!Near(PixelAt(c, { r.Center().x - 90 + i * 2.0, r.b + 17.0 }), t.canvasBg, 40)) ++label;
            if (page < 6) bad += "page colour; ";
            if (grid < 1) bad += "grid; ";
            if (outside < 10) bad += "outside colour; ";
            if (label < 8) bad += "label; ";
            if (!bad.empty()) { bad += code ? "(Code)" : "(Preview)"; break; }
            Shot(code ? "empty_code" : "empty_preview", c.hwnd());
        }
        const double diff = std::fabs(t.page.r - t.canvasBg.r) + std::fabs(t.page.g - t.canvasBg.g) + std::fabs(t.page.b - t.canvasBg.b);
        Check(bad.empty() && diff > 0.12, "Canvas: grid, a page of its own colour and its label, in Code and in Preview", bad);
        Back();
    });
    // The windows beside the page: there in Edit, Preview and Live, however often the UI is changed.
    S.steps.push_back([] {
        Keep();
        CanvasPanel& c = S.win->canvas;
        std::string bad;
        for (const wchar_t* name : { L"Healer Animated", L"Plume Static", L"Tank Animated", L"Healer Animated" }) for (int mode = 0; mode < 3; ++mode) {
            if (!Open(name)) { bad += "can't open; "; continue; }
            app().opt.codeMode = mode == 0;
            app().Refresh();
            if (mode == 2) c.SetLive(true);
            Draw(c);
            Node* win = nullptr;
            app().doc.Walk([&](Node* n) { if (!win && n->level == Level::Window && n->frameType == "Settings Window") win = n; });
            const Rect b = win ? transform::Box(win) : Rect{};
            const Vec2 at = W(b.l + 30, b.t + b.H() * 0.5);
            const Vec2 page = W(app().doc.screen.width, 0);
            if (!win || b.l < app().doc.screen.width || at.x < page.x || at.x > c.Content().r) bad += Narrow(name) + ": its windows are out of view; ";
            else if (Near(PixelAt(c, at), T().canvasBg, 6)) bad += Narrow(name) + (mode == 0 ? " (Edit)" : mode == 1 ? " (Preview)" : " (Live)") + ": no window; ";
            if (name[0] == L'H') Shot("windows_beside_" + std::to_string(mode), c.hwnd());
            c.SetLive(false);
        }
        Check(bad.empty(), "Canvas: a UI's windows stand beside the page in Edit, Preview and Live, also after changing UIs", bad);
        Back();
    });
    // A click on nothing deselects: canvas (Edit and Preview), Structure, toolbar, title bar.
    S.steps.push_back([] {
        Keep();
        MainWindow& w = *S.win;
        std::string bad;
        app().SetTool(ToolId::Select);
        w.canvas.ResetView();
        auto pick = [] { Node* n = ByName("Health Bar"); app().Select(n); Draw(S.win->tree); return n != nullptr; };
        const Rect page = SelfTestAccess::Page(w.canvas);
        for (const bool code : { true, false }) {
            app().opt.codeMode = code;
            if (!pick()) bad += "no Health Bar; ";
            Click(w.canvas, { page.l - 14, page.b + 8 });
            if (!app().selected.empty()) bad += code ? "canvas (Edit); " : "canvas (Preview); ";
        }
        app().opt.codeMode = true;
        app().SetTool(ToolId::Select);
        while (app().doc.roots.size() > 1) app().doc.roots.pop_back();   // (room under the last row)
        if (Node* bar = ByName("Health Bar")) for (Node* n = bar; n->parent; n = n->parent)   // (nothing but the way to it)
            for (size_t k = n->parent->children.size(); k-- > 0;) if (n->parent->children[k].get() != n) n->parent->children.erase(n->parent->children.begin() + (long)k);
        const Rect list = SelfTestAccess::TreeList(w.tree);
        if (pick()) { Click(w.tree, { list.l + list.W() / 2, list.b - 3 }); if (!app().selected.empty()) bad += "Structure; "; }
        for (auto& q : { std::pair<Panel*, const char*>{ &w.toolbar, "toolbar" }, { &w.top, "title bar" } }) {
            Draw(*q.first);
            const Rect r = q.first->Content();
            Vec2 at{ -1, 0 };
            for (double x = r.l + 3; x < r.r && at.x < 0; x += 4) {
                bool hit = false;
                for (auto& h : q.first->ui.Hits()) hit |= h.r.Contains({ x, r.Center().y });
                if (!hit) at = { x, r.Center().y };
            }
            if (at.x < 0 || !pick()) continue;
            Click(*q.first, at);
            if (!app().selected.empty()) bad += std::string(q.second) + "; ";
        }
        Check(bad.empty(), "Select: a click on an empty spot of the canvas, Structure or the toolbar deselects", bad);
        Back();
    });
    // The timeline shows what plays: a row for each, its segment and its keyframes; a segment can be dragged.
    S.steps.push_back([] {
        Keep();
        MainWindow& w = *S.win;
        std::string bad;
        if (!Open(L"Plume Animated")) bad += "can't open; ";
        Draw(w.timeline);
        int segments = 0, withKeys = 0;
        std::string glint;
        for (auto& r : w.timeline.Rows()) {
            TimelinePanel::Segment s;
            if (r.segNode.empty() || !w.timeline.SegmentOf(r, s)) continue;
            ++segments;
            if (!r.segChannels.empty()) ++withKeys;
            if (Node* n = app().doc.Find(r.segNode); n && n->name == "Glint" && glint.empty()) glint = r.segNode;
        }
        if (segments < 20 || withKeys < 12) bad += std::to_string(segments) + " segments, " + std::to_string(withKeys) + " with keyframes; ";
        Node* n = app().doc.Find(glint);
        if (!n) bad += "no Glint row; ";
        else {
            app().Select(n);
            Draw(w.timeline);
            std::string row;
            for (auto& r : w.timeline.Rows()) if (r.segNode == glint && row.empty()) row = r.id;
            const Rect at = w.timeline.SegmentRect(row);
            const auto before = anim::Read(n, "x");
            const Vec2 from{ at.l + at.W() * 0.6, at.Center().y };
            Drag(w.timeline, from, { from.x + 60, from.y });
            n = app().doc.Find(glint);
            const auto after = n ? anim::Read(n, "x") : before;
            if (before.empty() || after.size() != before.size() || after[0].ms <= before[0].ms) bad += "its segment does not move; ";
            Shot("timeline_segments", w.timeline.hwnd());
        }
        Check(bad.empty(), "Timeline: everything that plays has its segment and keyframes, and a segment can be dragged", bad);
        Back();
    });
}

} // namespace fz::selftest::kit
