// Store package metadata (see Meta.h).
#include "Store/Meta.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include <ctime>
#include <map>

namespace fz::store {

const std::vector<std::string>& Sections() {
    FZ_TRACE();
    static const std::vector<std::string> s = { "Action Bars", "All Meters", "Aura", "Buff Bars", "Chat", "Components", "Functions",
                                                "Menus/Windows", "Navigation", "Mini Map", "Notifications", "Quests", "UI", "Unit Frames" };
    return s;
}

namespace {
std::string SectionOfFrame(const std::string& t) {
    FZ_TRACE();
    if (t.empty()) return "";
    if (t == "UI") return "UI";
    static const std::map<std::string, std::string> kOne = {
        { "Action Bars", "Action Bars" }, { "Pet Bar", "Action Bars" }, { "Stance Bar", "Action Bars" }, { "Totem Bar", "Action Bars" },
        { "Mount and Toy Bar", "Action Bars" }, { "Buff Bar", "Buff Bars" }, { "Debuff Bar", "Buff Bars" }, { "Micro Menu", "Navigation" },
        { "Bag Bar", "Navigation" }, { "Mini Map", "Mini Map" }, { "Detached Mini Map", "Mini Map" }, { "Map", "Navigation" },
        { "Quest Tracker", "Quests" }, { "Quest Log", "Quests" }, { "Quest Dialog", "Quests" }, { "Chat Widget", "Chat" },
        { "Damage Meter", "All Meters" }, { "Healing Meter", "All Meters" }, { "Threat Meter", "All Meters" }, { "XP per Hour", "All Meters" },
        { "Swing Timer", "All Meters" }, { "Proc Overlay", "Notifications" }, { "Floating Text", "Notifications" }, { "Loot Roll", "Notifications" },
        { "Cooldown Tracker", "Aura" }, { "Diminishing Returns", "Aura" }, { "Raid Cooldowns", "Aura" }, { "Cast Bar", "Unit Frames" },
        { "Name Plates", "Unit Frames" }, { "Custom Element", "Functions" } };
    if (auto it = kOne.find(t); it != kOne.end()) return it->second;
    if (t.find("Unit") != std::string::npos || t.find("Party") != std::string::npos || t.find("Raid Frames") != std::string::npos ||
        t.find("Target") != std::string::npos || t.find("Player") != std::string::npos || t.find("Boss") != std::string::npos ||
        t.find("Arena") != std::string::npos || t.find("Focus") != std::string::npos || t.find("Pet Frame") != std::string::npos)
        return "Unit Frames";
    return "";
}
} // namespace

std::string GuessSection(const Document& doc) {
    FZ_TRACE();
    std::map<std::string, int> votes;
    bool ui = false, window = false, any = false;
    doc.Walk([&](const Node* n) {
        if (n->level == Level::UI) ui = true;
        if (n->level == Level::Window) window = true;
        if (n->level == Level::Widget || n->level == Level::Window) {
            any = true;
            if (std::string s = SectionOfFrame(n->frameType); !s.empty()) ++votes[s];
        }
    });
    if (ui) return "UI";
    std::string best;
    int most = 0;
    for (auto& v : votes) if (v.second > most) { most = v.second; best = v.first; }
    if (!best.empty()) return best;
    if (window) return "Menus/Windows";
    return any ? "Functions" : "Components";
}

std::vector<std::string> PartsOf(const Document& doc) {
    FZ_TRACE();
    std::vector<std::string> out;
    doc.Walk([&](const Node* n) {
        const char* lv = n->level == Level::UI ? "ui" : n->level == Level::Window ? "window" : n->level == Level::Widget ? "widget" : nullptr;
        if (lv) out.push_back(std::string(lv) + ":" + n->id);
    });
    return out;
}

std::string NowUtc() {
    FZ_TRACE();
    std::time_t t = std::time(nullptr);
    std::tm g{};
    gmtime_s(&g, &t);
    char b[32];
    std::strftime(b, sizeof(b), "%Y-%m-%d %H:%M:%S", &g);
    return b;
}

namespace {
// one line per value: line breaks become spaces
std::string Line(std::string v) {
    FZ_TRACE();
    for (char& c : v) if (c == '\r' || c == '\n') c = ' ';
    return v;
}
} // namespace

std::string ToInfo(const Meta& m) {
    FZ_TRACE();
    std::string parts;
    for (auto& p : m.contains) parts += (parts.empty() ? "" : "; ") + p;
    return "Name: " + Line(m.name) + "\nFormat: " + Line(m.format) + "\nSection: " + Line(m.section) + "\nVersion: " + std::to_string(m.version) +
           "\nCreated: " + Line(m.created) + "\nUpdated: " + Line(m.updated) + "\nDate: " + Line(m.updated) + "\nAuthor: " + Line(m.author) +
           "\nAuthorId: " + Line(m.authorId) + "\nDescription: " + Line(m.description) + "\nParents: " + Line(m.parents) +
           "\nPacks: " + Line(m.packs) + "\nContains: " + parts + "\n";
}

Meta FromInfo(const std::string& text) {
    FZ_TRACE();
    Meta m;
    m.format.clear();
    for (std::string line : Split(text, '\n')) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t c = line.find(':');
        if (c == std::string::npos) continue;
        std::string k = line.substr(0, c), v = line.substr(c + 1);
        if (!v.empty() && v[0] == ' ') v.erase(0, 1);
        if (k == "Name") m.name = v;
        else if (k == "Format") m.format = v;
        else if (k == "Section") m.section = v;
        else if (k == "Version") m.version = std::max(1, std::atoi(v.c_str()));
        else if (k == "Created") m.created = v;
        else if (k == "Updated") m.updated = v;
        else if (k == "Date" && m.updated.empty()) m.updated = v;
        else if (k == "Author") m.author = v;
        else if (k == "AuthorId") m.authorId = v;
        else if (k == "Description") m.description = v;
        else if (k == "Parents") m.parents = v;
        else if (k == "Packs") m.packs = v;
        else if (k == "Contains") {
            for (std::string p : Split(v, ';')) {
                while (!p.empty() && p[0] == ' ') p.erase(0, 1);
                while (!p.empty() && p.back() == ' ') p.pop_back();
                if (!p.empty()) m.contains.push_back(p);
            }
        }
    }
    return m;
}

void Bump(Meta& m, const Meta& previous) {
    FZ_TRACE();
    m.updated = NowUtc();
    if (!previous.name.empty() && !previous.created.empty()) {
        m.created = previous.created;
        m.version = previous.version + 1;
    } else {
        m.created = m.updated;
        m.version = 1;
    }
}

} // namespace fz::store
