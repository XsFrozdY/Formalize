#include "Data/TextTokens.h"
#include "Core/Trace.h"
#include "Data/Catalog.h"
#include "Core/Text.h"
#include <algorithm>

namespace fz {

std::vector<std::string> TokensIn(const std::string& tpl) {
    FZ_TRACE();
    std::vector<std::string> out;
    size_t p = 0;
    while ((p = tpl.find('{', p)) != std::string::npos) {
        size_t e = tpl.find('}', p);
        if (e == std::string::npos) break;
        out.push_back(tpl.substr(p + 1, e - p - 1));
        p = e + 1;
    }
    return out;
}

static std::string Sample(const std::string& id) {
    FZ_TRACE();
    if (StartsWith(id, "setting:")) {
        const CatalogEntry* e = Catalog::Get("setting_keys").Find(id.substr(8));
        if (!e) return "";
        auto spec = Split(e->extra, ';');
        return spec.size() > 1 ? spec[1] : "";
    }
    if (id == "value") return "75";
    if (id == "row.label") return "Player Frame";
    const CatalogEntry* e = Catalog::Get("text_sources").Find(id);
    return e ? e->extra : "";
}

static std::string Label(const std::string& id) {
    FZ_TRACE();
    if (StartsWith(id, "setting:")) {
        const CatalogEntry* e = Catalog::Get("setting_keys").Find(id.substr(8));
        return e ? e->Label() : id;
    }
    if (id == "value") return "Slider Value";
    if (id == "row.label") return "List Row Label";
    const CatalogEntry* e = Catalog::Get("text_sources").Find(id);
    return e ? e->Label() : id;
}

// "uf.party1.name" for the third member shown in Preview -> the sample of uf.party3.name. A raid's frames are
// all "raid<n>": they share the samples of uf.raid, each with a name of its own.
static std::string MemberSample(const std::string& id, int member) {
    FZ_TRACE();
    for (const char* group : { "party", "raid", "boss", "arena" }) {
        const std::string head = std::string("uf.") + group;
        if (!StartsWith(id, head)) continue;
        size_t p = head.size();
        int n = 0;
        while (p < id.size() && id[p] >= '0' && id[p] <= '9') n = n * 10 + (id[p++] - '0');
        if (p >= id.size() || id[p] != '.') break;   // (partypet, raidpet)
        const std::string what = id.substr(p);
        n = std::max(1, n) + member;
        if (std::string(group) == "raid") {
            static const char* names[] = { "Ilyra Moonvale", "Brakka Stonefist", "Thaelis Dawnwhisper", "Durn Ironbeard", "Kael Emberfall", "Mirelle Ashford", "Aileena Falanaar", "Torvik Greymane" };
            return what == ".name" ? names[(n - 1) % 8] : Sample("uf.raid" + what);
        }
        const std::string own = Sample(head + std::to_string(n) + what);
        return own.empty() ? Sample(id) : own;
    }
    return Sample(id);
}

static std::string CutName(const std::string& full, const std::string& fmt) {
    FZ_TRACE();
    // "Last name" is WoW Forever's second (secondary) name.
    size_t sp = full.find(' ');
    if (fmt == "first") return sp == std::string::npos ? full : full.substr(0, sp);
    if (fmt == "last") return sp == std::string::npos ? full : full.substr(sp + 1);
    return full;
}

std::string ExpandText(const std::string& tpl, bool code, const std::string& nameFormat, int member) {
    FZ_TRACE();
    std::string out;
    size_t p = 0;
    for (;;) {
        size_t s = tpl.find('{', p);
        if (s == std::string::npos) { out += tpl.substr(p); break; }
        size_t e = tpl.find('}', s);
        if (e == std::string::npos) { out += tpl.substr(p); break; }
        out += tpl.substr(p, s - p);
        std::string id = tpl.substr(s + 1, e - s - 1);
        if (code) out += "[" + Label(id) + "]";
        else {
            std::string v = MemberSample(id, member);
            if (EndsWith(id, ".name")) v = CutName(v, nameFormat);
            out += v;
        }
        p = e + 1;
    }
    return out;
}

std::vector<std::string> UnknownTokens(const std::string& tpl) {
    FZ_TRACE();
    std::vector<std::string> out;
    for (auto& id : TokensIn(tpl)) {
        if (id == "value" || id == "row.label") continue;
        if (StartsWith(id, "setting:")) { if (!Catalog::Get("setting_keys").Find(id.substr(8))) out.push_back(id); continue; }
        if (!Catalog::Get("text_sources").Find(id)) out.push_back(id);
    }
    return out;
}

} // namespace fz
