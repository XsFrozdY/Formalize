// Formalize: writing a design so that a new export needs only /reload (checklist 1.11).
//
// WoW only finds files that existed when the game started, and SetSVG takes a file, not
// SVG text. So the addon install makes a pool of empty slot files once
// (Slots\s0001.svg ..., Slots\n001_1..9.svg for nine-slice pictures, Slots\m01.tga for
// masks), and every export writes its pictures into free slots. Each design's Lua is
// kept in Slots\designs\<Name>.lua, and all of them are joined into Export.lua, which
// the .toc always loads. Slots\owners.txt says which design holds which slot.
// Included by Writer.cpp (namespace sx).

namespace {

const int kSvgSlots = 2400, kNineSlots = 160, kMaskSlots = 24;

std::wstring SlotName(wchar_t kind, int n) {
    wchar_t b[32];
    if (kind == L's') std::swprintf(b, 32, L"Slots/s%04d.svg", n);
    else if (kind == L'n') std::swprintf(b, 32, L"Slots/n%03d_%%d.svg", n);   // a pattern: 1..9
    else std::swprintf(b, 32, L"Slots/m%02d.tga", n);
    return b;
}

std::wstring Native(const std::wstring& addon, std::wstring rel) {
    std::replace(rel.begin(), rel.end(), L'/', L'\\');
    return addon + L"\\" + rel;
}

std::wstring Fill9(const std::wstring& pattern, int k) {
    std::wstring s = pattern;
    size_t at = s.find(L"%d");
    if (at != std::wstring::npos) s.replace(at, 2, std::to_wstring(k));
    return s;
}

// The smallest valid pictures: an empty SVG and a 1x1 transparent TGA.
const char* kEmptySvg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"1\" height=\"1\" viewBox=\"0 0 1 1\"/>";
std::string EmptyTga() {
    std::string t(18, '\0');
    t[2] = 2; t[12] = 1; t[14] = 1; t[16] = 32; t[17] = 8 | 0x20;
    t += std::string(4, '\0');
    return t;
}

struct Owners {
    std::map<std::wstring, std::wstring> of;   // slot name -> design (safe name)
    void Load(const std::wstring& addon) {
        std::string bytes;
        if (!ReadWholeFile(addon + L"\\Slots\\owners.txt", bytes, 1u << 24)) return;
        std::wstring text = FromUtf8(bytes);
        size_t pos = 0;
        while (pos < text.size()) {
            size_t end = text.find(L'\n', pos);
            if (end == std::wstring::npos) end = text.size();
            std::wstring line = Trim(text.substr(pos, end - pos));
            pos = end + 1;
            size_t bar = line.find(L'|');
            if (bar != std::wstring::npos) of[line.substr(0, bar)] = line.substr(bar + 1);
        }
    }
    bool Save(const std::wstring& addon) const {
        std::wstring s = L"# Which exported design uses which slot file. Written by Formalize Designer.\n";
        for (const auto& kv : of) s += kv.first + L"|" + kv.second + L"\n";
        return WriteWholeFile(addon + L"\\Slots\\owners.txt", ToUtf8(s));
    }
    // A free slot of this kind; past the pool it makes a new one (then the game needs one restart).
    // Where the last search for a free slot of each kind stopped: during one export slots are only taken (the
    // old ones are given back after it), so the next free one is never before it. (Searching from 1 every
    // time made a big export take minutes: files x slots in use.)
    std::map<wchar_t, int> next;
    std::wstring Take(wchar_t kind, const std::wstring& design, int pool, bool& beyondPool) {
        int& from = next[kind];
        for (int n = std::max(1, from);; ++n) {
            std::wstring name = SlotName(kind, n);
            if (of.count(name)) continue;
            if (n > pool) beyondPool = true;
            of[name] = design;
            from = n + 1;
            return name;
        }
    }
};

} // namespace

// Makes the slot pool in the installed addon. Files that exist are left alone.
bool EnsureSlotPool(const std::wstring& addon, std::wstring& note) {
    if (!MakeFolder(addon + L"\\Slots\\designs")) { note = L"Could not create " + addon + L"\\Slots."; return false; }
    int made = 0;
    auto make = [&](const std::wstring& rel, const std::string& bytes) {
        std::wstring p = Native(addon, rel);
        if (FileExists(p)) return true;
        ++made;
        return WriteWholeFile(p, bytes);
    };
    for (int n = 1; n <= kSvgSlots; ++n) if (!make(SlotName(L's', n), kEmptySvg)) return false;
    for (int n = 1; n <= kNineSlots; ++n)
        for (int k = 1; k <= 9; ++k) if (!make(Fill9(SlotName(L'n', n), k), kEmptySvg)) return false;
    std::string tga = EmptyTga();
    for (int n = 1; n <= kMaskSlots; ++n) if (!make(SlotName(L'm', n), tga)) return false;
    if (made) note = L"Made " + std::to_wstring(made) + L" picture slots (the game needs one full restart to find them).";
    return true;
}

// Joins every Slots\designs\*.lua into Export.lua.
bool WriteExportLua(const std::wstring& addon, std::vector<std::wstring>& names) {
    std::wstring all = L"-- Written by Formalize Designer on every export: every exported design. Do not edit.\n"
                       L"-- It is always listed in Formalize_Addon.toc, so a new export only needs /reload.\n";
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((addon + L"\\Slots\\designs\\*.lua").c_str(), &fd);
    std::vector<std::wstring> files;
    if (h != INVALID_HANDLE_VALUE) {
        do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) files.push_back(fd.cFileName); } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(files.begin(), files.end());
    for (const std::wstring& f : files) {
        std::string bytes;
        if (!ReadWholeFile(addon + L"\\Slots\\designs\\" + f, bytes, 1u << 26)) continue;
        names.push_back(f.substr(0, f.size() - 4));
        // Each design in its own function: its early `return` must not end the whole file.
        all += L"\ndo (function()\n" + FromUtf8(bytes) + L"\nend)() end\n";   // Lua 5.1: no empty ";" statement
    }
    std::wstring tmp = addon + L"\\Export.lua.fztmp";
    if (WriteWholeFile(tmp, ToUtf8(all)) &&
        MoveFileExW(tmp.c_str(), (addon + L"\\Export.lua").c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(tmp.c_str());   // (no half-written leftovers)
    return false;
}

bool WriteDesign(const Design& source, const std::wstring& addonPath, std::wstring& report) {
    Design d = source;   // part file names are filled in here
    std::wstring note;
    if (!EnsureSlotPool(addonPath, note)) {
        report = note + L" Is the folder write-protected?";
        return false;
    }
    Files files;
    MakeParts(d, files);

    // Nine-slice patterns get a group of nine slots; every other picture one slot.
    Owners owners;
    owners.Load(addonPath);
    // The old slots stay until this export is complete, so a failed export keeps the old design working (0.7).
    std::vector<std::wstring> old;
    for (const auto& kv : owners.of) if (kv.second == d.safe) old.push_back(kv.first);
    bool beyond = false;
    std::map<std::wstring, std::wstring> slot;   // part name -> slot name
    std::vector<std::wstring> patterns;
    for (const OutParent& p : d.parents)
        for (const OutLayer& l : p.layers) if (l.nine.on && !l.nine.file.empty()) patterns.push_back(l.nine.file);
    for (const StylePart& sp : d.style.parts) if (sp.nine.on && !sp.nine.file.empty()) patterns.push_back(sp.nine.file);
    for (const std::wstring& pat : patterns) {
        if (slot.count(pat)) continue;
        std::wstring group = owners.Take(L'n', d.safe, kNineSlots, beyond);
        slot[pat] = group;
        for (int k = 1; k <= 9; ++k) slot[Fill9(pat, k)] = Fill9(group, k);
    }
    for (const auto& f : files.list)
        if (!slot.count(f.first)) slot[f.first] = owners.Take(L's', d.safe, kSvgSlots, beyond);
    for (const auto& f : files.binary)
        if (!slot.count(f.first)) slot[f.first] = owners.Take(L'm', d.safe, kMaskSlots, beyond);
    slot[L"overview.svg"] = owners.Take(L's', d.safe, kSvgSlots, beyond);

    // Pictures first, so the Lua never points at a slot that isn't written.
    size_t written = 0;
    for (const auto& f : files.list) {
        if (!WriteWholeFile(Native(addonPath, slot[f.first]), ToUtf8(f.second))) {
            report = L"Could not write " + Native(addonPath, slot[f.first]) + L".";
            return false;
        }
        ++written;
    }
    for (const auto& f : files.binary) {
        if (!WriteWholeFile(Native(addonPath, slot[f.first]), f.second)) {
            report = L"Could not write " + Native(addonPath, slot[f.first]) + L".";
            return false;
        }
        ++written;
    }
    WriteWholeFile(Native(addonPath, slot[L"overview.svg"]), ToUtf8(DesignSvg(d)));

    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t stamp[32];
    std::swprintf(stamp, 32, L"%04u-%02u-%02u %02u:%02u", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
    long long unixTime = static_cast<long long>(std::time(nullptr));
    std::wstring lua = LayoutLua(d, stamp, unixTime);
    // parts = { ["parts/..."] = "Slots/...", ... } right after the design's opening line
    std::wstring map = L"    parts = {\n";
    for (const auto& kv : slot) map += L"        [" + LuaString(kv.first) + L"] = " + LuaString(kv.second) + L",\n";
    map += L"    },\n";
    size_t at = lua.find(L"    format = 2,\n");
    if (at != std::wstring::npos) lua.insert(at, map);
    // Nothing the game reads changes until Export.lua is swapped in whole. If that fails, the
    // design's own file goes back to what it was and the slot list is not saved, so the
    // previous working design stays in game and the next export starts from it.
    const std::wstring designLua = addonPath + L"\\Slots\\designs\\" + d.safe + L".lua";
    const std::wstring backup = designLua + L".fzbak";
    const bool hadOld = GetFileAttributesW(designLua.c_str()) != INVALID_FILE_ATTRIBUTES;
    if (hadOld) CopyFileW(designLua.c_str(), backup.c_str(), FALSE);
    if (!WriteWholeFile(designLua + L".fztmp", ToUtf8(lua)) ||
        !MoveFileExW((designLua + L".fztmp").c_str(), designLua.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW((designLua + L".fztmp").c_str());
        DeleteFileW(backup.c_str());
        report = L"Could not write the design into " + addonPath + L"\\Slots\\designs. The design in game is unchanged.";
        return false;
    }
    std::vector<std::wstring> all;
    if (!WriteExportLua(addonPath, all)) {
        if (hadOld) MoveFileExW(backup.c_str(), designLua.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        else DeleteFileW(designLua.c_str());
        report = L"Could not write " + addonPath + L"\\Export.lua. The design in game is unchanged.";
        return false;
    }
    DeleteFileW(backup.c_str());
    for (const std::wstring& o : old) owners.of.erase(o);
    owners.Save(addonPath);

    report = L"'" + d.name + L"' was exported to " + addonPath + L"\\Export.lua (" + std::to_wstring(written) +
             L" pictures in picture slots).\n\nDesigns in this WoW folder: ";
    for (size_t i = 0; i < all.size(); ++i) report += (i ? L", " : L"") + all[i];
    report += L"\n\n";
    if (!note.empty()) report += note + L"\n\n";
    if (beyond)
        report += L"This export needed more picture slots than the addon had, so new files were made: restart the "
                  L"game fully once. ";
    report += L"In WoW: type /reload. Type /formalize designs to choose which designs are used.";
    return true;
}

// Takes one exported design out of the game: its slots are freed, its design file goes, and
// Export.lua is written again without it (My Stuff: Remove from game).
bool RemoveDesign(const std::wstring& addonPath, const std::wstring& safe, std::wstring& report) {
    const std::wstring designLua = addonPath + L"\\Slots\\designs\\" + safe + L".lua";
    if (GetFileAttributesW(designLua.c_str()) == INVALID_FILE_ATTRIBUTES) { report = L"'" + safe + L"' isn't in this WoW folder."; return false; }
    const std::wstring aside = designLua + L".fzremoved";
    if (!MoveFileExW(designLua.c_str(), aside.c_str(), MOVEFILE_REPLACE_EXISTING)) { report = L"The design file is in use (is the game running?)."; return false; }
    std::vector<std::wstring> all;
    if (!WriteExportLua(addonPath, all)) {
        MoveFileExW(aside.c_str(), designLua.c_str(), MOVEFILE_REPLACE_EXISTING);
        report = L"Could not write Export.lua, so the design stays.";
        return false;
    }
    DeleteFileW(aside.c_str());
    DeleteFileW((addonPath + L"\\Slots\\designs\\" + safe + L".items").c_str());
    Owners owners;
    owners.Load(addonPath);
    for (auto it = owners.of.begin(); it != owners.of.end();) it = it->second == safe ? owners.of.erase(it) : std::next(it);
    owners.Save(addonPath);
    report = L"'" + safe + L"' was taken out of the game. In WoW: type /reload.";
    return true;
}
