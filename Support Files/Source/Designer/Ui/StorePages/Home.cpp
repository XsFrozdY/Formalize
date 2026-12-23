// The Store window: news, guide, wiki and change log.
#include "Ui/StorePages/StorePages.h"

namespace fz {

void StorePanel::PaintHome(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    // the tree: News, Guide, Wiki, Change Log, each split into Designer, Addon, Bridge, Author Projects
    Rect tree{ r.l, r.t, r.l + 220, r.t + 10000 };
    double y = tree.t;
    auto star = [&](double x, double yy) { g.Text(L"\u2605", { x, yy, x + 16, yy + 20 }, 12.f, t.danger, Align::Left, true); };
    for (auto& tr : store::pages::Trees()) {
        g.Text(Widen(tr), { tree.l, y, tree.r - 20, y + 22 }, 13.f, t.text, Align::Left, true);
        if (store::pages::AnyNew(posts_, tr)) star(tree.r - 20, y);
        y += 24;
        for (auto& pt : store::pages::Parts()) {
            Rect row{ tree.l + 14, y, tree.r, y + 22 };
            bool on = tr == tree_ && pt == part_;
            if (on || ui.Hot(row)) g.FillRound(row, 3, on ? t.selection : t.panel2);
            g.Text(Widen(pt), { row.l + 6, row.t, row.r - 20, row.b }, 12.f, on ? t.text : t.muted);
            if (store::pages::AnyNew(posts_, tr, pt)) star(row.r - 18, row.t);
            std::string a = tr, b = pt;
            ui.Add(row, "tree:" + a + "/" + b).click = [this, a, b] { tree_ = a; part_ = b; postId_.clear(); postBlocks_.clear(); Invalidate(); };
            y += 24;
        }
        y += 6;
    }
    // the posts of the chosen branch
    Rect side{ tree.r + 20, r.t, r.r, r.b };
    double py = side.t;
    std::vector<store::pages::Post> list;
    for (auto& p : posts_) if (p.tree == tree_ && p.part == part_) list.push_back(p);
    bool dated = tree_ == "News" || tree_ == "Change Log";
    std::sort(list.begin(), list.end(), [&](const store::pages::Post& a, const store::pages::Post& b) { return dated ? a.time > b.time : a.chapter < b.chapter; });
    if (list.empty()) g.Text(L"No posts here yet.", { side.l, py, side.r, py + 22 }, 13.f, t.muted);
    long long now = (long long)std::time(nullptr);
    for (auto& p : list) {
        Rect row{ side.l, py, side.r, py + 26 };
        bool on = p.id == postId_;
        g.FillRound(row, 4, on ? t.selection : ui.Hot(row) ? t.panel2 : t.panel);
        std::wstring head = dated ? When(p.time) + L"   " : (p.chapter.empty() ? L"" : Widen(p.chapter) + L"   ");
        g.Text(head + Widen(p.title), { row.l + 10, row.t, row.r - 160, row.b }, 12.f, t.text, Align::Left, store::pages::IsNew(p));
        if (store::pages::IsNew(p)) star(row.r - 20, row.t + 3);
        else if (dated) g.Text(store::pages::ReadAgo(p, now), { row.r - 160, row.t, row.r - 10, row.b }, 11.f, on ? t.text : t.muted, Align::Right);
        std::string id = p.id;
        ui.Add(row, "post:" + id).click = [this, id] { OpenPost(id); };
        py += 30;
    }
    if (!postBlocks_.empty()) {
        py += 10;
        g.Line({ side.l, py }, { side.r, py }, t.border);
        py += 12;
        py += store::safetext::Draw(&g, postBlocks_, side.l, py, side.W(), t.text, t.accent, &links_);
    }
    contentH_ = std::max(y, py) - r.t + scroll_ + 20;
}

void StorePanel::OpenPost(const std::string& id) {
    FZ_TRACE();
    postId_ = id;
    for (auto& p : posts_) {
        if (p.id != id) continue;
        auto text = std::make_shared<std::string>();
        auto err = std::make_shared<std::string>();
        store::pages::Post post = p;
        store::pages::Run([post, text, err] { store::pages::FetchPostText(post, *text, *err); }, [this, post, text, err, id] {
            if (postId_ != id) return;
            postBlocks_ = store::safetext::Parse(err->empty() ? *text : "The post couldn't be loaded: " + *err);
            if (err->empty()) store::pages::MarkRead(post);
            Invalidate();
        });
    }
    Invalidate();
}

int StorePanel::Seen(const std::string& list) {
    FZ_TRACE();
    std::string s;
    paths::ReadFile(paths::Support(L"Settings\\store_seen.json"), s);
    Json j;
    return Json::Parse(s, j) ? j.Get(list).AsInt() : 0;
}

void StorePanel::SetSeen(const std::string& list, int n) {
    FZ_TRACE();
    std::string s;
    paths::ReadFile(paths::Support(L"Settings\\store_seen.json"), s);
    Json j;
    if (!Json::Parse(s, j) || !j.IsObject()) j = Json::Object();
    if (j.Get(list).AsInt(-1) == n) return;
    j.Set(list, n);
    paths::EnsureDir(paths::Support(L"Settings"));
    paths::WriteFileAtomic(paths::Support(L"Settings\\store_seen.json"), j.Dump(true));
}

} // namespace fz
