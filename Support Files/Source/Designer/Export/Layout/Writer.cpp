// The addon export: writes a design into the installed sUIte addon.
//
//   Interface\AddOns\Formalize_Addon\
//       sUIte.toc                    gets the line "Designs\Designs.xml" if it is missing
//       Designs\Designs.xml          one <Script file="<Name>\layout.lua"/> per design folder
//       Designs\<Name>.svg           the whole design on its page (1920x1080 unless the design says otherwise)
//       Designs\<Name>\layout.lua    sUIte.RegisterDesign("<Name>", { format = 2, ... })
//       Designs\<Name>\parts\*.svg   one picture per layer, bar slices, bar backgrounds
//
// The contract is AddOns/Formalize_Addon/EXPORT_FORMAT.md (format 2). Coordinates are
// design pixels: (0,0) is the top-left of the page (design.width x design.height,
// 1920x1080 by default) and y grows downwards, exactly like the designer canvas.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "Core/Trace.h"
#include "Core/Paths.h"
#include "Anim/Trigger.h"
#include "Anim/Logic.h"
#include "Store/Signing.h"
#include "Core/Text.h"
#include <shlobj.h>

#include "Export/GameSupport.h"
#include "Model.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <cwchar>
#include <cwctype>

namespace sx {

// ---------------------------------------------------------------- text and files

std::string ToUtf8(const std::wstring& text) {
    FZ_TRACE();
    if (text.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring FromUtf8(const std::string& text) {
    FZ_TRACE();
    if (text.empty()) return std::wstring();
    size_t skip = text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
                          static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF
                      ? 3
                      : 0;
    int n = MultiByteToWideChar(CP_UTF8, 0, text.data() + skip, static_cast<int>(text.size() - skip), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data() + skip, static_cast<int>(text.size() - skip), &out[0], n);
    return out;
}

bool ReadWholeFile(const std::wstring& path, std::string& bytes, uint64_t limit) {
    FZ_TRACE();
    bytes.clear();
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(f, &size) != 0 && size.QuadPart >= 0 && static_cast<uint64_t>(size.QuadPart) <= limit;
    if (ok) {
        bytes.resize(static_cast<size_t>(size.QuadPart));
        size_t done = 0;
        while (ok && done < bytes.size()) {
            DWORD chunk = static_cast<DWORD>(std::min<size_t>(bytes.size() - done, 1u << 20));
            DWORD got = 0;
            ok = ReadFile(f, &bytes[done], chunk, &got, nullptr) != 0 && got > 0;
            done += got;
        }
    }
    CloseHandle(f);
    if (!ok) bytes.clear();
    return ok;
}

bool WriteWholeFile(const std::wstring& path, const std::string& bytes) {
    FZ_TRACE();
    int tries = 0;
    HANDLE f = INVALID_HANDLE_VALUE;
    do f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    while (f == INVALID_HANDLE_VALUE && fz::paths::WaitWhileInUse(tries));
    if (f == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    size_t done = 0;
    while (ok && done < bytes.size()) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(bytes.size() - done, 1u << 20));
        DWORD wrote = 0;
        ok = WriteFile(f, bytes.data() + done, chunk, &wrote, nullptr) != 0 && wrote == chunk;
        done += wrote;
    }
    CloseHandle(f);
    return ok;
}

bool FolderExists(const std::wstring& path) {
    FZ_TRACE();
    if (path.empty()) return false;
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

bool FileExists(const std::wstring& path) {
    FZ_TRACE();
    if (path.empty()) return false;
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool MakeFolder(const std::wstring& path) {
    FZ_TRACE();
    int r = SHCreateDirectoryExW(nullptr, path.c_str(), nullptr);
    return r == ERROR_SUCCESS || r == ERROR_ALREADY_EXISTS || r == ERROR_FILE_EXISTS;
}

std::wstring LuaString(const std::wstring& s) {
    FZ_TRACE();
    std::wstring o = L"\"";
    for (wchar_t c : s) {
        if (c == L'\\') o += L"\\\\";
        else if (c == L'"') o += L"\\\"";
        else if (c == L'\n') o += L"\\n";
        else if (c == L'\t') o += L"\\t";
        else if (c == L'\r') continue;
        else if (c < 0x20) {
            o += L"\\" + std::to_wstring(static_cast<int>(c));
        } else {
            o.push_back(c);
        }
    }
    return o + L"\"";
}

// A setting value the designer typed: on/off/true/false as a boolean, a number as a number,
// anything else as a string.
std::wstring LuaValue(const std::wstring& raw) {
    FZ_TRACE();
    size_t a = raw.find_first_not_of(L" \t"), e = raw.find_last_not_of(L" \t");
    std::wstring v = a == std::wstring::npos ? L"" : raw.substr(a, e - a + 1), l = v;
    for (auto& ch : l) ch = (wchar_t)towlower(ch);
    if (l == L"true" || l == L"on" || l == L"yes") return L"true";
    if (l == L"false" || l == L"off" || l == L"no") return L"false";
    if (!v.empty()) {
        wchar_t* end = nullptr;
        wcstod(v.c_str(), &end);
        if (end && *end == 0) return v;
    }
    return LuaString(v);
}

namespace {

std::wstring I(int v) { return std::to_wstring(v); }

[[maybe_unused]] std::wstring Lower(std::wstring s) {
    FZ_TRACE();
    for (wchar_t& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

std::wstring Trim(const std::wstring& s) {
    FZ_TRACE();
    size_t a = s.find_first_not_of(L" \t\r\n");
    if (a == std::wstring::npos) return L"";
    size_t b = s.find_last_not_of(L" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Animation (checklist 1.11 / 1.13): the item's own keyframes as
//   anim = { mode = "loop", start = ms, stop = ms, ch = { x = { ms, value, interp, ms, value, interp, ... }, ... } }
// Only numbers are written (whatever the project file holds), so nothing in a key reaches the Lua as code.
// Logic rules: logic = { { "if", "player", "combat", "", "loop", 1000, "combat" }, ... } (Logic.lua)
std::wstring LogicLua(const std::string& prop) {
    std::wstring s = L"logic = { ";
    for (const fz::logic::Stack& q : fz::logic::Read(prop))
        s += L"{ " + LuaString(fz::Widen(q.statement)) + L", " + LuaString(fz::Widen(q.whom)) + L", " + LuaString(fz::Widen(q.trigger)) + L", " + LuaString(fz::Widen(q.text)) + L", " +
             LuaString(fz::Widen(q.duration)) + L", " + fz::Widen(fz::FormatNumber(q.ms, 0)) + L", " + LuaString(fz::Widen(q.until)) + L" }, ";
    return s + L"}";
}

std::wstring TriggerLua(const TreeItem* it) {
    FZ_TRACE();
    fz::Node n;
    for (const char* k : { "anim.trigger", "anim.event", "anim.spell", "anim.command", "anim.logic" }) n.PutProp(k, fz::Narrow(it->Prop(fz::Widen(k))));
    fz::anim::Trigger t = fz::anim::TriggerOf(&n);
    if (t.NeedsEvent() && !fz::anim::KnownEvent(t.event)) t.event = "casting";
    if (t.mode == "always" || (t.NeedsCommand() && t.command.empty())) return L"";
    if (t.mode == "logic") return L"trigger = \"logic\", " + LogicLua(t.logic) + L", ";
    if (t.NeedsCommand()) return L"trigger = \"" + std::wstring(t.mode == "toggle" ? L"toggle" : L"event") + L"\", event = \"command:" + fz::Widen(t.command) + L"\", ";
    std::wstring s = L"trigger = \"" + fz::Widen(t.mode) + L"\", event = \"" + fz::Widen(t.event) + L"\", ";
    if (!t.spell.empty()) s += L"spell = " + LuaString(fz::Widen(t.spell)) + L", ";
    return s;
}

std::wstring AnimLua(const TreeItem* it, const std::wstring& frames = L"") {
    FZ_TRACE();
    if (!it) return L"";
    const std::wstring moving = frames.empty() ? L"" : L", frames = { svg = " + LuaString(frames) + L", n = " + I((int)it->frames.size()) +
                                                       L", step = " + fz::Widen(fz::FormatNumber(it->frameMs, 2)) + L" }";
    auto num = [](const std::string& s, double lo, double hi) {
        double v = std::strtod(s.c_str(), nullptr);
        if (!std::isfinite(v)) v = 0;
        return fz::Widen(fz::FormatNumber(std::min(hi, std::max(lo, v)), 3));
    };
    std::wstring ch;
    for (const wchar_t* c : { L"x", L"y", L"scale", L"rotation", L"opacity", L"anchorx", L"anchory" }) {
        std::string v = fz::Narrow(it->Prop(std::wstring(L"anim.") + c));
        if (v.empty()) continue;
        std::wstring keys;
        int n = 0;
        for (const std::string& part : fz::Split(v, ';')) {
            std::vector<std::string> f = fz::Split(part, ':');
            if (f.size() < 2 || ++n > 4096) continue;
            keys += num(f[0], 0, 86400000) + L"," + num(f[1], -1e6, 1e6) + L"," + num(f.size() > 2 ? f[2] : "0", 0, 7) + L",";
        }
        if (!keys.empty()) ch += std::wstring(c) + L" = { " + keys + L" }, ";
    }
    if (ch.empty() && moving.empty()) return L"";
    for (const wchar_t* c : { L"anchorx", L"anchory" })   // an anchor that is set but not animated
        if (it->Prop(std::wstring(L"anim.") + c).empty() && !it->Prop(std::wstring(L"xf.") + c).empty())
            ch += std::wstring(c) + L" = { 0," + num(fz::Narrow(it->Prop(std::wstring(L"xf.") + c)), 0, 100) + L",0, }, ";
    std::wstring mode = it->Prop(L"anim.mode", L"once");
    if (mode != L"loop" && mode != L"continuous" && mode != L"endless") mode = L"once";
    std::string len = fz::Narrow(it->Prop(L"anim.len", L"0"));
    std::string stop = fz::Narrow(it->Prop(L"anim.end"));
    const std::wstring trig = TriggerLua(it);
    return L"anim = { " + trig + L"mode = \"" + mode + L"\", start = " + num(fz::Narrow(it->Prop(L"anim.start", L"0")), 0, 86400000) +
           L", stop = " + num(stop.empty() ? len : stop, 0, 86400000) + L", ch = { " + ch + L"}" + moving + L" }";
}

// Whose transforms reach it besides its own: { anim = { ... }, take = "msf", set = 0.5, x, y, w, h = that one's box, seen from its Widget }
std::wstring GroupsLua(const TreeItem* it, double x0, double y0) {
    FZ_TRACE();
    std::wstring gs;
    if (it) for (const TreeItem& g : it->groups) {
        const std::wstring a = AnimLua(&g), take = g.Prop(L"take"), set = g.Prop(L"take.set");
        const std::vector<std::string> b = fz::Split(fz::Narrow(g.Prop(L"group.box")), ';');
        if ((a.empty() && set.empty()) || b.size() != 4) continue;
        auto num = [&](size_t i, double less) { return fz::Widen(fz::FormatNumber(fz::ParseNumber(b[i], 0) - less, 2)); };
        gs += L" { " + (a.empty() ? L"" : a + L", ") + (take.empty() ? L"" : L"take = \"" + take + L"\", ") + (set.empty() ? L"" : L"set = " + set + L", ") +
              L"x = " + num(0, x0) + L", y = " + num(1, y0) + L", w = " + num(2, 0) + L", h = " + num(3, 0) + L" },";
    }
    return gs;
}

// Effects that play in game (Export/GameSupport.cpp): fx = { { kind = "pulse", speed = 1, trigger = "always" }, ... }
std::wstring FxTrigger(const fz::anim::Trigger& t) {
    if (t.mode == "always" || (t.NeedsCommand() && t.command.empty())) return L", trigger = \"always\"";
    if (t.mode == "logic") return L", trigger = \"logic\", " + LogicLua(t.logic);
    std::wstring s = L", trigger = \"" + std::wstring(t.mode == "toggle" ? L"toggle" : t.NeedsCommand() ? L"event" : fz::Widen(t.mode)) + L"\", event = " +
                     LuaString(fz::Widen(t.NeedsCommand() ? "command:" + t.command : fz::anim::KnownEvent(t.event) ? t.event : "casting"));
    if (!t.spell.empty()) s += L", spell = " + LuaString(fz::Widen(t.spell));
    return s;
}

// One number of a particle's "name=value,..." list.
double ParseField(const std::string& fields, const std::string& name) {
    for (const std::string& kv : fz::Split(fields, ',')) if (kv.substr(0, kv.find('=')) == name) return fz::ParseNumber(kv.substr(kv.find('=') + 1), 0);
    return 0;
}

// Effects as pictures and particles (Export/FxBake.cpp), played by the addon's FxPlay.lua.
std::wstring FxPicturesLua(const OutLayer& l) {
    FZ_TRACE();
    std::wstring out;
    if (!l.item) return out;
    auto f = [](double v, int d = 3) { return fz::Widen(fz::FormatNumber(v, d)); };
    size_t k = 0;
    for (const auto& s : l.item->fx.steps) {
        if (k >= l.fxSvg.size()) break;
        out += L"{ kind = \"steps\", svg = " + LuaString(l.fxSvg[k++]) + L", n = " + I((int)s.svg.size()) + L", total = " + f(std::max(1.0, s.total), 1) +
               L", x = " + f(s.box.l - l.x0, 2) + L", y = " + f(s.box.t - l.y0, 2) + L", w = " + f(s.box.W(), 2) + L", h = " + f(s.box.H(), 2) + L", at = { ";
        for (const auto& a : s.at) out += f(a.first, 1) + L"," + I(a.second + 1) + L",";
        out += L" }";
        if (s.replace) out += L", replace = true";
        if (s.back) out += L", back = true";
        if (s.once) out += L", once = true";
        if (s.sync) out += L", sync = true";
        if (!s.path.empty()) {
            out += std::wstring(s.vertical ? L", vertical = true" : L"") + (s.reverse ? L", reverse = true" : L"") + L", path = { ";
            for (const auto& p : s.path) out += f(p.first, 3) + L"," + f(p.second, 4) + L",";
            out += L" }";
        }
        out += FxTrigger(s.trigger) + L" }, ";
    }
    size_t g = 0;
    for (const auto& p : l.item->fx.particles) {
        if (k >= l.fxSvg.size()) break;
        out += L"{ kind = \"particles\", what = \"" + fz::Widen(p.kind) + L"\", svg = " + LuaString(l.fxSvg[k++]) + L", look = \"" + fz::Widen(p.look) + L"\", blend = \"" + fz::Widen(p.blend) + L"\"";
        if (p.clip) out += L", clip = true";
        if (p.tint) out += L", tint = true";
        if (fz::Split(p.fields, ',').size() && ParseField(p.fields, "halo") > 0 && k < l.fxSvg.size()) out += L", halo = " + LuaString(l.fxSvg[k++]);
        if (!p.inside.empty()) {
            out += L", inside = { ";
            for (const auto& q : p.inside) out += f(q.x) + L"," + f(q.y) + L",";
            out += L" }";
        }
        if (!p.path.empty()) {
            out += std::wstring(p.vertical ? L", vertical = true" : L"") + (p.reverse ? L", reverse = true" : L"") + L", path = { ";
            for (const auto& q : p.path) out += f(q.first, 3) + L"," + f(q.second, 4) + L",";
            out += L" }";
        }
        if (const Shape& s = l.item->fxGraphics[g++]; !s.nodes.empty() && s.box.W() > 0) out += L", tall = " + f(s.box.H() / s.box.W());
        out += L", v = { ";
        for (const std::string& kv : fz::Split(p.fields, ',')) out += fz::Widen(kv.substr(0, kv.find('='))) + L" = " + f(fz::ParseNumber(kv.substr(kv.find('=') + 1), 0)) + L", ";
        out += L"}" + FxTrigger(p.trigger) + L" }, ";
    }
    return out;
}

// One particle, white, so the game can colour it: 32 x 32 (a line: 8 x 32, its bright end up).
std::string ParticleSvg(const std::string& look) {
    const bool line = look == "streak";
    std::string s = std::string("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"") + (line ? "8" : "32") + "\" height=\"32\" viewBox=\"0 0 " + (line ? "8" : "32") + " 32\" preserveAspectRatio=\"none\">";
    if (look == "soft") for (int k = 1; k <= 8; ++k) s += "<circle cx=\"16\" cy=\"16\" r=\"" + std::to_string(18 - 2 * k) + "\" fill=\"#FFFFFF\" fill-opacity=\"" + fz::FormatNumber(1.0 / (9 - k), 3) + "\"/>";
    else if (look == "circle") s += "<circle cx=\"16\" cy=\"16\" r=\"15.5\" fill=\"#FFFFFF\"/>";
    else if (look == "square") s += "<rect x=\"1\" y=\"1\" width=\"30\" height=\"30\" fill=\"#FFFFFF\"/>";
    else if (line) s += "<path d=\"M4 0L7 3L4.6 32L3.4 32L1 3Z\" fill=\"#FFFFFF\"/>";
    else {
        std::string d;
        for (int k = 0; k < 10; ++k) {
            const double a = k * 3.14159265358979 / 5, r = k % 2 ? 7 : 15.5;
            d += (k ? "L" : "M") + fz::FormatNumber(16 + std::sin(a) * r, 2) + " " + fz::FormatNumber(16 - std::cos(a) * r, 2);
        }
        s += "<path d=\"" + d + "Z\" fill=\"#FFFFFF\"/>";
    }
    return s + "</svg>";
}

std::wstring FxLua(const OutLayer& l) {
    FZ_TRACE();
    const TreeItem* it = l.item;
    if (!it) return L"";
    std::wstring out;
    for (const std::string& e : fz::Split(fz::Narrow(it->Prop(L"fx.list")), ';')) {
        const std::vector<std::string> f = fz::Split(e, ':');
        if (f.size() < 10 || !fz::gamesupport::PlayableKind(f[0])) continue;
        auto num = [&](size_t i, double div, double lo, double hi) { return fz::Widen(fz::FormatNumber(std::clamp(fz::ParseNumber(f[i], 0) / div, lo, hi), 4)); };
        out += L"{ kind = \"" + fz::Widen(f[0]) + L"\", speed = " + num(1, 100, 0.01, 4);
        const bool rules = f[2] == "logic" && f.size() > 10;
        if (rules) { std::string q = f[10]; for (char& ch : q) if (ch == '\x01') ch = ';'; out += L", trigger = \"logic\", " + LogicLua(q); }
        else if (f[2] == "always" || f[3] == "/") out += L", trigger = \"always\"";
        else out += L", trigger = \"" + fz::Widen(f[2]) + L"\", event = " + LuaString(fz::Widen(f[3][0] == '/' ? "command:" + f[3].substr(1) : f[3]));
        if (!rules && f.size() > 10 && !f[10].empty()) out += L", spell = " + LuaString(fz::Widen(f[10]));
        if (f[4] == "unbound") out += L", unbound = true";
        // the colour, only as #RRGGBB hex digits
        if (f[5].size() == 7 && f[5][0] == '#' && std::all_of(f[5].begin() + 1, f[5].end(), [](char ch) { return std::isxdigit((unsigned char)ch) != 0; }))
            out += L", color = \"" + fz::Widen(f[5]) + L"\"";
        if (f[0] == "pulse") out += L", amount = " + num(6, 100, 0, 2);
        if (f[0] == "flash" || f[0] == "fade") out += L", low = " + num(7, 100, 0, 1);
        if (f[8] == "1") out += L", back = true";
        if (f[9] != "100") out += L", strength = " + num(9, 100, 0, 1);
        if (f.size() > 14 && (f[12] == "health" || f[12] == "power")) out += L", follow = \"" + fz::Widen(f[12]) + L"\", from = " + num(13, 100, 0, 1) + L", full = " + num(14, 100, 0, 1);
        if (f.size() > 11 && !f[11].empty()) {   // its own keyframes
            const std::vector<std::string> part = fz::Split(f[11], '|'), head = fz::Split(part[0], '~');
            auto val = [](const std::string& s) { return fz::Widen(fz::FormatNumber(std::clamp(fz::ParseNumber(s, 0), -1e6, 86400000.0), 4)); };
            if (head.size() == 3) {
                out += L", keys = { mode = \"" + std::wstring(head[0] == "loop" ? L"loop" : head[0] == "endless" ? L"endless" : L"once") + L"\", start = " + val(head[1]) + L", stop = " + val(head[2]) + L", ch = { ";
                for (size_t p = 1; p < part.size(); ++p) {
                    const std::vector<std::string> v = fz::Split(part[p], '~');
                    if (v[0] != "speed" && v[0] != "amount" && v[0] != "low" && v[0] != "strength") continue;
                    out += fz::Widen(v[0]) + L" = { ";
                    for (size_t q = 1; q < v.size(); ++q) out += val(v[q]) + L",";
                    out += L" }, ";
                }
                out += L"} }";
            }
        }
        out += L" }, ";
    }
    out += FxPicturesLua(l);
    return out.empty() ? L"" : L"fx = { " + out + L"}";
}

std::wstring Num3(double v) {   // 0..1 values with up to 4 decimals
    FZ_TRACE();
    if (!std::isfinite(v)) v = 0;
    long long s = std::llround(v * 10000.0);
    std::wstring out = std::to_wstring(s / 10000);
    long long f = s % 10000;
    if (f) {
        wchar_t buf[8];
        std::swprintf(buf, 8, L"%04lld", f);
        std::wstring fs = buf;
        while (!fs.empty() && fs.back() == L'0') fs.pop_back();
        out += L"." + fs;
    }
    return out;
}

std::wstring List(const std::vector<std::wstring>& v) {
    FZ_TRACE();
    std::wstring s = L"{";
    for (size_t i = 0; i < v.size(); ++i) s += (i ? L", " : L" ") + LuaString(v[i]);
    return s + (v.empty() ? L"}" : L" }");
}

// Whether it turns in game: by itself, an Effect, its Widget or something it hangs on.
bool Turns(const OutLayer& l, const OutParent& p) {
    FZ_TRACE();
    const std::wstring all = AnimLua(l.item) + GroupsLua(l.item, 0, 0) + AnimLua(p.item) + GroupsLua(p.item, 0, 0);
    return all.find(L"rotation = {") != std::wstring::npos || (l.item && (L";" + l.item->Prop(L"fx.list")).find(L";spin:") != std::wstring::npos);
}

struct Files {
    std::vector<std::pair<std::wstring, std::wstring>> list;   // path relative to the design folder -> content
    std::vector<std::pair<std::wstring, std::string>> binary;  // 2.4.0: pictures that are not text (the slot mask TGA)
};

// 2.4.0: a copy of a bar layer whose shapes have every fill colour turned to `color` (keeping each one's lightness).
struct Recolored {
    std::vector<Shape> shapes;
    OutLayer layer;
    Recolored(const OutLayer& l, uint32_t color) : layer(l) {
        shapes.reserve(l.shapes.size());
        for (const Shape* s : l.shapes) shapes.push_back(RecolorShape(*s, color));
        for (size_t i = 0; i < shapes.size(); ++i) layer.shapes[i] = &shapes[i];
    }
};

// Where every colour of a picture is a shade of the UI's accent, its files are written white (each shade as a grey) and
// the addon colours them: the accent colour chosen in game then reaches every one of them. A picture in one colour only
// takes it too when that is the accent itself, however pale, or when it is marked as an accent part (`marked`).
std::wstring TintFiles(std::vector<std::pair<std::wstring, std::wstring>>& list, size_t from, const std::wstring& accent, bool* soft, bool marked) {
    FZ_TRACE();
    struct Hsv { double h = 0, s = 0, v = 0; };
    auto hsv = [](const std::wstring& hex) {
        double c[3];
        for (int i = 0; i < 3; ++i) c[i] = static_cast<double>(std::wcstol(hex.substr(static_cast<size_t>(i) * 2, 2).c_str(), nullptr, 16));
        const double hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]}), d = hi - lo;
        Hsv o{0, hi > 0 ? d / hi : 0, hi};
        if (d > 0) o.h = hi == c[0] ? 60 * (c[1] - c[2]) / d : hi == c[1] ? 120 + 60 * (c[2] - c[0]) / d : 240 + 60 * (c[0] - c[1]) / d;
        return o;
    };
    if (accent.size() != 7 || from >= list.size()) return L"";
    Hsv own = hsv(accent.substr(1));
    std::wstring base = accent;   // what white stands for
    auto blank = [](const std::wstring& svg) { return svg.find(L"fill-opacity=\"0.004\"") != std::wstring::npos; };   // (an empty nine-slice piece)
    if (own.v < 60) return L"";
    const std::wstring mark = L"=\"#";
    std::wstring only;   // the one colour of all its files, or "-"
    for (size_t i = from; i < list.size(); ++i) {
        const std::wstring &f = list[i].first, &svg = list[i].second;
        if (f.find(L"-x") != std::wstring::npos || f.find(L"-p") != std::wstring::npos || f.find(L"-h") != std::wstring::npos) continue;
        if (f.find(L"-g") != std::wstring::npos || blank(svg)) continue;
        for (size_t at = svg.find(mark); at != std::wstring::npos; at = svg.find(mark, at + 3)) {
            if (at + 10 > svg.size() || svg[at + 9] != L'"') continue;
            const std::wstring c = svg.substr(at + 2, 7);
            only = only.empty() || Lower(only) == Lower(c) ? c : L"-";
            if (marked && hsv(c.substr(1)).v > own.v * 1.02) { base = c; own = hsv(c.substr(1)); }   // (a paler shade is its brightest)
        }
    }
    const bool single = only.size() == 7 && (marked || Lower(only) == Lower(accent)) && hsv(only.substr(1)).v >= 60;
    if (!single && own.s < (marked ? 0.2 : 0.35)) return L"";
    auto all = [&](const std::wstring& svg) {
        int n = 0;
        for (size_t at = svg.find(mark); at != std::wstring::npos; at = svg.find(mark, at + 3)) {
            if (at + 10 > svg.size() || svg[at + 9] != L'"') continue;
            if (single && Lower(svg.substr(at + 2, 7)) == Lower(only)) { ++n; continue; }
            const Hsv c = hsv(svg.substr(at + 3, 6));
            double turn = std::fabs(c.h - own.h);
            turn = std::min(turn, 360 - turn);
            if (turn > (marked ? 12 : 8) || c.s < (marked ? 0.25 : 0.35) || c.v > own.v * 1.02) return 0;
            ++n;
        }
        return n;
    };
    auto grey = [&](std::wstring& svg) {
        for (size_t at = svg.find(mark); at != std::wstring::npos; at = svg.find(mark, at + 3)) {
            if (at + 10 > svg.size() || svg[at + 9] != L'"') continue;
            wchar_t t[8];
            const unsigned g = static_cast<unsigned>(std::clamp(static_cast<int>(std::lround(255 * hsv(svg.substr(at + 3, 6)).v / (single ? hsv(only.substr(1)).v : own.v))), 0, 255));
            std::swprintf(t, 8, L"%02X%02X%02X", g, g, g);
            svg.replace(at + 3, 6, t);
        }
    };
    auto kind = [](const std::wstring& f, const wchar_t* k) { return f.find(k) != std::wstring::npos; };
    auto effect = [&](const std::wstring& f) { return kind(f, L"-x") || kind(f, L"-p") || kind(f, L"-h"); };   // colours of their own
    bool some = false, softs = true, anySoft = false;
    for (size_t i = from; i < list.size(); ++i) {
        const std::wstring& f = list[i].first;
        const std::wstring& svg = list[i].second;
        if (effect(f)) continue;
        if (kind(f, L"-g")) { anySoft = true; softs = softs && all(svg) > 0; continue; }
        if (svg.find(mark) == std::wstring::npos || blank(svg)) continue;
        if (!all(svg)) return L"";
        some = true;
    }
    if (!some) return L"";
    for (size_t i = from; i < list.size(); ++i)
        if (!effect(list[i].first) && (softs || !kind(list[i].first, L"-g"))) grey(list[i].second);
    if (soft) *soft = anySoft && softs;
    return single ? only : base;
}

// Decides the part files of every layer and renders them.
void MakeParts(Design& d, Files& files) {
    FZ_TRACE();
    std::map<std::string, std::wstring> fxSeen;   // Effects' pictures -> their files
    for (OutParent& p : d.parents) {
        for (OutLayer& l : p.layers) {
            std::wstring base = L"parts/" + p.id + L"_" + l.id;
            const size_t before = files.list.size();
            int w = l.x1 - l.x0, h = l.y1 - l.y0;
            (void)w; (void)h;
            if (l.item && !l.shapes.empty()) {   // its Effects: pictures and particles; the same ones are written once
                l.fxSvg.clear();
                int k = 0;
                for (const auto& s : l.item->fx.steps) {
                    std::string all;
                    for (const std::string& v : s.svg) all += v;
                    std::wstring& pattern = fxSeen[all];
                    if (pattern.empty()) {
                        pattern = base + L"-x" + I(++k) + L"_%02d.svg";   // "-": see below
                        for (size_t q = 0; q < s.svg.size(); ++q) {
                            wchar_t num[8];
                            std::swprintf(num, 8, L"%02d", static_cast<int>(q + 1));
                            files.list.push_back({base + L"-x" + I(k) + L"_" + num + L".svg", fz::Widen(s.svg[q])});
                        }
                    }
                    l.fxSvg.push_back(pattern);
                }
                for (size_t q = 0; q < l.item->fx.particles.size(); ++q) {
                    const auto& p = l.item->fx.particles[q];
                    OutLayer g;
                    std::string svg = ParticleSvg(p.look);
                    if (p.look == "own" && !l.item->fxGraphics[q].nodes.empty()) {
                        const Shape& s = l.item->fxGraphics[q];
                        g.shapes = { &s };
                        g.x0 = (int)std::floor(s.box.x0); g.y0 = (int)std::floor(s.box.y0); g.x1 = (int)std::ceil(s.box.x1); g.y1 = (int)std::ceil(s.box.y1);
                        svg = fz::Narrow(LayerSvg(g, 0, L""));
                    }
                    std::wstring& file = fxSeen[svg];
                    if (file.empty()) { file = base + L"-p" + I((int)q + 1) + L".svg"; files.list.push_back({file, fz::Widen(svg)}); }
                    l.fxSvg.push_back(file);
                    if (ParseField(p.fields, "halo") > 0) {   // the glow round each: a soft dot
                        const std::string soft = ParticleSvg("soft");
                        std::wstring& glow = fxSeen[soft];
                        if (glow.empty()) { glow = base + L"-h" + I((int)q + 1) + L".svg"; files.list.push_back({glow, fz::Widen(soft)}); }
                        l.fxSvg.push_back(glow);
                    }
                }
            }
            if (l.role == Role::Text || l.shapes.empty() || l.blank) continue;
            if (!l.maskFile.empty()) {   // portraits: the circle-square / squircle mask, made from the outline
                l.maskFile = base + L"_mask.tga";
                const bool map = l.mapShape == L"rounded" || l.mapShape == L"custom";   // (a map is large: a coarse edge shows)
                files.binary.push_back({l.maskFile, MaskTga(l, map ? 256 : 64)});
            }
            if (l.role == Role::Bar) {
                if (l.segments > 0) { l.marksSvg = base + L"-t.svg"; files.list.push_back({l.marksSvg, MarksSvg(l)}); }
                if (l.lowGlow > 0 || l.threatGlow) { l.haloSvg = base + L"-g.svg"; files.list.push_back({l.haloSvg, HaloSvg({ &l }, l.x0, l.y0, l.x1, l.y1, 0.35)}); }
                l.svg = base + L".svg";
                files.list.push_back({l.svg, LayerSvg(l, 1, L"")});
                if (l.bg) {
                    l.bgSvg = base + L"_bg.svg";
                    files.list.push_back({l.bgSvg, LayerSvg(l, 3, L"")});
                }
                if (l.hasStroke) {
                    l.lineSvg = base + L"_line.svg";
                    files.list.push_back({l.lineSvg, LayerSvg(l, 2, L"")});
                }
                if (l.slices.empty() && (l.heal || l.absorb || l.lag || l.rested)) {
                    // heals, shields, rested XP and the lag zone of a bar that fills in one direction:
                    // the whole bar shape in one colour
                    std::vector<Poly> polys;
                    std::vector<std::pair<const Shape*, const Poly*>> pieces;
                    for (const Shape* sh : l.shapes) {
                        bool closed = false;
                        Poly poly = Flatten(*sh, closed);
                        if (closed && poly.size() >= 3) polys.push_back(poly);
                    }
                    size_t k = 0;
                    for (const Shape* sh : l.shapes) {
                        bool closed = false;
                        Poly poly = Flatten(*sh, closed);
                        if (closed && poly.size() >= 3) pieces.push_back({sh, &polys[k++]});
                    }
                    if (!pieces.empty()) {
                        auto overlay = [&](bool on, const wchar_t* suffix, const std::wstring& color, std::wstring& file) {
                            if (!on) return;
                            file = base + suffix;
                            files.list.push_back({file, PolySvg(pieces, l.x0, l.y0, l.x1 - l.x0, l.y1 - l.y0, color)});
                        };
                        overlay(l.heal, L"_heal.svg", l.healColor, l.healSvg);
                        overlay(l.absorb, L"_absorb.svg", l.absorbColor, l.absorbSvg);
                        overlay(l.rested, L"_rested.svg", l.restedColor, l.restedSvg);
                        overlay(l.lag, L"_lag.svg", l.lagColor, l.lagSvg);
                    }
                }
                // 2.4.0: colour variants (power types / green, yellow, red) of the fill picture
                if (!l.variants.empty() && l.slices.empty()) {
                    for (const auto& v : l.variants) {
                        Recolored rc(l, v.second);
                        const std::wstring file = base + L"_v-" + v.first + L".svg";
                        files.list.push_back({file, LayerSvg(rc.layer, 1, L"")});
                        l.variantSvgs.push_back({v.first, file});
                    }
                }
                if (!l.variants.empty() && !l.slices.empty()) {
                    for (const auto& v : l.variants) {
                        Recolored rc(l, v.second);
                        l.variantPatterns.push_back({v.first, base + L"_s%02d_v-" + v.first + L".svg"});
                        for (size_t i = 0; i < l.slices.size(); ++i) {
                            const Slice& s = l.slices[i];
                            std::vector<std::pair<const Shape*, const Poly*>> pieces;
                            for (const auto& pc : s.pieces) pieces.push_back({rc.layer.shapes[pc.first], &pc.second});
                            wchar_t num[8];
                            std::swprintf(num, 8, L"%02d", static_cast<int>(i + 1));
                            files.list.push_back({base + L"_s" + num + L"_v-" + v.first + L".svg", PolySvg(pieces, s.x0, s.y0, s.x1 - s.x0, s.y1 - s.y0, L"")});
                        }
                    }
                }
                if (!l.slices.empty()) {
                    l.slicePattern = base + L"_s%02d.svg";
                    if (l.heal) l.healPattern = base + L"_h%02d.svg";
                    if (l.absorb) l.absorbPattern = base + L"_a%02d.svg";
                    if (l.rested) l.restedPattern = base + L"_r%02d.svg";
                    if (l.lag) l.lagPattern = base + L"_l%02d.svg";
                    for (size_t i = 0; i < l.slices.size(); ++i) {
                        const Slice& s = l.slices[i];
                        std::vector<std::pair<const Shape*, const Poly*>> pieces;
                        for (const auto& pc : s.pieces) pieces.push_back({l.shapes[pc.first], &pc.second});
                        wchar_t num[8];
                        std::swprintf(num, 8, L"%02d", static_cast<int>(i + 1));
                        int sw = s.x1 - s.x0, sh = s.y1 - s.y0;
                        files.list.push_back({base + L"_s" + num + L".svg", PolySvg(pieces, s.x0, s.y0, sw, sh, L"")});
                        if (l.heal) files.list.push_back({base + L"_h" + num + L".svg", PolySvg(pieces, s.x0, s.y0, sw, sh, l.healColor)});
                        if (l.absorb) files.list.push_back({base + L"_a" + num + L".svg", PolySvg(pieces, s.x0, s.y0, sw, sh, l.absorbColor)});
                        if (l.rested) files.list.push_back({base + L"_r" + num + L".svg", PolySvg(pieces, s.x0, s.y0, sw, sh, l.restedColor)});
                        if (l.lag) files.list.push_back({base + L"_l" + num + L".svg", PolySvg(pieces, s.x0, s.y0, sw, sh, l.lagColor)});
                    }
                }
                continue;
            }
            if (l.role == Role::Portrait || l.role == Role::Map || l.role == Role::CastIcon) {
                l.svg = base + L".svg";
                files.list.push_back({l.svg, LayerSvg(l, 1, L"")});
                if (l.hasStroke) {
                    l.lineSvg = base + L"_line.svg";
                    files.list.push_back({l.lineSvg, LayerSvg(l, 2, L"")});
                }
                continue;
            }
            l.svg = base + L".svg";
            files.list.push_back({l.svg, LayerSvg(l, 0, L"flat")});
            if (!l.nine.on) MakeSoft(l, base, files.list);
            if (l.role == Role::Picture && !l.nine.on && l.item && l.item->frames.empty() && Turns(l, p)) MakeTurns(l, base, files.list);
            if (l.role == Role::Picture && l.item && !l.item->frames.empty() && !l.nine.on) {
                l.framesSvg = base + L"-f%02d.svg";   // "-": see below
                OutLayer f = l;
                for (size_t k = 0; k < l.item->frames.size(); ++k) {
                    f.shapes = { &l.item->frames[k] };
                    wchar_t num[8];
                    std::swprintf(num, 8, L"%02d", static_cast<int>(k + 1));
                    files.list.push_back({base + L"-f" + num + L".svg", LayerSvg(f, 0, L"flat")});
                }
            }
            if (l.nine.on) {   // 2.3.0: shape layers of a parent with stretch = fit
                // "-": layer ids never hold one, so these names can't meet another layer's files
                l.nine.file = base + L"_9-%d.svg";
                for (int k = 1; k <= 9; ++k) files.list.push_back({base + L"_9-" + I(k) + L".svg", NinePieceSvg(l, l.nine, k)});
            }
            if (l.role == Role::Picture && !d.uiName.empty()) l.tint = TintFiles(files.list, before, d.style.accent, &l.tintSoft, l.uiPart == L"accent");
        }
        if (p.type == L"Player Frame" && p.any) {   // the combat flash: the Widget's own outline
            std::vector<const OutLayer*> seen;
            for (const OutLayer& l : p.layers)
                if (!l.disabled && !l.shapes.empty() && (l.role == Role::Picture || l.role == Role::Bar || l.role == Role::Portrait || l.role == Role::CastIcon)) seen.push_back(&l);
            if (!seen.empty()) {
                p.flashSvg = L"parts/" + p.id + L"-flash.svg";
                files.list.push_back({p.flashSvg, HaloSvg(seen, p.x0, p.y0, p.x1, p.y1, 0.4)});
            }
        }
    }
    // 2.3.0: the style kit, parts/style_<part>.svg and, for stretchable parts, parts/style_<part>_1..9.svg
    for (StylePart& sp : d.style.parts) {
        const OutLayer& l = d.parents[sp.parent].layers[sp.layer];
        const std::wstring base = L"parts/style_" + sp.name;
        const size_t before = files.list.size();
        sp.svg = base + L".svg";
        files.list.push_back({sp.svg, LayerSvg(l, 0, L"flat")});
        if (sp.nine.on) {
            sp.nine.file = base + L"_%d.svg";
            for (int k = 1; k <= 9; ++k) files.list.push_back({base + L"_" + I(k) + L".svg", NinePieceSvg(l, sp.nine, k)});
        }
        sp.tint = TintFiles(files.list, before, d.style.accent, nullptr, false);
        if (!sp.mask.empty()) files.binary.push_back({sp.mask, MaskTga(l)});   // 2.4.0: the slot mask
    }
}

// 2.4.0: variants = { mana = "parts/..", ... }
std::wstring VariantsLua(const std::vector<std::pair<std::wstring, std::wstring>>& v) {
    FZ_TRACE();
    std::wstring s = L"variants = {";
    for (size_t i = 0; i < v.size(); ++i) s += (i ? L", " : L" ") + v[i].first + L" = " + LuaString(v[i].second);
    return s + L" }";
}

std::wstring NineLua(const NineSlice& n) {
    FZ_TRACE();
    return L"nine = { file = " + LuaString(n.file) + L", l = " + I(n.l) + L", t = " + I(n.t) + L", r = " + I(n.r) + L", b = " + I(n.b) + L" }";
}

// control = { kind = "toggle", bind = "general.scale", part = "box", options = { { value = .., label = .. } }, page = ".." }
std::wstring ControlLua(const ControlInfo& c) {
    FZ_TRACE();
    std::vector<std::wstring> f;
    if (!c.kind.empty()) f.push_back(L"kind = " + LuaString(c.kind));
    if (!c.bind.empty()) f.push_back(L"bind = " + LuaString(c.bind));
    if (!c.kind.empty() && !c.part.empty()) f.push_back(L"part = " + LuaString(c.part));
    if (!c.options.empty()) {
        std::wstring o = L"options = {";
        for (size_t i = 0; i < c.options.size(); ++i) {
            o += (i ? L", " : L" ") + std::wstring(L"{ value = ") + LuaString(c.options[i].first) + L", label = " + LuaString(c.options[i].second) + L" }";
        }
        f.push_back(o + L" }");
    }
    if (!c.page.empty()) f.push_back(L"page = " + LuaString(c.page));
    if (!c.def.empty()) f.push_back(L"default = " + LuaValue(c.def));
    if (c.locked) f.push_back(L"locked = true");
    std::wstring s = L"control = {";
    for (size_t i = 0; i < f.size(); ++i) s += (i ? L", " : L" ") + f[i];
    return s + L" }";
}

const wchar_t* BagKind(Role r) {
    FZ_TRACE();
    switch (r) {
        case Role::BagItems: return L"bagitems";
        case Role::BagSearch: return L"bagsearch";
        case Role::BagMoney: return L"bagmoney";
        case Role::BagCurrency: return L"bagcurrency";
        case Role::BagBar: return L"bagbar";
        case Role::BagTools: return L"bagtools";
        default: return nullptr;
    }
}

std::wstring LayerLua(const OutParent& p, const OutLayer& l) {
    FZ_TRACE();
    std::wstring s = L"                { id = " + LuaString(l.id) + L", name = " + LuaString(l.name) + L", ";
    if (l.item && l.item->HasProp(L"fz.id")) s += L"fzid = " + LuaString(l.item->Prop(L"fz.id")) + L", ";   // the Designer's ID (0.7)
    auto box = [&]() {
        return L"x = " + I(l.x0 - p.x0) + L", y = " + I(l.y0 - p.y0) + L", w = " + I(l.x1 - l.x0) + L", h = " +
               I(l.y1 - l.y0);
    };
    auto file = [&](const wchar_t* key, const std::wstring& v) {
        return v.empty() ? std::wstring() : std::wstring(L", ") + key + L" = " + LuaString(v);
    };
    const std::wstring ind = L"\n                  ";
    switch (l.role) {
        case Role::Bar: {
            s += L"kind = \"bar\", source = " + LuaString(l.source) + L", direction = " + LuaString(l.direction) +
                 L", preview = " + Num3(l.preview) + L"," + ind + box() + file(L"svg", l.svg) + file(L"bg", l.bgSvg) +
                 file(L"line", l.lineSvg);
            if (!l.shapes.empty()) {   // the colour it is seen in: the addon keeps the accent the player chose away from it
                const Shape& f = *l.shapes.back();
                const uint32_t c = f.hasFill && !f.fill.stops.empty() ? f.fill.stops[f.fill.stops.size() / 2].color : f.fillColor;
                s += L", tone = " + LuaString(Color(c));
            }
            if (l.heal) s += L"," + ind + L"heal = { color = " + LuaString(l.healColor) + file(L"svg", l.healSvg) + L" }";
            if (l.absorb) s += L"," + ind + L"absorb = { color = " + LuaString(l.absorbColor) + file(L"svg", l.absorbSvg) + L" }";
            if (l.rested) s += L"," + ind + L"rested = { color = " + LuaString(l.restedColor) + file(L"svg", l.restedSvg) + L" }";
            if (l.lag) s += L"," + ind + L"lag = { color = " + LuaString(l.lagColor) + file(L"svg", l.lagSvg) + L" }";
            if (l.spark) s += L", spark = true";
            if (l.lowGlow > 0) s += L", lowGlow = " + I(l.lowGlow);
            if (l.threatGlow) s += L", threatGlow = true";
            if (l.tickSpark) s += L", tickSpark = true";
            if (l.ease > 0 || l.segments > 0) s += L", ease = " + I(l.ease);
            if (l.segments > 0 || l.source == L"uf.player.xp") s += L", segments = " + I(l.segments);   // 2.4.0: XP bars always say it (0 = off; the addon's default is 10)
            if (!l.marksSvg.empty()) s += L"," + ind + L"marks = { svg = " + LuaString(l.marksSvg) + L", pad = " + I(kMarkPad) + L" }";
            if (!l.haloSvg.empty()) s += L"," + ind + L"glow = { svg = " + LuaString(l.haloSvg) + L", pad = " + I(kHaloPad) + L" }";
            if (!l.colorMode.empty()) s += L", colorMode = " + LuaString(l.colorMode);
            if (!l.variantSvgs.empty()) s += L"," + ind + VariantsLua(l.variantSvgs);
            if (!l.slices.empty()) {
                s += L"," + ind + L"slices = { file = " + LuaString(l.slicePattern);
                if (!l.healPattern.empty()) s += L", heal = " + LuaString(l.healPattern);
                if (!l.absorbPattern.empty()) s += L", absorb = " + LuaString(l.absorbPattern);
                if (!l.restedPattern.empty()) s += L", rested = " + LuaString(l.restedPattern);
                if (!l.lagPattern.empty()) s += L", lag = " + LuaString(l.lagPattern);
                if (!l.variantPatterns.empty()) s += L"," + ind + L"    " + VariantsLua(l.variantPatterns);
                s += L", length = " + I(static_cast<int>(std::lround(l.pathLength)));
                const auto edge = [&](const Pt* q) {   // in parts of the layer's size, so it goes along when that changes
                    const double w = std::max(1, p.x1 - p.x0), h = std::max(1, p.y1 - p.y0);
                    std::wstring t = L"{ ";
                    for (int k = 0; k < 2; ++k) t += (k ? L", " : L"") + Num3((q[k].x - p.x0) / w) + L", " + Num3((q[k].y - p.y0) / h);
                    return t + L" }";
                };
                bool edges = l.spark;
                for (const Slice& sl : l.slices) edges = edges && sl.hasEdge;
                if (edges) s += L", last = " + edge(l.slices.back().to);
                for (const Slice& sl : l.slices) {
                    s += L"," + ind + L"    { x = " + I(sl.x0 - p.x0) + L", y = " + I(sl.y0 - p.y0) + L", w = " +
                         I(sl.x1 - sl.x0) + L", h = " + I(sl.y1 - sl.y0) + L", dir = " + LuaString(sl.dir) +
                         L", f0 = " + Num3(sl.f0) + L", f1 = " + Num3(sl.f1) + (sl.fade ? L", fade = true" : L"") + (edges ? L", edge = " + edge(sl.from) : L"") + L" }";
                }
                s += ind + L"}";
            }
            break;
        }
        case Role::Text:
            s += L"kind = \"text\", text = " + LuaString(l.text) + L"," + ind + L"preview = " + LuaString(l.preview_text) +
                 L", size = " + Num(l.size) + L", justifyH = " + LuaString(l.justify) + L", color = " +
                 LuaString(l.color) + L", outline = " + LuaString(l.outline) + (l.cutText ? L", fit = false" : L"") + L"," + ind + box();
            if (!l.nameFormat.empty()) s += L", nameFormat = " + LuaString(l.nameFormat);
            break;
        case Role::Portrait:
            s += L"kind = \"portrait\", unit = " + LuaString(l.unit) + L", shape = " + LuaString(l.mapShape) + L"," +
                 ind + box() + file(L"svg", l.svg) + file(L"line", l.lineSvg);
            if (l.model) s += L", model = true";
            if (!l.maskFile.empty()) s += L", mask = " + LuaString(l.maskFile);
            break;
        case Role::Elite:
            s += L"kind = \"elite\", unit = " + LuaString(l.unit) + L"," + ind + box() + file(L"svg", l.svg);
            break;
        case Role::CastIcon:
            s += L"kind = \"casticon\", unit = " + LuaString(l.unit) + L", shape = " + LuaString(l.mapShape) + L"," +
                 ind + box() + file(L"svg", l.svg) + file(L"line", l.lineSvg);
            break;
        case Role::Map:
            if (!l.maskFile.empty()) s += L"mask = " + LuaString(l.maskFile) + L", ";
            s += L"kind = \"minimap\", shape = " + LuaString(l.mapShape) + L"," + ind + box() + file(L"svg", l.svg) +
                 file(L"line", l.lineSvg);
            break;
        case Role::ActionBar: {
            // one layer = one Blizzard bar; the parent's actionbar.count is not passed on any more
            const bool named = l.bar == L"pet" || l.bar == L"stance";
            s += L"kind = \"actionbar\", bar = " + (named ? LuaString(l.bar) : l.bar) + L", buttons = " + I(l.buttons) +
                 L", rows = " + I(l.rows) + L"," + ind + box() + file(L"svg", l.svg);
            break;
        }
        case Role::Aura:
            s += L"kind = \"aura\", filter = " + LuaString(l.filter) + L", count = " + I(l.count) + L", unit = " +
                 LuaString(l.unit) + L", style = " + LuaString(l.auraStyle.empty() ? L"bars" : l.auraStyle) + L", back = " + LuaString(l.auraBack) + L"," + ind + box() +
                 file(L"svg", l.svg);
            break;
        case Role::Meter:
            s += L"kind = \"meter\", mode = " + LuaString(l.mode) + L", rows = " + I(l.meterRows) + L"," + ind + box() +
                 file(L"svg", l.svg);
            break;
        case Role::Chat:
            s += L"kind = \"chat\"," + ind + box() + file(L"svg", l.svg);
            break;
        case Role::ChatInput:
            s += L"kind = \"chatinput\"," + ind + box() + file(L"svg", l.svg);
            break;
        case Role::QuestList:
            s += L"kind = \"questlist\", size = " + Num(l.size) + L", color = " + LuaString(l.color) + L", bars = " +
                 (l.questBars ? L"true" : L"false") + L"," + ind + box() + file(L"svg", l.svg);
            break;
        case Role::Button:
            s += L"kind = \"button\", action = " + LuaString(l.action) + (l.blank ? L", blank = true" : L"") + L"," + ind + box() + file(L"svg", l.svg);
            if (l.clickLine > 0) {   // x, y, w, h of every rectangle its line is clicked in
                s += L"," + ind + L"clicks = {";
                for (const ClickTile& t : l.clickTiles) s += L" " + I(t.x) + L"," + I(t.y) + L"," + I(t.w) + L"," + I(t.h) + L",";
                s += L" }";
            }
            break;
        case Role::MicroMenu:
            s += L"kind = \"micromenu\"," + ind + box() + file(L"svg", l.svg);
            break;
        case Role::Bags:
            s += L"kind = \"bags\"," + ind + box() + file(L"svg", l.svg);
            break;
        case Role::BagItems:
        case Role::BagSearch:
        case Role::BagMoney:
        case Role::BagCurrency:
        case Role::BagBar:
        case Role::BagTools:
            s += L"kind = " + LuaString(BagKind(l.role)) + L",";
            if (l.hasTextStyle) s += L" size = " + Num(l.size) + L", color = " + LuaString(l.color) + L",";
            s += ind + box() + file(L"svg", l.svg);
            break;
        case Role::Cooldowns:   // 2.4.0
            s += L"kind = \"cooldowns\",";
            if (l.size > 0) s += L" size = " + Num(l.size) + L",";            // cooldowns.size: icon size in px
            if (l.meterRows >= 0) s += L" gap = " + I(l.meterRows) + L",";      // cooldowns.gap: px between icons
            s += ind + box() + file(L"svg", l.svg);
            break;
        case Role::Extra: {   // Formalize: kind = the role, opts = its own settings (numbers stay numbers)
            s += L"kind = " + LuaString(l.extraKind) + L",";
            if (!l.extraOpts.empty()) {
                s += L" opts = {";
                for (const auto& kv : l.extraOpts) {
                    const std::wstring& v = kv.second;
                    bool num = !v.empty() && v.find_first_not_of(L"0123456789.-") == std::wstring::npos && v != L"-" && v != L".";
                    std::wstring val = num ? v : (v == L"1" || v == L"true") ? L"true" : (v == L"false") ? L"false" : LuaString(v);
                    s += L" [" + LuaString(kv.first) + L"] = " + val + L",";
                }
                s += L" },";
            }
            s += ind + box() + file(L"svg", l.svg);
            break;
        }
        case Role::Custom:
            s += L"kind = \"custom\"," + ind + box() + file(L"svg", l.svg) + L"," + ind + L"code = " + LuaString(l.code);
            {
                // code from a store entry carries the store's signature; the addon checks it before running
                std::string entry, sig;
                if (::fz::store::sign::SignedCode(::fz::Narrow(l.code), entry, sig))
                    s += L"," + ind + L"entry = " + LuaString(::fz::Widen(entry)) + L", sig = " + LuaString(::fz::Widen(sig));
            }
            break;
        default:
            s += L"kind = \"shape\"," + ind + box() + file(L"svg", l.svg);
            break;
    }
    if (l.nine.on && !l.nine.file.empty()) s += L"," + ind + NineLua(l.nine);
    if (l.control.Any()) s += L"," + ind + ControlLua(l.control);
    if (l.alpha < 1) s += L", alpha = " + Num3(std::max(0.0, l.alpha));
    if (std::string b = LayerLook(l.item).blend; !b.empty() && b != "SCREEN") s += L", blend = " + LuaString(fz::Widen(b));   // ADD, MOD, ALPHAKEY, DISABLE
    if (!l.uiPart.empty()) s += L", part = " + LuaString(l.uiPart);   // what its UI's settings do with it
    if (!l.tint.empty()) s += L", tint = " + LuaString(l.tint);   // white pictures, coloured in game (R.Tint)
    if (!l.collapse.empty()) s += L", collapse = " + LuaString(l.collapse);   // 2.4.0
    if (l.disabled) s += L", disabled = true";
    if (!l.softSvg.empty()) {   // its drop shadow and outer glow (R.Soft)
        s += L"," + ind + L"soft = { svg = " + LuaString(l.softSvg) + L", a = {";
        for (double a : l.softAlpha) s += L" " + Num3(a) + L",";
        s += l.tintSoft ? L" }, tint = true }" : L" } }";
    }
    if (l.turnCount > 0)   // itself turned (R.Turns)
        s += L"," + ind + L"turns = { svg = " + LuaString(l.turnSvg) + L", n = " + I(l.turnCount) + L", round = " + fz::Widen(fz::FormatNumber(l.turnRound, 6)) + L", w = " + I(l.turnSide) +
             L", x = " + Num(l.turnX) + L", y = " + Num(l.turnY) + L" }";
    if (std::wstring a = AnimLua(l.item, l.framesSvg); !a.empty()) s += L"," + ind + a;
    if (const std::wstring gs = GroupsLua(l.item, p.x0, p.y0); !gs.empty()) s += L"," + ind + L"links = {" + gs + L" }";
    if (std::wstring a = FxLua(l); !a.empty()) s += L"," + ind + a;
    return s + L" },\n";
}

std::wstring LayoutLua(const Design& d, const std::wstring& stamp, long long unixTime) {
    FZ_TRACE();
    std::wstring s;
    s += L"-- Exported by Formalize Designer. Exporting again replaces it, so edit the design, not this text.\n";
    s += L"-- Format 2, with parts = the slot files it uses. Loaded by Export.lua.\n\n";
    s += L"if not (Formalize and Formalize.RegisterDesign) then\n";
    s += L"    print(\"|cffffb000Formalize: the design \" .. " + LuaString(d.name) +
         L" .. \" needs a newer Formalize addon. Export it again from Formalize Designer, which updates the addon.|r\")\n";
    s += L"    return\nend\n\n";
    s += L"Formalize.RegisterDesign(" + LuaString(d.safe) + L", {\n";
    s += L"    format = 2,\n";
    s += L"    name = " + LuaString(d.name) + L",\n";
    if (!d.author.empty()) s += L"    author = " + LuaString(d.author) + L",\n";
    s += L"    exported = " + LuaString(stamp) + L", exportedAt = " + std::to_wstring(unixTime) + L",\n";
    s += L"    overview = " + LuaString(L"overview.svg") + L",\n";
    if (!d.uiName.empty()) {   // its own tab of settings in game (UiTab.lua)
        s += L"    ui = { name = " + LuaString(d.uiName);
        if (!d.uiStart.empty()) {
            s += L", start = {";
            for (auto& kv : d.uiStart) s += L" [" + LuaString(kv.first) + L"] = " + LuaValue(kv.second) + L",";
            s += L" }";
        }
        if (!d.uiFixed.empty()) s += L", fixed = " + List(d.uiFixed);
        s += L" },\n";
    }
    if (!d.layouts.empty()) {
        s += L"    layouts = {";
        for (auto& e : d.layouts) s += L" { id = " + LuaString(e.first) + L", name = " + LuaString(e.second) + L" },";
        s += L" },\n    layoutActive = " + LuaString(d.layoutActive) + L",\n";
    }
    s += L"    design = { width = " + I(d.pageW) + L", height = " + I(d.pageH) + L" },\n";
    if (!d.style.parts.empty()) {   // 2.3.0: the style kit
        s += L"    style = {\n";
        if (!d.style.font.empty()) s += L"        font = " + LuaString(d.style.font) + L",\n";
        s += L"        accent = " + LuaString(d.style.accent) + L", text = " + LuaString(d.style.text) + L", muted = " +
             LuaString(d.style.muted) + L",\n";
        s += L"        parts = {\n";
        for (const StylePart& sp : d.style.parts) {
            s += L"            [" + LuaString(sp.name) + L"] = { svg = " + LuaString(sp.svg) + L", w = " + I(sp.w) + L", h = " + I(sp.h);
            if (sp.nine.on) s += L",\n                " + NineLua(sp.nine);
            if (sp.hasInner) s += L",\n                inner = { x = " + I(sp.inner[0]) + L", y = " + I(sp.inner[1]) + L", w = " + I(sp.inner[2]) + L", h = " + I(sp.inner[3]) + L" }";
            if (!sp.mask.empty()) s += L", mask = " + LuaString(sp.mask);
            if (!sp.tint.empty()) s += L", tint = " + LuaString(sp.tint);
            s += L" },\n";
        }
        s += L"        },\n";
        s += L"    },\n";
    }
    // 2.4.0: packs (group parents; a design without groups is one "UI" pack). The addon's chooser offers each as one click.
    s += L"    packs = {\n";
    for (const OutPack& k : d.packs) {
        s += L"        { id = " + LuaString(k.id) + L", name = " + LuaString(k.name) + L", kind = " + LuaString(k.kind);
        if (!k.parent.empty()) s += L", parent = " + LuaString(k.parent);
        s += L",\n          parents = " + List(k.parents) + L" },\n";
    }
    s += L"    },\n";
    s += L"    parents = {\n";
    for (const OutParent& p : d.parents) {
        s += L"        {\n";
        s += L"            id = " + LuaString(p.id) + L", name = " + LuaString(p.name) + L", type = " + LuaString(p.type) + L",\n";
        if (p.item && p.item->HasProp(L"fz.id")) s += L"            fzid = " + LuaString(p.item->Prop(L"fz.id")) + L",\n";
        if (!p.unit.empty() || !p.group.empty()) {
            s += L"           ";
            if (!p.unit.empty()) s += L" unit = " + LuaString(p.unit) + L",";
            if (!p.group.empty()) s += L" group = " + LuaString(p.group) + L", count = " + I(p.groupCount) + L"," + (p.group == L"raid" && p.groupColumn != 5 ? L" column = " + I(p.groupColumn) + L"," : std::wstring());
            if (!p.when.empty()) s += L" when = " + LuaString(p.when) + L",";
            s += L"\n";
        }
        if (!p.groupId.empty()) s += L"            groupId = " + LuaString(p.groupId) + L",   -- the group parent (pack) it sits in\n";
        s += L"            hideOthers = " + std::wstring(p.hideOthers ? L"true" : L"false") + L",\n";
        if (p.hideOthers && !p.replaces.empty()) s += L"            replaces = " + List(p.replaces) + L",\n";
        s += L"            slots = " + List(p.slots) + L",\n";
        if (p.disabled) s += L"            disabled = true,   -- hidden in the designer: built but off until turned on in the settings\n";
        if (!p.skinFrames.empty()) {
            s += L"            skin = { frames = " + List(p.skinFrames) + L", strip = " + (p.skinStrip ? L"true" : L"false") + L" },\n";
        }
        if (!p.flashSvg.empty()) s += L"            flash = { svg = " + LuaString(p.flashSvg) + L", pad = " + I(kHaloPad) + L" },   -- its outline: the combat flash\n";
        if (p.settingsWindow) {
            s += L"            settings = { links = " + List(p.links) + L", sections = " + List(p.sections) + L" },\n";
        }
        if (p.offscreen) s += L"            offscreen = true,   -- outside the page: hidden until opened, then centred\n";
        if (p.stack > 0) s += L"            stack = " + I(p.stack) + L",   -- 0 = the bottom; higher is on top\n";
        if (!p.showWhen.empty()) s += L"            showWhen = " + LuaString(p.showWhen) + L",\n";
        if (!p.startValues.empty()) {
            s += L"            startValues = {";
            for (auto& kv : p.startValues) s += L" [" + LuaString(kv.first) + L"] = " + LuaValue(kv.second) + L",";
            s += L" },\n";
        }
        if (!p.fixed.empty()) {
            s += L"            fixed = {";
            for (auto& k : p.fixed) s += L" " + LuaString(k) + L",";
            s += L" },\n";
        }
        if (!p.stretch.empty()) s += L"            stretch = " + LuaString(p.stretch) + L",\n";
        if (!p.movable) s += L"            movable = false,\n";
        if (!p.anchorPoint.empty()) {
            // the point as fractions of the box: LEFT 0, CENTER 0.5, RIGHT 1; TOP 0, BOTTOM 1
            auto fx = [](const std::wstring& pt) { return pt.find(L"LEFT") != std::wstring::npos ? 0.0 : pt.find(L"RIGHT") != std::wstring::npos ? 1.0 : 0.5; };
            auto fy = [](const std::wstring& pt) { return pt.find(L"TOP") != std::wstring::npos ? 0.0 : pt.find(L"BOTTOM") != std::wstring::npos ? 1.0 : 0.5; };
            double tx = 0, ty = 0, tw = d.pageW, th = d.pageH;
            std::wstring to;
            if (!p.anchorTo.empty()) {
                for (const OutParent& q : d.parents)
                    if (&q != &p && q.item && q.item->Prop(L"fz.id") == p.anchorTo) {
                        to = q.id; tx = q.x0; ty = q.y0; tw = q.x1 - q.x0; th = q.y1 - q.y0;
                        break;
                    }
            }
            const double ox = fx(p.anchorPoint), oy = fy(p.anchorPoint);
            const double w = p.x1 - p.x0, h = p.y1 - p.y0;
            // where it is drawn, as an offset from the same point of what it hangs on (unless typed)
            double ax = p.anchorHasX ? p.anchorX : (p.x0 + ox * w) - (tx + ox * tw);
            double ay = p.anchorHasY ? p.anchorY : (p.y0 + oy * h) - (ty + oy * th);
            if (const std::vector<std::string> b = fz::Split(fz::Narrow(p.item ? p.item->Prop(L"anchor.part") : L""), ';'); b.size() == 4) {   // typed as seen from one of its parts
                auto n = [&](size_t i) { return fz::ParseNumber(b[i], 0); };
                if (p.anchorHasX) ax += n(0) + ox * n(2) - (tx + ox * tw);
                if (p.anchorHasY) ay += n(1) + oy * n(3) - (ty + oy * th);
            }
            s += L"            anchor = { point = " + LuaString(p.anchorPoint) + (to.empty() ? L"" : L", to = " + LuaString(to)) +
                 L", x = " + I(static_cast<int>(std::lround(ax))) + L", y = " + I(static_cast<int>(std::lround(ay))) + L" },\n";
        }
        if (std::wstring a = AnimLua(p.item); !a.empty()) s += L"            " + a + L",\n";
        if (const std::wstring gs = GroupsLua(p.item, p.x0, p.y0); !gs.empty()) s += L"            groups = {" + gs + L" },\n";
        s += L"            x = " + I(p.x0) + L", y = " + I(p.y0) + L", w = " + I(p.x1 - p.x0) + L", h = " + I(p.y1 - p.y0) + L",\n";
        if (!p.places.empty() && !p.offscreen) {   // where it sits in each layout
            s += L"            places = {";
            for (const auto& q : p.places) {
                const double x = p.drawnX + q.dx + (p.x0 - p.drawnX) * q.scale, y = p.drawnY + q.dy + (p.y0 - p.drawnY) * q.scale;
                s += L" [" + LuaString(q.id) + L"] = { x = " + I(static_cast<int>(std::lround(x))) + L", y = " + I(static_cast<int>(std::lround(y)));
                if (std::fabs(q.scale - 1) > 1e-4) s += L", s = " + Num3(q.scale);
                if (q.off) s += L", off = true";
                s += L" },";
            }
            s += L" },\n";
        }
        s += L"            layers = {\n";
        for (const OutLayer& l : p.layers) s += LayerLua(p, l);
        s += L"            },\n";
        s += L"        },\n";
    }
    s += L"    },\n";
    s += L"})\n";
    return s;
}

}  // namespace

#include "Export/Layout/WriteSlots.inc"

}  // namespace sx
