// The tool walk-through (--selftest): every tool picked by clicking its toolbar button and used
// the way a person would, one stage per step so the window repaints in between and each stage
// can be watched: Navigate pans in every direction and zooms; Draw makes a complex open Stroke
// (corners and curves) and a Region closed by clicking its first point; the Stroke's and the
// Region's settings are changed in Properties; the Region becomes an Action Component whose
// settings are changed too; Pathing gives it a bar path; Select clicks, moves, Shift-picks,
// nudges and box-selects; copy, paste, delete, undo and redo by their keys; Text places and
// types a text; Stretch resizes. Everything made is taken back at the end.
#include "SelfTestKit.h"
#include "Core/Trace.h"
#include "Core/Text.h"
#include "Ui/CanvasPanel.h"
#include "Ui/ColorPicker.h"
#include "Ui/PopupMenu.h"
#include "Ui/Dialogs.h"
#include "Ui/WindowFrame.h"
#include <algorithm>
#include <cmath>

namespace fz::selftest::kit {

namespace {
// The dialog's sections don't overlap: every button starts below the title row and the question.
std::string g_sectionInfo;
bool Sectioned(Panel& p) {
    float top = 1e9f, bottom = 0;
    for (const Hit& h : p.ui.Hits()) if (h.id.rfind("btn:", 0) == 0) { top = std::min(top, (float)h.r.t); bottom = std::max(bottom, (float)h.r.b); }
    RECT cr; GetClientRect(p.hwnd(), &cr);
    const float clientB = cr.bottom / p.Scale();
    const bool framed = frame::Applied(GetAncestor(p.hwnd(), GA_ROOT));
    g_sectionInfo = "top " + std::to_string((int)top) + " bottom " + std::to_string((int)bottom) + " client " + std::to_string((int)clientB) +
                    (framed ? ", themed title bar" : ", WHITE title bar");
    // header + pad + one text line + pad above; the whole last row inside the window with its margin below
    return framed && top < 1e8f && top >= p.HeaderHeight() + 18.f + 18.f + 18.f && bottom <= clientB - 10.f;
}

std::string g_stroke, g_region, g_text;   // the walk's own items (ids)
int g_n0 = 0;                             // items before the walk

Node* Find(const std::string& id) { return id.empty() ? nullptr : app().doc.Find(id); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// A tool by its toolbar button; true when that tool is now active.
bool PickTool(const char* icon, ToolId id) {
    bool clicked = ClickButton(S.win->toolbar, icon);
    RedrawWindow(S.win->toolbar.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    return clicked && app().tool == id;
}

// A Properties control by the start of its id ("chk:Fill", "btn:8 px:", "dd:Line ends"),
// scrolled into view first so it can be seen being used. Returns its box (empty when absent).
Rect PropHit(const std::string& prefix) {
    PropertiesPanel& p = S.win->props;
    for (int pass = 0; pass < 2; ++pass) {
        RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        for (auto& h : p.ui.Hits()) {
            if (h.id.rfind(prefix, 0) != 0) continue;
            RECT cr; GetClientRect(p.hwnd(), &cr);
            double ph = (cr.bottom - cr.top) / p.Scale();
            if (pass == 0 && (h.r.t < 60 || h.r.b > ph - 60)) {
                SelfTestAccess::PropsScroll(p) += h.r.t - ph / 3;   // bring it a third of the way down
                if (SelfTestAccess::PropsScroll(p) < 0) SelfTestAccess::PropsScroll(p) = 0;
                break;                                               // look again after the redraw
            }
            return h.r;
        }
    }
    return {};
}
bool PropClick(const std::string& prefix) {
    Rect r = PropHit(prefix);
    if (r.W() <= 0) return false;
    Click(S.win->props, { (r.l + r.r) / 2, (r.t + r.b) / 2 });
    return true;
}
// A dropdown answered with `value` (the menu's self-test pick).
bool PropChoose(const std::string& prefix, const std::string& value) {
    g_menuTestPick = value;
    bool ok = PropClick(prefix);
    if (!ok) g_menuTestPick.clear();
    return ok;
}
// A colour field answered with `hex` (the colour picker's self-test answer).
bool PropColour(const std::string& prefix, const std::string& hex) {
    g_colorTestPick = Color::Hex(hex, Color::Rgb(0));
    g_colorTestOn = true;
    bool ok = PropClick(prefix);
    if (!ok) g_colorTestOn = false;
    return ok;
}
// A number field: opened with a click, typed into, Enter.
bool PropNumber(const std::string& prefix, const wchar_t* value) {
    if (!PropClick(prefix)) return false;
    HWND e = SelfTestAccess::EditBox(S.win->props);
    if (!e) return false;
    SetWindowTextW(e, value);
    SendMessageW(e, WM_KEYDOWN, VK_RETURN, 0);
    return true;
}
std::string Hex(const Color& c) { return c.ToHex(false); }

} // namespace

void AddWalkSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    CanvasPanel& c = w.canvas;

    // Navigate: its button, then panning right, left, down and up.
    st.push_back([&] {
        app().SelectNone();
        c.ResetView();
        g_n0 = CountNodes();
        bool picked = PickTool("navigate", ToolId::Navigate);
        Vec2 mid{ 500, 400 };
        Vec2 o = c.offset;
        Drag(c, mid, mid + Vec2{ 140, 0 });
        bool right = Near(c.offset.x - o.x, 140, 2) && Near(c.offset.y, o.y, 1);
        o = c.offset;
        Drag(c, mid, mid + Vec2{ -220, 0 });
        bool left = Near(c.offset.x - o.x, -220, 2) && Near(c.offset.y, o.y, 1);
        Shot("walk_navigate_sideways");
        Check(picked && right && left, "Walk: Navigate (its toolbar button) pans right and left",
              std::string(picked ? "" : "not picked ") + (right ? "" : "no right ") + (left ? "" : "no left"));
    });
    st.push_back([&] {
        Vec2 mid{ 500, 400 };
        Vec2 o = c.offset;
        Drag(c, mid, mid + Vec2{ 0, 120 });
        bool down = Near(c.offset.y - o.y, 120, 2) && Near(c.offset.x, o.x, 1);
        o = c.offset;
        Drag(c, mid, mid + Vec2{ 0, -200 });
        bool up = Near(c.offset.y - o.y, -200, 2) && Near(c.offset.x, o.x, 1);
        o = c.offset;
        Drag(c, mid, mid + Vec2{ 90, 70 });
        bool diagonal = Near(c.offset.x - o.x, 90, 2) && Near(c.offset.y - o.y, 70, 2);
        // the wheel zooms in and back out
        double z0 = c.zoom;
        float s = c.Scale();
        POINT sp{ (LONG)std::lround(mid.x * s), (LONG)std::lround(mid.y * s) };
        ClientToScreen(c.hwnd(), &sp);
        SendMessageW(c.hwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, 120), MAKELPARAM(sp.x, sp.y));
        bool in = c.zoom > z0 * 1.05;
        SendMessageW(c.hwnd(), WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)-120), MAKELPARAM(sp.x, sp.y));
        bool out = Near(c.zoom, z0, z0 * 0.01);
        Shot("walk_navigate_moved");
        WithKeys({ VK_CONTROL }, [&] { Key(c, '0'); });
        Check(down && up && diagonal && in && out, "Walk: Navigate pans down, up and diagonally; the wheel zooms in and out",
              std::string(down ? "" : "no down ") + (up ? "" : "no up ") + (diagonal ? "" : "no diagonal ") + (in ? "" : "no zoom in ") + (out ? "" : "no zoom out"));
    });

    // Draw: a complex open Stroke, corners and curves, ended with Enter.
    st.push_back([&] {
        bool picked = PickTool("draw", ToolId::Draw);
        app().SelectNone();
        int n0 = CountNodes();
        Click(c, W(1250, 420));
        Drag(c, W(1330, 380), W(1390, 370));     // a curve (smooth point)
        Click(c, W(1420, 470));
        Drag(c, W(1520, 400), W(1560, 460));     // another curve
        Click(c, W(1580, 520));
        Click(c, W(1650, 480));
        Key(c, VK_RETURN);
        Node* p = app().Primary();
        g_stroke = p ? p->id : "";
        int curves = 0;
        if (p && p->shape) for (auto& q : p->shape->points) if (q.out.x != 0 || q.out.y != 0) ++curves;
        bool ok = p && p->shape && p->shape->points.size() == 6 && !p->shape->closed && !p->shape->fillOn && curves >= 2;
        Shot("walk_draw_stroke");
        Check(picked && ok && CountNodes() > n0, "Walk: Draw (its toolbar button) makes a complex open Stroke with corners and curves",
              p && p->shape ? std::to_string(p->shape->points.size()) + " points, " + std::to_string(curves) + " curves" + (p->shape->closed ? ", closed" : "") : "nothing drawn");
    });

    // The Stroke's settings in Properties: width (preset and slider), line ends, colour.
    st.push_back([&] {
        Node* p = Find(g_stroke);
        if (!p) { Check(false, "Walk: stroke settings (no stroke)"); return; }
        app().Select(p);
        app().Refresh();
        if (!p->shape->strokeOn) PropClick("chk:Line");
        bool lineOn = Find(g_stroke)->shape->strokeOn;
        bool w8 = PropClick("btn:8 px:") && Near(Find(g_stroke)->shape->strokeWidth, 8, 0.01);
        bool w3 = PropClick("btn:3 px:") && Near(Find(g_stroke)->shape->strokeWidth, 3, 0.01);
        bool slid = PropNumber("sld:Line width", L"10") && Find(g_stroke)->shape->strokeWidth > 6 && Find(g_stroke)->shape->strokeWidth < 14;
        bool ends = PropChoose("dd:Line ends", "3") && Find(g_stroke)->shape->cap == LineCap::Pointed;
        bool flat = PropChoose("dd:Line ends", "1") && Find(g_stroke)->shape->cap == LineCap::Flat;
        bool colour = PropColour("col:Line colour", "#FF7A00") && Hex(Find(g_stroke)->shape->stroke) == "#FF7A00";
        Shot("walk_stroke_settings");
        Check(lineOn && w8 && w3 && slid && ends && flat && colour, "Walk: Stroke settings work (line on, 8 px / 3 px, width slider, line ends, line colour)",
              std::string(lineOn ? "" : "line off ") + (w8 ? "" : "8px ") + (w3 ? "" : "3px ") + (slid ? "" : "slider ") + (ends ? "" : "pointed ") + (flat ? "" : "flat ") + (colour ? "" : "colour ") +
              "width=" + FormatNumber(Find(g_stroke)->shape->strokeWidth, 1));
    });

    // Draw: a Region closed by clicking its first point again.
    st.push_back([&] {
        bool picked = PickTool("draw", ToolId::Draw);
        app().SelectNone();
        Click(c, W(1250, 620));
        Drag(c, W(1420, 590), W(1480, 610));     // a curve on the top edge
        Click(c, W(1560, 760));
        Click(c, W(1330, 820));
        Click(c, W(1250, 620));                  // the first point: closes it
        Node* p = app().Primary();
        g_region = p ? p->id : "";
        bool closed = p && p->shape && p->shape->closed && p->shape->points.size() == 4;
        Shot("walk_draw_region");
        Check(picked && closed, "Walk: Draw connects the end to the start: a Region",
              p && p->shape ? std::to_string(p->shape->points.size()) + " points" + (p->shape->closed ? ", closed" : ", open") : "nothing drawn");
    });

    // The Region's settings: fill, fill colour, gradient, opacity, line off and on.
    st.push_back([&] {
        Node* p = Find(g_region);
        if (!p) { Check(false, "Walk: region settings (no region)"); return; }
        PickTool("select", ToolId::Select);
        app().Select(p);
        app().Refresh();
        if (!p->shape->fillOn) PropClick("chk:Fill");
        bool fill = Find(g_region)->shape->fillOn;
        bool colour = PropColour("col:Fill colour", "#2E8B57") && Hex(Find(g_region)->shape->fill) == "#2E8B57";
        bool linear = PropChoose("dd:Gradient", "1") && Find(g_region)->shape->gradient.type == GradientType::Linear;
        bool radial = PropChoose("dd:Gradient", "2") && Find(g_region)->shape->gradient.type == GradientType::Radial;
        Shot("walk_region_gradient");
        bool none = PropChoose("dd:Gradient", "0") && Find(g_region)->shape->gradient.type == GradientType::None;
        bool opacity = PropNumber("sld:Opacity", L"50");
        double op = std::atof(Find(g_region)->Prop("opacity").c_str());
        opacity = opacity && op > 40 && op < 60;
        bool wasLine = Find(g_region)->shape->strokeOn;
        bool lineOff = PropClick("chk:Line") && Find(g_region)->shape->strokeOn != wasLine;
        bool lineBack = PropClick("chk:Line") && Find(g_region)->shape->strokeOn == wasLine;
        bool reopen = PropChoose("dd:Path", "0") && !Find(g_region)->shape->closed;
        bool reclose = PropChoose("dd:Path", "1") && Find(g_region)->shape->closed;
        Shot("walk_region_settings");
        Check(fill && colour && linear && radial && none && opacity && lineOff && lineBack && reopen && reclose,
              "Walk: Region settings work (fill, fill colour, linear / radial / no gradient, opacity, line off and on, open and close)",
              std::string(fill ? "" : "fill ") + (colour ? "" : "colour ") + (linear ? "" : "linear ") + (radial ? "" : "radial ") + (none ? "" : "none ") +
              (opacity ? "" : "opacity=" + Find(g_region)->Prop("opacity") + " ") + (lineOff ? "" : "line off ") + (lineBack ? "" : "line back ") +
              (reopen ? "" : "open ") + (reclose ? "" : "close"));
    });

    // The Region becomes an Action Component; its settings.
    st.push_back([&] {
        Node* p = Find(g_region);
        if (!p) { Check(false, "Walk: Action Component (no region)"); return; }
        app().Select(p);
        app().Refresh();
        bool action = PropChoose("dd:Kind", "1") && Find(g_region)->action && Find(g_region)->Prop("role") == "bar";
        bool source = PropChoose("dd:Bar shows", "uf.player.health") && Find(g_region)->Prop("bar.source") == "uf.player.health";
        bool heal = PropClick("chk:Incoming heal") && Find(g_region)->Prop("bar.heal") == "0" && PropClick("chk:Incoming heal") && Find(g_region)->Prop("bar.heal") != "0";   // on by default
        bool shield = PropClick("chk:Shield") && Find(g_region)->Prop("bar.shield") == "0" && PropClick("chk:Shield") && Find(g_region)->Prop("bar.shield") != "0";
        bool glow = PropClick("chk:Flashing glow at low health") && Find(g_region)->Prop("bar.lowglow") == "1";
        bool spark = PropClick("chk:Spark at the fill edge") && Find(g_region)->Prop("bar.spark") == "1";
        bool colour = PropChoose("dd:Colour", "static") && Find(g_region)->Prop("bar.color") == "static";
        bool preview = PropNumber("sld:Preview fill", L"30");
        double pv = std::atof(Find(g_region)->Prop("bar.preview").c_str());
        preview = preview && pv > 20 && pv < 40;
        Shot("walk_action_settings");
        Check(action && source && heal && shield && glow && spark && colour && preview,
              "Walk: the Region becomes an Action Component; its settings work (bar shows, heal, shield, low-health glow, spark, colour, preview fill)",
              std::string(action ? "" : "action ") + (source ? "" : "source ") + (heal ? "" : "heal ") + (shield ? "" : "shield ") + (glow ? "" : "glow ") +
              (spark ? "" : "spark ") + (colour ? "" : "colour ") + (preview ? "" : "preview=" + Find(g_region)->Prop("bar.preview")));
    });

    // Pathing: start and end on the Action Component's outline.
    st.push_back([&] {
        Node* p = Find(g_region);
        if (!p || !p->shape) { Check(false, "Walk: Pathing (no region)"); return; }
        app().Select(p);
        bool picked = PickTool("pathing", ToolId::Pathing);
        Vec2 a = p->shape->points[0].p, b = p->shape->points[2].p;
        Click(c, W(a.x, a.y));
        Click(c, W(b.x, b.y));
        p = Find(g_region);
        bool ok = p && p->shape->pathStart.Valid() && p->shape->pathEnd.Valid() && p->shape->barPath.size() >= 2;
        // corner to corner across this diamond the straight line fits inside: the path is that line
        double bend = 0;
        if (ok) {
            const Vec2 ab = b - a;
            for (const Vec2& q : p->shape->barPath) {
                const double t = std::clamp(((q - a).x * ab.x + (q - a).y * ab.y) / std::max(1e-9, ab.x * ab.x + ab.y * ab.y), 0.0, 1.0);
                bend = std::max(bend, Dist(q, a + ab * t));
            }
        }
        Shot("walk_pathing");
        Check(picked && ok && bend < 1.0, "Walk: Pathing (its toolbar button) gives the Action Component a bar path, straight corner to corner",
              p ? std::to_string(p->shape->barPath.size()) + " path points, off the straight line " + std::to_string(bend) : "");
    });

    // Select: click, move, Shift-pick, nudge, box-select.
    st.push_back([&] {
        bool picked = PickTool("select", ToolId::Select);
        app().SelectNone();
        Options keep = app().opt;
        app().opt.snapOn = false;
        Rect b0 = Bounds(Find(g_region));
        Vec2 in{ (b0.l + b0.r) / 2, (b0.t + b0.b) / 2 };
        Click(c, W(in.x, in.y));
        bool clicked = app().Primary() && app().Primary()->id == g_region;
        Drag(c, W(in.x, in.y), W(in.x + 60, in.y + 40));
        Rect b1 = Bounds(Find(g_region));
        bool moved = Near(b1.l - b0.l, 60, 3) && Near(b1.t - b0.t, 40, 3);
        Vec2 sp = Find(g_stroke)->shape->points[2].p;    // a point on the Stroke's line
        WithKeys({ VK_SHIFT }, [&] { Click(c, W(sp.x, sp.y)); });
        bool two = app().selected.size() == 2;
        Key(c, VK_RIGHT);
        Rect b2 = Bounds(Find(g_region));
        bool nudged = Near(b2.l - b1.l, 1, 0.01);
        WithKeys({ VK_SHIFT }, [&] { Key(c, VK_DOWN); });
        Rect b3 = Bounds(Find(g_region));
        bool nudged10 = Near(b3.t - b2.t, 10, 0.01);
        app().SelectNone();
        Drag(c, W(1180, 330), W(1720, 900));            // a box round both
        bool boxed = false;
        {
            bool hasS = false, hasR = false;
            for (Node* n : app().Selection()) { if (n->id == g_stroke) hasS = true; if (n->id == g_region) hasR = true; }
            boxed = hasS && hasR;
        }
        app().opt = keep;
        Shot("walk_select");
        Check(picked && clicked && moved && two && nudged && nudged10 && boxed,
              "Walk: Select (its toolbar button) clicks, moves, Shift-picks, nudges (1 / Shift 10) and box-selects",
              std::string(clicked ? "" : "click ") + (moved ? "" : "move ") + (two ? "" : "shift-pick ") + (nudged ? "" : "nudge ") + (nudged10 ? "" : "nudge10 ") + (boxed ? "" : "box"));
    });

    // Copy, paste, delete, undo and redo by their keys.
    st.push_back([&] {
        app().Select(Find(g_region));
        int n = CountNodes();
        WithKeys({ VK_CONTROL }, [&] { Key(c, 'C'); });
        bool copied = !SelfTestAccess::Clip(app()).empty();
        WithKeys({ VK_CONTROL }, [&] { Key(c, 'V'); });
        Node* pasted = app().Primary();
        bool paste = CountNodes() == n + 1 && pasted && pasted->id != g_region && pasted->shape &&
                     pasted->shape->points.size() == Find(g_region)->shape->points.size() && pasted->action;
        Shot("walk_paste");
        const int nPaste = CountNodes();
        const size_t nSel = app().Selection().size();
        // Delete asks first, in a Formalize window: answered with its own Yes button
        bool asked = false, answered = false, delSections = false;
        dialogs::g_testDialog = [&](Panel& p) { asked = p.Title() == L"Remove"; delSections = Sectioned(p); Shot("walk_delete_dialog", p.hwnd()); answered = AnswerDialog(p, L"Yes"); };
        Key(c, VK_DELETE);
        dialogs::g_testDialog = [](Panel& p) { AnswerDialog(p); };
        const int nDel = CountNodes();
        bool del = nDel == n;
        WithKeys({ VK_CONTROL }, [&] { Key(c, 'Z'); });
        const int nUndo = CountNodes();
        bool undo = nUndo == n + 1;
        WithKeys({ VK_CONTROL }, [&] { Key(c, 'Y'); });
        const int nRedo = CountNodes();
        bool redo = nRedo == n;
        app().Select(Find(g_stroke));
        Key(c, VK_DELETE);
        bool strokeGone = Find(g_stroke) == nullptr;
        WithKeys({ VK_CONTROL }, [&] { Key(c, 'Z'); });
        bool strokeBack = Find(g_stroke) != nullptr;
        Check(asked && answered && delSections, "Walk: Delete asks first in a Formalize window (not a Windows box), sectioned, dark title bar, Yes clicked in it", g_sectionInfo);
        Check(copied && paste && del && undo && redo && strokeGone && strokeBack,
              "Walk: Ctrl+C / Ctrl+V copy the Action Component, Delete removes, Ctrl+Z / Ctrl+Y undo and redo",
              std::string(copied ? "" : "copy ") + (paste ? "" : "paste ") + (del ? "" : "delete ") + (undo ? "" : "undo ") + (redo ? "" : "redo ") +
              (strokeGone ? "" : "stroke delete ") + (strokeBack ? "" : "stroke undo") +
              " [n " + std::to_string(n) + " paste " + std::to_string(nPaste) + " sel " + std::to_string(nSel) + " del " + std::to_string(nDel) +
              " undo " + std::to_string(nUndo) + " redo " + std::to_string(nRedo) + "]");
    });

    // "There are unsaved changes": a Formalize window with its 6 buttons in 2 rows of 3.
    st.push_back([&] {
        std::vector<float> xs, ys;
        size_t buttons = 0;
        bool owned = false, sections = false;
        dialogs::g_testDialog = [&](Panel& p) {
            owned = GetWindow(p.hwnd(), GW_OWNER) != nullptr;
            sections = Sectioned(p); Shot("walk_unsaved_dialog", p.hwnd());
            for (const Hit& h : p.ui.Hits()) if (h.id.rfind("btn:", 0) == 0) {
                ++buttons;
                if (std::find(xs.begin(), xs.end(), (float)h.r.l) == xs.end()) xs.push_back((float)h.r.l);
                if (std::find(ys.begin(), ys.end(), (float)h.r.t) == ys.end()) ys.push_back((float)h.r.t);
            }
            AnswerDialog(p, L"Cancel");
        };
        dialogs::Unsaved u = dialogs::UnsavedChanges(S.win->hwnd());
        dialogs::g_testDialog = [](Panel& p) { AnswerDialog(p); };
        Check(owned && sections && buttons == 6 && xs.size() == 3 && ys.size() == 2 && u == dialogs::Unsaved::Cancel,
              "Walk: \"There are unsaved changes\" is a Formalize window, dark title bar, 6 buttons in 2 rows of 3, Cancel clicked in it",
              std::to_string(buttons) + " buttons, " + std::to_string(xs.size()) + " columns, " + std::to_string(ys.size()) + " rows, " + g_sectionInfo);
    });

    // Text: place and type.
    st.push_back([&] {
        bool picked = PickTool("text", ToolId::Text);
        app().SelectNone();
        int n = CountNodes();
        Click(c, W(1300, 930));
        Node* p = app().Primary();
        g_text = p ? p->id : "";
        bool placed = CountNodes() > n && p && p->Prop("role") == "text";
        bool typed = false;
        HWND eb = SelfTestAccess::EditBox(c);
        if (eb) {
            SetWindowTextW(eb, L"Walk text");
            WithKeys({ VK_CONTROL }, [&] { SendMessageW(eb, WM_KEYDOWN, VK_RETURN, 0); });
            if (c.Editing()) SendMessageW(eb, WM_KEYDOWN, VK_RETURN, 0);
            Node* t = Find(g_text);
            typed = t && t->Prop("text.value") == "Walk text";
        }
        Shot("walk_text");
        Check(picked && placed && typed, "Walk: Text (its toolbar button) places a text and takes what is typed",
              std::string(placed ? "" : "not placed ") + (eb ? "" : "no edit box ") + (typed ? "" : "text=" + (Find(g_text) ? Find(g_text)->Prop("text.value") : std::string("?"))));
    });

    // Stretch: a handle resizes the Action Component.
    st.push_back([&] {
        Options keep = app().opt;
        app().opt.snapOn = false;
        app().Select(Find(g_region));
        bool picked = PickTool("stretch", ToolId::Stretch);
        app().Select(Find(g_region));
        Rect b0 = c.NodeBounds(Find(g_region));
        double my = (b0.t + b0.b) / 2;
        Drag(c, W(b0.r, my), W(b0.r + 80, my));
        Rect b1 = c.NodeBounds(Find(g_region));
        bool wider = Near(b1.W(), b0.W() + 80, 4);
        app().opt = keep;
        Shot("walk_stretch");
        Check(picked && wider, "Walk: Stretch (its toolbar button) resizes with a handle",
              std::to_string((int)b0.W()) + " -> " + std::to_string((int)b1.W()));
    });

    // Everything the walk made is taken back; Select again.
    st.push_back([&] {
        int guard = 0;
        while (CountNodes() > g_n0 && app().hist.CanUndo() && guard++ < 200) app().Undo();
        bool clean = CountNodes() == g_n0 && !Find(g_stroke) && !Find(g_region) && !Find(g_text);
        bool back = PickTool("select", ToolId::Select);
        app().SelectNone();
        c.ResetView();
        Check(clean && back, "Walk: undo takes everything the walk made back, and Select is active again",
              std::to_string(CountNodes()) + " vs " + std::to_string(g_n0));
        Check(dialogs::g_testDialogUnanswered.empty(), "Walk: every dialog was answered in its Formalize window (none left waiting)",
              std::to_string(dialogs::g_testDialogUnanswered.size()) + " unanswered");
        // every window with a title bar (main window, undocked panels) has the theme's frame, not Windows' white one
        struct Count { int all = 0, themed = 0; } n;
        EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM lp) -> BOOL {
            const LONG_PTR st = GetWindowLongPtrW(h, GWL_STYLE);
            if (!(st & WS_CHILD) && (st & WS_CAPTION) == WS_CAPTION) {
                auto* c = (Count*)lp; ++c->all; if (frame::Applied(h)) ++c->themed;
            }
            return TRUE;
        }, (LPARAM)&n);
        Check(n.all > 0 && n.themed == n.all, "Walk: every Designer window's title bar is in the theme's (dark) frame, none white",
              std::to_string(n.themed) + " of " + std::to_string(n.all) + " windows");
    });
}

} // namespace fz::selftest::kit
