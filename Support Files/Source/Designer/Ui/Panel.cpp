#include "Ui/Panel.h"
#include "Tools/Modes.h"
#include "Render/Card.h"
#include "Render/FxCard.h"
#include "Render/ShapeGeo.h"
#include "Ui/Theme.h"
#include "Ui/Cursors.h"
#include "Ui/PopupMenu.h"
#include "Core/Trace.h"
#include <algorithm>
#include <windowsx.h>

namespace fz {

static const UINT_PTR kWordsTimer = 0x5E1;   // marking text past the window's edge moves the page
static const wchar_t* kPanelClass = L"FormalizePanel";

static void RegisterPanelClass() {
    FZ_TRACE();
    static bool done = false;
    if (done) return;
    WNDCLASSEXW wc{ sizeof wc };
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = &Panel::Proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kPanelClass;
    wc.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    RegisterClassExW(&wc);
    done = true;
}

Panel::Panel(std::wstring title, std::string section, bool dock)
    : dockable(dock), title_(std::move(title)), section_(std::move(section)) {}

Panel::~Panel() {
    FZ_TRACE();
    DropTarget();
    if (editFont_) DeleteObject(editFont_);
    if (editBrush_) DeleteObject(editBrush_);
    if (hwnd_) DestroyWindow(hwnd_);
}

HWND Panel::Create(HWND parent) {
    FZ_TRACE();
    RegisterPanelClass();
    hwnd_ = CreateWindowExW(0, kPanelClass, title_.c_str(), WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                            0, 0, 100, 100, parent, nullptr, GetModuleHandleW(nullptr), this);
    return hwnd_;
}

void Panel::Invalidate() { if (hwnd_) InvalidateRect(hwnd_, nullptr, FALSE); }

Rect Panel::Client() const {
    FZ_TRACE();
    RECT rc{};
    GetClientRect(hwnd_, &rc);
    return { 0, 0, rc.right / scale_, rc.bottom / scale_ };
}

Rect Panel::Content() const {
    FZ_TRACE();
    Rect c = Client();
    c.t += HeaderHeight();
    return c;
}

Rect Panel::ToScreen(const Rect& r) const {
    FZ_TRACE();
    POINT a{ (LONG)(r.l * scale_), (LONG)(r.t * scale_) }, b{ (LONG)(r.r * scale_), (LONG)(r.b * scale_) };
    ClientToScreen(hwnd_, &a);
    ClientToScreen(hwnd_, &b);
    return { (double)a.x, (double)a.y, (double)b.x, (double)b.y };
}

Vec2 Panel::ScreenToDip(POINT p) const {
    FZ_TRACE();
    ScreenToClient(hwnd_, &p);
    return { p.x / scale_, p.y / scale_ };
}

bool Panel::unpaced = false;

bool Panel::EnsureTarget() {
    FZ_TRACE();
    if (window_ && cardTurn_ != card::Turn()) DropTarget();   // (the card was lost meanwhile)
    if (rt_) return true;
    RECT rc;
    GetClientRect(hwnd_, &rc);
    if (window_ && !window_->Resize((UINT)rc.right, (UINT)rc.bottom, 96.f * scale_)) { delete window_; window_ = nullptr; }
    if (!window_) window_ = card::Window::Make(hwnd_, 96.f * scale_);
    if (window_) {
        cardTurn_ = card::Turn();
        rt_ = window_->Target();
        rt_->AddRef();
        rt_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        KeepRamps(rt_);
        return true;
    }
    ID2D1HwndRenderTarget* onWindow = nullptr;
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties();
    props.dpiX = props.dpiY = 96.f * scale_;
    if (FAILED(gfx::Factory()->CreateHwndRenderTarget(props, D2D1::HwndRenderTargetProperties(hwnd_, D2D1::SizeU(rc.right, rc.bottom), unpaced ? D2D1_PRESENT_OPTIONS_IMMEDIATELY : D2D1_PRESENT_OPTIONS_NONE), &onWindow)))
        return false;
    rt_ = onWindow;
    rt_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    KeepRamps(rt_);
    return true;
}

void Panel::LetGo() {
    FZ_TRACE();
    TargetGone();
    DropRamps(rt_);
    SafeRelease(rt_);
}

void Panel::DropTarget() {
    FZ_TRACE();
    LetGo();
    delete window_;
    window_ = nullptr;
}

void Panel::PaintHeader(Gfx& g) {
    FZ_TRACE();
    if (!showHeader_) return;
    const Theme& t = T();
    if (collapsed && dockable && Client().W() < 60) {
        // A collapsed side panel: a narrow strip with an expand button and its title running down.
        Rect all = Client();
        g.FillRect(all, t.header);
        Rect eb{ 4, 4, all.r - 4, 28 };
        if (ui.Hot(eb)) g.FillRound(eb, 4, t.panel2);
        Vec2 c = eb.Center();
        g.Line(c + Vec2(-2, -4), c + Vec2(2, 0), t.text, 1.6f);
        g.Line(c + Vec2(2, 0), c + Vec2(-2, 4), t.text, 1.6f);
        Hit& he = ui.Add(all, "panel.expand");
        he.click = [this] { if (onToggleCollapse) onToggleCollapse(this); };
        he.tip = L"Expands this panel.";
        he.tipTitle = title_;
        D2D1_MATRIX_3X2_F old;
        g.rt()->GetTransform(&old);
        g.rt()->SetTransform(D2D1::Matrix3x2F::Rotation(90.f, D2D1::Point2F(0, 0)) * D2D1::Matrix3x2F::Translation((float)all.r - 6.f, 36.f) * old);
        g.Text(title_, { 0, 0, all.H() - 40, all.r - 12 }, 12.5f, t.text, Align::Left, true);
        g.rt()->SetTransform(old);
        return;
    }
    Rect h{ 0, 0, Client().r, HeaderHeight() };
    g.FillRect(h, t.header);
    g.Line({ 0, h.b - 0.5 }, { h.r, h.b - 0.5 }, t.border);
    Rect right{ h.l, h.t, h.r - 6, h.b };
    if (dockable) {
        Rect dockR{ right.r - 24, 3, right.r, 27 };
        ui.IconButton(g, dockR, floating ? "dock" : "undock", floating ? L"Dock" : L"Undock",
                      [this] { if (onToggleDock) onToggleDock(this); }, false, true,
                      floating ? L"Puts this panel back into the main window." : L"Floats this panel in its own window, which can go on any monitor.");
        right.r -= 26;
        Rect colR{ right.r - 24, 3, right.r, 27 };
        bool hot = ui.Hot(colR);
        if (hot) g.FillRound(colR, 4, t.panel2);
        Vec2 c = colR.Center();
        Color col = hot ? t.text : t.muted;
        if (collapsed) { g.Line(c + Vec2(-4, -2), c + Vec2(0, 2), col, 1.6f); g.Line(c + Vec2(0, 2), c + Vec2(4, -2), col, 1.6f); }
        else { g.Line(c + Vec2(-4, 2), c + Vec2(0, -2), col, 1.6f); g.Line(c + Vec2(0, -2), c + Vec2(4, 2), col, 1.6f); }
        Hit& hc = ui.Add(colR, "panel.collapse");
        hc.click = [this] { if (onToggleCollapse) onToggleCollapse(this); };
        hc.tip = collapsed ? L"Expands this panel." : L"Collapses this panel.";
        hc.tipTitle = collapsed ? L"Expand" : L"Collapse";
        right.r -= 28;
    }
    HeaderExtras(g, right);
    g.Text(title_, { 12, 0, right.r, h.b }, 13.f, t.text, Align::Left, true);
}

void Panel::Render() {
    FZ_TRACE();
    if (!EnsureTarget()) return;
    rt_->BeginDraw();
    {
        Gfx g(rt_);
        ui.Begin();
        words.runs.clear();
        if (readable_ && !collapsed) g.runs = &words.runs;
        g.Clear(T().panel);
        if (!collapsed || !showHeader_) {
            Rect c = Content();
            g.PushClip(c);
            Paint(g, c);
            g.PopClip();
        }
        PaintHeader(g);
        g.runs = nullptr;
        words.Paint(g);
    }
    const HRESULT drawn = rt_->EndDraw();
    fxr::oncard::FrameDone();
    bool gone = drawn == (HRESULT)D2DERR_RECREATE_TARGET;
    if (window_ && ((FAILED(drawn) && !gone) || !window_->Show(!unpaced))) gone = true;
    if (!gone) return;
    const bool card = window_ != nullptr;
    DropTarget();
    if (!card) return;
    if (card::Device() && FAILED(card::Device()->GetDeviceRemovedReason())) card::Lost();
    Invalidate();   // drawn again on what there is now
}

void Panel::UpdateTooltip(Vec2 p) {
    FZ_TRACE();
    const Hit* h = ui.At(p);
    if (h && !h->tip.empty()) {
        POINT s{ (LONG)(h->r.l * scale_), (LONG)(h->r.b * scale_ + 6) };
        ClientToScreen(hwnd_, &s);
        tooltip::Hover(section_ + "/" + h->id, h->tipTitle, h->tip, s);
        tipId_ = section_ + "/" + h->id;
    } else if (!tipId_.empty()) {
        tooltip::Leave(tipId_);
        tipId_.clear();
    }
}

bool Panel::Words(UINT msg, WPARAM wp, Vec2 p) {
    FZ_TRACE();
    if (!readable_ || collapsed) return false;
    const Hit* h = ui.At(p);
    switch (msg) {
    case WM_LBUTTONDOWN:
        // on something that is dragged (a slider, a number) the drag is its own; on something that is clicked,
        // letting go without having moved is still the click
        if (h && h->drag) words.Clear(); else words.Down(p, !h);
        return false;
    case WM_MOUSEMOVE:
        if (!words.Move(p)) return false;
        ui.Cancel();
        ui.Move(p);
        SetTimer(hwnd_, kWordsTimer, 30, nullptr);
        Invalidate();
        return true;
    case WM_TIMER: {
        if (!words.Marking()) { KillTimer(hwnd_, kWordsTimer); return true; }
        const Rect c = Content();
        const double out = p.y < c.t + 8 ? p.y - c.t - 8 : p.y > c.b - 8 ? p.y - c.b + 8 : 0;
        if (out != 0) {
            MouseWheel({ c.Center().x, c.Center().y }, (int)std::clamp(-out * 3, -120.0, 120.0), 0);
            Invalidate();
            UpdateWindow(hwnd_);
            words.Move(p);
        }
        return true;
    }
    case WM_LBUTTONUP:
        KillTimer(hwnd_, kWordsTimer);
        if (!words.Up()) return false;
        Invalidate();
        return true;
    case WM_LBUTTONDBLCLK:
        if (h || !words.Word(p)) return false;
        Invalidate();
        return true;
    case WM_RBUTTONDOWN:
        if ((h && h->rclick) || (!words.Any() && !words.Over(p))) return false;
        return true;
    case WM_RBUTTONUP:
        if ((h && h->rclick) || (!words.Any() && !words.Over(p))) return false;
        WordsMenu(p);
        return true;
    case WM_KEYDOWN:
        if (CurrentMods() != (int)Mods::Ctrl) return false;
        if (wp == 'C' && words.Any()) { CopyText(hwnd_, words.Text()); return true; }
        if (wp == 'A' && reading_) { words.All(); Invalidate(); return true; }
        return false;
    }
    return false;
}

void Panel::WordsMenu(Vec2 p) {
    FZ_TRACE();
    std::vector<MenuItem> items;
    auto add = [&](const wchar_t* label, const char* value, const wchar_t* hint, bool on) { MenuItem m; m.label = label; m.value = value; m.hint = hint; m.enabled = on; items.push_back(m); };
    const std::wstring piece = words.Piece(p);
    add(L"Copy", "copy", L"Ctrl+C", words.Any());
    add(L"Copy this text", "piece", L"", !piece.empty());
    add(L"Select everything here", "all", reading_ ? L"Ctrl+A" : L"", true);
    std::string picked;
    if (!ShowMenu(hwnd_, ToScreen({ p.x, p.y, p.x + 1, p.y + 1 }), items, picked)) return;
    if (picked == "copy") CopyText(hwnd_, words.Text());
    if (picked == "piece") CopyText(hwnd_, piece);
    if (picked == "all") words.All();
    Invalidate();
}

LRESULT CALLBACK Panel::Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    FZ_TRACE();
    Panel* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = (Panel*)((CREATESTRUCTW*)lp)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)self);
        self->hwnd_ = hwnd;
        self->scale_ = GetDpiForWindow(hwnd) / 96.f;
    } else {
        self = (Panel*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    }
    if (!self) return DefWindowProcW(hwnd, msg, wp, lp);
    return self->Handle(msg, wp, lp);
}

LRESULT Panel::Handle(UINT msg, WPARAM wp, LPARAM lp) {
    FZ_TRACE();
    bool handled = false;
    LRESULT r = Message(msg, wp, lp, handled);
    if (handled) return r;
    auto dip = [&] { return Vec2{ GET_X_LPARAM(lp) / scale_, GET_Y_LPARAM(lp) / scale_ }; };
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(hwnd_, &ps);
        Render();
        EndPaint(hwnd_, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE:
        if (window_) LetGo();   // (its next paint asks for one of the new size)
        else if (rt_) static_cast<ID2D1HwndRenderTarget*>(rt_)->Resize(D2D1::SizeU(LOWORD(lp), HIWORD(lp)));
        Resized();
        Invalidate();
        return 0;
    case WM_DPICHANGED_AFTERPARENT:
    case WM_DPICHANGED:
        scale_ = GetDpiForWindow(hwnd_) / 96.f;
        DropTarget();
        if (msg == WM_DPICHANGED) {
            RECT* s = (RECT*)lp;
            SetWindowPos(hwnd_, nullptr, s->left, s->top, s->right - s->left, s->bottom - s->top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        Invalidate();
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            POINT p; GetCursorPos(&p);
            Vec2 d = ScreenToDip(p);
            HCURSOR c = nullptr;
            const Hit* h = ui.At(d);
            if (h && h->cursor) c = h->cursor;
            if (!c && !h) c = Cursor(d);
            if (!c && !h && readable_ && words.Over(d)) c = cursors::Get(CursorKind::Text);
            SetCursor(c ? c : cursors::Get(CursorKind::Arrow));
            return TRUE;
        }
        break;
    case WM_MOUSEMOVE: {
        Vec2 p = dip();
        if (!tracking_) {
            TRACKMOUSEEVENT tme{ sizeof tme, TME_LEAVE, hwnd_, 0 };
            TrackMouseEvent(&tme);
            tracking_ = true;
        }
        if (Words(msg, wp, p)) return 0;
        bool uiTook = ui.Move(p);
        UpdateTooltip(p);
        if (!uiTook) MouseMove(p, CurrentMods());
        Invalidate();
        return 0;
    }
    case WM_MOUSELEAVE:
        tracking_ = false;
        ui.Leave();
        if (!tipId_.empty()) { tooltip::Leave(tipId_); tipId_.clear(); }
        MouseLeave();
        Invalidate();
        return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: {
        int b = msg == WM_LBUTTONDOWN ? 0 : msg == WM_RBUTTONDOWN ? 1 : 2;
        if (Editing()) EndEdit(true);
        SetFocus(hwnd_);
        SetCapture(hwnd_);
        tooltip::Hide();
        Vec2 p = dip();
        if (Words(msg, wp, p)) return 0;
        if (Locked() && Content().Contains(p)) { modes::May("panels"); return 0; }
        if (!ui.Down(p, b)) MouseDown(p, b, CurrentMods());
        Invalidate();
        return 0;
    }
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: {
        int b = msg == WM_LBUTTONUP ? 0 : msg == WM_RBUTTONUP ? 1 : 2;
        if (GetCapture() == hwnd_ && !(wp & (MK_LBUTTON | MK_RBUTTON | MK_MBUTTON))) ReleaseCapture();
        Vec2 p = dip();
        if (Words(msg, wp, p)) return 0;
        if (Locked() && Content().Contains(p)) { ui.Cancel(); return 0; }
        if (!ui.Up(p, b)) MouseUp(p, b, CurrentMods());
        Invalidate();
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        Vec2 p = dip();
        if (Words(msg, wp, p)) return 0;
        if (Locked() && Content().Contains(p)) return 0;
        if (!ui.Dbl(p)) DoubleClick(p, CurrentMods());
        Invalidate();
        return 0;
    }
    case WM_MOUSEWHEEL: {
        POINT s{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        MouseWheel(ScreenToDip(s), GET_WHEEL_DELTA_WPARAM(wp), CurrentMods());
        Invalidate();
        return 0;
    }
    case WM_TIMER:
        if (wp == kWordsTimer) { Words(msg, wp, ui.Mouse()); return 0; }
        break;
    case WM_KEYDOWN: case WM_SYSKEYDOWN:
        if (Words(msg, wp, {})) return 0;
        if (!Locked() && Key((UINT)wp, CurrentMods(), true)) { Invalidate(); return 0; }
        if (onUnhandledKey && onUnhandledKey((UINT)wp, CurrentMods())) return 0;
        break;
    case WM_KEYUP: case WM_SYSKEYUP:
        if (Key((UINT)wp, CurrentMods(), false)) { Invalidate(); return 0; }
        break;
    case WM_CHAR:
        Char((wchar_t)wp);
        return 0;
    case WM_CAPTURECHANGED:
        return 0;
    case WM_CLOSE:
        if (floating && onToggleDock) { onToggleDock(this); return 0; }
        break;
    case WM_EXITSIZEMOVE:
        if (onMoved) onMoved(this);
        break;
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wp;
        Color c = T().text, b = T().panel2;
        SetTextColor(dc, RGB((int)(c.r * 255), (int)(c.g * 255), (int)(c.b * 255)));
        SetBkColor(dc, RGB((int)(b.r * 255), (int)(b.g * 255), (int)(b.b * 255)));
        if (editBrush_) DeleteObject(editBrush_);
        editBrush_ = CreateSolidBrush(RGB((int)(b.r * 255), (int)(b.g * 255), (int)(b.b * 255)));
        return (LRESULT)editBrush_;
    }
    case WM_COMMAND:
        if ((HWND)lp == edit_ && HIWORD(wp) == EN_KILLFOCUS) { EndEdit(true); return 0; }
        break;
    }
    return DefWindowProcW(hwnd_, msg, wp, lp);
}

// ------------------------------------------------------------- inline edit

LRESULT CALLBACK Panel::EditProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    FZ_TRACE();
    Panel* self = (Panel*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (msg == WM_KEYDOWN) {
        bool multi = (GetWindowLongW(h, GWL_STYLE) & ES_MULTILINE) != 0;
        if (wp == VK_RETURN && (!multi || (GetKeyState(VK_CONTROL) & 0x8000))) { self->EndEdit(true); return 0; }
        if (wp == VK_ESCAPE) { self->EndEdit(false); return 0; }
        if (wp == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; }
    }
    if (msg == WM_CHAR && (wp == VK_RETURN || wp == VK_ESCAPE) && !(GetWindowLongW(h, GWL_STYLE) & ES_MULTILINE)) return 0;
    return CallWindowProcW(self->editOldProc_, h, msg, wp, lp);
}

void Panel::BeginEdit(const Rect& r, const std::wstring& text, std::function<void(const std::wstring&, bool)> done,
                      bool multiline, float fontSize) {
    FZ_TRACE();
    if (edit_) EndEdit(true);
    if (editFont_) DeleteObject(editFont_);
    editFont_ = CreateFontW(-(int)(fontSize * scale_), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    DWORD style = WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT;
    if (multiline) style |= ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL;
    edit_ = CreateWindowExW(0, L"EDIT", text.c_str(), style, (int)((r.l + 3) * scale_), (int)((r.t + 2) * scale_),
                            (int)((r.W() - 6) * scale_), (int)((r.H() - 4) * scale_), hwnd_, nullptr, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(edit_, WM_SETFONT, (WPARAM)editFont_, TRUE);
    SetWindowLongPtrW(edit_, GWLP_USERDATA, (LONG_PTR)this);
    editOldProc_ = (WNDPROC)SetWindowLongPtrW(edit_, GWLP_WNDPROC, (LONG_PTR)&Panel::EditProc);
    editDone_ = std::move(done);
    SetFocus(edit_);
    SendMessageW(edit_, EM_SETSEL, 0, -1);
}

void Panel::EndEdit(bool commit) {
    FZ_TRACE();
    if (!edit_) return;
    HWND e = edit_;
    edit_ = nullptr;
    int n = GetWindowTextLengthW(e);
    std::wstring text(n, L'\0');
    GetWindowTextW(e, text.data(), n + 1);
    auto done = std::move(editDone_);
    editDone_ = nullptr;
    DestroyWindow(e);
    SetFocus(hwnd_);
    if (done) done(text, commit);
    Invalidate();
}

} // namespace fz
