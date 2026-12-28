// The Store window: news, guide, wiki and change log.
#include "Ui/StorePages/StorePages.h"

namespace fz {

void StorePanel::PaintHome(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    // the tree stays where it is while the posts scroll: News, Guide, Wiki, Change Log, each with its parts
    Rect tree{ r.l, r.t + scroll_, r.l + 190, r.t + 10000 };
    double y = tree.t;
    auto star = [&](double x, double yy) { g.Text(L"\u2605", { x, yy, x + 16, yy + 20 }, 12.f, t.danger, Align::Left, true); };
    for (auto& tr : store::pages::Trees()) {
        g.Text(Widen(tr), { tree.l, y, tree.r - 20, y + 22 }, 13.f, t.text, Align::Left, true);
        if (store::pages::AnyNew(posts_, tr)) star(tree.r - 20, y);
        y += 24;
        for (auto& pt : store::pages::Parts(tr)) {
            Rect row{ tree.l + 14, y, tree.r, y + 22 };
            bool on = tr == tree_ && pt == part_;
            if (on || ui.Hot(row)) g.FillRound(row, 3, on ? t.selection : t.panel2);
            g.Text(Widen(pt), { row.l + 6, row.t, row.r - 20, row.b }, 12.f, on ? t.text : t.muted);
            if (store::pages::AnyNew(posts_, tr, pt)) star(row.r - 18, row.t);
            std::string a = tr, b = pt;
            ui.Add(row, "tree:" + a + "/" + b).click = [this, a, b] { tree_ = a; part_ = b; ClosePost(); };
            y += 24;
        }
        y += 6;
    }
    // every red star off at once, here and under My Account
    const int stars = Stars();
    const Rect clear{ tree.l, y + 6, tree.r, y + 34 };
    ui.Button(g, clear, L"Clear all stars", [this] { ClearStars(); }, false, stars > 0,
              stars > 0 ? L"Marks every post as read and takes the red stars off your account's lists (" + std::to_wstring(stars) + L" now). News counts for the Verified badge once you open it, not by clearing its star." : L"There is no red star anywhere.");
    y = clear.b + 6;
    g.Line({ tree.r + 10, body_.t }, { tree.r + 10, body_.b }, t.border);
    // the posts of the chosen branch, or the one that is open
    const Rect side{ tree.r + 26, r.t, r.r, r.b };
    double h = 0;
    const auto open = std::find_if(posts_.begin(), posts_.end(), [&](const store::pages::Post& p) { return p.id == postId_; });
    h = open != posts_.end() ? PaintPost(g, side, *open) : PaintPosts(g, side);
    contentH_ = std::max(y - tree.t, h) + 32;
}

int StorePanel::Stars() const {
    FZ_TRACE();
    int n = 0;
    for (auto& p : posts_) n += store::pages::IsNew(p);
    const std::string me = store::SignedInAs();
    if (me.empty()) return n;
    int received = 0;
    for (auto& e : index_) if (e.login == me) received += e.likes;
    return n + ((int)me_.Get("inbox").size() > Seen("inbox")) + ((int)me_.Get("mentions").size() > Seen("mentions")) + (received > Seen("others_likes"));
}

void StorePanel::ClearStars() {
    FZ_TRACE();
    const int n = Stars();
    store::pages::MarkRead(posts_);
    const std::string me = store::SignedInAs();
    if (!me.empty()) {
        int received = 0;
        for (auto& e : index_) if (e.login == me) received += e.likes;
        if (me_.Get("inbox").IsArray()) { SetSeen("inbox", (int)me_.Get("inbox").size()); SetSeen("mentions", (int)me_.Get("mentions").size()); }
        SetSeen("others_likes", received);
    }
    status_ = "Cleared " + std::to_string(n) + (n == 1 ? " star." : " stars.");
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
