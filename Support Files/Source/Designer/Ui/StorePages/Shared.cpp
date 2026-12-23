// The Store window: what the pages share.
#include "Ui/StorePages/StorePages.h"

namespace fz {

std::string NowIso() {
    FZ_TRACE();
    std::time_t t = std::time(nullptr);
    std::tm g{};
    gmtime_s(&g, &t);
    char b[32];
    std::strftime(b, sizeof(b), "%Y-%m-%dT%H:%M:%SZ", &g);
    return b;
}

std::wstring When(const std::string& iso) {
    FZ_TRACE();
    if (iso.size() < 16) return Widen(iso);
    return Widen(iso.substr(0, 10) + " " + iso.substr(11, 5));
}

std::wstring Bytes(double b) {
    FZ_TRACE();
    wchar_t s[32];
    if (b >= 1024 * 1024) swprintf(s, 32, L"%.1f MB", b / (1024 * 1024));
    else swprintf(s, 32, L"%.0f KB", b / 1024);
    return s;
}

const wchar_t* const kPublic = L"This isn't a messaging app. What you write here is a public file of the store: anyone can fetch it and read it, at any time.";

double DrawBadge(Gfx& g, double x, double middle, double size) {
    FZ_TRACE();
    const double r = size / 2;
    const Vec2 c{ x + r, middle };
    g.FillCircle(c, r, Color::Rgb(0x2F8FE6));
    const Color white{ 1, 1, 1, 1 };
    g.Line({ c.x - r * 0.45, c.y + r * 0.02 }, { c.x - r * 0.10, c.y + r * 0.40 }, white, (float)(size * 0.14));
    g.Line({ c.x - r * 0.10, c.y + r * 0.40 }, { c.x + r * 0.50, c.y - r * 0.36 }, white, (float)(size * 0.14));
    return size;
}

Color Fade(Color c, float a) { FZ_TRACE(); c.a *= a; return c; }

std::wstring Lower(std::wstring s) { FZ_TRACE(); for (auto& ch : s) ch = (wchar_t)towlower(ch); return s; }

void QueueAndSend(StorePanel* p, store::OutboxItem item, const std::string& done) {
    FZ_TRACE();
    store::Queue(item);
    auto log = std::make_shared<std::string>();
    store::pages::Run([log] { store::SendDue(*log); }, [p, log, done] {
        p->status_ = log->empty() ? done : *log;
        while (!p->status_.empty() && p->status_.back() == '\n') p->status_.pop_back();
        p->Invalidate();
    });
}

} // namespace fz
