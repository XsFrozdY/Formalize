// The Store window's posts: the list of a branch, an open post with its pictures, and its "Code": the
// files an update touched, each opening to what is new (white) and what changed (now | before).
#include "Core/Clock.h"
#include "Ui/StorePages/StorePages.h"

namespace fz {

namespace {
const double kLine = 16;
bool Dated(const std::string& tree) { FZ_TRACE(); return tree == "News" || tree == "Change Log"; }
std::string PicKey(const std::string& file) { FZ_TRACE(); return "post:" + file; }
std::wstring FileName(const std::string& path) { FZ_TRACE(); const size_t s = path.rfind('/'); return Widen(s == std::string::npos ? path : path.substr(s + 1)); }
std::string Folder(const std::string& path) { FZ_TRACE(); const size_t s = path.rfind('/'); return s == std::string::npos ? "" : path.substr(0, s); }

// A page with a folded corner and the file's ending on it.
void FileIcon(Gfx& g, const Rect& r, const std::wstring& name, Color edge) {
    FZ_TRACE();
    const Theme& t = T();
    const double fold = 9;
    g.FillRect({ r.l, r.t, r.r - fold, r.b }, t.panel2);
    g.FillRect({ r.r - fold, r.t + fold, r.r, r.b }, t.panel2);
    const Vec2 p[] = { { r.l, r.t }, { r.r - fold, r.t }, { r.r, r.t + fold }, { r.r, r.b }, { r.l, r.b }, { r.l, r.t } };
    for (int i = 0; i < 5; ++i) g.Line(p[i], p[i + 1], edge, 1.4f);
    g.Line({ r.r - fold, r.t }, { r.r - fold, r.t + fold }, edge, 1.4f);
    g.Line({ r.r - fold, r.t + fold }, { r.r, r.t + fold }, edge, 1.4f);
    const size_t dot = name.rfind(L'.');
    g.Text(dot == std::wstring::npos ? L"" : name.substr(dot + 1), { r.l, r.b - 21, r.r, r.b - 5 }, 11.f, edge, Align::Center, true);
}
} // namespace

void StorePanel::ClosePost() {
    FZ_TRACE();
    postId_.clear(); postBlocks_.clear(); postPieces_.clear();
    codeText_.clear(); codeSay_.clear(); codeFiles_.clear(); codeRows_.clear();
    codeOpen_ = false; codeFile_ = -1;
    scroll_ = 0;
    Invalidate();
}

void StorePanel::OpenPost(const std::string& id) {
    FZ_TRACE();
    ClosePost();
    postId_ = id;
    for (auto& p : posts_) {
        if (p.id != id) continue;
        tree_ = p.tree; part_ = p.part;
        auto text = std::make_shared<std::string>();
        auto err = std::make_shared<std::string>();
        store::pages::Post post = p;
        store::pages::Run([post, text, err] { store::pages::FetchPostText(post, *text, *err); }, [this, post, text, err, id] {
            if (postId_ != id) return;
            // A picture stands on a line of its own: ![what it shows](posts/pictures/name.jpg)
            Piece piece;
            std::string words;
            auto flush = [&] { piece.words = store::safetext::Parse(words); words.clear(); if (!piece.words.empty()) postPieces_.push_back(piece); piece = {}; };
            for (std::string line : Split(err->empty() ? *text : "The post couldn't be loaded: " + *err, '\n')) {
                while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
                const size_t mid = line.rfind("](");
                if (line.rfind("![", 0) == 0 && mid != std::string::npos && line.back() == ')') {
                    flush();
                    piece.picture = line.substr(mid + 2, line.size() - mid - 3);
                    piece.caption = Widen(line.substr(2, mid - 2));
                    postPieces_.push_back(piece);
                    piece = {};
                    continue;
                }
                words += line + "\n";
            }
            flush();
            for (auto& x : postPieces_) postBlocks_.insert(postBlocks_.end(), x.words.begin(), x.words.end());
            if (err->empty()) { store::pages::MarkRead(post); ReadPost(post); }
            Invalidate();
        });
    }
    Invalidate();
}

void StorePanel::OpenCode() {
    FZ_TRACE();
    codeOpen_ = !codeOpen_;
    Invalidate();
    if (!codeOpen_ || !codeFiles_.empty()) return;
    for (auto& p : posts_) {
        if (p.id != postId_ || p.code.empty()) continue;
        codeSay_ = "Loading the code\u2026";
        auto text = std::make_shared<std::string>();
        auto err = std::make_shared<std::string>();
        auto files = std::make_shared<std::vector<store::codelog::File>>();
        store::pages::Post post = p;
        store::pages::Run([post, text, err, files] {
            if (store::pages::FetchPostFile(post, post.code, 64u * 1024 * 1024, *text, *err)) *files = store::codelog::Files(*text);
        }, [this, post, text, err, files] {
            if (postId_ != post.id) return;
            codeText_ = std::move(*text);
            codeFiles_ = std::move(*files);
            codeSay_ = err->empty() ? "" : "The code couldn't be loaded: " + *err;
            Invalidate();
        });
    }
}

void StorePanel::OpenCodeFile(int i) {
    FZ_TRACE();
    codeFile_ = i == codeFile_ ? -1 : i;
    codeRows_.clear();
    if (codeFile_ >= 0 && codeFile_ < (int)codeFiles_.size()) codeRows_ = store::codelog::Rows(codeText_, codeFiles_[(size_t)codeFile_]);
    Invalidate();
}

void StorePanel::WantPicture(const store::pages::Post& p, const std::string& file) {
    FZ_TRACE();
    const std::string key = PicKey(file);
    {
        std::lock_guard<std::mutex> l(imgLock_);
        if (png_.count(key)) return;
        png_[key] = "";   // asked
    }
    store::pages::Post post = p;
    store::pages::Run([this, post, file, key] {
        std::string data, err;
        if (!store::pages::FetchPostFile(post, file, 8 * 1024 * 1024, data, err)) return;
        if (data.compare(0, 4, "\x89PNG") != 0 && data.compare(0, 3, "\xFF\xD8\xFF") != 0) return;   // only real pictures
        std::lock_guard<std::mutex> l(imgLock_);
        png_[key] = std::move(data);
    }, [this] { Invalidate(); });
}

// Draws a post's picture into the box's width (or, with fill, over the whole box) and returns its height.
double StorePanel::Picture(Gfx& g, const store::pages::Post& p, const std::string& file, const Rect& box, bool fill) {
    FZ_TRACE();
    const Theme& t = T();
    if (box.b < body_.t - 600 || box.t > body_.b + 600) {   // far off the page: its size is enough once it is known
        auto it = bmp_.find(PicKey(file));
        if (it == bmp_.end() || !it->second) { if (fill) return box.H(); }
    }
    WantPicture(p, file);
    ID2D1Bitmap* b = Preview(g, PicKey(file));
    if (!b) { g.FillRound(box, 6, t.panel2); return box.H(); }
    const D2D1_SIZE_F s = b->GetSize();
    if (fill) {
        const double k = std::max(box.W() / s.width, box.H() / s.height), w = box.W() / k, h = box.H() / k;
        g.rt()->DrawBitmap(b, D2D1::RectF((float)box.l, (float)box.t, (float)box.r, (float)box.b), 1.f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,
                           D2D1::RectF((float)((s.width - w) / 2), (float)((s.height - h) / 2), (float)((s.width + w) / 2), (float)((s.height + h) / 2)));
        g.DrawRect(box, t.border);
        return box.H();
    }
    const double w = std::min(box.W(), (double)s.width), h = w * s.height / s.width;
    const Rect at{ box.l, box.t, box.l + w, box.t + h };
    g.rt()->DrawBitmap(b, D2D1::RectF((float)at.l, (float)at.t, (float)at.r, (float)at.b));
    g.DrawRect(at, t.border);
    return h;
}

constexpr double kBanner = 1200.0 / 340;   // a banner's width to its height

double StorePanel::PaintPosts(Gfx& g, const Rect& r) {
    FZ_TRACE();
    const Theme& t = T();
    double y = r.t;
    std::vector<store::pages::Post> list;
    for (auto& p : posts_) if (p.tree == tree_ && p.part == part_) list.push_back(p);
    const bool dated = Dated(tree_);
    std::sort(list.begin(), list.end(), [&](const store::pages::Post& a, const store::pages::Post& b) { return dated ? a.time > b.time : a.chapter < b.chapter; });
    g.Text(Widen(tree_ + " \u2022 " + part_), { r.l, y, r.r - 160, y + 26 }, 17.f, t.text, Align::Left, true);
    g.Text(std::to_wstring(list.size()) + (list.size() == 1 ? L" post" : L" posts"), { r.r - 160, y, r.r, y + 26 }, 12.f, t.muted, Align::Right);
    y += 36;
    if (list.empty()) { g.Text(L"No posts here yet.", { r.l, y, r.r, y + 22 }, 13.f, t.muted); return y + 30 - r.t; }
    const long long now = clock::SecondsOrPc();
    for (auto& p : list) {
        const bool pic = !p.banner.empty(), fresh = store::pages::IsNew(p);
        const Rect box{ r.l, y, r.r, y + (pic ? 112 : p.summary.empty() ? 36 : 60) };
        y = box.b + 10;
        if (box.b < body_.t || box.t > body_.b) continue;
        g.FillRound(box, 6, ui.Hot(box) ? t.panel2 : t.panel);
        g.DrawRound(box, 6, t.border);
        double x = box.l + 14;
        const double bw = std::min(96 * kBanner, r.W() * 0.42);
        if (pic) { Picture(g, p, p.banner, { box.l + 8, box.t + 8, box.l + 8 + bw, box.b - 8 }, true); x = box.l + bw + 24; }
        const Rect head{ x, box.t + 7, box.r - 130, box.t + 29 };
        g.Text((dated || p.chapter.empty() ? L"" : Widen(p.chapter) + L".  ") + Widen(p.title), head, 13.5f, t.text, Align::Left, true);
        if (dated) g.Text(When(p.time), { x, head.b - 1, box.r - 14, head.b + 16 }, 11.f, t.muted);
        g.Text(fresh ? L"\u2605 New" : store::pages::ReadAgo(p, now), { box.r - 130, head.t, box.r - 14, head.b }, 11.f, fresh ? t.danger : t.muted, Align::Right, fresh);
        if (!p.summary.empty()) {
            const double top = head.b + (dated ? 18 : 2);
            g.Text(Widen(p.summary), { x, top, box.r - 14, box.b - 6 }, 12.f, t.muted, Align::Left, false, false, pic);
        }
        const std::string id = p.id;
        ui.Add(box, "post:" + id).click = [this, id] { OpenPost(id); };
    }
    return y - r.t;
}

double StorePanel::PaintPost(Gfx& g, const Rect& r, const store::pages::Post& p) {
    FZ_TRACE();
    const Theme& t = T();
    double y = r.t;
    ui.Button(g, { r.l, y, r.l + 84, y + 26 }, L"\u2190 Back", [this] { ClosePost(); });
    if (!p.code.empty()) ui.Button(g, { r.r - 110, y, r.r, y + 26 }, codeOpen_ ? L"Hide the code" : L"Code", [this] { OpenCode(); }, codeOpen_);
    y += 38;
    if (!p.banner.empty()) { Picture(g, p, p.banner, { r.l, y, r.r, y + r.W() / kBanner }, true); y += r.W() / kBanner + 14; }
    g.Text(Widen(p.title), { r.l, y, r.r, y + 30 }, 21.f, t.text, Align::Left, true);
    y += 32;
    if (Dated(p.tree)) { g.Text(When(p.time) + L"  \u2022  " + Widen(p.part), { r.l, y, r.r, y + 18 }, 12.f, t.muted); y += 26; }
    if (codeOpen_) y += PaintCode(g, { r.l, y, r.r, y }) + 18;
    if (postPieces_.empty()) { g.Text(L"Loading\u2026", { r.l, y, r.r, y + 22 }, 12.f, t.muted); return y + 30 - r.t; }
    const double wide = std::min(r.W(), 860.0);   // (lines stay readable in a wide window)
    for (auto& x : postPieces_) {
        if (x.picture.empty()) { y += store::safetext::Draw(&g, x.words, r.l, y, wide, t.text, t.accent, &links_) + 6; continue; }
        y += Picture(g, p, x.picture, { r.l, y, r.l + wide, y + 200 }, false) + 4;
        if (!x.caption.empty()) { g.Text(x.caption, { r.l, y, r.l + wide, y + 18 }, 11.f, t.muted); y += 18; }
        y += 12;
    }
    return y - r.t;
}

void StorePanel::ReadPost(const store::pages::Post& p) {
    FZ_TRACE();
    const std::string me = store::SignedInAs();
    if (store::pages::Opened(p, me) && !me.empty()) Visited({ p.id }, "");
}

void StorePanel::Visited(const std::vector<std::string>& posts, const std::string& day) {
    FZ_TRACE();
    if (posts.empty() && day.empty()) return;
    store::OutboxItem o;
    o.kind = "visit";
    o.fields["by"] = store::SignedInAs();
    if (!day.empty()) o.fields["day"] = day;
    for (auto& id : posts) o.fields["posts"] += (o.fields["posts"].empty() ? "" : ",") + id;
    store::pages::Run([o] { store::Queue(o); }, [this, day] { if (!day.empty()) SendWaiting(false); });   // (not here: something may just be going out)
}

void StorePanel::SendWaiting(bool visitsNow) {
    FZ_TRACE();
    if (sending_ || store::SignedInAs().empty()) return;
    sending_ = true;
    store::pages::Run([visitsNow] {
        bool any = false;
        for (auto& o : store::Outbox()) any = any || o.state == "waiting";
        std::string log;
        if (any) store::SendDue(log, visitsNow);   // (what doesn't get through stays, and is tried again)
    }, [this] { sending_ = false; });
}

double StorePanel::PaintCode(Gfx& g, const Rect& r) {
    FZ_TRACE();
    const Theme& t = T();
    double y = r.t;
    const Color green = Color::Rgb(0x7EE08A), red = Color::Rgb(0xFF7B7B), white = Color::Rgb(0xFFFFFF);
    if (codeFiles_.empty()) { g.Text(codeSay_.empty() ? L"No file changed." : Widen(codeSay_), { r.l, y, r.r, y + 22 }, 12.f, t.muted); return 26; }
    int added = 0, removed = 0;
    for (auto& f : codeFiles_) { added += f.added; removed += f.removed; }
    // 1. what the colours say
    const Rect key{ r.l, y, r.r, y + 34 };
    g.FillRound(key, 5, t.panel);
    g.DrawRound(key, 5, t.border);
    g.Text(std::to_wstring(codeFiles_.size()) + (codeFiles_.size() == 1 ? L" file" : L" files") + L"  \u2022  " + std::to_wstring(added) + L" lines in, " + std::to_wstring(removed) + L" out",
           { key.l + 12, key.t, key.l + 300, key.b }, 12.f, t.text, Align::Left, true);
    double kx = key.r - 12;
    for (auto& k : { std::pair<const wchar_t*, Color>{ L"\u25A0 Before", red }, { L"\u25A0 Changed", green }, { L"\u25A0 New", white } }) {
        const double w = g.TextWidth(k.first, 12.f, true) + 16;
        g.Text(k.first, { kx - w, key.t, kx, key.b }, 12.f, k.second, Align::Right, true);
        kx -= w;
    }
    y = key.b + 12;
    // 2. the files, folder by folder; an open one shows its code under its row
    const double cellW = 128, cellH = 92;
    const int cols = std::max(1, (int)(r.W() / cellW));
    for (size_t i = 0; i < codeFiles_.size();) {
        const std::string dir = Folder(codeFiles_[i].path);
        size_t end = i;
        while (end < codeFiles_.size() && Folder(codeFiles_[end].path) == dir) ++end;
        g.Text(Widen(dir), { r.l, y, r.r, y + 20 }, 12.f, t.muted, Align::Left, true);
        g.Line({ r.l, y + 21 }, { r.r, y + 21 }, t.border);
        y += 28;
        for (size_t row = i; row < end; row += (size_t)cols) {
            int open = -1;
            for (size_t k = row; k < std::min(end, row + (size_t)cols); ++k) {
                const auto& f = codeFiles_[k];
                const Rect cell{ r.l + (double)(k - row) * cellW, y, r.l + (double)(k - row + 1) * cellW - 6, y + cellH - 6 };
                const bool on = (int)k == codeFile_;
                if (on) open = (int)k;
                if (cell.b < body_.t || cell.t > body_.b) continue;
                if (on || ui.Hot(cell)) g.FillRound(cell, 5, on ? t.selection : t.panel);
                const std::wstring name = FileName(f.path);
                const Color edge = f.state == "new" ? white : f.state == "gone" ? red : green;
                FileIcon(g, { cell.Center().x - 17, cell.t + 6, cell.Center().x + 17, cell.t + 48 }, name, edge);
                g.Text(name, { cell.l + 3, cell.t + 50, cell.r - 3, cell.t + 67 }, 11.f, on ? white : t.text, Align::Center);
                g.Text(L"+" + std::to_wstring(f.added) + L"  \u2212" + std::to_wstring(f.removed), { cell.l + 3, cell.t + 66, cell.r - 3, cell.b - 2 }, 10.f, on ? white : t.muted, Align::Center);
                const int n = (int)k;
                Hit& h = ui.Add(cell, "code:" + f.path);
                h.click = [this, n] { OpenCodeFile(n); };
                h.tip = Widen(f.path) + (f.state == "new" ? L"\nA new file" : f.state == "gone" ? L"\nTaken out" : L"\nChanged");
            }
            y += cellH;
            if (open < 0) continue;
            // 3. the code: now on the left, before on the right; a line longer than its side goes on below itself
            const Rect box{ r.l, y, r.r, y };
            const double numW = 46, cw = g.CodeWidth(), half = (r.W() - 1) / 2;
            const int fullChars = std::max(20, (int)((r.W() - numW - 14) / cw)), halfChars = std::max(12, (int)((half - numW - 14) / cw));
            auto lines = [&](const std::wstring& s, int chars) { return std::max(1, (int)((s.size() + (size_t)chars - 1) / (size_t)chars)); };
            double all = 30;
            for (auto& c : codeRows_) all += kLine * (c.kind == store::codelog::Row::Changed ? std::max(lines(c.text, halfChars), lines(c.old, halfChars))
                                                     : c.kind == store::codelog::Row::Gone ? lines(c.old, halfChars) : lines(c.text, fullChars));
            const Rect frame{ box.l, y, box.r, y + all + 8 };
            g.FillRound(frame, 4, Color::Rgb(0x14161A));
            g.Text(Widen(codeFiles_[(size_t)open].path), { frame.l + 10, y, frame.r - 90, y + 26 }, 12.f, white, Align::Left, true);
            ui.Button(g, { frame.r - 70, y + 3, frame.r - 6, y + 24 }, L"Close", [this, open] { OpenCodeFile(open); });
            double cy = y + 30;
            auto put = [&](const std::wstring& s, int number, double x, int chars, Color c) {
                if (number && cy + kLine >= body_.t && cy <= body_.b) g.Code(std::to_wstring(number), { x, cy, x + numW - 8, cy + kLine }, Color::Rgb(0x5C6370), true);
                for (int l = 0; l < lines(s, chars); ++l) {
                    const double ly = cy + l * kLine;
                    const std::wstring piece = s.substr(std::min(s.size(), (size_t)(l * chars)), (size_t)chars);
                    const Rect at{ x + numW, ly, x + numW + chars * cw + 6, ly + kLine };
                    if (ly + kLine >= body_.t && ly <= body_.b) g.Code(piece, at, c, false, l > 0);
                    else g.Unseen(piece, at, l > 0);
                }
            };
            for (auto& c : codeRows_) {
                using R = store::codelog::Row;
                const double h = kLine * (c.kind == R::Changed ? std::max(lines(c.text, halfChars), lines(c.old, halfChars)) : c.kind == R::Gone ? lines(c.old, halfChars) : lines(c.text, fullChars));
                {
                    if (c.kind == R::Place) g.Line({ frame.l + 8, cy + kLine / 2 }, { frame.r - 8, cy + kLine / 2 }, Color::Rgb(0x2E333B));
                    else if (c.kind == R::Changed || c.kind == R::Gone) {
                        const double mid = frame.l + half;
                        if (c.now) { g.FillRect({ frame.l + 1, cy, mid, cy + h }, Color{ 0.18f, 0.62f, 0.28f, 0.16f }); put(c.text, c.now, frame.l, halfChars, green); }
                        if (c.was) { g.FillRect({ mid + 1, cy, frame.r - 1, cy + h }, Color{ 0.80f, 0.20f, 0.20f, 0.16f }); put(c.old, c.was, mid, halfChars, red); }
                    } else put(c.text, c.now, frame.l, fullChars, c.kind == R::New ? white : Color::Rgb(0x7D8590));
                }
                cy += h;
            }
            g.DrawRound(frame, 4, t.border);
            y = frame.b + 12;
        }
        i = end;
        y += 6;
    }
    return y - r.t;
}

} // namespace fz
