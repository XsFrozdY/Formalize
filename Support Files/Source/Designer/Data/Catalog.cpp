#include "Data/Catalog.h"
#include "Core/Trace.h"
#include "Core/Paths.h"
#include "Core/Text.h"
#include <map>
#include <memory>

namespace fz {

namespace {
std::map<std::string, std::unique_ptr<Catalog>>& Cache() { static std::map<std::string, std::unique_ptr<Catalog>> m; return m; }
} // namespace

std::string CatalogEntry::Label() const {
    FZ_TRACE();
    size_t p = path.rfind('/');
    return p == std::string::npos ? path : path.substr(p + 1);
}

const Catalog& Catalog::Get(const std::string& name) {
    FZ_TRACE();
    auto it = Cache().find(name);
    if (it != Cache().end()) return *it->second;
    auto c = std::make_unique<Catalog>();
    std::string text;
    paths::ReadFile(paths::Support(L"Data\\" + Widen(name) + L".txt"), text);
    for (auto& raw : Split(text, '\n')) {
        std::string line = Trim(raw);
        if (line.empty() || line[0] == '#') continue;
        auto parts = Split(line, '|');
        CatalogEntry e;
        e.path = parts[0];
        e.id = parts.size() > 1 ? parts[1] : parts[0];
        if (parts.size() > 2) {
            e.extra = parts[2];
            for (size_t i = 3; i < parts.size(); ++i) e.extra += "|" + parts[i];
        }
        c->entries_.push_back(e);
    }
    Catalog* raw = c.get();
    Cache()[name] = std::move(c);
    return *raw;
}

void Catalog::ReloadAll() { Cache().clear(); }

const CatalogEntry* Catalog::Find(const std::string& id) const {
    FZ_TRACE();
    for (auto& e : entries_) if (e.id == id) return &e;
    return nullptr;
}

std::vector<MenuItem> Catalog::Menu(const std::string& current) const {
    FZ_TRACE();
    std::vector<MenuItem> items;
    for (auto& e : entries_) AddByPath(items, Widen(e.path), e.id, e.id == current);
    return items;
}

} // namespace fz
