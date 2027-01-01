#include "SelfTest.h"
#include "SelfTestKit.h"
#include "Core/Clock.h"
#include "Core/Trace.h"
#include "App.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Tools/Modes.h"
#include "Plugins/PluginHost.h"
#include "Render/ImageOut.h"
#include "Ui/MainWindow.h"
#include "Ui/GoToId.h"
#include "Ui/Dialogs.h"
#include <fstream>
#include <sstream>
#include <cmath>
#include <dwmapi.h>
#include <cstring>
#include <stdexcept>
#include <functional>
#include <vector>

namespace fz {


namespace selftest {

bool CaptureWindow(HWND h, const std::wstring& pngPath) {
    FZ_TRACE();
    RECT r; GetWindowRect(h, &r);
    int w = r.right - r.left, hh = r.bottom - r.top;
    if (w <= 0 || hh <= 0) return false;
    HDC sdc = GetDC(nullptr);
    HDC mdc = CreateCompatibleDC(sdc);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -hh;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(sdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HGDIOBJ old = SelectObject(mdc, bmp);
    PrintWindow(h, mdc, PW_RENDERFULLCONTENT);
    std::vector<BYTE> px((BYTE*)bits, (BYTE*)bits + (size_t)w * hh * 4);
    for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
    std::vector<BYTE> png;
    bool ok = imageout::EncodePng(w, hh, px, png) &&
              paths::WriteFileAtomic(pngPath, std::string((const char*)png.data(), png.size()));
    SelectObject(mdc, old); DeleteObject(bmp); DeleteDC(mdc); ReleaseDC(nullptr, sdc);
    return ok;
}

namespace kit {

Script S;

void Check(bool ok, const std::string& name, const std::string& detail) {
    FZ_TRACE();
    (ok ? S.passed : S.failed)++;
    S.results += (ok ? "PASS " : "FAIL ") + name + (detail.empty() ? "" : "  (" + detail + ")") + "\n";
}

// The main window's title shows where the self-test is ("Self-test: step 12 of 140 ...").
void SetTitleProgress(const std::wstring& what) {
    SetWindowTextW(S.win->hwnd(), (L"Formalize Designer \u2014 Self-test running: " + what + L" (" +
                                   std::to_wstring(S.passed) + L" passed, " + std::to_wstring(S.failed) + L" failed)").c_str());
}

void Shot(const std::string& name, HWND h) {
    FZ_TRACE();
    HWND target = h ? h : S.win->hwnd();
    RedrawWindow(target, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    DwmFlush();   // the screen shows what was just drawn
    char num[8]; snprintf(num, sizeof num, "%02d_", ++S.shotNo);
    CaptureWindow(h ? h : S.win->hwnd(), paths::Join(S.folder, Widen(num + name + ".png")));
}

int CountNodes() { int n = 0; app().doc.Walk([&](Node*) { ++n; }); return n; }
Node* ByName(const std::string& name) {
    FZ_TRACE();
    Node* f = nullptr;
    app().doc.Walk([&](Node* n) { if (!f && n->name == name) f = n; });
    return f;
}

Node* Plate() {
    FZ_TRACE();
    Node* frame = ByName("Player Frame");
    Node* best = nullptr;
    if (frame) for (auto& c : frame->children) {
        if (c->action || !c->shape || !c->shape->fillOn || !c->Prop("role").empty()) continue;
        if (!best || Bounds(c.get()).W() * Bounds(c.get()).H() > Bounds(best).W() * Bounds(best).H()) best = c.get();
    }
    return best;
}

Vec2 On(Node* n, Node* picked) {
    FZ_TRACE();
    if (!n || !n->shape) return { -1, -1 };
    const Rect b = Bounds(n);
    const CanvasPanel& c = S.win->canvas;
    // the widest free stretch of a row: a drag from its middle stays clear of what lies beside it. Not where a handle
    // is once the thing is picked (its points, path ends, corners, sides and middle), unless there is nowhere else.
    std::vector<Vec2> handles;
    for (const Node* q : { n, picked }) if (q) { const Rect k = Bounds(const_cast<Node*>(q)); for (int i = 0; i < 9; ++i) handles.push_back({ k.l + k.W() * (i % 3) / 2, k.t + k.H() * (i / 3) / 2 }); }
    for (const auto& p : n->shape->points) handles.push_back(p.p);
    if (!n->shape->barPath.empty()) { handles.push_back(n->shape->barPath.front()); handles.push_back(n->shape->barPath.back()); }
    // sure: really inside its shape (a click also takes what is 4 px away), and a pixel to any side still is
    const auto sure = [&](Vec2 p, double px) {
        for (int i = 0; i < 8; ++i) if (c.ComponentAt({ p.x + px / c.zoom * std::cos(i * 0.7853981634), p.y + px / c.zoom * std::sin(i * 0.7853981634) }) != n) return false;
        return true;
    };
    const auto onHandle = [&](Vec2 p) { for (const Vec2& h : handles) if (Dist(h, p) * c.zoom < 9) return true; return false; };
    struct Row { double from, to, y; };
    std::vector<Row> rows;
    for (int y = 1; y < 24; ++y) {
        const double wy = b.t + b.H() * y / 24;
        double from = -1;
        for (int x = 0; x <= 60; ++x) {
            const double wx = b.l + b.W() * x / 60;
            const bool on = x < 60 && c.ComponentAt({ wx, wy }) == n;
            if (on && from < 0) from = wx;
            if (!on && from >= 0) { rows.push_back({ from, wx - b.W() / 60, wy }); from = -1; }
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& p, const Row& q) { return p.to - p.from > q.to - q.from; });
    for (const double clear : { 5.0, 1.5, 0.0 }) for (const Row& r : rows) for (const double k : { 0.5, 0.35, 0.65, 0.2, 0.8 }) {
        const Vec2 p{ r.from + (r.to - r.from) * k, r.y };
        if (!onHandle(p) && sure(p, clear)) return p;
    }
    return rows.empty() ? b.Center() : Vec2{ rows[0].from, rows[0].y };
}

// How many items a thing is, itself and all inside.
int Under(const Node* n) { int k = 1; for (const auto& c : n->children) k += Under(c.get()); return k; }

std::string g_opened;   // the preset as it was opened

// Room where the preset has nothing.
bool Free(double w, double h, Vec2& at) {
    FZ_TRACE();
    const CanvasPanel& c = S.win->canvas;
    const auto& s = app().doc.screen;
    double best = 1e9;
    for (double y = 20; y + h < s.height - 20; y += 20) for (double x = 20; x + w < s.width - 20; x += 20) {
        const double off = std::hypot(x + w / 2 - s.width / 2.0, y + h / 2 - s.height / 2.0);
        if (off < best && c.ComponentsIn({ x, y, x + w, y + h }).empty()) { best = off; at = { x, y }; }
    }
    return best < 1e9;
}

// Mouse in a panel, at panel DIP coordinates.
void Mouse(Panel& p, UINT msg, Vec2 dip, WPARAM keys) {
    FZ_TRACE();
    float s = p.Scale();
    SendMessageW(p.hwnd(), msg, keys, MAKELPARAM((int)std::lround(dip.x * s), (int)std::lround(dip.y * s)));
}
// After every tool action on the canvas: a picture of the whole Designer, in "Tool use\"
// (numbered in order, named by the active tool and what was done), to see what it did.
void ToolShot(Panel& p, const std::string& what) {
    FZ_TRACE();
    if (&p != (Panel*)&S.win->canvas) return;
    HWND h = S.win->hwnd();
    RedrawWindow(h, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    DwmFlush();
    const std::wstring dir = paths::Join(S.folder, L"Tool use");
    paths::EnsureDir(dir);
    char num[8]; snprintf(num, sizeof num, "%03d_", ++S.toolShotNo);
    CaptureWindow(h, paths::Join(dir, Widen(num + std::string(ToolName(app().tool)) + "_" + what + ".png")));
}
void Click(Panel& p, Vec2 dip) {
    FZ_TRACE();
    Mouse(p, WM_MOUSEMOVE, dip);
    Mouse(p, WM_LBUTTONDOWN, dip, MK_LBUTTON);
    Mouse(p, WM_LBUTTONUP, dip);
    ToolShot(p, "click");
}
void Drag(Panel& p, Vec2 a, Vec2 b) {
    FZ_TRACE();
    Mouse(p, WM_MOUSEMOVE, a);
    Mouse(p, WM_LBUTTONDOWN, a, MK_LBUTTON);
    for (int i = 1; i <= 8; ++i) Mouse(p, WM_MOUSEMOVE, a + (b - a) * (i / 8.0), MK_LBUTTON);
    Mouse(p, WM_LBUTTONUP, b);
    ToolShot(p, "drag");
}
Vec2 W(double x, double y) { return S.win->canvas.ToScreen({ x, y }); }   // world -> canvas DIPs
void Key(Panel& p, UINT vk) {
    FZ_TRACE();
    SendMessageW(p.hwnd(), WM_KEYDOWN, vk, 0);
    SendMessageW(p.hwnd(), WM_KEYUP, vk, 0xC0000000);
    char name[32];
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
        snprintf(name, sizeof name, "key_%s%c", (GetKeyState(VK_CONTROL) & 0x8000) ? "Ctrl+" : "", (char)vk);
    else {
        const char* k = vk == VK_RETURN ? "Enter" : vk == VK_DELETE ? "Delete" : vk == VK_ESCAPE ? "Esc" : vk == VK_BACK ? "Backspace" :
                        vk == VK_LEFT ? "Left" : vk == VK_RIGHT ? "Right" : vk == VK_UP ? "Up" : vk == VK_DOWN ? "Down" : nullptr;
        if (k) snprintf(name, sizeof name, "key_%s%s", (GetKeyState(VK_SHIFT) & 0x8000) ? "Shift+" : "", k);
        else snprintf(name, sizeof name, "key_%02X", vk);
    }
    ToolShot(p, name);
}
bool AnswerDialog(Panel& p, const std::wstring& label) {
    FZ_TRACE();
    const std::string want = label.empty() ? "" : "btn:" + Narrow(label) + ":";
    for (const Hit& h : p.ui.Hits()) {
        if (h.id.rfind("btn:", 0) != 0) continue;
        if (!want.empty() && h.id.rfind(want, 0) != 0) continue;
        Click(p, h.r.Center());
        return true;
    }
    return false;
}
Rect Bounds(Node* n) { return n && n->shape ? n->shape->Bounds() : Rect{}; }
void WithKeys(std::initializer_list<int> keys, const std::function<void()>& fn) {
    FZ_TRACE();
    BYTE st[256];
    GetKeyboardState(st);
    BYTE saved[256];
    memcpy(saved, st, sizeof st);
    for (int k : keys) {
        st[k] |= 0x80;
        if (k == VK_SHIFT) st[VK_LSHIFT] |= 0x80;
        if (k == VK_CONTROL) st[VK_LCONTROL] |= 0x80;
        if (k == VK_MENU) st[VK_LMENU] |= 0x80;
    }
    SetKeyboardState(st);
    fn();
    SetKeyboardState(saved);
}

// The installed registry is the user's: the test's fake WoW folders don't stay in it.
std::string g_registryBefore;
bool g_hadRegistry = false;

void Finish() {
    FZ_TRACE();
    if (g_hadRegistry) paths::WriteFileAtomic(paths::Support(L"Settings\\installed.json"), g_registryBefore);
    else DeleteFileW(paths::Support(L"Settings\\installed.json").c_str());
    const std::string tally = std::to_string(S.passed) + " passed, " + std::to_string(S.failed) + " failed";
    S.results += "\n" + tally + "\n";
    paths::WriteFileAtomic(paths::Join(S.folder, L"results.txt"), S.results);
    // End trigger: finished.txt appears last (after results.txt and every picture), the title says so,
    // and the Designer closes straight away.
    SetWindowTextW(S.win->hwnd(), (L"Formalize Designer \u2014 SELF-TEST FINISHED: " + Widen(tally)).c_str());
    paths::WriteFileAtomic(paths::Join(S.folder, L"finished.txt"), "SELF-TEST FINISHED\n" + tally + "\n");
    app().hist.MarkSaved();
    DestroyWindow(S.win->hwnd());
}

void Build() {
    FZ_TRACE();
    MainWindow& w = *S.win;
    auto& st = S.steps;

    {
        // Function IDs (0.7): the build-time list agrees with the running code, and the trail holds this function.
        const std::string me = FZ_FN_ID();
        TraceFrame f{};
        bool listed = trace::Lookup(me, f) && std::string(f.fn) == __func__ && std::string(f.file) == "SelfTest.cpp";
        auto trail = trace::Snapshot();
        bool onTrail = !trail.empty() && me == trail.back().id;
        Check(listed && onTrail, "Function IDs: build list matches the code, and the trail is kept",
              me + " " + (listed ? f.fn : "not listed") + ", " + std::to_string(trace::Known().size()) + " functions");
    }

    {
        // Go to ID (0.7): an element, a Designer function, an addon function and an unknown ID.
        Node* n = nullptr;
        std::wstring e = gotoid::Describe(S.barId, n);
        std::wstring d = gotoid::Describe(std::string("1-") + FZ_FN_ID(), n);
        Node* none = nullptr;
        std::wstring u = gotoid::Describe("3-zzzzzzzz", none);
        std::string fnids;
        std::wstring ad = L"(no FnIds.lua)";
        if (paths::ReadFile(paths::Support(L"Addon\\Formalize_Addon\\FnIds.lua"), fnids)) {
            size_t q = fnids.find("\"B.Update\"");
            size_t idEnd = q == std::string::npos ? q : fnids.rfind('"', q - 3);
            if (idEnd != std::string::npos) ad = gotoid::Describe("3-" + fnids.substr(idEnd - 8, 8), none);
        }
        Node* el = nullptr;
        gotoid::Describe(S.barId, el);
        Check(el && el->name == "Health Bar" && d.find(L"SelfTest.cpp") != std::wstring::npos &&
              ad.find(L"Bindings.lua, lines") != std::wstring::npos && u.find(L"Nothing has the ID") == 0,
              "Go to ID: element, Designer function, addon function, unknown", Narrow(e + L" | " + d + L" | " + ad));
    }

    // The own C library (Core/OldRuntime.cpp) through the text streams: it once crashed on any decimal number.
    st.push_back([] {
        std::ostringstream o;
        o << 1.5 << " " << -2e30 << " " << std::hex << 255;
        std::istringstream in("1.5 -2e30 3");
        double a = 0, b = 0; int c = 0;
        in >> a >> b >> c;
        std::wostringstream w;
        w << 0.25;
        Check(o.str() == "1.5 -2e+30 ff" && a == 1.5 && b == -2e30 && c == 3 && w.str() == L"0.25", "Text streams write and read decimal numbers", o.str());
    });
    st.push_back([&] {
        Shot("loaded");
        Check(CountNodes() > 100 && ByName("Player Frame") && Plate() && !S.barId.empty(), "the preset the tests run on is open: " + Narrow(paths::FileName(S.project)), std::to_string(CountNodes()) + " items");
        app().SetTool(ToolId::Select);
    });
    // Select tool: click picks a shape
    st.push_back([&] {
        Click(w.canvas, W(OnBar().x, OnBar().y));   // on the Health Bar's long straight
        Node* p = app().Primary();
        Check(p && p->name == "Health Bar", "Select: click picks the Health Bar", p ? p->name : "nothing");
        Shot("select_health_bar");
    });
    // Select tool: drag moves, one undo step takes it back
    st.push_back([&] {
        Node* bar = ByName("Health Bar");
        Rect before = Bounds(bar);
        w.canvas.ZoomAt(W(before.Center().x, before.Center().y), 1 / w.canvas.zoom);   // (close enough that its handles aren't all over it)
        const Vec2 from = OnBar();
        Drag(w.canvas, W(from.x, from.y), W(from.x + 40, from.y));
        w.canvas.ResetView();
        Rect after = Bounds(bar);
        Check(std::fabs((after.l - before.l) - 40) < 4.5, "Select: drag moves the selection",
              "dx=" + std::to_string(after.l - before.l));
        app().Undo();
        Rect undone = Bounds(ByName("Health Bar"));
        Check(std::fabs(undone.l - before.l) < 0.01, "Undo takes the move back in one step");
    });
    // Box selection over empty space
    st.push_back([&] {
        Drag(w.canvas, W(1060, 505), W(1, 1079));   // round the whole Circle Straight frame
        Check(app().Selection().size() >= 3, "Select: box selection picks everything inside",
              std::to_string(app().Selection().size()) + " selected");
        Shot("box_selection");
        app().SelectNone();
    });
    // Draw tool: four clicks and a click on the first point make a closed Region
    st.push_back([&] {
        int before = CountNodes();
        app().SetTool(ToolId::Draw);
        Click(w.canvas, W(300, 200));
        Click(w.canvas, W(500, 200));
        Click(w.canvas, W(500, 350));
        Click(w.canvas, W(300, 350));
        Click(w.canvas, W(300, 200));
        int after = CountNodes();
        Node* p = app().Primary();
        Check(after == before + 2 && p && p->parent && p->parent->level == Level::Widget, "Draw: with nothing selected, a new Widget holds the new Visual Component",
              std::to_string(before) + " -> " + std::to_string(after));
        Check(p && p->shape && p->shape->closed && p->shape->points.size() == 4,
              "Draw: clicking the first point closes a Region",
              p && p->shape ? std::to_string(p->shape->points.size()) + " points" : "no shape");
        Shot("draw_region");
        app().Undo();
        Check(CountNodes() == before, "Draw: the whole region is one undo step");
    });
    // Draw tool: Enter ends an open Stroke
    st.push_back([&] {
        int before = CountNodes();
        Click(w.canvas, W(300, 500));
        Click(w.canvas, W(600, 500));
        Key(w.canvas, VK_RETURN);
        Node* p = app().Primary();
        Check(CountNodes() > before && p && p->shape && !p->shape->closed && !p->shape->fillOn,
              "Draw: Enter ends an open Stroke, never filled");
        app().Undo();
        app().SetTool(ToolId::Select);
    });
    // Text tool
    st.push_back([&] {
        int before = CountNodes();
        app().SetTool(ToolId::Text);
        Click(w.canvas, W(300, 450));
        Node* p = app().Primary();
        Check(CountNodes() > before && p && p->Prop("role") == "text", "Text: a click places a Text Component");
        Shot("text_tool");
        app().Undo();
        Check(!w.canvas.Editing(), "Undo closes the open text box");
        app().SetTool(ToolId::Select);
    });
    // Edit / Preview
    st.push_back([&] {
        app().opt.codeMode = true; app().Refresh();
    });
    st.push_back([&] {
        Shot("code_mode");
        app().opt.codeMode = false; app().Refresh();
    });
    st.push_back([&] { app().opt.codeMode = true; app().Refresh(); });   // (the tools below stretch and path)
    // Copy / paste below the original, with a unique name
    st.push_back([&] {
        app().Select(ByName("Health Bar"));
        app().Copy();
        int before = CountNodes();
        app().Paste(false);
        Node* p = app().Primary();
        Check(p && CountNodes() == before + Under(p) && p->name == "Health Bar 2", "Paste: copy gets a unique name",
              p ? p->name : "nothing");
        Check(p && Bounds(p).t > Bounds(ByName("Health Bar")).t, "Paste button: pastes just below the original");
        app().Undo();
        Check(CountNodes() == before, "Undo takes the paste back");
    });
    // Resize by the bottom-right handle, then rotate just outside it
    st.push_back([&] {
        app().SetTool(ToolId::Select);
        app().Select(Plate());
        app().Refresh();
        Rect b = w.canvas.SelectionBounds();
        Vec2 br = w.canvas.ToScreen({ b.r, b.b });
        Drag(w.canvas, br, br + Vec2{ 40, 0 });
        Rect a = Bounds(Plate());
        Check(a.W() > b.W() + 20, "Select: dragging a handle resizes", std::to_string(b.W()) + " -> " + std::to_string(a.W()));
        app().Undo();
        Check(std::fabs(Bounds(Plate()).W() - b.W()) < 0.01, "Undo takes the resize back");
    });
    st.push_back([&] {
        app().Select(Plate());
        app().Refresh();
        Rect b = w.canvas.SelectionBounds();
        Vec2 tr = w.canvas.ToScreen({ b.r, b.t });   // its top right corner (the bottom is at the screen's edge)
        Drag(w.canvas, tr + Vec2{ 12, -12 }, tr + Vec2{ -60, 120 });
        Rect a = Bounds(Plate());
        Check(std::fabs(a.H() - b.H()) > 5 || std::fabs(a.W() - b.W()) > 5, "Select: dragging just outside a corner rotates",
              std::to_string(b.H()) + " -> " + std::to_string(a.H()));
        Shot("rotated");
        app().Undo();
    });
    // Pathing: start and end on the bar's outline make the yellow path
    st.push_back([&] {
        Node* bar = ByName("Health Bar");
        size_t pathBefore = bar && bar->shape ? bar->shape->barPath.size() : 0;
        int startBefore = bar && bar->shape ? bar->shape->pathStart.segment : -1;
        app().Select(bar);
        app().SetTool(ToolId::Pathing);
        // the tips of its two rounded ends (points of the shape)
        const Vec2 tipS = bar->shape->SegmentPoint(bar->shape->pathStart.segment, bar->shape->pathStart.t);
        const Vec2 tipE = bar->shape->SegmentPoint(bar->shape->pathEnd.segment, bar->shape->pathEnd.t);
        Click(w.canvas, W(tipS.x, tipS.y));
        Click(w.canvas, W(tipE.x, tipE.y));
        bar = ByName("Health Bar");
        Check(bar && bar->shape->pathStart.Valid() && bar->shape->pathEnd.Valid() && bar->shape->barPath.size() >= 2,
              "Pathing: two clicks on the outline make the bar path",
              bar ? std::to_string(bar->shape->barPath.size()) + " path points" : "");
        Shot("pathing");
        app().Undo();
        bar = ByName("Health Bar");
        Check(bar && bar->shape->barPath.size() == pathBefore && bar->shape->pathStart.segment == startBefore, "Pathing: one undo step");
        app().SetTool(ToolId::Select);
    });
    // Draw: Esc with one point cancels
    st.push_back([&] {
        app().SelectNone();
        int before = CountNodes();
        app().SetTool(ToolId::Draw);
        Click(w.canvas, W(1200, 1000));
        Key(w.canvas, VK_ESCAPE);
        Check(CountNodes() == before, "Draw: Esc with one point cancels", std::to_string(CountNodes() - before) + " left over");
        app().SetTool(ToolId::Select);
    });
    // Paste at the pointer puts the top-left there
    st.push_back([&] {
        app().Select(Plate());
        app().Copy();
        app().Paste(true, { 100, 100 });
        Rect a = Bounds(app().Primary());
        Check(std::fabs(a.l - 100) < 3 && std::fabs(a.t - 100) < 3, "Paste hotkey: pastes at the pointer (top-left anchor)",
              std::to_string(a.l) + "," + std::to_string(a.t));
        app().Undo();
    });
    // Drag the splitter between Structure and the canvas
    st.push_back([&] {
        RECT l = SelfTestAccess::LeftR(w);
        int x = l.right + 2, y = (l.top + l.bottom) / 2;
        HWND h = w.hwnd();
        SendMessageW(h, WM_MOUSEMOVE, 0, MAKELPARAM(x, y));
        SendMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
        for (int i = 1; i <= 6; ++i) SendMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(x + i * 10, y));
        SendMessageW(h, WM_LBUTTONUP, 0, MAKELPARAM(x + 60, y));
        RECT l2 = SelfTestAccess::LeftR(w);
        Check((l2.right - l2.left) > (l.right - l.left) + 40, "Splitter: dragging resizes Structure",
              std::to_string(l.right - l.left) + " -> " + std::to_string(l2.right - l2.left));
        SendMessageW(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(l2.right + 2, y));
        SendMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(l.right + 2, y));
        SendMessageW(h, WM_LBUTTONUP, 0, MAKELPARAM(l.right + 2, y));
    });
    // Structure: the eye hides an item, one undo step
    st.push_back([&] {
        app().SelectNone(); app().SetTool(ToolId::Select);
        RedrawWindow(w.tree.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Vec2 mid, eye;
        bool found = SelfTestAccess::Row(w.tree, Plate()->name, mid, eye);
        Click(w.tree, eye);
        Node* back = Plate();
        Check(found && back && !back->visible, "Structure: the eye hides an item");
        app().Undo();
        back = Plate();
        Check(back && back->visible, "Structure: hiding is one undo step");
    });
    // Structure: rename with a double-click; names stay unique; Ctrl+Z undoes
    st.push_back([&] {
        RedrawWindow(w.tree.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Vec2 mid, eye;
        SelfTestAccess::Row(w.tree, "Name Text", mid, eye);
        const std::string id = ByName("Name Text")->id;
        float s = w.tree.Scale();
        SendMessageW(w.tree.hwnd(), WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM((int)(mid.x * s), (int)(mid.y * s)));
        HWND e = SelfTestAccess::EditBox(w.tree);
        Check(e != nullptr, "Structure: double-click opens the rename box");
        if (e) {
            SetWindowTextW(e, L"Health Bar");
            SendMessageW(e, WM_KEYDOWN, VK_RETURN, 0);
            SendMessageW(e, WM_CHAR, L'\r', 0);
        }
        Node* p = ByName("Health Bar 2");
        Check(p != nullptr && p->id == id, "Structure: rename keeps names unique (Health Bar 2)");
        app().Undo();
        Check(app().doc.Find(id) && app().doc.Find(id)->name == "Name Text", "Structure: Ctrl+Z undoes a rename");
    });
    // Structure: F2 renames the selected item; Esc cancels
    st.push_back([&] {
        app().Select(Plate());
        SetFocus(w.tree.hwnd());
        Key(w.tree, VK_F2);
        HWND e = SelfTestAccess::EditBox(w.tree);
        Check(e != nullptr, "Structure: F2 opens the rename box");
        if (e) {
            SetWindowTextW(e, L"Changed");
            SendMessageW(e, WM_KEYDOWN, VK_ESCAPE, 0);
            SendMessageW(e, WM_CHAR, 27, 0);
        }
        Check(Plate() && !ByName("Changed"), "Structure: Esc cancels a rename");
    });
    // Structure: drag a row to the upper third of another = before it
    st.push_back([&] {
        RedrawWindow(w.tree.hwnd(), nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
        Vec2 a, b, eye;
        SelfTestAccess::Row(w.tree, "Name Text", a, eye);
        const std::string top = Plate()->name;
        SelfTestAccess::Row(w.tree, top, b, eye);
        SelfTestAccess::Row(w.tree, "Name Text", a, eye);   // (the list may have scrolled)
        SelfTestAccess::Row(w.tree, top, b, eye);
        Node* widget = ByName("Player Frame");
        Drag(w.tree, a, b + Vec2{ 0, -7 });
        widget = ByName("Player Frame");
        std::string first = widget && !widget->children.empty() ? widget->children[0]->name : "";
        Check(first == "Name Text", "Structure: dropping on the upper third puts it before", "first is " + first);
        Shot("tree_drag_drop");
        app().Undo();
        widget = ByName("Player Frame");
        first = widget && !widget->children.empty() ? widget->children[0]->name : "";
        Check(first == top, "Structure: a move is one undo step");
    });
    // Float the Structure panel, then dock it back
    st.push_back([&] {
        SelfTestAccess::Float(w, &w.tree);
        Check(w.tree.floating && GetParent(w.tree.hwnd()) == nullptr && IsWindowVisible(w.tree.hwnd()),
              "Structure floats into its own window");
    });
    st.push_back([&] {
        Shot("structure_floating");
        Shot("structure_floating_window", w.tree.hwnd());
        RECT c; GetClientRect(w.canvas.hwnd(), &c);
        Check(c.left == 0 && (w.canvas.Client().l == 0), "canvas still drawn while Structure floats");
        SelfTestAccess::Dock(w, &w.tree);
        Check(!w.tree.floating && GetParent(w.tree.hwnd()) == w.hwnd(), "Structure docks back");
    });
    // Collapse the right panel and open it again
    st.push_back([&] {
        RECT c0; GetWindowRect(w.canvas.hwnd(), &c0);
        SelfTestAccess::Collapse(w, &w.props);
        RECT c1; GetWindowRect(w.canvas.hwnd(), &c1);
        Check(w.props.collapsed && (c1.right - c1.left) > (c0.right - c0.left),
              "Collapsing Properties gives the canvas the space");
    });
    st.push_back([&] {
        Shot("properties_collapsed");
        SelfTestAccess::Collapse(w, &w.props);
        Check(!w.props.collapsed, "Properties opens again");
    });
    // A Designer plugin (.fdpi) loads and works through the host interface
    st.push_back([&] {
        bool loaded = false;
        for (auto& p : plugins::List()) if (p.name == L"Self-test Plugin" && p.enabled && p.module) loaded = true;
        if (!loaded) { S.results += "SKIP plugin (no selftest.fdpi in Plugins\\Designer)\n"; return; }
        Check(loaded, "Plugin: a .fdpi DLL loads from Plugins\\Designer");
        app().Select(Plate());
        plugins::SendEvent("selftest", "");
        Check(ByName("Renamed By Plugin") != nullptr, "Plugin: changes the design through the host interface");
        app().Undo();
        Check(Plate() != nullptr, "Plugin: its change is one undo step");
        // A plugin that crashes is switched off and reported with its ID; the Designer keeps running.
        int before = CountNodes();
        plugins::SendEvent("selftest.crash", "");
        plugins::Info* me = nullptr;
        for (auto& p : plugins::List()) if (p.name == L"Self-test Plugin") me = &p;
        bool off = me && !me->enabled && me->error.find(L"crashed (0xC0000005)") == 0;
        bool reported = false;
        for (auto& r : report::Recent()) if (r.find("A Designer plugin crashed") != std::string::npos && r.find("Plugin: Self-test Plugin (") != std::string::npos) reported = true;
        plugins::SendEvent("start", "");   // other events still go out
        // A failed action is rolled back to the last good state, reported, and work carries on.
        Node* back = Plate();
        bool rolled = false, actionReported = false;
        if (back) {
            int nodes = CountNodes();
            bool ok = app().Guard("Test action", [&] {
                back->name = "Half Done";
                app().doc.Create(Level::Widget, nullptr, -1, "Half Made");
                throw std::runtime_error("test failure (on purpose)");
            });
            rolled = !ok && Plate() && !ByName("Half Done") && !ByName("Half Made") && CountNodes() == nodes;
            for (auto& r : report::Recent()) if (r.find("\"Test action\" failed and was undone: test failure") != std::string::npos) actionReported = true;
        }
        Check(rolled && actionReported, "Failed action: rolled back through undo, reported, work carries on");
        Check(off && reported && CountNodes() == before, "Plugin: a crash switches only it off, with a report and its ID",
              me ? Narrow(me->error) : "not listed");
        if (me) settings::Set("plugins.off." + Narrow(paths::FileName(me->file)), false);   // (on again for the next run)
        settings::Save();
    });
    // A dialog the steps didn't answer gets its first button, clicked in the Formalize window (never a wait).
    dialogs::g_testDialog = [](Panel& p) { AnswerDialog(p); };
    // FZ_TEST_ONLY=shipped,live,canvas,timeline,effects: only those groups (for trying a change; the full run proves it).
    if (const char* only = std::getenv("FZ_TEST_ONLY")) {
        const std::string which = only;
        if (which.find("base") == std::string::npos) st.clear();   // (the steps above)
        if (which.find("shipped") != std::string::npos) AddShippedSteps();
        if (which.find("live") != std::string::npos) AddLiveSteps();
        if (which.find("canvas") != std::string::npos) AddCanvasSteps();
        if (which.find("timeline") != std::string::npos) AddTimelineSteps();
        if (which.find("tools") != std::string::npos) AddToolSteps();
        if (which.find("words") != std::string::npos) AddWordSteps();
        if (which.find("home") != std::string::npos) AddHomeSteps();
        if (which.find("store") != std::string::npos) AddStoreSteps();
        if (which.find("talk") != std::string::npos) AddTalkSteps();
        if (which.find("clock") != std::string::npos) AddClockSteps();
        if (which.find("modes") != std::string::npos) AddModeSteps();
        if (which.find("pathing") != std::string::npos) AddPathingSteps();
        if (which.find("export") != std::string::npos) AddExportSteps();
        if (which.find("anchors") != std::string::npos) AddAnchorSteps();
        if (which.find("status") != std::string::npos) AddStatusSteps();
        if (which.find("fit") != std::string::npos) AddFitSteps();
        if (which.find("tls") != std::string::npos) AddTlsSteps();
        if (which.find("guides") != std::string::npos) AddGuideSteps();
        if (which.find("actions") != std::string::npos) AddActionSteps();
        if (which.find("suite") != std::string::npos) AddSuiteSteps();
        if (which.find("walk") != std::string::npos) AddWalkSteps();
        if (which.find("stretch") != std::string::npos) AddStretchSteps();
        if (which.find("addon") != std::string::npos) AddAddonCheckSteps();   // (with "export" before it: the checks read its export)
        if (which.find("levels") != std::string::npos) AddLevelSteps();
        if (which.find("project") != std::string::npos) AddProjectSteps();
        if (which.find("options") != std::string::npos) AddOptionsSteps();
        if (which.find("tree") != std::string::npos) AddTreeSteps();
        if (which.find("roles") != std::string::npos) AddRoleSteps();
        if (which.find("panels") != std::string::npos) AddPanelSteps();
        if (which.find("shapes") != std::string::npos) AddShapeSteps();
        if (which.find("front") != std::string::npos) AddFrontSteps();
        if (which.find("effects") != std::string::npos) { AddFxGameSteps(); AddFxCardSteps(); }
        st.push_back([&] { Finish(); });
        return;
    }
    // Every group starts with the preset as it was opened: what one leaves behind mustn't decide how the next one goes.
    const auto left = [](const char* group) {
        S.steps.push_back([group] {
            app().EnterMode(modes::Mode::Edit);
            std::string err;
            Json j;
            const std::string& was = g_opened;
            const std::string now = app().doc.ToJson().Dump();
            if (now != was) {
                size_t i = 0;
                while (i < was.size() && i < now.size() && was[i] == now[i]) ++i;
                const size_t from = i > 160 ? i - 160 : 0;
                std::ofstream(std::filesystem::path(paths::Join(S.folder, L"left_behind.txt")), std::ios::app)
                    << group << ": " << CountNodes() << " of " << S.items << " items\n  was " << was.substr(from, 260) << "\n  now " << now.substr(from, 260) << "\n";
                if (!Json::Parse(was, j) || !app().doc.FromJson(j, err)) Check(false, "the preset can be read again", err);
            }
            app().SelectNone();
            app().hist.Reset();
            app().SetTool(ToolId::Select);
            S.win->canvas.ResetView();
            RECT cr{}; GetClientRect(S.win->canvas.hwnd(), &cr);
            const Options& o = app().opt;
            Node* at = S.win->canvas.ComponentAt(On(Plate()));
            std::ofstream(std::filesystem::path(paths::Join(S.folder, L"left_state.txt")), std::ios::app)
                << group << ": canvas " << cr.right << "x" << cr.bottom << " zoom " << S.win->canvas.zoom << " playhead " << S.win->timeline.playhead << " playing " << S.win->timeline.playing
                << " snap " << o.snapOn << o.snapW << "/" << o.snapTolerance << " solo " << o.solo << " code " << o.codeMode << " fit " << o.fitPage << " guides " << o.guides
                << " options " << S.win->props.showOptions << " live " << S.win->canvas.Previewing() << " plate " << (at ? at->name : "nothing") << "\n";
        });
    };
    if (const char* only = std::getenv("FZ_TEST_TO"); only && std::string(only) == "Tree") {   // (up to the Structure's own steps, in their usual order)
        AddToolSteps(); left("Tool"); AddWalkSteps(); left("Walk"); AddPathingSteps(); left("Pathing"); AddStretchSteps(); left("Stretch"); AddLevelSteps(); left("Level");
        AddProjectSteps(); left("Project"); AddOptionsSteps(); left("Options"); AddTreeSteps(); left("Tree"); AddModeSteps(); left("Mode");
        st.push_back([&] { Finish(); });
        return;
    }
    AddToolSteps(); left("Tool");      // SelfTestTools.cpp
    AddWalkSteps(); left("Walk");      // SelfTestWalk.cpp
    AddPathingSteps(); left("Pathing");   // SelfTestPathing.cpp
    AddStretchSteps(); left("Stretch");   // SelfTestStretch.cpp
    AddLevelSteps(); left("Level");     // SelfTestLevels.cpp
    AddProjectSteps(); left("Project");   // SelfTestProject.cpp
    AddOptionsSteps(); left("Options");   // SelfTestOptions.cpp
    AddTreeSteps(); left("Tree");      // SelfTestTree.cpp
    AddShapeSteps(); left("Shape");     // SelfTestShapes.cpp
    AddPanelSteps(); left("Panel");     // SelfTestPanels.cpp
    AddCanvasSteps(); left("Canvas");    // SelfTestCanvas.cpp
    AddRoleSteps(); left("Role");      // SelfTestRoles.cpp
    AddExportSteps(); left("Export");    // SelfTestExport.cpp
    AddUploadSteps(); left("Upload");    // SelfTestUpload.cpp
    AddLiveSteps(); left("Live");      // SelfTestLive.cpp
    AddHomeSteps(); left("Home");      // SelfTestHome.cpp
    AddWordSteps(); left("Word");      // SelfTestWords.cpp
    AddTimelineSteps(); left("Timeline");  // SelfTestTimeline.cpp
    AddStoreSteps(); left("Store");     // SelfTestStore.cpp
    AddTalkSteps(); left("Talk");      // SelfTestTalk.cpp
    AddClockSteps(); left("Clock");     // SelfTestClock.cpp
    AddModeSteps(); left("Mode");      // SelfTestModes.cpp
    AddAnchorSteps(); left("Anchor");    // SelfTestAnchors.cpp
    AddStatusSteps(); left("Status");    // SelfTestStatus.cpp
    AddFitSteps(); left("Fit");       // SelfTestFit.cpp
    AddTlsSteps(); left("Tls");       // SelfTestTls.cpp
    AddGuideSteps(); left("Guide");     // SelfTestGuides.cpp
    AddActionSteps(); left("Action");    // SelfTestActions.cpp
    AddSuiteSteps(); left("Suite");     // SelfTestSuite.cpp
    AddFrontSteps(); left("Front");     // SelfTestFront.cpp
    AddAdditionSteps(); left("Addition");  // SelfTestAddition.cpp
    AddProofSteps(); left("Proof");     // SelfTestProof.cpp
    AddLogicSteps(); left("Logic");     // SelfTestLogic.cpp
    AddShippedSteps(); left("Shipped");   // SelfTestShipped.cpp
    AddFxGameSteps(); left("FxGame");    // SelfTestFxGame.cpp
    AddFxCardSteps(); left("FxCard");    // SelfTestFxCard.cpp
    AddAddonCheckSteps(); left("AddonCheck"); // SelfTestLevels.cpp
    // Save and load back
    st.push_back([&] {
        std::wstring out = paths::Join(S.folder, L"saved.fpf");
        bool saved = app().SaveTo(out);
        int before = CountNodes();
        bool loaded = saved && app().Load(out);
        Check(saved && loaded && CountNodes() == before, "Save and Load give back the same project");
        Node* bar = ByName("Health Bar");
        Check(bar && bar->id == S.barId, "IDs survive saving");
    });
    st.push_back([&] { Shot("end"); Finish(); });
}

} // namespace kit
using namespace kit;

void Start(MainWindow& win, const std::wstring& folder) {
    FZ_TRACE();
    S.win = &win;
    S.folder = folder;
    DisableProcessWindowsGhosting();   // (some steps are busy for seconds: Windows would put a stand-in in the window's place)
    S.project = app().filePath;
    if (Node* bar = ByName("Health Bar")) S.barId = bar->id;
    S.items = CountNodes();
    g_opened = app().doc.ToJson().Dump();
    // Some presets lay a gloss over the bar: what covers it is hidden, so the steps that click the bar reach it.
    for (int k = 0; k < 8; ++k) {
        const Node* bar = ByName("Health Bar");
        if (!bar || !bar->shape || bar->shape->barPath.empty()) break;
        const auto& line = bar->shape->barPath;
        Node* over = win.canvas.ComponentAt(line[line.size() / 2]);
        if (!over || over == bar) break;
        over->visible = false;
    }
    app().hist.Reset();
    g_hadRegistry = paths::ReadFile(paths::Support(L"Settings\\installed.json"), g_registryBefore);
    report::SetQuiet(true);
    clock::SetForTest((long long)std::time(nullptr));
    paths::EnsureDir(folder);
    Build();
    SetTimer(win.hwnd(), 78, 1200, [](HWND h, UINT, UINT_PTR, DWORD) {
        KillTimer(h, 78);
        SetTimer(h, 79, 350, [](HWND h2, UINT, UINT_PTR, DWORD) {
            if (S.next >= S.steps.size()) { KillTimer(h2, 79); return; }
            auto step = S.steps[S.next++];
            SetTitleProgress(L"step " + std::to_wstring(S.next) + L" of " + std::to_wstring(S.steps.size()));
            step();
        });
    });
}

} // namespace selftest
} // namespace fz
