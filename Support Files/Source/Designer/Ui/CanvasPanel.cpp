#include "Ui/CanvasPanel.h"
#include "Ui/Tutorial.h"
#include "Export/Layout/Model.h"
#include "Ui/SizeGuides.h"
#include "Ui/Theme.h"
#include "Ui/PopupMenu.h"
#include "Lua/LiveGame.h"
#include "Render/ShapeGeo.h"
#include "Anim/Pose.h"
#include "Anim/Keyframes.h"
#include "Anim/Happening.h"
#include "Render/FxRender.h"
#include "Render/RolePreview.h"
#include "Data/TextTokens.h"
#include "Tools/Layouts.h"
#include "Tools/Modes.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace fz {

namespace {
const int kResolutions[] = { 480, 720, 1080, 1440, 1920, 2160, 2560, 4320, 8640 };
const char* kResLabels[] = { "480p", "720p", "1080p", "2K", "1920 (upright)", "4K", "2560 (upright)", "8K", "16K" };
static_assert(std::size(kResolutions) == std::size(kResLabels));
const char* kAspects[] = { "4:3", "5:4", "3:2", "1:1", "16:10", "16:9", "17:9", "21:9 (64:27)", "21:9 (43:18)",
                           "24:10", "32:10", "32:9", "48:9", "48:10", "9:16", "10:16", "3:4" };
std::string AspectValue(const std::string& label) {
    FZ_TRACE();
    if (label == "21:9 (64:27)") return "64:27";
    if (label == "21:9 (43:18)") return "43:18";
    return label;
}
std::string AspectLabel(const std::string& v) {
    FZ_TRACE();
    if (v == "64:27") return "21:9 (64:27)";
    if (v == "43:18") return "21:9 (43:18)";
    return v;
}
} // namespace

CanvasPanel::CanvasPanel() : Panel(L"Canvas", "canvas", false) { readable_ = false; }

void CanvasPanel::Resized() {
    FZ_TRACE();
    if (firstLayout_ && Content().W() > 300 && Content().H() > 200) { firstLayout_ = false; OpeningView(); }
}

void CanvasPanel::ZoomAt(Vec2 s, double f) {
    FZ_TRACE();
    double nz = std::clamp(zoom * f, 0.02, 64.0);
    Vec2 w = ToWorld(s);
    zoom = nz;
    offset = { s.x - w.x * zoom, s.y - w.y * zoom };
    Invalidate();
}

void CanvasPanel::ZoomIn() { ZoomAt(Content().Center(), 1.25); }
void CanvasPanel::ZoomOut() { ZoomAt(Content().Center(), 0.8); }

void CanvasPanel::ResetView() {
    FZ_TRACE();
    Rect c = Content();
    const ScreenSpec& s = app().doc.screen;
    zoom = std::min((c.W() - 80) / s.width, (c.H() - 80) / s.height);
    if (zoom <= 0) zoom = 0.4;
    offset = { c.l + (c.W() - s.width * zoom) / 2, c.t + (c.H() - s.height * zoom) / 2 - 8 };
    Invalidate();
}

void CanvasPanel::OpeningView() {
    FZ_TRACE();
    const Rect c = Content();
    const double w = app().doc.screen.width, h = app().doc.screen.height;
    Rect all{ 0, 0, w, h };
    app().doc.Walk([&](Node* n) { if (n->shape) { const Rect b = n->shape->Bounds(); all.Add(Vec2{ b.l, b.t }); all.Add(Vec2{ b.r, b.b }); } });
    ResetView();
    if (all.r <= w + 1 && all.b <= h + 1 && all.l >= -1 && all.t >= -1) return;
    // At most half a page more to either side and down, so the page itself stays readable.
    const Rect r{ std::max(all.l, -w * 0.5), std::max(all.t, -h * 0.5), std::min(all.r, w * 1.5), std::min(all.b, h * 1.25) };
    const double z = std::min((c.W() - 60) / r.W(), (c.H() - 80) / r.H());
    if (z <= 0) return;
    zoom = z;
    offset = { c.l + (c.W() - r.W() * z) / 2 - r.l * z, c.t + (c.H() - r.H() * z) / 2 - r.t * z };
    Invalidate();
}

void CanvasPanel::CenterOn(const Rect& w) {
    FZ_TRACE();
    Rect c = Content();
    offset = { c.l + c.W() / 2 - (w.l + w.r) / 2 * zoom, c.t + c.H() / 2 - (w.t + w.b) / 2 * zoom };
    Invalidate();
}

// How far apart the grid's marks are drawn: far enough to be read, the steps doubled as often as it takes.
double CanvasPanel::Marks(double step) const {
    while (step * zoom < 9) step *= 2;
    return step;
}

Vec2 CanvasPanel::Snap(Vec2 w, int mods) const {
    FZ_TRACE();
    const Options& o = app().opt;
    if (!o.snapOn || HasMod(mods, Mods::Shift)) return w;
    // Each direction on its own: always onto the nearest step. A mark that is drawn pulls a little harder than the
    // steps between the marks (far zoomed out only every second, fourth, ... step has one: DrawGrid).
    const double tol = PxToWorld(o.snapTolerance);
    const auto to = [&](double v, double step) {
        if (step <= 0) return v;   // 0 = off
        const double mark = std::round(v / Marks(step)) * Marks(step);
        return std::fabs(mark - v) <= tol ? mark : std::round(v / step) * step;
    };
    return { to(w.x, o.snapW), to(w.y, o.snapLink ? o.snapW : o.snapH) };
}

// --------------------------------------------------------------- hit tests

bool CanvasPanel::ShapeContains(const Node* n, Vec2 w, double tol) const {
    FZ_TRACE();
    if (!n->shape || n->shape->points.size() < 2) return false;
    ID2D1PathGeometry* geo = BuildGeometry(*n->shape);
    if (!geo) return false;
    BOOL in = FALSE;
    if (n->shape->closed) geo->FillContainsPoint(gfx::P(w), nullptr, 0.25f, &in);
    if (!in) geo->StrokeContainsPoint(gfx::P(w), (float)std::max(tol * 2, n->shape->strokeWidth), nullptr, nullptr, 0.25f, &in);
    geo->Release();
    return in != FALSE;
}

static bool OnOutline(const Node* n, Vec2 w, double reach) {
    FZ_TRACE();
    ID2D1PathGeometry* geo = BuildGeometry(*n->shape);
    BOOL on = FALSE;
    if (geo) { geo->StrokeContainsPoint(gfx::P(w), (float)(reach * 2), nullptr, nullptr, 0.25f, &on); geo->Release(); }
    return on != FALSE;
}

Node* CanvasPanel::ComponentAt(Vec2 w, bool includeHidden) const {
    FZ_TRACE();
    auto order = app().doc.DrawOrder();
    double tol = PxToWorld(4);
    const double ms = ShownMs();
    auto boundsOf = [this](const Node* q) { return NodeBounds(q); };
    const Vec2 at = w;
    const Node* absent = Previewing() ? Absent() : nullptr;
    Node* blank = nullptr;   // a Blank Action the click is inside of: only when nothing that can be seen is there
    for (size_t i = order.size(); i-- > 0;) {
        Node* n = order[i];
        if (n->level != Level::Component || !n->shape) continue;
        if (!includeHidden && !EffectivelyVisible(n)) continue;
        if (Previewing() && (rolepreview::Hidden(n) || (absent && n->parent == absent))) continue;   // Preview doesn't show it
        // What can't be seen doesn't catch the click meant for the empty canvas (it is picked in the Structure).
        if (n->Blank() && Previewing()) continue;
        if (!n->Blank() && n->Prop("role") != "text" && !n->shape->strokeOn && n->shape->gradient.type == GradientType::None && n->shape->fill.a * EffectiveOpacity(n) < 0.05 && !app().IsSelected(n)) continue;
        w = at;
        if (anim::HasKeys(n)) {   // where it is drawn now, not where it was made
            const anim::Pose p = anim::PoseAt(n, ms, boundsOf);
            const double det = p.a * p.d - p.b * p.c;
            if (std::fabs(det) > 1e-9) { const Vec2 q{ at.x - p.e, at.y - p.f }; w = { (p.d * q.x - p.c * q.y) / det, (p.a * q.y - p.b * q.x) / det }; }
        }
        if (n->Blank() && !app().IsSelected(n)) {
            if (OnOutline(n, w, n->ClicksLine() ? std::max(tol, n->ClickWidth() / 2) : tol)) return n;
            if (!blank && !n->ClicksLine() && ShapeContains(n, w, tol)) blank = n;
            continue;
        }
        if (ShapeContains(n, w, tol)) return n;
    }
    return blank;
}

std::vector<Node*> CanvasPanel::ComponentsIn(const Rect& r) const {
    FZ_TRACE();
    std::vector<Node*> v;
    app().doc.Walk([&](Node* n) {
        if (n->level == Level::Component && n->shape && !n->shape->points.empty() && EffectivelyVisible(n)) {
            Rect b = n->shape->Bounds();
            if (b.l >= r.l && b.r <= r.r && b.t >= r.t && b.b <= r.b) v.push_back(n);
        }
    });
    return v;
}

Rect CanvasPanel::NodeBounds(const Node* n) const {
    FZ_TRACE();
    Rect r{};
    bool any = false;
    std::function<void(const Node*)> grow = [&](const Node* x) {
        if (x->shape && !x->shape->points.empty()) {
            Rect b = x->shape->Bounds();
            if (!any) { r = b; any = true; } else { r.Add({ b.l, b.t }); r.Add({ b.r, b.b }); }
        }
        for (auto& c : x->children) grow(c.get());
    };
    grow(n);
    return any ? r : Rect{};
}

Rect CanvasPanel::SelectionBounds() const {
    FZ_TRACE();
    Rect r{};
    bool any = false;
    for (Node* n : app().Selection()) {
        Rect b = NodeBounds(n);
        if (b.Empty() && b.W() == 0 && b.H() == 0 && !(n->shape && !n->shape->points.empty())) continue;
        if (!any) { r = b; any = true; } else { r.Add({ b.l, b.t }); r.Add({ b.r, b.b }); }
    }
    return r;
}

// ------------------------------------------------------------------ input

ToolInput CanvasPanel::Input(Vec2 p, int b, int mods) const {
    FZ_TRACE();
    ToolInput in;
    in.screen = p;
    in.raw = ToWorld(p);
    in.world = Snap(in.raw, mods);
    in.button = b;
    in.mods = mods;
    return in;
}

void CanvasPanel::MouseDown(Vec2 p, int b, int mods) {
    FZ_TRACE();
    lastMouse = p;
    if (!problemId.empty()) { problemId.clear(); problemLabel.clear(); Invalidate(); }
    if (b == 2 || (b == 0 && (app().tool == ToolId::Navigate || spacePan_) && !app().ActiveTool()->Busy())) {
        panning_ = true;
        panStart_ = p;
        panOffset_ = offset;
        return;
    }
    if (!modes::May(modes::IdOf(app().tool))) {   // Live (or a tool that isn't for this mode): only looking round
        if (b == 0 && modes::Now() == modes::Mode::Live) { panning_ = true; panStart_ = p; panOffset_ = offset; }
        return;
    }
    blocked_ = !tutorial::Allows(Input(p, b, mods));
    if (blocked_) { tutorial::Point(); return; }
    Tool* t = app().ActiveTool();
    app().Guard(ToolName(app().tool), [&] { t->Down(*this, Input(p, b, mods)); });
    if (Previewing() && t->Busy()) Hold(true);
}

// While something is dragged in Preview its animation stands still, so it stays under the pointer.
void CanvasPanel::Hold(bool on) {
    FZ_TRACE();
    if (on == (held_ >= 0)) return;
    if (on) { held_ = ShownMs(); heldSince_ = GetTickCount64(); return; }
    held_ = -1;
    if (previewFrom_ >= 0) previewFrom_ += (double)(GetTickCount64() - heldSince_);
}

void CanvasPanel::MouseMove(Vec2 p, int mods) {
    FZ_TRACE();
    lastMouse = p;
    if (panning_) {
        offset = panOffset_ + (p - panStart_);
        Invalidate();
        return;
    }
    if (!modes::Allowed(app().tool, modes::Now()) || blocked_ || (tutorial::Locked() && !app().ActiveTool()->Busy())) { pointerLabel.clear(); return; }
    Tool* t = app().ActiveTool();
    app().Guard(ToolName(app().tool), [&] { t->Move(*this, Input(p, 0, mods)); });
    pointerLabel = t->PointerLabel();
    std::wstring h = t->Hint();
    if (h != app().hint) { app().hint = h; app().Refresh(); }
}

void CanvasPanel::MouseUp(Vec2 p, int b, int mods) {
    FZ_TRACE();
    if (panning_) { panning_ = false; return; }
    if (blocked_) { blocked_ = false; return; }
    if (!modes::Allowed(app().tool, modes::Now())) return;
    Tool* t = app().ActiveTool();
    app().Guard(ToolName(app().tool), [&] { t->Up(*this, Input(p, b, mods)); });
    Hold(false);
}

void CanvasPanel::DoubleClick(Vec2 p, int mods) {
    FZ_TRACE();
    if (!modes::Allowed(app().tool, modes::Now()) || !tutorial::Allows(Input(p, 0, mods))) return;
    Tool* t = app().ActiveTool();
    app().Guard(ToolName(app().tool), [&] { t->DoubleClick(*this, Input(p, 0, mods)); });
}

void CanvasPanel::MouseWheel(Vec2 p, int delta, int mods) {
    FZ_TRACE();
    double step = HasMod(mods, Mods::Ctrl) ? 1.05 : 1.15;   // Ctrl = finer zoom
    ZoomAt(p, delta > 0 ? step : 1 / step);
}

bool CanvasPanel::Key(UINT vk, int mods, bool down) {
    FZ_TRACE();
    if (vk == VK_SPACE && !app().ActiveTool()->Busy()) { spacePan_ = down; return true; }
    if (!modes::Allowed(app().tool, modes::Now()) || (tutorial::Locked() && !app().ActiveTool()->Busy())) return false;
    Tool* t = app().ActiveTool();
    bool used = false;
    app().Guard(ToolName(app().tool), [&] { used = t->Key(*this, vk, mods, down); });
    return used;
}

HCURSOR CanvasPanel::Cursor(Vec2 p) {
    FZ_TRACE();
    if (panning_) return cursors::Get(CursorKind::PanGrab);
    if (spacePan_ || app().tool == ToolId::Navigate || !modes::Allowed(app().tool, modes::Now())) return cursors::Get(CursorKind::Pan);
    if (tutorial::Locked() && !app().ActiveTool()->Busy()) return LoadCursorW(nullptr, IDC_NO);
    return cursors::Get(app().ActiveTool()->Cursor(*this, Input(p, 0, CurrentMods())));
}

// ---------------------------------------------------------------- header

void CanvasPanel::HeaderExtras(Gfx& g, Rect& r) {
    FZ_TRACE();
    const Theme& t = T();
    Document& d = app().doc;
    // Aspect
    Rect asp{ r.r - 130, 4, r.r, 26 };
    ui.Dropdown(g, asp, L"Aspect", Widen(AspectLabel(d.screen.aspect)), [this](const Rect& sr) {
        if (!modes::May("screen")) return;
        std::vector<MenuItem> items;
        for (auto a : kAspects) { MenuItem m; m.label = Widen(a); m.value = a; m.checked = AspectValue(a) == app().doc.screen.aspect; items.push_back(m); }
        std::string pick;
        if (ShowMenu(hwnd(), sr, items, pick, sr.W())) {
            app().doc.screen.aspect = AspectValue(pick);
            app().doc.screen.Recalc();      // aspect only widens or narrows the bounds
            app().Changed("Aspect");
        }
    }, L"The aspect ratio of the in-game screen. It only widens or narrows the bounds.");
    // Resolution
    Rect res{ asp.l - 110, 4, asp.l - 8, 26 };
    std::wstring rl = L"1080p";
    for (int i = 0; i < (int)std::size(kResolutions); ++i) if (kResolutions[i] == d.screen.res) rl = Widen(kResLabels[i]);
    ui.Dropdown(g, res, L"", rl, [this](const Rect& sr) {
        if (!modes::May("screen")) return;
        std::vector<MenuItem> items;
        for (int i = 0; i < (int)std::size(kResolutions); ++i) { MenuItem m; m.label = Widen(kResLabels[i]); m.value = std::to_string(kResolutions[i]); m.checked = kResolutions[i] == app().doc.screen.res; items.push_back(m); }
        std::string pick;
        if (ShowMenu(hwnd(), sr, items, pick, sr.W())) {
            int nr = std::atoi(pick.c_str());
            Document& doc = app().doc;
            if (nr > 0 && nr != doc.screen.res) {
                // Changing the resolution scales the whole design.
                double f = (double)nr / doc.screen.res;
                doc.Walk([f](Node* n) {
                    if (!n->shape) return;
                    Rect from{ 0, 0, 1, 1 }, to{ 0, 0, f, f };
                    n->shape->Transform(from, to);
                    n->shape->strokeWidth *= f;
                    if (n->props.count("text.size")) n->PutProp("text.size", FormatNumber(n->PropNum("text.size", 14) * f, 2));
                });
                layouts::Rescale(doc, f);
                doc.screen.res = nr;
                doc.screen.Recalc();
                zoom /= f;
                app().Changed("Resolution");
            }
        }
    }, L"The in-game resolution. Changing it scales the whole design.");
    // Edit / Preview
    Rect play{ res.l - 54, 4, res.l - 8, 26 }, prev{ play.l - 66, 4, play.l, 26 }, code{ prev.l - 54, 4, prev.l, 26 };
    const bool isCode = app().opt.codeMode, isLive = !isCode && live::On();
    auto seg = [&](const Rect& sr, const wchar_t* label, bool on, bool val) {
        g.FillRect(sr, on ? t.accent : (ui.Hot(sr) ? t.panel2.Mix(t.accent, 0.2f) : t.panel2));
        g.DrawRect(sr, on ? t.accent : t.border);
        g.Text(label, sr, 12.f, on ? Color::Rgb(0xFFFFFF) : t.text, Align::Center);
        Hit& h = ui.Add(sr, std::string("mode:") + (val ? "code" : "preview"));
        h.click = [this, val] { app().EnterMode(val ? modes::Mode::Edit : modes::Mode::Preview); app().opt.Save(); RestartPreview(); app().Refresh(); };
        h.tip = val ? L"For editing: outlines, paths and handles show, and texts show their tokens, for example [Player Name]."
                    : L"As in game: no paths or outlines on the page; texts show sample values, and animations and Effects play. Click it again to start them over.";
        h.tipTitle = label;
    };
    seg(code, L"Edit", isCode, true);
    seg(prev, L"Preview", !isCode && !isLive, false);
    g.FillRect(play, isLive ? t.accent : (ui.Hot(play) ? t.panel2.Mix(t.accent, 0.2f) : t.panel2));
    g.DrawRect(play, isLive ? t.accent : t.border);
    g.Text(L"Live", play, 12.f, isLive ? Color::Rgb(0xFFFFFF) : t.text, Align::Center);
    Hit& lh = ui.Add(play, "mode:live");
    lh.click = [this] { SetLive(true); };
    lh.tip = L"Runs the Formalize addon itself on this design, in a short fight with a group: bars fill, casts run, texts count. Click it again to start over. Icons and portraits are the game's own, so a stand-in shows.";
    lh.tipTitle = L"Live";
    // What Preview acts out
    if (!isCode && !isLive) {
        Rect hr{ code.l - 172, 4, code.l - 8, 26 };
        std::wstring now;
        for (auto& e : Split(happening::Choices(), ',')) if (e.substr(0, e.find('=')) == happening::Id(happening::Now())) now = Widen(e.substr(e.find('=') + 1));
        ui.Dropdown(g, hr, L"Plays", now, [this](const Rect& sr) {
            std::vector<MenuItem> items;
            for (auto& e : Split(happening::Choices(), ',')) { MenuItem m; m.value = e.substr(0, e.find('=')); m.label = Widen(e.substr(e.find('=') + 1)); m.checked = m.value == happening::Id(happening::Now()); items.push_back(m); }
            std::string pick;
            if (ShowMenu(hwnd(), sr, items, pick, sr.W()) && !pick.empty()) { happening::Set(happening::Of(pick)); RestartPreview(); app().Refresh(); }
        }, L"What Preview acts out: a fight of 40 seconds in which every trigger has its moment, everything at the same time, or nothing.");
        code.l = hr.l;
    }
    // Zoom
    Rect zr{ code.l - 64, 4, code.l - 8, 26 };
    g.Text(std::to_wstring((int)std::lround(zoom * 100)) + L"%", zr, 11.5f, t.muted, Align::Right);
    Hit& zh = ui.Add(zr, "zoom.reset");
    zh.click = [this] { ResetView(); };
    zh.tip = L"Click to fit the in-game screen in view. Mouse wheel zooms; drag with Navigate or the middle mouse button to pan.";
    zh.tipTitle = L"Zoom";
    r.r = zr.l - 6;
    // Layout: which arrangement of the UI's Widgets is shown (Tools/Layouts.h)
    if (Node* u = layouts::Current(d, app().Primary()); u && r.r - r.l > 210) {
        Rect lr{ r.r - 200, 4, r.r - 4, 26 };
        const std::string id = u->id;
        ui.Dropdown(g, lr, L"Layout", Widen(layouts::NameOf(u, layouts::Active(u))), [this, id](const Rect& sr) {
            Node* n = app().doc.Find(id);
            if (!n) return;
            std::vector<MenuItem> items;
            for (auto& e : layouts::Of(n)) { MenuItem m; m.label = Widen(e.name); m.value = e.id; m.checked = e.id == layouts::Active(n); items.push_back(m); }
            std::string pick;
            if (ShowMenu(hwnd(), sr, items, pick, sr.W()) && !pick.empty())
                app().Guard("Switch layout", [&] { if (Node* t = app().doc.Find(id)) { layouts::Switch(app().doc, t, pick); app().Changed("Switch layout", true); } });
        }, L"The arrangement of the UI's Widgets shown here. Moving, scaling or hiding a Widget changes it in this layout only. Players switch layouts in game.");
        r.r = lr.l - 6;
    }
}

// --------------------------------------------------------------- painting

void CanvasPanel::DrawGrid(Gfx& g, const Rect& view) {
    FZ_TRACE();
    const Options& o = app().opt;
    double sw = o.snapW > 0 ? o.snapW : 10, sh = o.snapLink ? sw : (o.snapH > 0 ? o.snapH : 10);
    sw = Marks(sw); sh = Marks(sh);
    Vec2 a = ToWorld({ view.l, view.t }), b = ToWorld({ view.r, view.b });
    double x0 = std::floor(a.x / sw) * sw, y0 = std::floor(a.y / sh) * sh;
    Color c = T().grid;
    float arm = (float)std::clamp(sw * zoom * 0.16, 1.5, 3.5);
    ID2D1SolidColorBrush* br = g.Brush(c);
    for (double y = y0; y <= b.y; y += sh)
        for (double x = x0; x <= b.x; x += sw) {
            Vec2 s = ToScreen({ x, y });
            g.rt()->DrawLine(D2D1::Point2F((float)s.x - arm, (float)s.y), D2D1::Point2F((float)s.x + arm, (float)s.y), br, 1.f);
            g.rt()->DrawLine(D2D1::Point2F((float)s.x, (float)s.y - arm), D2D1::Point2F((float)s.x, (float)s.y + arm), br, 1.f);
        }
}

Rect CanvasPanel::PageOnScreen() const {
    const ScreenSpec& s = app().doc.screen;
    const Vec2 a = ToScreen({ 0, 0 }), b = ToScreen({ (double)s.width, (double)s.height });
    return { a.x, a.y, b.x, b.y };
}

// The page (the in-game screen) and everything round it are two colours, whatever the mode. The grid covers
// both while editing; in Preview it leaves a page with something on it clean.
void CanvasPanel::DrawBackground(Gfx& g, const Rect& c) {
    FZ_TRACE();
    const Theme& t = T();
    const Rect page = PageOnScreen();
    const bool clean = Previewing() && !app().doc.roots.empty();
    g.FillRect(c, t.canvasBg);
    if (!clean) g.FillRect(page, t.page);
    DrawGrid(g, c);
    if (clean) g.FillRect(page, t.page);
    DrawBounds(g);
}

void CanvasPanel::DrawBounds(Gfx& g) {
    FZ_TRACE();
    const ScreenSpec& s = app().doc.screen;
    Vec2 a = ToScreen({ 0, 0 }), b = ToScreen({ (double)s.width, (double)s.height });
    g.DrawRect({ a.x, a.y, b.x, b.y }, T().bounds, 1.5f);
    g.Text(Widen(s.Label()), { a.x, b.y + 6, b.x, b.y + 24 }, 11.5f, T().boundsText, Align::Center);
}

// Outlines and names only. The one thing to click is each one's Tall / Wide button.
void CanvasPanel::DrawGuides(Gfx& g, const Rect& view) {
    FZ_TRACE();
    if (!app().opt.guides) return;
    Document& d = app().doc;
    const Theme& t = T();
    const double u = guides::Unit(d);
    const float size = (float)std::clamp(std::round(11.5 * u * zoom * 2) / 2, 0.0, 40.0);
    const bool busy = app().ActiveTool()->Busy();
    auto button = [&](const Rect& r, const wchar_t* label, const std::string& id, const wchar_t* tip, std::function<void()> click) {
        g.FillRound(r, 3, ui.Hot(r) && !busy ? t.panel2.Mix(t.accent, 0.35f) : t.panel2);
        g.DrawRound(r, 3, t.border, 1);
        g.Text(label, r, size, t.text, Align::Center);
        if (busy) return;
        Hit& h = ui.Add(r, id);
        h.click = std::move(click);
        h.tip = tip;
        h.tipTitle = label;
    };
    const Rect all = guides::Bounds(d);
    const Vec2 a = ToScreen({ all.l, all.t }), b = ToScreen({ all.r, all.b });
    if (!Rect{ a.x, a.y, b.x, b.y }.Intersects(view)) return;
    if (size >= 5) {
        const double top = ToScreen({ 0, -84 * u }).y, h = 20 * u * zoom, w = 64 * u * zoom, r = ToScreen({ all.r, 0 }).x;
        button({ r - w, top, r, top + h }, L"All Wide", "guides.wide", L"Shows every recommended size in its wide form.", [] { guides::SetAll(app().doc, true); app().Changed("Recommended sizes"); });
        button({ r - 2 * w - 6, top, r - w - 6, top + h }, L"All Tall", "guides.tall", L"Shows every recommended size in its tall form, as the presets have it.", [] { guides::SetAll(app().doc, false); app().Changed("Recommended sizes"); });
        button({ r - 3 * w - 12, top, r - 2 * w - 12, top + h }, L"Hide", "guides.hide", L"Hides the recommended sizes. Options, Editing brings them back.", [] { app().opt.guides = false; app().opt.Save(); app().Refresh(); });
        g.Text(L"Recommended sizes: guides only, not part of the design", { r - 3 * w - 24 - 460 * u * zoom, top, r - 3 * w - 24, top + h }, size, t.boundsText, Align::Right);
    }
    std::wstring group;
    for (const guides::Guide& q : guides::All(d)) {
        const Vec2 c0 = ToScreen({ q.cell.l, q.cell.t }), c1 = ToScreen({ q.cell.r, q.cell.b });
        const bool first = q.group != group;
        group = q.group;
        if (first) {   // the group's name above its block, readable from further away than the names in it
            double right = q.cell.r;
            for (const guides::Guide& o : guides::All(d)) if (o.group == group) right = std::max(right, o.cell.r);
            const double r = ToScreen({ right, 0 }).x, high = std::max(16.0, 24 * u * zoom);
            if (r - c0.x > group.size() * 9.0) g.Text(group, { c0.x, c0.y - high - 4, r, c0.y - 4 }, std::clamp(size * 1.3f, 11.f, 40.f), t.boundsText);
        }
        if (!Rect{ c0.x, c0.y, c1.x, c1.y }.Intersects(view)) continue;
        const Vec2 r0 = ToScreen({ q.at.l, q.at.t }), r1 = ToScreen({ q.at.r, q.at.b });
        g.DrawRect({ r0.x, r0.y, r1.x, r1.y }, t.bounds.WithAlpha(0.7f), 1.f);
        if (size < 5) continue;
        const double bw = 38 * u * zoom, line = 15 * u * zoom;
        const std::string type = q.type;
        const bool wide = q.wide;
        button({ c0.x, c0.y, c0.x + bw, c0.y + line }, wide ? L"Wide" : L"Tall", "guide:" + type, wide ? L"Click for the tall form of this size." : L"Click for the wide form of this size.",
               [type, wide] { guides::SetWide(app().doc, type, !wide); app().Changed("Recommended sizes"); });
        g.Text(q.label + L"  " + std::to_wstring((int)std::lround(q.w * u)) + L" \u00D7 " + std::to_wstring((int)std::lround(q.h * u)), { c0.x + bw + 6 * u * zoom, c0.y, c1.x, c0.y + line }, size, t.boundsText);
    }
}

void CanvasPanel::DrawText(Gfx& g, const Node* n, float alpha) {
    FZ_TRACE();
    std::string tpl = n->Prop("text.value");
    if (tpl.empty()) return;
    Rect box = n->shape ? n->shape->Bounds() : Rect{};
    std::wstring text = Widen(ExpandText(tpl, app().opt.codeMode, n->Prop("text.name", "setting"), member_));
    float size = (float)n->PropNum("text.size", 14);
    // Too long for its box: a single line shrinks until it fits, down to half its size (the addon: Bindings.lua, Fit).
    if (n->Prop("text.fit", "1") != "0" && box.H() < size * 2.4 && text.find(L'\n') == std::wstring::npos)
        if (const float w = g.TextWidth(text, size); w > box.W() && box.W() > 1) size = std::max(size / 2, size * (float)box.W() / w * 0.99f);
    std::string al = n->Prop("text.align", "CENTER");
    Align a = al == "LEFT" ? Align::Left : al == "RIGHT" ? Align::Right : Align::Center;
    Color c = Color::Hex(n->Prop("text.color", "#FFFFFF"));
    std::string edge = n->Prop("text.outline", "OUTLINE");
    if (edge != "NONE") {
        float o = edge == "THICKOUTLINE" ? 1.6f : 0.9f;
        Color k = Color::Rgb(0x000000, 0.85f * alpha);
        for (int dx = -1; dx <= 1; ++dx)
            for (int dy = -1; dy <= 1; ++dy)
                if (dx || dy) g.Text(text, { box.l + dx * o, box.t + dy * o, box.r + dx * o, box.b + dy * o }, size, k, a);
    }
    g.Text(text, box, size, c.WithAlpha(c.a * alpha), a);
}

// A bar's fill (as far as its preview says) and its line.
static void DrawFill(Gfx& g, const Shape& shape, float a, bool showBg, double fill) {
    FZ_TRACE();
    Shape fg = shape;
    if (showBg) fg.strokeOn = false;
    // The fill as the game cuts it (Export/Layout/Geometry.cpp): along the centre line,
    // its front turning with the line and leaning from the start edge's angle to the end's.
    std::vector<sx::Poly> polys;
    bool cut = false;
    if (shape.barPath.size() >= 2) {
        sx::Shape region = sx::ShapeFromDesigner(shape), line = sx::PathFromDesigner(shape.barPath);
        cut = sx::FillAlongPath({ &region }, line, fill, polys);
    }
    if (cut) {
        ID2D1PathGeometry* geo = nullptr;
        if (!polys.empty() && SUCCEEDED(gfx::Factory()->CreatePathGeometry(&geo))) {
            ID2D1GeometrySink* sink = nullptr;
            if (SUCCEEDED(geo->Open(&sink))) {
                sink->SetFillMode(D2D1_FILL_MODE_WINDING);
                for (auto& poly : polys) {
                    if (poly.size() < 3) continue;
                    sink->BeginFigure(D2D1::Point2F((float)poly[0].x, (float)poly[0].y), D2D1_FIGURE_BEGIN_FILLED);
                    for (size_t k = 1; k < poly.size(); ++k) sink->AddLine(D2D1::Point2F((float)poly[k].x, (float)poly[k].y));
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                }
                sink->Close();
                sink->Release();
            }
            ID2D1Layer* layer = nullptr;
            if (SUCCEEDED(g.rt()->CreateLayer(&layer))) {
                g.rt()->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), geo), layer);
                DrawShape(g, fg, a);
                g.rt()->PopLayer();
                layer->Release();
            }
            geo->Release();
        }
    } else {
        Rect b = shape.Bounds(), clip = b;
        clip.r = b.l + b.W() * fill;
        g.PushClip(clip);
        DrawShape(g, fg, a);
        g.PopClip();
    }
}

bool CanvasPanel::Previewing() const { return !app().opt.codeMode; }

void CanvasPanel::RestartPreview() {
    previewFrom_ = (double)GetTickCount64();
    if (Previewing() && onPreview) onPreview();
    Invalidate();
}

void CanvasPanel::SetLive(bool on) {
    FZ_TRACE();
    if (!on) { if (live::On()) { live::Stop(); Invalidate(); } return; }
    app().EnterMode(modes::Mode::Live);
    app().opt.Save();
    RestartPreview();
    liveOf_ = liveSeen_ = app().hist.Current();
    liveWhole_ = false;
    live::Start(app().doc);
    app().Refresh();
}

void CanvasPanel::WatchLive() {
    FZ_TRACE();
    if (!live::On()) return;
    const std::string& now = app().hist.Current();
    if (now == liveOf_) return;
    if (now != liveSeen_) { liveSeen_ = now; liveSince_ = GetTickCount64(); return; }
    if (GetTickCount64() - liveSince_ < 1200) return;
    liveOf_ = now;
    live::Start(app().doc);
    Invalidate();
}

Shape CanvasPanel::PosedShape(const Node* n) const {
    FZ_TRACE();
    const double ms = ShownMs();
    Shape s = anim::ShapeAt(n, ms);
    if (!anim::HasKeys(n)) return s;
    const anim::Pose p = anim::PoseAt(n, ms, [this](const Node* q) { return NodeBounds(q); });
    auto dir = [&](Vec2 v) { return Vec2{ p.a * v.x + p.c * v.y, p.b * v.x + p.d * v.y }; };
    for (auto& q : s.points) { q.p = p.Apply(q.p); q.in = dir(q.in); q.out = dir(q.out); }
    for (auto& q : s.barPath) q = p.Apply(q);
    return s;
}

Vec2 CanvasPanel::Unpose(const Node* n, Vec2 v) const {
    FZ_TRACE();
    if (!anim::HasKeys(n)) return v;
    const anim::Pose p = anim::PoseAt(n, ShownMs(), [this](const Node* q) { return NodeBounds(q); });
    const double det = p.a * p.d - p.b * p.c;
    if (std::fabs(det) < 1e-9) return v;
    return { (p.d * v.x - p.c * v.y) / det, (p.a * v.y - p.b * v.x) / det };
}

double CanvasPanel::ShownMs() const {
    if (held_ >= 0) return held_;
    double ms = 0;
    const bool used = previewTime && previewTime(ms);
    if (!used && live::On() && !drawEverything) return 0;
    if (used || drawEverything || !Previewing()) return ms;
    return previewFrom_ < 0 ? 0 : (double)GetTickCount64() - previewFrom_;
}

bool CanvasPanel::Animates() const {
    FZ_TRACE();
    if (!Previewing()) return false;
    if (live::On()) return !liveWhole_ || liveShown_ != live::Count();   // (its own fight only; until it has started the design holds still)
    bool any = false;
    app().doc.Walk([&](Node* n) {
        if (any || !EffectivelyVisible(n)) return;
        any = anim::HasOwnKeys(n) || (n->level == Level::Component && !n->children.empty() && fxr::Moves(n));
    });
    return any;
}

Vec2 CanvasPanel::PoseShift(const Node* n) const {
    FZ_TRACE();
    if (!n || !anim::HasKeys(n)) return {};
    const Vec2 c = NodeBounds(n).Center();
    return anim::PoseAt(n, ShownMs(), [this](const Node* q) { return NodeBounds(q); }).Apply(c) - c;
}

// The 20 "bars" of an XP bar: marks on top of everything the bar shows, its Effects too (the export draws the same: Svg.cpp MarksSvg).
static void DrawMarks(Gfx& g, const Node* n, double ms, float a) {
    FZ_TRACE();
    const std::string src = n->Prop("bar.source");
    if (!n->action || !n->shape || !n->shape->closed || (src != "uf.player.xp" && src != "uf.pet.xp" && src != "pet.xp") || !n->PropBool("bar.segments", true)) return;
    const Shape shape = anim::ShapeAt(n, ms);
    const sx::Shape region = sx::ShapeFromDesigner(shape);
    sx::Shape path;
    if (shape.barPath.size() >= 2) path = sx::PathFromDesigner(shape.barPath);
    const std::vector<sx::Mark> marks = sx::BarMarks({ &region }, shape.barPath.size() >= 2 ? &path : nullptr, 20);
    const Color line = Color::Hex(n->Prop("bar.segments.color", "#FFFFFF")), fifth = Color::Hex(n->Prop("bar.segments.fifth", "#FFC93C"));
    for (const auto& m : marks) g.Line({ m.a.x, m.a.y }, { m.b.x, m.b.y }, Color::Rgb(0x05070A, a), (float)(m.fifth ? sx::kMarkFifth + 2 : sx::kMarkEdge));
    for (const auto& m : marks) g.Line({ m.a.x, m.a.y }, { m.b.x, m.b.y }, (m.fifth ? fifth : line).WithAlpha(a), (float)(m.fifth ? sx::kMarkFifth : sx::kMarkLine));
}

const Node* CanvasPanel::Absent() const {
    FZ_TRACE();
    const Node *boss = nullptr, *arena = nullptr;
    app().doc.Walk([&](Node* n) {
        if (n->level != Level::Widget || !EffectivelyVisible(n)) return;
        if (n->frameType == "Boss Frames") boss = n; else if (n->frameType == "Arena Frames") arena = n;
    });
    if (!boss || !arena) return nullptr;
    const Rect b = NodeBounds(boss), r = NodeBounds(arena);
    return !b.Intersects(r) ? nullptr : r.W() > b.W() + 1 ? boss : arena;
}

void CanvasPanel::DrawDesign(Gfx& g) {
    FZ_TRACE();
    Document& d = app().doc;
    Node* prim = app().Primary();
    Node* soloWidget = nullptr;
    if (app().opt.solo && prim && prim->level == Level::Component) soloWidget = prim->parent;
    D2D1_MATRIX_3X2_F old;
    g.rt()->GetTransform(&old);
    const D2D1_MATRIX_3X2_F view = D2D1::Matrix3x2F::Scale((float)zoom, (float)zoom) * D2D1::Matrix3x2F::Translation((float)offset.x, (float)offset.y) * old;
    g.rt()->SetTransform(view);
    // Unlimited canvas: only what is near the view is drawn (the view and one view-size all
    // round it, the "9 grids"), so a huge design stays quick.
    Rect c = Content();
    Vec2 w0 = ToWorld({ c.l, c.t }), w1 = ToWorld({ c.r, c.b });
    double vw = w1.x - w0.x, vh = w1.y - w0.y;
    const Rect nearView{ w0.x - vw, w0.y - vh, w1.x + vw, w1.y + vh };
    const double ms = ShownMs();
    auto boundsOf = [this](const Node* q) { return NodeBounds(q); };
    drawnLastPaint = 0;
    const Rect page{ 0, 0, (double)d.screen.width, (double)d.screen.height };
    std::map<const Node*, bool> onPage;   // (Live plays what is on the page itself)
    // Bosses and arena enemies are never there together: where their frames share a place, Preview shows the larger.
    const Node* absent = Previewing() ? Absent() : nullptr;
    for (Node* n : d.DrawOrder()) {
        if (n->level != Level::Component || !EffectivelyVisible(n)) continue;
        if (absent && n->parent == absent) continue;
        if (outsideOnly_) {
            const Node* w = n->parent ? n->parent : n;
            auto it = onPage.find(w);
            if (it == onPage.end()) it = onPage.emplace(w, NodeBounds(w).Intersects(page)).first;
            if (it->second) continue;
        }
        if (soloWidget && n->parent == soloWidget && n != prim) continue;   // hide others while editing
        float a = (float)EffectiveOpacity(n);
        // Animation preview: drawn where its keyframes (and its holders') put it at the playhead.
        anim::Pose pose;
        if (anim::HasKeys(n)) pose = anim::PoseAt(n, ms, boundsOf);
        Rect nb = NodeBounds(n);
        if (pose.moved) {
            Rect pb{ 1e300, 1e300, -1e300, -1e300 };
            for (Vec2 q : { Vec2{ nb.l, nb.t }, Vec2{ nb.r, nb.t }, Vec2{ nb.l, nb.b }, Vec2{ nb.r, nb.b } }) {
                Vec2 m = pose.Apply(q);
                pb = { std::min(pb.l, m.x), std::min(pb.t, m.y), std::max(pb.r, m.x), std::max(pb.b, m.y) };
            }
            nb = pb;
        }
        if (!drawEverything && !nb.Empty() && !nb.Intersects(nearView)) continue;
        ++drawnLastPaint;
        a *= (float)pose.opacity;
        g.rt()->SetTransform(pose.moved ? D2D1::Matrix3x2F((float)pose.a, (float)pose.b, (float)pose.c, (float)pose.d, (float)pose.e, (float)pose.f) * view : view);
        const std::vector<const Node*> fx = n->shape && n->shape->points.size() >= 2 ? fxr::Active(n) : std::vector<const Node*>{};
        // Party, raid, boss and arena frames are drawn once and shown once per member in game: so does Preview.
        if (const Node* w = Previewing() ? n->parent : nullptr; w && (w->props.count("group.count") || w->props.count("raid.groups"))) {
            const bool raid = w->props.count("raid.groups") > 0;
            const int all = std::clamp(raid ? 5 * (int)w->PropNum("raid.groups", 8) : (int)w->PropNum("group.count", 1), 1, 40);
            const int per = raid ? std::clamp((int)w->PropNum("group.column", 5), 1, 40) : all;
            const Rect cell = NodeBounds(w);
            const double gap = 4 * w->PropNum("xf.scale", 100) / 100;
            D2D1_MATRIX_3X2_F now;
            g.rt()->GetTransform(&now);
            for (int i = 1; i < all; ++i) {
                const anim::Pose q = anim::CopyPoseAt(n, w, { (i / per) * (cell.W() + gap), (i % per) * (cell.H() + gap) }, ms, boundsOf);
                g.rt()->SetTransform(D2D1::Matrix3x2F((float)q.a, (float)q.b, (float)q.c, (float)q.d, (float)q.e, (float)q.f) * view);
                member_ = i;
                DrawPart(g, n, 0, ms, a);
            }
            member_ = 0;
            g.rt()->SetTransform(now);
        }
        if (fx.empty()) { DrawPart(g, n, 0, ms, a); DrawMarks(g, n, ms, a); continue; }
        // Its Effects play on it (Render/FxRender.cpp).
        fxr::Scene sc;
        FLOAT dx = 96, dy = 96;
        g.rt()->GetDpi(&dx, &dy);
        sc.ms = ms;
        sc.pxPerUnit = zoom * dx / 96;
        sc.opacity = a;
        sc.bounds = n->shape->Bounds();
        const double line = n->shape->strokeOn ? n->shape->strokeWidth / 2 : 0;
        sc.bounds = { sc.bounds.l - line, sc.bounds.t - line, sc.bounds.r + line, sc.bounds.b + line };
        sc.draw = [this, n](Gfx& pg, int p, double at) { DrawPart(pg, n, p, at, 1.f); };
        sc.poseAt = [n, boundsOf](double at) { return anim::PoseAt(n, at, boundsOf); };
        sc.find = [](const std::string& id) { return app().doc.Find(id); };
        sc.drawOther = [this, ms](Gfx& pg, const Node* o) { DrawPart(pg, o, 0, ms, 1.f); };
        sc.acts = Previewing();
        const bool bar = n->action && n->shape->closed && n->PropBool("bar.bg", true);
        // A list's row template: every row plays what belongs to it (a poison's skulls on the poison's row).
        const rolepreview::Rows rows = Previewing() && n->action ? rolepreview::RowsOf(n) : rolepreview::Rows{};
        if (!rows.count) { fxr::Draw(g, n, bar, sc); DrawMarks(g, n, ms, a); continue; }
        D2D1_MATRIX_3X2_F now;
        g.rt()->GetTransform(&now);
        for (int i = 0; i < rows.count; ++i) {
            g.rt()->SetTransform(D2D1::Matrix3x2F::Translation(0.f, (float)(rows.pitch * i)) * now);
            sc.draw = [this, n, i](Gfx& pg, int p, double at) { row_ = i; DrawPart(pg, n, p, at, 1.f); row_ = -1; };
            sc.only = [&](const Node* e) { return rolepreview::RowPlays(rows, i, e); };
            sc.acts = false;
            fxr::Draw(g, n, bar, sc);
            rolepreview::RowText(g, rows, i, n->shape->Bounds(), a);
        }
        g.rt()->SetTransform(now);
    }
    if (outsideOnly_) { g.rt()->SetTransform(old); return; }
    // Unbound Flash and Fade: over the whole screen.
    g.rt()->SetTransform(view);
    for (Node* n : d.DrawOrder()) {
        if (n->level != Level::Component || n->children.empty() || !EffectivelyVisible(n)) continue;
        for (const Node* e : fxr::Active(n)) {
            const Color tint = fxr::ScreenTint(e, ms);
            if (tint.a > 0) g.FillRect({ 0, 0, (double)d.screen.width, (double)d.screen.height }, tint);
        }
    }
    g.rt()->SetTransform(old);
}

// How full the fight that Preview acts out makes a bar now (Anim/Happening.h); below 0: as its Preview fill says.
static double PreviewShare(const Node* bar, double ms) {
    const std::vector<std::string> p = Split(bar->Prop("bar.source"), '.');
    if (p.size() != 3 || p[0] != "uf") return -1;
    return p[2] == "health" || p[2] == "power" || p[2] == "xp" ? happening::Share(p[2], p[1], ms) : -1;
}

void CanvasPanel::DrawPart(Gfx& g, const Node* n, int part, double ms, float a) {
    FZ_TRACE();
    const bool isText = n->Prop("role") == "text";
    if (n->shape && n->shape->points.size() >= 2) {
        const Shape shape = anim::ShapeAt(n, ms);   // every point where its keyframes put it
        if (isText) {
            // A text's region is its box: only outlined while it (or its Widget) is selected, in Edit mode.
            const bool editing = part == 0 && !drawEverything && !Previewing() && (app().IsSelected(n) || (n->parent && app().IsSelected(n->parent)));
            if (editing) {
                ID2D1PathGeometry* geo = BuildGeometry(shape);
                if (geo) { g.DrawGeometry(geo, T().accent.WithAlpha(0.7f), (float)(1 / zoom), Gfx::Dashed()); geo->Release(); }
            }
        } else if (n->Blank()) {
            // Nothing to see but in Edit, where a faint outline says where it is clicked.
            if (part == 0 && !drawEverything && !Previewing() && !live::On())
                if (ID2D1PathGeometry* geo = BuildGeometry(shape)) {
                    if (n->ClicksLine()) g.DrawGeometry(geo, T().text.WithAlpha(0.12f), (float)n->ClickWidth());
                    g.DrawGeometry(geo, T().text.WithAlpha(0.45f), (float)(1 / zoom), Gfx::Dashed());
                    geo->Release();
                }
        } else if (n->action && shape.closed) {
            // A bar: the empty part behind, then the preview fill along its path.
            const bool showBg = n->PropBool("bar.bg", true);
            double fill = std::clamp(n->PropNum("bar.preview", 70) / 100.0, 0.0, 1.0);   // the row is in %
            if (Previewing()) if (const double now = PreviewShare(n, ms); now >= 0) fill = now;
            // A row template: Preview shows it once per row, as the list in the game does.
            if (Previewing()) {
                const rolepreview::Rows rows = rolepreview::RowsOf(n);
                for (int i = std::max(0, row_); i < (row_ < 0 ? rows.count : row_ + 1); ++i) {
                    Shape one = shape;
                    if (row_ < 0) one.Translate({ 0, rows.pitch * i });
                    if (const uint32_t c = rolepreview::RowColor(rows, i)) { one.fill = Color::Rgb(c, one.fill.a); one.gradient.type = GradientType::None; }
                    if (part != 2 && showBg) {
                        Shape bg = one;
                        bg.fill = bg.fill.Mix(Color::Rgb(0x000000), 0.65f);
                        bg.gradient.type = GradientType::None;
                        DrawShape(g, bg, a);
                    }
                    if (part == 1) continue;
                    DrawFill(g, one, a, showBg, rolepreview::RowFill(rows, i));
                    if (row_ < 0) rolepreview::RowText(g, rows, i, one.Bounds(), a);
                }
                if (rows.count) return;
            }
            if (showBg && part != 2) {
                Shape bg = shape;
                bg.fill = bg.fill.Mix(Color::Rgb(0x000000), 0.65f);
                bg.gradient.type = GradientType::None;
                DrawShape(g, bg, a);
            }
            if (part == 1) return;
            DrawFill(g, shape, a, showBg, fill);
        } else if (!Previewing() || !rolepreview::Hidden(n)) {
            // (a list of auras: its background only where something is listed)
            if (!Previewing() || n->Prop("role") != "aura" || rolepreview::PushListed(g, n, shape)) {
                DrawShapeWithLook(g, shape, a, look::Read([n](const std::string& k) { return n->Prop(k); }));
                if (Previewing() && n->Prop("role") == "aura") g.rt()->PopAxisAlignedClip();
            }
            if (Previewing()) rolepreview::Draw(g, n, shape, a);
        }
    }
    if (isText) DrawText(g, n, a);
}

void CanvasPanel::DrawPathGuides(Gfx& g) {
    FZ_TRACE();
    // A bar's path: bright when selected or Pathing is on, faint otherwise. Never exported.
    app().doc.Walk([&](Node* n) {
        if (n->level != Level::Component || !n->action || !n->shape || n->shape->barPath.size() < 2 || !EffectivelyVisible(n)) return;
        bool bright = app().IsSelected(n) || app().tool == ToolId::Pathing;
        Color y = Color::Rgb(0xF2C744, bright ? 1.f : 0.35f);
        const std::vector<Vec2> bp = PosedShape(n).barPath;
        if (bp.size() < 2) return;
        for (size_t i = 1; i < bp.size(); ++i) g.Line(ToScreen(bp[i - 1]), ToScreen(bp[i]), y, bright ? 2.f : 1.2f);
        g.FillCircle(ToScreen(bp.front()), bright ? 5.f : 3.5f, Color::Rgb(0x3FBF5F, bright ? 1.f : 0.5f));
        g.FillCircle(ToScreen(bp.back()), bright ? 5.f : 3.5f, Color::Rgb(0xE04848, bright ? 1.f : 0.5f));
    });
}

void CanvasPanel::DrawSelection(Gfx& g) {
    FZ_TRACE();
    const Theme& t = T();
    for (Node* n : app().Selection()) {
        if (n->level == Level::Component && n->shape && n->shape->points.size() >= 2) {
            Shape s = PosedShape(n);
            for (auto& p : s.points) { p.p = ToScreen(p.p); p.in = p.in * zoom; p.out = p.out * zoom; }
            ID2D1PathGeometry* geo = BuildGeometry(s);
            if (geo) { g.DrawGeometry(geo, t.selection, 1.2f); geo->Release(); }
            // The points picked here or in the timeline, whatever the tool.
            if (n == app().Primary())
                for (int i : app().selPoints)
                    if (i >= 0 && i < (int)s.points.size()) {
                        const Vec2 p = s.points[(size_t)i].p;
                        g.FillCircle(p, 4.5f, t.selection);
                        g.DrawCircle(p, 8.f, t.accentHot, 1.8f);
                    }
        } else {
            Rect b = NodeBounds(n);
            const Vec2 sh = PoseShift(n);
            b = { b.l + sh.x, b.t + sh.y, b.r + sh.x, b.b + sh.y };
            if (b.W() > 0 || b.H() > 0) {
                Vec2 a = ToScreen({ b.l, b.t }), c = ToScreen({ b.r, b.b });
                g.DrawRect({ a.x - 3, a.y - 3, c.x + 3, c.y + 3 }, t.selection.WithAlpha(0.8f), 1.f);
            }
        }
    }
}

void CanvasPanel::Paint(Gfx& g, const Rect& c) {
    FZ_TRACE();
    const Theme& t = T();
    LARGE_INTEGER f, a0, a1;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a0);
    frames.Mark((double)a0.QuadPart * 1000 / (double)f.QuadPart);
    struct Timed { LARGE_INTEGER &f, &a, &b; double& out; ~Timed() { QueryPerformanceCounter(&b); out = (double)(b.QuadPart - a.QuadPart) * 1000 / (double)f.QuadPart; } } timed{ f, a0, a1, lastPaintMs };
    if (!Previewing() && live::On()) live::Stop();   // (a tool was picked: editing is in Edit)
    DrawBackground(g, c);
    if (Previewing()) {   // as in game: no outlines, paths or handles; the windows beside the page show as well
        if (live::On() && live::Latest()) {
            outsideOnly_ = true;
            DrawDesign(g);
            outsideOnly_ = false;
            const Rect page = PageOnScreen();
            const Rect scr{ std::max(c.l, page.l), std::max(c.t, page.t), std::min(c.r, page.r), std::min(c.b - 24, page.b) };
            if (scr.r > scr.l && scr.b > scr.t) {
                g.PushClip(scr);
                D2D1_MATRIX_3X2_F old;
                g.rt()->GetTransform(&old);
                g.rt()->SetTransform(D2D1::Matrix3x2F::Scale((float)zoom, (float)zoom) * D2D1::Matrix3x2F::Translation((float)offset.x, (float)offset.y) * old);
                FLOAT dx = 96, dy = 96;
                g.rt()->GetDpi(&dx, &dy);
                liveShown_ = live::Count();
                liveWhole_ = live::Draw(g, zoom * dx / 96);
                g.rt()->SetTransform(old);
                g.PopClip();
            }
        } else {
            if (live::On()) { liveShown_ = live::Count(); liveWhole_ = true; }   // (until the addon has started)
            DrawDesign(g);
        }
        if (!live::On()) {   // editing here: only what the tool itself shows (the selection's box, a dragged one)
            if (modes::Allowed(app().tool, modes::Mode::Preview)) app().ActiveTool()->DrawOverlay(*this, g);
        } else {
            // what it is doing, on a strip of its own below the picture
            const Rect bar{ c.l, c.b - 24, c.r, c.b };
            const bool bad = live::Now() == live::State::Failed;
            const auto shown = live::Latest();
            std::wstring say = L"Live  \u2022  " + live::Say();
            if (shown && shown->errors) say += L"  \u2022  " + std::to_wstring(shown->errors) + (shown->errors == 1 ? L" error: " : L" errors, the first: ") + Widen(live::Errors().substr(0, live::Errors().find('\n')));
            g.FillRect(bar, t.status);
            g.Line({ bar.l, bar.t + 0.5 }, { bar.r, bar.t + 0.5 }, t.border);
            g.Text(say, { bar.l + 10, bar.t, bar.r - 10, bar.b }, 11.5f, bad || (shown && shown->errors) ? t.danger : t.muted);
        }
        return;
    }
    DrawGuides(g, c);
    DrawDesign(g);
    DrawPathGuides(g);
    DrawSelection(g);
    if (!problemId.empty())
        if (Node* n = app().doc.Find(problemId)) {
            Rect b = NodeBounds(n);
            Vec2 a = ToScreen({ b.l, b.t }), e = ToScreen({ b.r, b.b });
            Rect r{ a.x - 6, a.y - 6, e.x + 6, e.y + 6 };
            g.DrawRound(r, 4, t.danger, 2.5f);
            g.DrawRound({ r.l - 4, r.t - 4, r.r + 4, r.b + 4 }, 6, t.danger.WithAlpha(0.35f), 2.f);
            if (!problemLabel.empty()) {
                float w = std::min(520.f, g.TextWidth(problemLabel, 11.f) + 14);
                Rect lr{ r.l, r.t - 24, r.l + w, r.t - 4 };
                g.FillRound(lr, 3, t.danger.WithAlpha(0.92f));
                g.Text(problemLabel, lr, 11.f, Color::Rgb(0xFFFFFF), Align::Center);
            }
        }
    app().ActiveTool()->DrawOverlay(*this, g);
    if (!pointerLabel.empty() && c.Contains(lastMouse)) {
        float w = g.TextWidth(pointerLabel, 11.f) + 12;
        Rect lr{ lastMouse.x + 18, lastMouse.y + 16, lastMouse.x + 18 + w, lastMouse.y + 34 };
        g.FillRound(lr, 3, t.panel2.WithAlpha(0.95f));
        g.DrawRound(lr, 3, t.accent, 1);
        g.Text(pointerLabel, lr, 11.f, t.text, Align::Center);
    }
}

} // namespace fz

namespace fz {

void CanvasPanel::RenderPreview(Gfx& g, double w, double h) {
    FZ_TRACE();
    double oz = zoom;
    Vec2 oo = offset;
    bool code = app().opt.codeMode, solo = app().opt.solo;
    app().opt.codeMode = false;
    app().opt.solo = false;
    const ScreenSpec& s = app().doc.screen;
    zoom = std::min(w / s.width, h / s.height);
    offset = { (w - s.width * zoom) / 2, (h - s.height * zoom) / 2 };
    g.FillRect({ 0, 0, w, h }, T().page);
    drawEverything = true;
    g.PushClip({ offset.x, offset.y, w - offset.x, h - offset.y });   // the page only: not the windows beside it
    DrawDesign(g);
    g.PopClip();
    drawEverything = false;
    zoom = oz;
    offset = oo;
    app().opt.codeMode = code;
    app().opt.solo = solo;
}

} // namespace fz
