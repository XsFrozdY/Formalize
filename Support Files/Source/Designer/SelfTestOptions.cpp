// Self-test steps (--selftest) for the Utilities toolbar (checklist 1.5): Help bubbles on/off
// (remembered), the Options in the right panel (theme, snapping, tolerance, hide others), and
// "Hide others while editing" on the canvas (checklist 1.2), read from real canvas pixels.
#include "SelfTestKit.h"
#include "Core/Settings.h"
#include "Core/Trace.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Theme.h"
#include <algorithm>
#include <cmath>

namespace fz::selftest::kit {

namespace {

bool HasHit(Panel& p, const std::string& id) {   // by the start of its id ("Snap Height (linked)")
    for (auto& h : p.ui.Hits()) if (h.id.rfind(id, 0) == 0) return true;
    return false;
}

const Hit* FindHit(Panel& p, const std::string& id) {
    for (auto& h : p.ui.Hits()) if (h.id == id) return &h;
    return nullptr;
}

} // namespace

COLORREF PixelAt(Panel& p, Vec2 dip) {
    RedrawWindow(p.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    RECT r; GetClientRect(p.hwnd(), &r);
    HDC sdc = GetDC(p.hwnd());
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP bmp = CreateCompatibleBitmap(sdc, r.right, r.bottom);
    HGDIOBJ old = SelectObject(mdc, bmp);
    PrintWindow(p.hwnd(), mdc, PW_CLIENTONLY | PW_RENDERFULLCONTENT);
    float s = p.Scale();
    COLORREF c = GetPixel(mdc, (int)std::lround(dip.x * s), (int)std::lround(dip.y * s));
    SelectObject(mdc, old); DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(p.hwnd(), sdc);
    return c;
}

namespace {

double Hue(Color c) {
    double r = c.r, g = c.g, b = c.b, mx = std::max({ r, g, b }), mn = std::min({ r, g, b }), d = mx - mn;
    if (d <= 0) return 0;
    double h = mx == r ? std::fmod((g - b) / d, 6.0) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4;
    h *= 60;
    return h < 0 ? h + 360 : h;
}

} // namespace

void AddOptionsSteps() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;
    CanvasPanel& c = w.canvas;

    st.push_back([&] {
        Options keep = app().opt;
        // Help: the top bar button turns the bubbles off and on; the choice is saved.
        bool was = app().opt.help;
        ClickButton(w.top, "help");
        bool flipped = app().opt.help == !was && settings::Bool("help", !was) == !was;
        ClickButton(w.top, "help");
        bool back = app().opt.help == was && settings::Bool("help", !was) == was;
        Check(flipped && back, "Help: the button turns help bubbles on and off; the choice is remembered");

        // Options: shown in the right panel with every setting.
        bool shownBefore = w.props.showOptions;
        if (!shownBefore) ClickButton(w.top, "options");
        RedrawWindow(w.props.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        std::string missing;
        for (const char* id : { "chk:Grid Snap", "sld:Snap Width", "sld:Snap Height", "chk:Link Width / Height",
                                "sld:Snap tolerance", "chk:Hide others while editing", "chk:Help bubbles" })
            if (!HasHit(w.props, id)) missing += std::string(id) + " ";
        bool theme = false;
        for (auto& h : w.props.ui.Hits()) if (h.id.rfind("dd:Theme", 0) == 0) theme = true;
        if (!theme) missing += "theme ";
        Check(w.props.showOptions && missing.empty(), "Options: shown in the right panel (theme, Grid Snap, Snap Width / Height, Link, tolerance, Hide others)", missing);

        // Snap Width can be dragged down to 0 (= off), and the setting is saved.
        app().opt.snapLink = false;
        RedrawWindow(w.props.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        bool zero = false;
        if (const Hit* h = FindHit(w.props, "sld:Snap Width")) {
            Vec2 from{ (h->r.l + h->r.r) / 2, (h->r.t + h->r.b) / 2 }, to{ h->r.l - 4000, (h->r.t + h->r.b) / 2 };
            Drag(w.props, from, to);
            zero = app().opt.snapW == 0 && (int)settings::Num("snap.width", -1) == 0;
        }
        Check(zero, "Options: Snap Width goes down to 0 (= off) and is saved", "snapW " + std::to_string(app().opt.snapW));
        app().opt = keep;
        app().opt.Save();
        if (!shownBefore) ClickButton(w.top, "options");

        // Themes: Dark (default), Light, Vivid, Muted, Faded, Custom; Dark leans blue, not teal.
        std::string ids;
        for (auto& th : Themes()) ids += th.id + " ";
        const Theme* dark = nullptr;
        for (auto& th : Themes()) if (th.id == "dark") dark = &th;
        double hue = dark ? Hue(dark->accent) : 0;
        bool allThemes = ids.find("dark ") == 0 && ids.find("light ") != std::string::npos && ids.find("vivid ") != std::string::npos &&
                         ids.find("muted ") != std::string::npos && ids.find("faded ") != std::string::npos && ids.find("custom ") != std::string::npos;
        Check(allThemes && hue >= 200 && hue <= 225, "Theme: Dark (default), Light, Vivid, Muted, Faded and Custom; Dark leans blue (not teal)",
              ids + "| dark accent hue " + std::to_string((int)hue));
    });

    // Hide others while editing (solo): with a Component selected, the rest of its Widget isn't drawn.
    st.push_back([&] {
        Options keep = app().opt;
        Node* bar = ByName("Health Bar");
        Node* back = Plate();
        if (!bar || !back || bar->parent != back->parent) { Check(false, "Solo: Health Bar and Back in one Widget"); return; }
        app().SetTool(ToolId::Select);
        c.ResetView();
        Rect bb = Bounds(back);
        // A point inside Back but away from the Health Bar.
        Vec2 at{ bb.l + 4, bb.t + 4 };
        // (a full frame hardly shows its plate: its other parts are away for as long as this takes)
        std::vector<Node*> away;
        for (auto& q : bar->parent->children) if (q.get() != bar && q.get() != back && q->visible) { q->visible = false; away.push_back(q.get()); }
        at = On(back, bar);   // a spot that nothing covers
        if (const Node* q = c.ComponentAt(at); q != back) Check(false, "the plate spot shows the Back", (q ? q->name : "nothing") + " at zoom " + std::to_string(c.zoom));
        app().SetSelection({ bar });
        app().opt.solo = false;
        COLORREF shown = PixelAt(c, W(at.x, at.y));
        const Vec2 seen = W(at.x, at.y);
        Shot("solo_off");
        app().opt.solo = true;
        COLORREF hidden = PixelAt(c, W(at.x, at.y));
        app().opt.solo = false;
        COLORREF again = PixelAt(c, W(at.x, at.y));
        for (Node* q : away) q->visible = true;
        char d[96];
        snprintf(d, sizeof d, "at %d,%d (on the canvas %d,%d): %06lX / %06lX / %06lX", (int)at.x, (int)at.y, (int)seen.x, (int)seen.y, (unsigned long)shown, (unsigned long)hidden, (unsigned long)again);
        Check(shown != hidden && shown == again, "Hide others while editing: the rest of the Widget isn't drawn", d);
        app().opt = keep;
    });
}

} // namespace fz::selftest::kit
