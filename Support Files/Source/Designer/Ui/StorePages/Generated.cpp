// The Store window: the entries, by kind.
#include "Ui/StorePages/StorePages.h"

namespace fz {

void StorePanel::PaintGenerated(Gfx& g, Rect r) {
    FZ_TRACE();
    const Theme& t = T();
    // Section, Sort, Search
    Rect sec{ r.l, r.t, r.l + 240, r.t + 26 }, so{ sec.r + 10, r.t, sec.r + 200, r.t + 26 }, se{ so.r + 10, r.t, std::max(so.r + 160, r.r - 110), r.t + 26 };
    ui.Dropdown(g, sec, L"Section", Widen(section_), [this](const Rect& at) {
        std::vector<MenuItem> items;
        for (auto& s : store::pages::SectionChoices()) { MenuItem m; m.label = Widen(s); m.value = s; m.checked = s == section_; items.push_back(m); }
        std::string pick;
        if (ShowMenu(hwnd(), at, items, pick)) { section_ = pick; scroll_ = 0; Invalidate(); }
    });
    ui.Dropdown(g, so, L"Sort", Widen(sort_), [this](const Rect& at) {
        std::vector<MenuItem> items;
        for (auto& s : store::pages::SortChoices()) { MenuItem m; m.label = Widen(s); m.value = s; m.checked = s == sort_; items.push_back(m); }
        std::string pick;
        if (ShowMenu(hwnd(), at, items, pick)) { sort_ = pick; Invalidate(); }
    });
    ui.TextField(g, se, L"Search", search_, [this](const std::wstring& s) { search_ = s; scroll_ = 0; Invalidate(); }, false, L"(type to search)");
    ui.Online().Button(g, { r.r - 100, r.t, r.r, r.t + 26 }, L"Refresh", [this] { Reload(); });
    auto list = store::pages::Browse(index_, section_, sort_, search_, NowIso());
    double y = r.t + 40;
    if (list.empty()) {
        g.Text(index_.empty() ? L"Nothing here yet." : L"No entries match.", { r.l, y, r.r, y + 30 }, 13.f, t.muted);
        contentH_ = 80;
        return;
    }
    const double cw = 230, ch = 240, gap = 14;
    int cols = std::max(1, (int)((r.W() + gap) / (cw + gap)));
    for (size_t i = 0; i < list.size(); ++i) {
        int col = (int)(i % (size_t)cols), row = (int)(i / (size_t)cols);
        Rect cr{ r.l + col * (cw + gap), y + row * (ch + gap), r.l + col * (cw + gap) + cw, y + row * (ch + gap) + ch };
        Card(g, cr, list[i], (int)i + 1);
    }
    contentH_ = 40 + ((list.size() + cols - 1) / cols) * (ch + gap) + 20;
}

void StorePanel::Card(Gfx& g, const Rect& r, const store::Entry& e, int number) {
    FZ_TRACE();
    const Theme& t = T();
    bool hot = ui.Hot(r);
    g.FillRound(r, 6, hot ? t.panel2 : t.panel);
    g.DrawRound(r, 6, hot ? t.accent : t.border);
    Rect pic{ r.l + 8, r.t + 8, r.r - 8, r.t + 8 + (r.W() - 16) * 9 / 16 };
    if (ID2D1Bitmap* b = Preview(g, e.id)) {
        D2D1_SIZE_F s = b->GetSize();
        double k = std::min(pic.W() / s.width, pic.H() / s.height);
        double w = s.width * k, h = s.height * k;
        Rect d{ pic.Center().x - w / 2, pic.Center().y - h / 2, pic.Center().x + w / 2, pic.Center().y + h / 2 };
        g.rt()->DrawBitmap(b, D2D1::RectF((float)d.l, (float)d.t, (float)d.r, (float)d.b));
    } else {
        g.FillRect(pic, t.panel2);
        g.Text(L"No preview", pic, 11.f, t.muted, Align::Center);
    }
    g.Text(L"#" + std::to_wstring(number), { pic.l + 4, pic.t + 2, pic.l + 60, pic.t + 20 }, 11.f, t.text, Align::Left, true);
    double y = pic.b + 6;
    g.Text(Widen(e.name), { r.l + 10, y, r.r - 10, y + 18 }, 13.f, t.text, Align::Left, true);
    {
        const std::wstring by = L"by " + Widen(e.author);
        double x = r.l + 10;
        g.Text(by, { x, y + 18, r.r - 10, y + 34 }, 11.f, t.muted);
        x += g.TextWidth(by, 11.f) + 4;
        if (e.verified) x += DrawBadge(g, x, y + 26, 12) + 2;
        g.Text(L" \u2022 " + Widen(e.section), { x, y + 18, r.r - 10, y + 34 }, 11.f, t.muted);
    }
    g.Text(L"\u2665 " + std::to_wstring(e.likes) + L"   \u2193 " + std::to_wstring(e.downloads) + L"   \u270E " + std::to_wstring(e.comments) +
               L"   views " + std::to_wstring(e.views),
           { r.l + 10, y + 34, r.r - 10, y + 50 }, 11.f, t.muted);
    g.Text(L"Created " + When(e.created) + L"\nUpdated " + When(e.updated), { r.l + 10, y + 50, r.r - 10, y + 80 }, 10.f, t.muted, Align::Left,
           false, false, true);
    std::string id = e.id;
    Hit& h = ui.Add(r, "card:" + id);
    h.click = [this, id] { OpenEntry(id); };
    h.tipTitle = Widen(e.name);
    h.tip = L"Views can't be counted without a server of our own, so they aren't shown.";
}

} // namespace fz
