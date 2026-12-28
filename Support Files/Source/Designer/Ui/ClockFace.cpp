#include "Ui/ClockFace.h"
#include "Core/Tls.h"
#include "Core/Clock.h"
#include "Core/Json.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Core/Zones.h"
#include "Ui/Dialogs.h"
#include "Ui/PopupMenu.h"
#include "Ui/Theme.h"

namespace fz {

namespace {
std::wstring File() { FZ_TRACE(); return paths::Support(L"Settings\\clock.json"); }

Json Load() {
    FZ_TRACE();
    std::string s;
    Json j;
    return paths::ReadFile(File(), s) && Json::Parse(s, j) && j.IsObject() ? j : Json::Object();
}

void Save(const Json& j) { FZ_TRACE(); paths::EnsureDir(paths::Support(L"Settings")); paths::WriteFileAtomic(File(), j.Dump(true)); }

Json Person(const Json& all, const std::string& login) { FZ_TRACE(); const Json& p = all.Get("people").Get(login); return p.IsObject() ? p : Json::Object(); }

void Keep(const std::string& login, const Json& person) {
    FZ_TRACE();
    Json all = Load(), people = all.Get("people").IsObject() ? all.Get("people") : Json::Object();
    people.Set(login, person);
    all.Set("people", people);
    Save(all);
}

bool Hours24() { FZ_TRACE(); return Load().Get("hours24").AsBool(true); }

std::wstring East(int s) {   // "UTC+09:00"
    FZ_TRACE();
    wchar_t b[24];
    swprintf(b, 24, L"UTC%c%02d:%02d", s < 0 ? L'-' : L'+', std::abs(s) / 3600, std::abs(s) / 60 % 60);
    return b;
}
} // namespace

std::wstring ClockFace::Text(long long utc, const std::string& zone, bool hours24) {
    FZ_TRACE();
    if (utc < 0) return L"Syncing";
    const long long s = ((utc + zones::Offset(zone, utc)) % 86400 + 86400) % 86400;
    const int h = (int)(s / 3600), m = (int)(s / 60 % 60);
    wchar_t b[24];
    if (hours24) swprintf(b, 24, L"%02d:%02d", h, m);
    else swprintf(b, 24, L"%d:%02d %ls", h % 12 ? h % 12 : 12, m, h < 12 ? L"AM" : L"PM");
    return b;
}

std::string ClockFace::ZoneFor(const std::string& login, const std::string& profileCountry, std::string* country) {
    FZ_TRACE();
    const Json me = Person(Load(), login);
    std::string code = me.Get("country").Str();
    // a country written on the account's page since then wins over what was chosen here before
    if (const std::string said = zones::CountryFrom(profileCountry); !said.empty() && (code.empty() || (profileCountry != me.Get("profile").Str() && said != code))) code = said;
    if (country) *country = code;
    const auto all = zones::Of(code);
    for (auto& z : all) if (z.id == me.Get("zone").Str()) return z.id;
    return all.size() == 1 ? all[0].id : "";
}

double ClockFace::Paint(Panel& p, Gfx& g, const Rect& r, const std::string& login, const std::string& profileCountry) {
    FZ_TRACE();
    const Theme& t = T();
    std::string country;
    zone_ = ZoneFor(login, profileCountry, &country);
    const long long now = clock::Seconds();
    const bool h24 = Hours24();
    shown_ = Text(now, zone_, h24);
    const std::wstring where = now < 0 ? L"" : zone_.empty() ? L"UTC" : zones::NameOf(country);
    const double w = g.TextWidth(shown_, 13.f, true) + (where.empty() ? 0 : g.TextWidth(where, 11.f) + 6) + 20;
    const Rect box{ r.r - w, r.t, r.r, r.b };
    if (p.ui.Hot(box)) g.FillRound(box, 4, t.panel2);
    g.Text(shown_, { box.l + 10, box.t, box.r, box.b }, 13.f, now < 0 ? t.muted : t.text, Align::Left, true);
    if (!where.empty()) g.Text(where, { box.l, box.t + 1, box.r - 10, box.b }, 11.f, t.muted, Align::Right);
    Hit& h = p.ui.Add(box, "clock");
    Panel* owner = &p;
    h.click = [owner] {
        Json all = Load();
        all.Set("hours24", !all.Get("hours24").AsBool(true));
        Save(all);
        owner->Invalidate();
    };
    h.rclick = [this, owner, box, login] { Choose(*owner, box, login); };
    h.tipTitle = L"The store's time";
    if (now < 0) h.tip = tls::Locked() ? std::wstring(tls::kNeeds) : L"Asking GitHub what time it is. This PC's own clock is never used.";
    else {
        bool summer = false;
        const int off = zones::Offset(zone_, now, &summer);
        std::string place = zone_;
        std::replace(place.begin(), place.end(), '_', ' ');
        h.tip = Widen(clock::Iso(now + off).substr(0, 10)) + (zone_.empty() ? L", UTC" : L", " + Widen(place) + L" (" + East(off) + (summer ? L", daylight saving" : L"") + L")") +
                L". It comes from GitHub, not from this PC's clock. Click: " + (h24 ? L"AM/PM" : L"24 hours") + L". Right click: choose your country and time zone.";
    }
    return w;
}

bool ClockFace::Tick() { FZ_TRACE(); return Text(clock::Seconds(), zone_, Hours24()) != shown_; }

void ClockFace::Choose(Panel& p, const Rect& at, const std::string& login) {
    FZ_TRACE();
    Json me = Person(Load(), login);
    std::vector<MenuItem> items{ MenuItem::Header(L"Your country (kept on this PC)") };
    // by first letter; a country with several zones opens them
    const long long now = std::max(0ll, clock::Seconds());
    MenuItem* group = nullptr;
    for (auto& c : zones::Countries()) {
        wchar_t first = (wchar_t)towupper(c.name[0]);
        if (first > L'Z') first = L'A';   // (\u00C5land)
        const std::wstring letter(1, first);
        group = nullptr;
        for (auto& i : items) if (!i.header && i.label == letter) group = &i;
        if (!group) { MenuItem m; m.label = letter; items.push_back(m); group = &items.back(); }
        MenuItem m;
        m.label = c.name;
        m.value = c.code;
        m.checked = c.code == me.Get("country").Str();
        const auto zs = zones::Of(c.code);
        if (zs.size() > 1) for (auto& z : zs) {
            MenuItem s;
            s.label = z.name;
            s.value = c.code + "|" + z.id;
            s.hint = East(zones::Offset(z.id, now));
            s.checked = m.checked && z.id == me.Get("zone").Str();
            m.sub.push_back(s);
        }
        group->sub.push_back(m);
    }
    std::string picked;
    if (!zones::Ready() || !ShowMenu(p.hwnd(), p.ToScreen(at), items, picked) || picked.empty()) return;
    const size_t bar = picked.find('|');
    const std::string code = picked.substr(0, bar);
    const auto zs = zones::Of(code);
    me.Set("country", code);
    me.Set("zone", bar != std::string::npos ? picked.substr(bar + 1) : zs.empty() ? std::string() : zs[0].id);
    me.Set("asked", true);
    Keep(login, me);
    p.Invalidate();
}

void ClockFace::AskOnce(Panel& p, const std::string& login, const std::string& profileCountry) {
    FZ_TRACE();
    if (login.empty() || !zones::Ready() || dialogs::g_testDialog) return;   // (the self-test asks on its own)
    Json me = Person(Load(), login);
    if (!profileCountry.empty() && profileCountry != me.Get("profile").Str()) {   // (what the account's page said when it was last looked at)
        std::string code;
        const std::string zone = ZoneFor(login, profileCountry, &code);
        if (code != me.Get("country").Str()) { me.Set("country", code); me.Set("zone", zone); me.Set("asked", false); }
        me.Set("profile", profileCountry);
        Keep(login, me);
    }
    if (me.Get("asked").AsBool(false) || !ZoneFor(login, profileCountry).empty()) return;
    me.Set("asked", true);
    Keep(login, me);
    const bool many = !me.Get("country").Str().empty();
    if (dialogs::Choose(p.hwnd(), L"Your time", many ? L"Your country has more than one time zone. Which one should the store's clock show? It stays on this PC."
                                                     : L"Which country's time should the store's clock show? It stays on this PC, and you can change it any time with a right click on the clock.",
                        { many ? L"Choose the zone" : L"Choose the country", L"Show UTC" }) != 0) return;
    const Rect c = p.Client();
    Choose(p, { c.r - 260, c.t + 10, c.r - 20, c.t + 40 }, login);
}

} // namespace fz
