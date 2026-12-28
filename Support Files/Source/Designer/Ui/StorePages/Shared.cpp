// The Store window: what the pages share.
#include "Core/Clock.h"
#include "Ui/StorePages/StorePages.h"

namespace fz {

std::string NowIso() { FZ_TRACE(); return clock::Iso(clock::SecondsOrPc()); }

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
    g.Icon("verified", { x, middle - size / 2, x + size, middle + size / 2 });   // the Formalize logo as a seal
    return size;
}

double StorePanel::Mark(Gfx& g, const std::string& login, double x, double middle, double size) {
    FZ_TRACE();
    return Verified(login) ? DrawBadge(g, x, middle, size) + 4 : 0;
}

std::wstring StorePanel::Barred(const std::string& kind, const std::map<std::string, std::string>& fields) const {
    FZ_TRACE();
    const std::string right = store::standing::RightOf(kind, fields), me = store::SignedInAs();
    if (right.empty()) return L"";
    if (!clock::Synced()) {
        clock::Retry();
        return L"Not sent: the store's time isn't known yet (no answer from GitHub), so it can't be looked up whether anything is restricted for you. It is being asked again; try once more in a moment.";
    }
    const auto taken = store::standing::Restricted(bans_, me, clock::Utc());
    if ( std::find(taken.begin(), taken.end(), right) == taken.end()) return L"";
    const std::string until = bans_.Get("restricted").Get(me).Get("until").Str();
    return Widen(store::standing::RightName(right)) + L" is restricted for you" + (until.empty() ? L". You can appeal on your Account page." : L" until " + When(until) + L".");
}

Color Fade(Color c, float a) { FZ_TRACE(); c.a *= a; return c; }

std::wstring Lower(std::wstring s) { FZ_TRACE(); for (auto& ch : s) ch = (wchar_t)towlower(ch); return s; }

void QueueAndSend(StorePanel* p, store::OutboxItem item, const std::string& done) {
    FZ_TRACE();
    if (const std::wstring no = p->Barred(item.kind, item.fields); !no.empty()) { p->status_ = Narrow(no); p->Invalidate(); return; }
    store::Queue(item);
    auto log = std::make_shared<std::string>();
    store::pages::Run([log] { store::SendDue(*log); }, [p, log, done] {
        p->status_ = log->empty() ? done : *log;
        while (!p->status_.empty() && p->status_.back() == '\n') p->status_.pop_back();
        p->Invalidate();
    });
}

} // namespace fz
