// "Import from game" (see GameReports.h).
#include "Ui/GameReports.h"
#include "Tools/Modes.h"
#include "App.h"
#include "Core/Paths.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"
#include "Doc/Document.h"
#include "Ui/CanvasPanel.h"
#include "Ui/Dialogs.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <set>

namespace fz::gamereports {

namespace {
// One Lua string literal at text[i] ('"' or '\''), decoded; i moves past it.
bool LuaString(const std::string& t, size_t& i, std::string& out) {
    FZ_TRACE();
    const char q = t[i++];
    out.clear();
    while (i < t.size()) {
        char c = t[i++];
        if (c == q) return true;
        if (c != '\\') { out += c; continue; }
        if (i >= t.size()) return false;
        char e = t[i++];
        switch (e) {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        case '\n': out += '\n'; break;
        default:
            if (e >= '0' && e <= '9') {
                int v = e - '0';
                for (int k = 0; k < 2 && i < t.size() && t[i] >= '0' && t[i] <= '9'; ++k) v = v * 10 + (t[i++] - '0');
                out += (char)v;
            } else out += e;
        }
    }
    return false;
}

GameReport Make(const std::string& text) {
    FZ_TRACE();
    GameReport r;
    r.text = text;
    r.title = text.substr(0, text.find('\n'));
    size_t c = text.find("(3-");
    if (c != std::string::npos && c + 11 < text.size() + 1) r.code = text.substr(c + 1, 10);
    size_t d = text.find("Design element: ");
    if (d != std::string::npos) {
        std::string line = text.substr(d + 16, text.find('\n', d) == std::string::npos ? std::string::npos : text.find('\n', d) - d - 16);
        line = Trim(line);
        size_t open = line.rfind(" (");
        if (open != std::string::npos && line.back() == ')') {
            r.elementId = line.substr(open + 2, line.size() - open - 3);
            r.elementPath = line.substr(0, open);
        } else r.elementPath = line;
    }
    return r;
}
} // namespace

std::vector<GameReport> Parse(const std::string& sv) {
    FZ_TRACE();
    std::vector<GameReport> out;
    size_t at = sv.find("[\"reports\"]");
    if (at == std::string::npos) return out;
    size_t i = sv.find('{', at);
    if (i == std::string::npos) return out;
    ++i;
    int level = 1;
    while (i < sv.size() && level > 0) {
        char c = sv[i];
        if (c == '"' || c == '\'') {
            std::string s;
            if (!LuaString(sv, i, s)) break;
            if (level == 1) out.push_back(Make(s));
            continue;
        }
        if (c == '-' && i + 1 < sv.size() && sv[i + 1] == '-') { i = sv.find('\n', i); if (i == std::string::npos) break; continue; }
        if (c == '{') ++level;
        else if (c == '}') --level;
        ++i;
    }
    return out;
}

std::vector<GameReport> Read(const std::wstring& wowRoot) {
    FZ_TRACE();
    std::vector<GameReport> out;
    std::set<std::string> seen;
    std::function<void(const std::wstring&, int)> walk = [&](const std::wstring& dir, int depth) {
        if (depth > 6) return;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            std::wstring p = paths::Join(dir, n);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) walk(p, depth + 1);
            } else if (_wcsicmp(n.c_str(), L"Formalize_Addon.lua") == 0) {
                std::string text;
                if (!paths::ReadFile(p, text)) continue;
                for (auto& r : Parse(text)) if (seen.insert(r.text).second) out.push_back(r);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    };
    const std::wstring wtf = paths::Join(wowRoot, L"WTF");
    if (paths::IsDir(wtf)) walk(wtf, 0);
    return out;
}

int Log(const std::vector<GameReport>& reports) {
    FZ_TRACE();
    const std::wstring file = paths::Support(L"Logs\\game_reports.log");
    paths::EnsureDir(paths::Support(L"Logs"));
    std::string have;
    paths::ReadFile(file, have);
    std::string add;
    int n = 0;
    for (auto& r : reports) {
        if (have.find(r.text) != std::string::npos) continue;
        add += r.text + "\n\n";
        ++n;
    }
    if (n) paths::WriteFileAtomic(file, have + add);
    return n;
}

GameChanges ParseChanges(const std::string& sv) {
    FZ_TRACE();
    GameChanges c;
    size_t at = sv.find("[\"forDesigner\"]");
    size_t i = at == std::string::npos ? std::string::npos : sv.find_first_of("{\n", at);
    if (i != std::string::npos && sv[i] == '{') {
        ++i;
        int level = 1;
        std::string key, s;
        bool haveKey = false;
        while (i < sv.size() && level > 0) {
            char ch = sv[i];
            if (ch == '"' || ch == '\'') {
                if (!LuaString(sv, i, s)) break;
                if (level != 1) continue;
                // ["ID"] = "line": the first string (in brackets) is the key, the second its value
                if (!haveKey) { key = s; haveKey = true; }
                else { c.frames[key] = s; haveKey = false; }
                continue;
            }
            if (ch == '-' && i + 1 < sv.size() && sv[i + 1] == '-') { i = sv.find('\n', i); if (i == std::string::npos) break; continue; }
            if (ch == '{') ++level;
            else if (ch == '}') --level;
            else if (ch == ',') haveKey = false;
            ++i;
        }
    }
    at = sv.find("[\"forDesignerSettings\"]");
    if (at != std::string::npos) {
        size_t q = sv.find_first_of("\"'\n", at + 23);
        if (q != std::string::npos && sv[q] != '\n') LuaString(sv, q, c.settings);
    }
    return c;
}

GameChanges ReadChanges(const std::wstring& wowRoot) {
    FZ_TRACE();
    GameChanges best;
    ULONGLONG newest = 0;
    std::function<void(const std::wstring&, int)> walk = [&](const std::wstring& dir, int depth) {
        if (depth > 6) return;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(paths::Join(dir, L"*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) return;
        do {
            std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            std::wstring p = paths::Join(dir, n);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) walk(p, depth + 1);
            } else if (_wcsicmp(n.c_str(), L"Formalize_Addon.lua") == 0) {
                const ULONGLONG t = ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
                std::string text;
                if (t < newest || !paths::ReadFile(p, text)) continue;
                GameChanges c = ParseChanges(text);
                if (c.frames.empty() && c.settings.empty()) continue;
                newest = t;
                best = std::move(c);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    };
    const std::wstring wtf = paths::Join(wowRoot, L"WTF");
    if (paths::IsDir(wtf)) walk(wtf, 0);
    return best;
}

int CountChanges(const GameChanges& c) {
    FZ_TRACE();
    int n = 0;
    for (auto& kv : c.frames) if (app().doc.Find(kv.first)) ++n;
    return n;
}

namespace {
std::map<std::string, std::string> Fields(const std::string& line) {
    std::map<std::string, std::string> f;
    for (const std::string& part : Split(line, ';')) {
        size_t eq = part.find('=');
        if (eq != std::string::npos) f[Trim(part.substr(0, eq))] = Trim(part.substr(eq + 1));
    }
    return f;
}
double Number(const std::map<std::string, std::string>& f, const char* k, double def) {
    auto it = f.find(k);
    if (it == f.end() || it->second.empty()) return def;
    char* end = nullptr;
    const double v = strtod(it->second.c_str(), &end);
    return end && *end == 0 ? v : def;
}
void Shapes(Node* n, std::vector<Shape*>& out) {
    if (n->shape) out.push_back(n->shape.get());
    for (auto& c : n->children) Shapes(c.get(), out);
}
std::string FormatNumber(double v) {
    char b[32];
    snprintf(b, sizeof b, "%.10g", v);
    return b;
}
} // namespace

int ApplyChanges(const GameChanges& c) {
    FZ_TRACE();
    Document& doc = app().doc;
    int changed = 0;
    for (auto& kv : c.frames) {
        Node* n = doc.Find(kv.first);
        if (!n) continue;
        const auto f = Fields(kv.second);
        std::vector<Shape*> shapes;
        Shapes(n, shapes);
        // size, grown from the same point the game grows it from (its anchor point, or the third of
        // the page it's in: Render.lua R.HomeXY / R.AutoPoint), then position
        const double scale = Number(f, "scale", 1), dx = Number(f, "dx", 0), dy = Number(f, "dy", 0);
        if (!shapes.empty() && (std::fabs(scale - 1) > 1e-9 || dx != 0 || dy != 0)) {
            Rect box = shapes[0]->Bounds();
            for (Shape* s : shapes) { Rect b = s->Bounds(); box.Add({ b.l, b.t }); box.Add({ b.r, b.b }); }
            if (std::fabs(scale - 1) > 1e-9) {
                const double pw = doc.screen.width, ph = doc.screen.height;
                double ox = 0, oy = 0;
                const std::string ap = n->Prop("anchor.point"), to = n->Prop("anchor.to");
                if (!ap.empty() && to.empty()) {
                    ox = ap.find("LEFT") != std::string::npos ? 0 : ap.find("RIGHT") != std::string::npos ? 1 : 0.5;
                    oy = ap.find("TOP") != std::string::npos ? 0 : ap.find("BOTTOM") != std::string::npos ? 1 : 0.5;
                } else if (to.empty() && pw > 0 && ph > 0) {
                    const double cx = (box.l + box.W() / 2) / pw, cy = (box.t + box.H() / 2) / ph;
                    ox = cx < 1.0 / 3 ? 0 : cx > 2.0 / 3 ? 1 : 0.5;
                    oy = cy < 1.0 / 3 ? 0 : cy > 2.0 / 3 ? 1 : 0.5;
                }
                // (a frame's own size grows it in place: the gap to its anchor stays)
                const double l = box.l + ox * box.W() * (1 - scale);
                const double t = box.t + oy * box.H() * (1 - scale);
                const Rect to2{ l, t, l + box.W() * scale, t + box.H() * scale };
                for (Shape* s : shapes) s->Transform(box, to2);
            }
            for (Shape* s : shapes) s->Translate({ dx, dy });
        }
        if (f.count("alpha")) n->props["opacity"] = FormatNumber(std::round(Number(f, "alpha", 1) * 1000) / 10);
        if (f.count("stack")) n->stack = std::max(0, (int)std::lround(Number(f, "stack", n->stack)));
        if (f.count("shown")) n->props["show.when"] = f.at("shown");
        ++changed;
    }
    if (!c.settings.empty()) {
        const auto chosen = Fields(c.settings);
        for (auto& top : doc.roots) {
            if (top->level != Level::UI) continue;
            std::map<std::string, std::string> start;
            std::vector<std::string> order;
            for (const std::string& kv : Split(top->props["settings.start"], ';')) {
                size_t eq = kv.find('=');
                if (eq == std::string::npos) continue;
                const std::string k = Trim(kv.substr(0, eq));
                if (!start.count(k)) order.push_back(k);
                start[k] = Trim(kv.substr(eq + 1));
            }
            for (auto& kv : chosen) { if (!start.count(kv.first)) order.push_back(kv.first); start[kv.first] = kv.second; }
            std::string out;
            for (auto& k : order) out += (out.empty() ? "" : ";") + k + "=" + start[k];
            top->props["settings.start"] = out;
            ++changed;
        }
    }
    return changed;
}

bool Show(const GameReport& r) {
    FZ_TRACE();
    App& a = app();
    Node* n = r.elementId.empty() ? nullptr : a.doc.Find(r.elementId);
    if (!a.canvas) return false;
    if (!n) { a.canvas->problemId.clear(); a.canvas->Invalidate(); return false; }
    a.Select(n);
    a.canvas->CenterOn(a.canvas->NodeBounds(n));
    a.EnterMode(modes::Mode::Edit);   // the red outline is an editing aid: Preview shows none
    a.canvas->problemId = r.elementId;
    a.canvas->problemLabel = Widen(r.title.size() > 90 ? r.title.substr(0, 90) + "..." : r.title);
    a.canvas->Invalidate();
    return true;
}

void Run(HWND owner) {
    FZ_TRACE();
    const std::wstring wow = Widen(settings::Str("export.wowFolder"));
    if (wow.empty() || !paths::IsDir(wow)) {
        dialogs::Info(owner, L"Import from game", L"Export once first, so the Designer knows where WoW Forever is.");
        return;
    }
    // 1. What the player changed in game (positions, sizes, opacity, Stack level, shown when, settings)
    bool applied = false;
    {
        const GameChanges ch = ReadChanges(wow);
        const int here = CountChanges(ch);
        if (here > 0 || !ch.settings.empty()) {
            std::wstring text = L"The game has changes the player made in game";
            text += here ? L" to " + std::to_wstring(here) + (here == 1 ? L" item" : L" items") + L" of this design (moved, resized, opacity, Stack level, shown when)" : L"";
            text += !ch.settings.empty() ? std::wstring(here ? L" and" : L"") + L" to the settings" : L"";
            text += L".\n\nBring them into the design? (One undo step.)";
            if (dialogs::Choose(owner, L"Import from game", text, { L"Bring them in", L"Skip" }) == 0) {
                ApplyChanges(ch);
                app().Changed("Import from game");
                app().Refresh();
                applied = true;
            }
        }
    }
    // 2. The addon's error reports
    std::vector<GameReport> all = Read(wow);
    const int fresh = Log(all);
    if (all.empty()) {
        if (!applied)
            dialogs::Info(owner, L"Import from game", L"The game has no changes or reports from Formalize. (They are saved when you log out or /reload.)");
        return;
    }
    // newest first; the ones about this project first of all
    std::vector<GameReport> mine, other;
    for (size_t i = all.size(); i-- > 0;) (app().doc.Find(all[i].elementId) ? mine : other).push_back(all[i]);
    std::vector<GameReport> list = mine;
    list.insert(list.end(), other.begin(), other.end());
    for (size_t i = 0; i < list.size(); ++i) {
        const GameReport& r = list[i];
        const bool here = Show(r);
        std::wstring text = L"Report " + std::to_wstring(i + 1) + L" of " + std::to_wstring(list.size()) +
                            (fresh ? L"  (" + std::to_wstring(fresh) + L" new, added to Support Files\\Logs\\game_reports.log)" : L"") + L"\n\n" +
                            Widen(r.text) + L"\n\n" +
                            (here ? L"The element is outlined in red on the canvas."
                                  : r.elementId.empty() ? L"This report names no design element."
                                                        : L"The element " + Widen(r.elementId) + L" isn't in the open project.");
        std::vector<std::wstring> buttons;
        if (i + 1 < list.size()) buttons.push_back(L"Next");
        buttons.push_back(L"Close");
        int pick = dialogs::Choose(owner, L"Import from game", text, buttons);
        if (pick < 0 || buttons[pick] == L"Close") break;
    }
}

} // namespace fz::gamereports
