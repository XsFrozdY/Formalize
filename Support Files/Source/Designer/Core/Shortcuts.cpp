#include "Core/Shortcuts.h"
#include "Core/Settings.h"
#include "Core/Text.h"
#include "Core/Trace.h"

namespace fz::shortcuts {

const std::vector<Command>& All() {
    FZ_TRACE();
    static const std::vector<Command> all = {
        { "navigate", L"Navigate tool", "H" }, { "select", L"Select tool", "V" }, { "draw", L"Draw tool", "P" }, { "text", L"Text tool", "T" },
        { "pathing", L"Pathing tool", "B" }, { "stretch", L"Stretch tool", "S" },
        { "new", L"New", "Ctrl+N" }, { "save", L"Save", "Ctrl+S" }, { "saveas", L"Save As", "Ctrl+Shift+S" }, { "load", L"Load", "Ctrl+O" },
        { "export", L"Export", "Ctrl+E" }, { "undo", L"Undo", "Ctrl+Z" }, { "redo", L"Redo", "Ctrl+Y" }, { "copy", L"Copy", "Ctrl+C" },
        { "paste", L"Paste", "Ctrl+V" }, { "delete", L"Remove", "Delete" }, { "goto", L"Go to an ID", "Ctrl+G" },
        { "zoomin", L"Zoom in", "Ctrl+Plus" }, { "zoomout", L"Zoom out", "Ctrl+Minus" }, { "zoomreset", L"Show the whole screen", "Ctrl+0" },
        { "help", L"Help bubbles", "F1" },
    };
    return all;
}

std::string Key(const std::string& id) {
    FZ_TRACE();
    for (auto& c : All()) if (id == c.id) return settings::Str("keys." + id, c.start);
    return "";
}

std::wstring Hint(const std::string& id) { FZ_TRACE(); const std::string k = Key(id); return k.empty() ? L"" : L" (" + Widen(k) + L")"; }

void Set(const std::string& id, const std::string& key) {
    FZ_TRACE();
    if (!key.empty()) for (auto& c : All()) if (id != c.id && Key(c.id) == key) settings::Set("keys." + std::string(c.id), "");
    settings::Set("keys." + id, key);
    settings::Save();
}

void Reset() { FZ_TRACE(); for (auto& c : All()) settings::Set("keys." + std::string(c.id), c.start); settings::Save(); }

std::string Of(UINT vk, int mods) {
    FZ_TRACE();
    if (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_MENU || vk == VK_LWIN || vk == VK_RWIN || vk == VK_CAPITAL || !vk) return "";
    std::string k;
    if (mods & 2) k += "Ctrl+";     // (Ui/Panel.h: 1 Shift, 2 Ctrl, 4 Alt)
    if (mods & 4) k += "Alt+";
    if (mods & 1) k += "Shift+";
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return k + (char)vk;
    if (vk >= VK_F1 && vk <= VK_F24) return k + "F" + std::to_string(vk - VK_F1 + 1);
    if (vk == VK_OEM_PLUS || vk == VK_ADD) return k + "Plus";
    if (vk == VK_OEM_MINUS || vk == VK_SUBTRACT) return k + "Minus";
    if (vk == VK_DELETE) return k + "Delete";
    if (vk == VK_INSERT) return k + "Insert";
    if (vk == VK_HOME) return k + "Home";
    if (vk == VK_END) return k + "End";
    if (vk == VK_PRIOR) return k + "Page Up";
    if (vk == VK_NEXT) return k + "Page Down";
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return k + "Num " + (char)('0' + vk - VK_NUMPAD0);
    wchar_t c = (wchar_t)MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR);
    return c > 32 && c < 0x8000 ? k + Narrow(std::wstring(1, c)) : "";
}

std::string Find(UINT vk, int mods) {
    FZ_TRACE();
    const std::string k = Of(vk, mods);
    if (!k.empty()) for (auto& c : All()) if (Key(c.id) == k) return c.id;
    if (k == "Ctrl+Shift+Z") return "redo";   // the other usual key for it, unless it was given to something else
    return "";
}

} // namespace fz::shortcuts
