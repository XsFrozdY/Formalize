// The addon export. The catalogues the exporter checks bar and text sources against.
#include "Parts.h"

namespace sx {

static void LoadCatalogueFile(const std::wstring& path, std::map<std::wstring, CatalogueEntry>& out) {
    FZ_TRACE();
    std::string bytes;
    if (!ReadWholeFile(path, bytes, 8ull * 1024 * 1024)) return;
    std::wstring text = FromUtf8(bytes);
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find(L'\n', pos);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = text.substr(pos, end - pos);
        pos = end + 1;
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty() || line[0] == L'#') continue;
        size_t a = line.find(L'|');
        if (a == std::wstring::npos) continue;
        size_t b = line.find(L'|', a + 1);
        std::wstring menu = line.substr(0, a);
        std::wstring id = line.substr(a + 1, b == std::wstring::npos ? std::wstring::npos : b - a - 1);
        std::wstring sample = b == std::wstring::npos ? L"" : line.substr(b + 1);
        size_t slash = menu.find_last_of(L'/');
        CatalogueEntry e{slash == std::wstring::npos ? menu : menu.substr(slash + 1), sample};
        if (!id.empty() && out.find(id) == out.end()) out[id] = e;
    }
}

const Catalogue& Sources() {
    FZ_TRACE();
    static Catalogue c;
    if (!c.loaded) {
        c.loaded = true;
        // Formalize: the catalogues are in Support Files\Data.
        std::vector<std::wstring> roots = {fz::paths::Support(L"Data")};
        for (const std::wstring& r : roots) {
            if (!c.texts.empty()) break;
            LoadCatalogueFile(r + L"\\text_sources.txt", c.texts);
            LoadCatalogueFile(r + L"\\bar_sources.txt", c.bars);
            LoadCatalogueFile(r + L"\\settings_sections.txt", c.sections);
            LoadCatalogueFile(r + L"\\setting_keys.txt", c.settingKeys);   // 2.3.0
        }
    }
    return c;
}

// Replaces {id} tokens with the catalogue's sample values; collects unknown ids.
// The lists name the party's members only: raid members have the same sources.
std::wstring Listed(const std::wstring& id) {
    return id.compare(0, 7, L"uf.raid") == 0 && id.size() > 7 && iswdigit(id[7]) ? L"uf.party1" + id.substr(std::min(id.size(), id.find(L'.', 7))) : id;
}

// "uf.player.health" -> "Player Health"
std::wstring SourceLabel(const std::wstring& id) {
    FZ_TRACE();
    const Catalogue& cat = Sources();
    auto it = cat.bars.find(id);
    if (it != cat.bars.end()) return it->second.label;
    return id;
}

std::wstring PreviewText(const std::wstring& tmpl, std::vector<std::wstring>& unknown) {
    FZ_TRACE();
    const Catalogue& cat = Sources();
    std::wstring out;
    size_t pos = 0;
    while (pos < tmpl.size()) {
        size_t a = tmpl.find(L'{', pos);
        if (a == std::wstring::npos) { out += tmpl.substr(pos); break; }
        size_t b = tmpl.find(L'}', a + 1);
        if (b == std::wstring::npos) { out += tmpl.substr(pos); break; }
        out += tmpl.substr(pos, a - pos);
        std::wstring id = tmpl.substr(a + 1, b - a - 1);
        auto it = cat.texts.find(Listed(id));
        if (it != cat.texts.end()) out += it->second.sample;
        else if (id.compare(0, 8, L"setting:") == 0) {
            // 2.3.0: {setting:<key>} works for any key (a key no part of Formalize defines shows its plain value)
        } else if (cat.loaded && !cat.texts.empty()) unknown.push_back(id);
        pos = b + 1;
    }
    return out;
}

}  // namespace sx
