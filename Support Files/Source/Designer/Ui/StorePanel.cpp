// The store window (see StorePanel.h).

#include "Core/Clock.h"
#include "Ui/StorePages/StorePages.h"

namespace fz {

// Never destroyed: it would outlive Direct2D and its window at exit (Windows frees it with the process).
StorePanel& Store() { FZ_TRACE(); static StorePanel* s = new StorePanel; return *s; }

StorePanel::StorePanel() : Panel(L"Store", "store", false) { reading_ = true; showHeader_ = false; }

StorePanel::~StorePanel() {
    FZ_TRACE();
    // The one store window lives until the program ends, after Direct2D is shut down: its
    // bitmaps are not released here (Windows frees them with the process).
    bmp_.clear();
}

void StorePanel::Open(HWND owner) {
    FZ_TRACE();
    owner_ = owner;
    if (!hwnd()) {
        Create(owner);
        HWND h = hwnd();
        SetParent(h, nullptr);
        SetWindowLongPtrW(h, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN);
        frame::Apply(h);
        SetWindowLongPtrW(h, GWLP_HWNDPARENT, (LONG_PTR)owner);   // owned: above the Designer, minimises with it
        SetWindowTextW(h, L"Formalize Designer User Content Store");
        RECT o{};
        GetWindowRect(owner, &o);
        float s = Scale();
        int w = (int)(1100 * s), hh = (int)(760 * s);
        SetWindowPos(h, nullptr, o.left + 60, o.top + 60, w, hh, SWP_NOZORDER | SWP_FRAMECHANGED);
        store::pages::SetNotify(h, kWmStore);
    }
    ShowWindow(hwnd(), SW_SHOW);
    SetForegroundWindow(hwnd());
    clock::Keep();
    if (posts_.empty()) posts_ = store::pages::ShippedPosts();
    if (index_.empty()) Reload();
    if (!store::SignedInAs().empty()) LoadAccount();   // (what may be done, the badge, the Inbox's star)
    if (!store::SignedInAs().empty() && store::pages::FirstToday()) {   // a day in the store (it counts for the Verified badge)
        Visited({}, NowIso().substr(0, 10));
    }
    SetTimer(hwnd(), kSendTimer, 60000, nullptr);
    SetTimer(hwnd(), kClockTimer, 1000, nullptr);
    SendWaiting(false);
}

void StorePanel::Reload() {
    FZ_TRACE();
    status_ = "Loading the store\u2026";
    auto entries = std::make_shared<std::vector<store::Entry>>();
    auto posts = std::make_shared<std::vector<store::pages::Post>>();
    auto err = std::make_shared<std::string>();
    auto badge = std::make_shared<std::vector<std::string>>();
    store::pages::Run([entries, posts, err, badge] {
        std::string e2;
        store::pages::FetchPosts(*posts, e2);   // (without the store: the posts this Designer came with)
        store::FetchIndex(*entries, *err, nullptr, badge.get());
    }, [this, entries, posts, err, badge] {
        index_ = *entries;
        verified_ = *badge;
        posts_ = *posts;
        Visited(store::pages::Adopt(posts_, store::SignedInAs()), "");
        status_ = err->empty() ? std::to_string(index_.size()) + " entries" : *err;
        for (auto& e : index_) FetchPreview(e);
        Invalidate();
    });
    Invalidate();
}

void StorePanel::Go(Page p) {
    FZ_TRACE();
    if (p == Page::Account && page_ != p) { LoadAccount(); SendWaiting(true); }   // (its numbers are always the newest)
    page_ = p;
    scroll_ = 0;
    Invalidate();
}

const store::Entry* StorePanel::Find(const std::string& id) const {
    FZ_TRACE();
    for (auto& e : index_) if (e.id == id) return &e;
    return nullptr;
}

// ------------------------------------------------------------------ previews

void StorePanel::FetchPreview(const store::Entry& e) {
    FZ_TRACE();
    if (e.preview.empty()) return;
    {
        std::lock_guard<std::mutex> l(imgLock_);
        if (png_.count(e.id)) return;
        png_[e.id] = "";   // asked
    }
    std::string id = e.id, url = store::FileUrl(e.preview);
    store::pages::Run([this, id, url] {
        net::Request r;
        r.url = url;
        r.maxBytes = 8 * 1024 * 1024;
        r.retries = 1;
        net::Response res = net::Send(r);
        // only real PNGs
        if (res.Ok() && res.body.size() > 8 && res.body.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0) {
            std::lock_guard<std::mutex> l(imgLock_);
            png_[id] = res.body;
        }
    }, [this] { Invalidate(); });
}

ID2D1Bitmap* StorePanel::Preview(Gfx& g, const std::string& id) {
    FZ_TRACE();
    if (bmpTarget_ != (void*)g.rt()) {   // a new render target: its bitmaps are new too
        for (auto& kv : bmp_) if (kv.second) kv.second->Release();
        bmp_.clear();
        bmpTarget_ = g.rt();
    }
    auto it = bmp_.find(id);
    if (it != bmp_.end()) return it->second;
    std::string png;
    {
        std::lock_guard<std::mutex> l(imgLock_);
        auto p = png_.find(id);
        if (p == png_.end() || p->second.empty()) return nullptr;
        png = p->second;
    }
    ID2D1Bitmap* out = nullptr;
    IWICImagingFactory* f = gfx::Wic();
    IWICStream* st = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* fr = nullptr;
    IWICFormatConverter* cv = nullptr;
    if (f && SUCCEEDED(f->CreateStream(&st)) && SUCCEEDED(st->InitializeFromMemory((BYTE*)png.data(), (DWORD)png.size())) &&
        SUCCEEDED(f->CreateDecoderFromStream(st, nullptr, WICDecodeMetadataCacheOnDemand, &dec)) && SUCCEEDED(dec->GetFrame(0, &fr)) &&
        SUCCEEDED(f->CreateFormatConverter(&cv)) &&
        SUCCEEDED(cv->Initialize(fr, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
        g.rt()->CreateBitmapFromWicBitmap(cv, nullptr, &out);
    if (cv) cv->Release();
    if (fr) fr->Release();
    if (dec) dec->Release();
    if (st) st->Release();
    bmp_[id] = out;
    return out;
}

// ------------------------------------------------------------------ painting

void StorePanel::Paint(Gfx& g, const Rect& c) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(c, t.bg);
    Remember();
    links_.clear();
    Rect body{ c.l, c.t + kTop, c.r, c.b - 22 };
    g.PushClip(body);
    body_ = body;
    Rect r{ body.l + 16, body.t + 12 - scroll_, body.r - 16, body.b };
    switch (page_) {
    case Page::Home: PaintHome(g, r); break;
    case Page::Generated: PaintGenerated(g, r); break;
    case Page::Users: PaintUsers(g, r); break;
    case Page::User: PaintUser(g, r); break;
    case Page::Entry: PaintEntry(g, r); break;
    case Page::MyStuff: PaintMyStuff(g, r); break;
    case Page::Account: PaintAccount(g, r); break;
    case Page::Builder: PaintBuilder(g, r); break;
    }
    g.PopClip();
    // links in rendered text
    for (auto& l : links_) {
        std::string url = l.url;
        ui.Add(l.r, "link:" + url).click = [this, url] { store::safetext::OpenLink(hwnd(), url); };
    }
    PaintTop(g, { c.l, c.t, c.r, c.t + kTop });   // after the page: what is scrolled under it can't be clicked
    // status line
    g.FillRect({ c.l, c.b - 22, c.r, c.b }, t.status);
    g.Text(Widen(status_) + (store::pages::Busy() ? L"   \u2022 working\u2026" : L""), { c.l + 10, c.b - 22, c.r - 10, c.b }, 11.f, t.muted);
    if (loggingIn_) PaintLogin(g, c);
    wheel_.Paint(g);
    // a place walked back to: down to where it was left, once enough of it is there
    if (wantScroll_ >= 0) {
        const double most = std::max(0.0, contentH_ - (c.H() - kTop - 22)), to = std::min(wantScroll_, most);
        if (most >= wantScroll_ || !store::pages::Busy()) wantScroll_ = -1;
        if (std::fabs(to - scroll_) > 0.5) { scroll_ = to; Invalidate(); }
    }
}

// ------------------------------------------------------------------ back and forward

bool StorePanel::Where::Same(const Where& o) const {
    FZ_TRACE();
    return page == o.page && entry == o.entry && user == o.user && tree == o.tree && part == o.part && post == o.post && tab == o.tab;
}

StorePanel::Where StorePanel::Here() const {
    FZ_TRACE();
    Where w;
    w.page = page_;
    w.scroll = scroll_;
    if (page_ == Page::Entry) w.entry = entryId_;
    if (page_ == Page::User) w.user = user_;
    if (page_ == Page::Account) w.tab = accountTab_;
    if (page_ == Page::Home) { w.tree = tree_; w.part = part_; w.post = postId_; }
    return w;
}

void StorePanel::Remember() {
    FZ_TRACE();
    const Where w = Here();
    if (at_ >= 0 && trail_[(size_t)at_].Same(w)) { if (wantScroll_ < 0) trail_[(size_t)at_].scroll = w.scroll; return; }
    trail_.resize((size_t)(at_ + 1));   // somewhere new: what was ahead is gone
    trail_.push_back(w);
    if (trail_.size() > 100) trail_.erase(trail_.begin());
    at_ = (int)trail_.size() - 1;
}

bool StorePanel::Step(int by) {
    FZ_TRACE();
    if (loggingIn_) return false;
    Remember();
    const int to = at_ + by;
    if (to < 0 || to >= (int)trail_.size()) return false;
    if (Editing()) EndEdit(true);
    at_ = to;
    const Where w = trail_[(size_t)to];   // (a copy: opening a page may add to the trail)
    switch (w.page) {
    case Page::Entry: LoadEntry(w.entry); break;
    case Page::User: OpenUser(w.user); break;
    case Page::Account: accountTab_ = w.tab; Go(w.page); break;
    case Page::Home:
        tree_ = w.tree; part_ = w.part;
        Go(w.page);
        if (w.post.empty()) ClosePost(); else OpenPost(w.post);
        break;
    default: Go(w.page); break;
    }
    trail_[(size_t)to].scroll = w.scroll;
    wantScroll_ = w.scroll;
    Invalidate();
    return true;
}

void StorePanel::Scroll(double by) {
    FZ_TRACE();
    const double most = std::max(0.0, contentH_ - (Client().H() - kTop - 22));
    scroll_ = std::clamp(scroll_ + by, 0.0, most);
    wantScroll_ = -1;
    Invalidate();
}

bool StorePanel::Verified(const std::string& login) const { FZ_TRACE(); return std::find(verified_.begin(), verified_.end(), login) != verified_.end(); }

void StorePanel::PaintTop(Gfx& g, const Rect& r) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(r, t.toolbar);
    g.Line({ r.l, r.b - 0.5 }, { r.r, r.b - 0.5 }, t.border);
    double x = r.l + 10;
    // back and forward, also on Mouse Button 4 and 5
    for (int by : { -1, 1 }) {
        const Rect b{ x, r.t + 8, x + 28, r.b - 8 };
        const bool can = by < 0 ? at_ > 0 : at_ + 1 < (int)trail_.size();
        ui.Button(g, b, by < 0 ? L"\u2190" : L"\u2192", [this, by] { Step(by); }, false, can, by < 0 ? L"Back (Mouse Button 4, or Alt and the left arrow)" : L"Forward (Mouse Button 5, or Alt and the right arrow)");
        x += 32;
    }
    x += 6;
    auto tab = [&](const wchar_t* label, Page p, bool on) {
        double w = g.TextWidth(label, 13.f, true) + 26;
        Rect b{ x, r.t + 8, x + w, r.b - 8 };
        ui.Button(g, b, label, [this, p] { Go(p); }, on);
        x += w + 6;
    };
    tab(L"Home", Page::Home, page_ == Page::Home);
    tab(L"Generated", Page::Generated, page_ == Page::Generated || page_ == Page::Entry);
    tab(L"Users", Page::Users, page_ == Page::Users || page_ == Page::User);
    tab(L"UI Builder", Page::Builder, page_ == Page::Builder);
    // right side: My Stuff, then Login / Register or the user's name
    double rx = r.r - 10;
    auto right = [&](const std::wstring& label, std::function<void()> fn, bool on) {
        double w = g.TextWidth(label, 13.f, true) + 26;
        Rect b{ rx - w, r.t + 8, rx, r.b - 8 };
        ui.Button(g, b, label, fn, on);
        rx -= w + 6;
    };
    std::string me = store::SignedInAs();
    if (me.empty()) {
        right(L"Register", [this] { StartSignIn(); }, false);
        right(L"Login", [this] { StartSignIn(); }, false);
    } else {
        // the avatar: a circle with the first letter (no picture is fetched)
        Rect av{ rx - 30, r.t + 8, rx, r.b - 8 };
        g.FillCircle(av.Center(), 15, t.accent);
        g.Text(Widen(me.substr(0, 1)), av, 14.f, Color{ 1, 1, 1, 1 }, Align::Center, true);
        ui.Add(av, "avatar").click = [this] { Go(Page::Account); };
        rx -= 36;
        right(Widen(me), [this] { Go(Page::Account); }, page_ == Page::Account);
    }
    right(L"My Stuff", [this] { Go(Page::MyStuff); }, page_ == Page::MyStuff);
    clock_.Paint(*this, g, { rx - 240, r.t + 8, rx - 4, r.b - 8 }, me, me_.Get("profile").Get("country").Str());
}

void StorePanel::MouseWheel(Vec2, int delta, int) {
    FZ_TRACE();
    Scroll(-delta / 120.0 * 60);
}

LRESULT StorePanel::Message(UINT m, WPARAM wp, LPARAM lp, bool& handled) {
    FZ_TRACE();
    if (!loggingIn_ && wheel_.Handle(*this, m, wp, lp, [this](double by) { Scroll(by); })) { handled = true; return 0; }
    if (m == WM_XBUTTONDOWN || m == WM_XBUTTONDBLCLK) { Step(GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? -1 : 1); handled = true; return TRUE; }
    if (m == WM_XBUTTONUP) { handled = true; return TRUE; }
    if (m == WM_SYSKEYDOWN && (wp == VK_LEFT || wp == VK_RIGHT)) { Step(wp == VK_LEFT ? -1 : 1); handled = true; return 0; }
    if (m == WM_TIMER && wp == kClockTimer) { if (IsWindowVisible(hwnd()) && clock_.Tick()) Invalidate(); handled = true; return 0; }
    if (m == WM_TIMER && wp == kSendTimer) { SendWaiting(false); handled = true; return 0; }
    if (m == kWmStore) { store::pages::Pump(); Invalidate(); handled = true; return 0; }
    if (m == WM_CLOSE) { wheel_.Stop(*this); ShowWindow(hwnd(), SW_HIDE); handled = true; return 0; }   // kept for next time
    handled = false;
    return 0;
}

// ------------------------------------------------------------------ actions

} // namespace fz
