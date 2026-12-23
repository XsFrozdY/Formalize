// The store window (see StorePanel.h).

#include "Ui/StorePages/StorePages.h"

namespace fz {

// Never destroyed: it would outlive Direct2D and its window at exit (Windows frees it with the process).
StorePanel& Store() { FZ_TRACE(); static StorePanel* s = new StorePanel; return *s; }

StorePanel::StorePanel() : Panel(L"Store", "store", false) { showHeader_ = false; }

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
    if (posts_.empty()) posts_ = store::pages::ShippedPosts();
    if (index_.empty()) Reload();
}

void StorePanel::Reload() {
    FZ_TRACE();
    status_ = "Loading the store\u2026";
    auto entries = std::make_shared<std::vector<store::Entry>>();
    auto posts = std::make_shared<std::vector<store::pages::Post>>();
    auto err = std::make_shared<std::string>();
    store::pages::Run([entries, posts, err] {
        std::string e2;
        store::pages::FetchPosts(*posts, e2);   // (without the store: the posts this Designer came with)
        store::FetchIndex(*entries, *err);
    }, [this, entries, posts, err] {
        index_ = *entries;
        posts_ = *posts;
        status_ = err->empty() ? std::to_string(index_.size()) + " entries" : *err;
        for (auto& e : index_) FetchPreview(e);
        Invalidate();
    });
    Invalidate();
}

void StorePanel::Go(Page p) { FZ_TRACE(); page_ = p; scroll_ = 0; Invalidate(); }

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
}

void StorePanel::PaintTop(Gfx& g, const Rect& r) {
    FZ_TRACE();
    const Theme& t = T();
    g.FillRect(r, t.toolbar);
    g.Line({ r.l, r.b - 0.5 }, { r.r, r.b - 0.5 }, t.border);
    double x = r.l + 10;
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
        ui.Add(av, "avatar").click = [this] { LoadAccount(); Go(Page::Account); };
        rx -= 36;
        right(Widen(me), [this] { LoadAccount(); Go(Page::Account); }, page_ == Page::Account);
    }
    right(L"My Stuff", [this] { Go(Page::MyStuff); }, page_ == Page::MyStuff);
}

void StorePanel::MouseWheel(Vec2, int delta, int) {
    FZ_TRACE();
    Rect c = Client();
    double maxScroll = std::max(0.0, contentH_ - (c.H() - kTop - 22));
    scroll_ = std::clamp(scroll_ - delta / 120.0 * 60, 0.0, maxScroll);
    Invalidate();
}

LRESULT StorePanel::Message(UINT m, WPARAM, LPARAM, bool& handled) {
    FZ_TRACE();
    if (m == kWmStore) { store::pages::Pump(); Invalidate(); handled = true; return 0; }
    if (m == WM_CLOSE) { ShowWindow(hwnd(), SW_HIDE); handled = true; return 0; }   // kept for next time
    handled = false;
    return 0;
}

// ------------------------------------------------------------------ actions

} // namespace fz
