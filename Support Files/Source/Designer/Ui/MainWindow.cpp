#include "Ui/MainWindow.h"
#include "Core/Shortcuts.h"
#include "Ui/Tutorial.h"
#include "Ui/StorePanel.h"
#include "App.h"
#include "Core/Paths.h"
#include "Core/Report.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Plugins/PluginHost.h"
#include "Render/ImageOut.h"
#include "Tools/Tool.h"
#include "Ui/Cursors.h"
#include "Ui/Dialogs.h"
#include "Ui/WindowFrame.h"
#include "Ui/GoToId.h"
#include "Ui/Theme.h"
#include <algorithm>
#include <shellapi.h>
#include <windowsx.h>

namespace fz {

namespace {
const wchar_t* kClass = L"FormalizeDesignerMain";
const double kTopH = 56, kStatusH = 26, kSplit = 5, kCollapsedW = 30;
MainWindow* g_main = nullptr;
enum { kTimerPlay = 1, kTimerAutosave = 2, kTimerIdle = 3 };

Json RectJson(const RECT& r) {
    FZ_TRACE();
    Json j = Json::Object();
    j.Set("x", (int)r.left); j.Set("y", (int)r.top); j.Set("w", (int)(r.right - r.left)); j.Set("h", (int)(r.bottom - r.top));
    return j;
}
bool JsonRect(const Json& j, RECT& r) {
    FZ_TRACE();
    if (!j.IsObject()) return false;
    r.left = j.Get("x").AsInt(); r.top = j.Get("y").AsInt();
    r.right = r.left + j.Get("w").AsInt(); r.bottom = r.top + j.Get("h").AsInt();
    return r.right - r.left > 50 && r.bottom - r.top > 30;
}
} // namespace

bool MainWindow::Create(int nCmdShow) {
    FZ_TRACE();
    g_main = this;
    WNDCLASSEXW wc{ sizeof wc };
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = &MainWindow::Proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kClass;
    wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);

    LoadLayout();
    RECT wr;
    bool have = JsonRect(settings::Root().Get("window"), wr) && MonitorFromRect(&wr, MONITOR_DEFAULTTONULL);
    if (!have) {
        RECT work; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        int w = std::min(1600L, work.right - work.left - 80), h = std::min(980L, work.bottom - work.top - 60);
        wr = { work.left + (work.right - work.left - w) / 2, work.top + (work.bottom - work.top - h) / 2, 0, 0 };
        wr.right = wr.left + w; wr.bottom = wr.top + h;
    }
    hwnd_ = CreateWindowExW(WS_EX_ACCEPTFILES, kClass, L"Formalize Designer", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            wr.left, wr.top, wr.right - wr.left, wr.bottom - wr.top, nullptr, nullptr, GetModuleHandleW(nullptr), this);
    frame::Install();
    frame::Apply(hwnd_);
    if (!hwnd_) return false;
    scale_ = GetDpiForWindow(hwnd_) / 96.f;
    app().mainWnd = hwnd_;
    app().canvas = &canvas;

    // The window icon comes from the vector app icon.
    if (HICON big = imageout::SvgToHicon("designer_app", GetSystemMetrics(SM_CXICON))) SendMessageW(hwnd_, WM_SETICON, ICON_BIG, (LPARAM)big);
    if (HICON sm = imageout::SvgToHicon("designer_app", GetSystemMetrics(SM_CXSMICON))) SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, (LPARAM)sm);

    Panel* all[] = { &top, &toolbar, &tree, &canvas, &timeline, &props, &status };
    for (Panel* p : all) {
        p->Create(hwnd_);
        p->onUnhandledKey = [this](UINT vk, int mods) { return Shortcut(vk, mods); };
        if (p->dockable) {
            p->onToggleDock = [this](Panel* q) { if (q->floating) Dock(q); else Float(q); };
            p->onToggleCollapse = [this](Panel* q) { ToggleCollapse(q); };
            p->onMoved = [this](Panel* q) { POINT c; GetCursorPos(&c); PanelMoved(q, c); };
        }
    }
    // The canvas previews the animation at the timeline's playhead (while playing or scrubbed).
    canvas.previewTime = [this](double& ms) { ms = timeline.playhead; return timeline.playing || timeline.playhead > 0; };
    app().playMs = [this] { return timeline.playhead; };
    canvas.onPreview = [this] { timeline.playing = false; timeline.playhead = 0; timeline.Invalidate(); };
    top.onOptions = [this] { props.showOptions = !props.showOptions; RefreshAll(); };
    tutorial::Attach(this);
    top.onStore = [this] { Store().Open(hwnd_); };
    top.optionsShown = [this] { return props.showOptions; };
    app().onRefresh = [this] { RefreshAll(); };
    app().onPicked = [this] { props.ShowSelected(); };
    app().onTitle = [this] { UpdateTitle(); };
    app().onEndEdits = [this](bool keep) {
        for (Panel* p : { (Panel*)&canvas, (Panel*)&tree, (Panel*)&props, (Panel*)&timeline })
            if (p->Editing()) p->EndEdit(keep);
    };
    tooltip::SetEnabled(app().opt.help);

    RestoreFloating();
    bool maxed = settings::Bool("window.max", false);
    ShowWindow(hwnd_, nCmdShow == SW_HIDE ? SW_HIDE : maxed ? SW_SHOWMAXIMIZED : nCmdShow);
    Layout();
    canvas.ResetView();
    UpdateTitle();
    SetTimer(hwnd_, kTimerPlay, 16, nullptr);
    SetTimer(hwnd_, kTimerAutosave, 60000, nullptr);
    SetTimer(hwnd_, kTimerIdle, 1000, nullptr);
    return true;
}

Panel* MainWindow::Dockable(const std::string& s) {
    FZ_TRACE();
    if (s == "toolbar") return &toolbar;
    if (s == "structure") return &tree;
    if (s == "timeline") return &timeline;
    if (s == "properties") return &props;
    return nullptr;
}

void MainWindow::LoadLayout() {
    FZ_TRACE();
    leftW_ = settings::Num("layout.left", 280);
    rightW_ = settings::Num("layout.right", 340);
    timelineH_ = settings::Num("layout.timeline", 180);
    tree.collapsed = settings::Bool("layout.structure.collapsed", false);
    props.collapsed = settings::Bool("layout.properties.collapsed", false);
    timeline.collapsed = settings::Bool("layout.timeline.collapsed", false);
}

void MainWindow::SaveLayout() {
    FZ_TRACE();
    settings::Set("layout.left", leftW_);
    settings::Set("layout.right", rightW_);
    settings::Set("layout.timeline", timelineH_);
    settings::Set("layout.structure.collapsed", tree.collapsed);
    settings::Set("layout.properties.collapsed", props.collapsed);
    settings::Set("layout.timeline.collapsed", timeline.collapsed);
    WINDOWPLACEMENT wp{ sizeof wp };
    GetWindowPlacement(hwnd_, &wp);
    settings::Root().Set("window", RectJson(wp.rcNormalPosition));
    settings::Set("window.max", wp.showCmd == SW_SHOWMAXIMIZED);
    Panel* dockables[] = { &toolbar, &tree, &timeline, &props };
    for (Panel* p : dockables) {
        settings::Set("float." + p->Section() + ".on", p->floating);
        if (p->floating) { RECT fr; GetWindowRect(p->hwnd(), &fr); settings::Root().Set("float." + p->Section(), RectJson(fr)); }
    }
    settings::Save();
}

void MainWindow::Layout() {
    FZ_TRACE();
    if (!hwnd_) return;
    RECT rc;
    GetClientRect(hwnd_, &rc);
    double s = S();
    int W = rc.right, H = rc.bottom;
    int topH = (int)(kTopH * s), statusH = (int)(kStatusH * s), gap = (int)(kSplit * s);
    HDWP dw = BeginDeferWindowPos(8);
    auto place = [&](Panel& p, int x, int y, int w, int h) {
        if (p.floating) return;
        dw = DeferWindowPos(dw, p.hwnd(), nullptr, x, y, std::max(0, w), std::max(0, h), SWP_NOZORDER | SWP_NOACTIVATE);
    };
    place(top, 0, 0, W, topH);
    if (!toolbar.floating) {
        // Between the title (350 DIPs) and Help / Options (94 DIPs from the right), as the top bar draws them.
        int tl = (int)(350 * s), tr = W - (int)(94 * s);
        int need = (int)(toolbar.NeededWidth() * s);
        int w = std::min(tr - tl, need);
        int x = tl + std::max(0, (tr - tl - w) / 2);
        place(toolbar, x, (int)(4 * s), w, topH - (int)(8 * s));
        SetWindowPos(toolbar.hwnd(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    }
    place(status, 0, H - statusH, W, statusH);
    int y0 = topH, y1 = H - statusH;
    int lw = tree.floating ? 0 : (int)((tree.collapsed ? kCollapsedW : leftW_) * s);
    int rw = props.floating ? 0 : (int)((props.collapsed ? kCollapsedW : rightW_) * s);
    int x0 = lw ? lw + gap : 0, x1 = rw ? W - rw - gap : W;
    place(tree, 0, y0, lw, y1 - y0);
    place(props, W - rw, y0, rw, y1 - y0);
    int th = timeline.floating ? 0 : (int)((timeline.collapsed ? 30 : timelineH_) * s);
    int cy1 = th ? y1 - th - gap : y1;
    place(canvas, x0, y0, x1 - x0, cy1 - y0);
    place(timeline, x0, y1 - th, x1 - x0, th);
    EndDeferWindowPos(dw);
    leftR_ = { 0, y0, lw, y1 };
    rightR_ = { W - rw, y0, W, y1 };
    canvasR_ = { x0, y0, x1, cy1 };
    timelineR_ = { x0, y1 - th, x1, y1 };
    InvalidateRect(hwnd_, nullptr, FALSE);
}

int MainWindow::SplitterAt(POINT p) const {
    FZ_TRACE();
    if (p.y < canvasR_.top || p.y > timelineR_.bottom) return 0;
    if (!tree.floating && !tree.collapsed && p.x >= leftR_.right && p.x < canvasR_.left) return 1;
    if (!props.floating && !props.collapsed && p.x >= canvasR_.right && p.x < rightR_.left) return 2;
    if (!timeline.floating && !timeline.collapsed && p.x >= canvasR_.left && p.x < canvasR_.right && p.y >= canvasR_.bottom && p.y < timelineR_.top) return 3;
    return 0;
}

// A floating panel was moved (or resized): remember where; dragged with the pointer onto the
// main window's edge where it lives (Structure left, Properties right, Timeline bottom,
// Toolbar top), it docks back.
void MainWindow::PanelMoved(Panel* q, POINT c) {
    FZ_TRACE();
    if (!q->floating) return;
    RECT mr; GetWindowRect(hwnd_, &mr);
    int edge = (int)(60 * S());
    bool nearEdge = PtInRect(&mr, c) && (
        (q == &tree && c.x < mr.left + edge) || (q == &props && c.x > mr.right - edge) ||
        (q == &timeline && c.y > mr.bottom - edge) || (q == &toolbar && c.y < mr.top + edge));
    RECT fr; GetWindowRect(q->hwnd(), &fr);
    settings::Root().Set("float." + q->Section(), RectJson(fr));
    settings::Save();
    if (nearEdge) Dock(q);
}

// At startup: panels that were floating come back floating, unless their monitor is gone
// (then they stay docked in the main window instead of floating off-screen).
void MainWindow::RestoreFloating() {
    FZ_TRACE();
    Panel* dockables[] = { &toolbar, &tree, &timeline, &props };
    for (Panel* p : dockables) {
        RECT fr;
        if (!p->floating && settings::Bool("float." + p->Section() + ".on", false) && JsonRect(settings::Root().Get("float." + p->Section()), fr) &&
            MonitorFromRect(&fr, MONITOR_DEFAULTTONULL))
            Float(p);
    }
}

void MainWindow::Float(Panel* p) {
    FZ_TRACE();
    HWND h = p->hwnd();
    RECT fr;
    if (!JsonRect(settings::Root().Get("float." + p->Section()), fr) || !MonitorFromRect(&fr, MONITOR_DEFAULTTONULL)) {
        // First time: where it is now, as its own window.
        RECT cur; GetWindowRect(h, &cur);
        int w = std::max(320L, cur.right - cur.left), hh = std::max(200L, cur.bottom - cur.top);
        if (p == &toolbar) hh = (int)(90 * S());
        fr = { cur.left + 30, cur.top + 30, cur.left + 30 + w, cur.top + 30 + hh };
    }
    p->collapsed = false;
    p->floating = true;
    SetParent(h, nullptr);
    SetWindowLongPtrW(h, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE);
    SetWindowLongPtrW(h, GWLP_HWNDPARENT, (LONG_PTR)hwnd_);   // owned: stays above the Designer, minimises with it
    SetWindowTextW(h, (L"Formalize Designer \u2014 " + p->Title()).c_str());
    SetWindowPos(h, nullptr, fr.left, fr.top, fr.right - fr.left, fr.bottom - fr.top, SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    frame::Apply(h);   // its title bar in Formalize's colours
    settings::Set("float." + p->Section() + ".on", true);
    Layout();
    RefreshAll();
}

void MainWindow::Dock(Panel* p) {
    FZ_TRACE();
    HWND h = p->hwnd();
    RECT fr;
    GetWindowRect(h, &fr);
    settings::Root().Set("float." + p->Section(), RectJson(fr));   // set aside for the next undock
    settings::Set("float." + p->Section() + ".on", false);
    p->floating = false;
    SetWindowLongPtrW(h, GWLP_HWNDPARENT, 0);
    SetWindowLongPtrW(h, GWL_STYLE, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
    SetParent(h, hwnd_);
    SetWindowPos(h, nullptr, 0, 0, 10, 10, SWP_NOZORDER | SWP_FRAMECHANGED);
    // Docking restores the panel's default place and size in the main window.
    if (p == &tree) leftW_ = 280;
    if (p == &props) rightW_ = 340;
    if (p == &timeline) timelineH_ = 180;
    SendMessageW(h, WM_DPICHANGED_AFTERPARENT, 0, 0);
    Layout();
    RefreshAll();
}

void MainWindow::ToggleCollapse(Panel* p) {
    FZ_TRACE();
    p->collapsed = !p->collapsed;
    if (p->floating) {
        RECT r; GetWindowRect(p->hwnd(), &r);
        static std::map<Panel*, int> keepH;
        if (p->collapsed) { keepH[p] = r.bottom - r.top; SetWindowPos(p->hwnd(), nullptr, 0, 0, r.right - r.left, (int)(70 * S()), SWP_NOMOVE | SWP_NOZORDER); }
        else SetWindowPos(p->hwnd(), nullptr, 0, 0, r.right - r.left, keepH.count(p) ? keepH[p] : (int)(400 * S()), SWP_NOMOVE | SWP_NOZORDER);
    }
    Layout();
    RefreshAll();
}

void MainWindow::UpdateTitle() {
    FZ_TRACE();
    std::wstring t = L"Formalize Designer \u2014 " + app().ProjectName() + (app().hist.Dirty() ? L" \u25CF" : L"");
    SetWindowTextW(hwnd_, t.c_str());
}

void MainWindow::RefreshAll() {
    FZ_TRACE();
    Panel* all[] = { &top, &toolbar, &tree, &canvas, &timeline, &props, &status };
    for (Panel* p : all) p->Invalidate();
    UpdateTitle();
}

bool MainWindow::Shortcut(UINT vk, int mods) {
    FZ_TRACE();
    App& a = app();
    std::string id = shortcuts::Find(vk, mods);
    if (id.empty() && (vk == VK_ADD || vk == VK_SUBTRACT)) id = shortcuts::Find(vk == VK_ADD ? VK_OEM_PLUS : VK_OEM_MINUS, mods);
    if (id.empty()) return false;
    static const std::pair<const char*, ToolId> tools[] = { { "navigate", ToolId::Navigate }, { "select", ToolId::Select }, { "draw", ToolId::Draw },
                                                            { "text", ToolId::Text }, { "pathing", ToolId::Pathing }, { "stretch", ToolId::Stretch } };
    for (auto& t : tools) if (id == t.first) { if (!a.ActiveTool()->Busy()) a.SetTool(t.second); return true; }
    if (id == "new") a.New();
    else if (id == "save") a.Save();
    else if (id == "saveas") a.SaveAs();
    else if (id == "load") a.LoadDialog();
    else if (id == "undo") a.Undo();
    else if (id == "redo") a.Redo();
    else if (id == "copy") a.Copy();
    else if (id == "paste") {
        POINT p; GetCursorPos(&p);
        if (WindowFromPoint(p) == canvas.hwnd()) a.Paste(true, canvas.ToWorld(canvas.ScreenToDip(p)));
        else a.Paste(false);
    }
    else if (id == "export") dialogs::RunExport(hwnd_);
    else if (id == "goto") gotoid::Run(hwnd_);
    else if (id == "zoomreset") canvas.ResetView();
    else if (id == "zoomin") canvas.ZoomIn();
    else if (id == "zoomout") canvas.ZoomOut();
    else if (id == "help") { a.opt.help = !a.opt.help; tooltip::SetEnabled(a.opt.help); a.opt.Save(); RefreshAll(); }
    else if (id == "delete") { if (a.ActiveTool()->Busy()) return false; a.DeleteSelection(); }
    else return false;
    return true;
}

LRESULT CALLBACK MainWindow::Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    FZ_TRACE();
    MainWindow* self = nullptr;
    if (m == WM_NCCREATE) {
        self = (MainWindow*)((CREATESTRUCTW*)l)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd_ = h;
    } else self = (MainWindow*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!self) return DefWindowProcW(h, m, w, l);
    LRESULT r = 0;
    bool ok = app().Guard("Main window", [&] { r = self->Handle(m, w, l); });
    return ok ? r : DefWindowProcW(h, m, w, l);
}

LRESULT MainWindow::Handle(UINT m, WPARAM w, LPARAM l) {
    FZ_TRACE();
    switch (m) {
    case WM_SIZE: Layout(); return 0;
    case WM_GETMINMAXINFO: { auto* mi = (MINMAXINFO*)l; mi->ptMinTrackSize = { (LONG)(900 * S()), (LONG)(560 * S()) }; return 0; }
    case WM_DPICHANGED: {
        scale_ = HIWORD(w) / 96.f;
        RECT* s = (RECT*)l;
        SetWindowPos(hwnd_, nullptr, s->left, s->top, s->right - s->left, s->bottom - s->top, SWP_NOZORDER | SWP_NOACTIVATE);
        cursors::Reset();
        Layout();
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd_, &ps);
        Color c = T().border;
        HBRUSH b = CreateSolidBrush(RGB((int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255)));
        FillRect(dc, &ps.rcPaint, b);   // the splitter gaps
        DeleteObject(b);
        EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_SETCURSOR: {
        POINT p; GetCursorPos(&p); ScreenToClient(hwnd_, &p);
        int s = SplitterAt(p);
        if (LOWORD(l) == HTCLIENT && s) { SetCursor(LoadCursorW(nullptr, s == 3 ? IDC_SIZENS : IDC_SIZEWE)); return TRUE; }
        break;
    }
    case WM_LBUTTONDOWN: {
        POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
        dragSplit_ = SplitterAt(p);
        if (dragSplit_) {
            SetCapture(hwnd_);
            dragFrom_ = p;
            dragStart_ = dragSplit_ == 1 ? leftW_ : dragSplit_ == 2 ? rightW_ : timelineH_;
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (dragSplit_) {
            POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
            double dx = (p.x - dragFrom_.x) / S(), dy = (p.y - dragFrom_.y) / S();
            if (dragSplit_ == 1) leftW_ = std::clamp(dragStart_ + dx, 160.0, 700.0);
            if (dragSplit_ == 2) rightW_ = std::clamp(dragStart_ - dx, 220.0, 800.0);
            if (dragSplit_ == 3) timelineH_ = std::clamp(dragStart_ - dy, 80.0, 600.0);
            Layout();
        }
        return 0;
    case WM_LBUTTONUP:
        if (dragSplit_) { dragSplit_ = 0; ReleaseCapture(); SaveLayout(); }
        return 0;
    case WM_TIMER:
        if (w == kTimerPlay) {
            timeline.Tick();
            status.Watch();
            // Preview: animations and Effects keep playing, no faster than they can be drawn.
            static ULONGLONG last = 0;
            const ULONGLONG now = GetTickCount64();
            if (now - last >= (ULONGLONG)std::max(30.0, canvas.lastPaintMs * 2) && !timeline.playing) {
                last = now;
                canvas.WatchLive();
                if (canvas.Animates()) canvas.Invalidate();
            }
        }
        if (w == kTimerAutosave && app().hist.Dirty()) app().Autosave();
        if (w == kTimerIdle) plugins::SendEvent("idle", "");
        return 0;
    case WM_DROPFILES: {
        HDROP d = (HDROP)w;
        wchar_t file[MAX_PATH];
        if (DragQueryFileW(d, 0, file, MAX_PATH)) {
            std::wstring f = file;
            if (EndsWith(ToLower(Narrow(f)), ".fpf") && app().ConfirmDiscard()) app().Load(f);
        }
        DragFinish(d);
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(w) != WA_INACTIVE) SetFocus(canvas.hwnd());
        return 0;
    case WM_CLOSE:
        if (!app().ConfirmDiscard()) return 0;
        SaveLayout();
        DestroyWindow(hwnd_);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd_, m, w, l);
}

int MainWindow::Run() {
    FZ_TRACE();
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) {
            // Shortcuts work everywhere except while typing in a text box.
            wchar_t cls[32] = {};
            GetClassNameW(msg.hwnd, cls, 32);
            bool typing = _wcsicmp(cls, L"Edit") == 0;
            int mods = CurrentMods();
            if (!typing && HasMod(mods, Mods::Ctrl) && Shortcut((UINT)msg.wParam, mods)) continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}

} // namespace fz
