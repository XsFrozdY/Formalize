// The addon export. What a button can do.
#include "Parts.h"

namespace sx {

const std::set<std::wstring>& ButtonActions() {
    FZ_TRACE();
    static const std::set<std::wstring> a = {
        L"settings", L"menu", L"character", L"spellbook", L"talents", L"questlog", L"worldmap", L"social", L"guild",
        L"lfg", L"pvp", L"collections", L"achievements", L"calendar", L"bags", L"macros", L"keybinds", L"help",
        L"shop", L"close",
        L"reset", L"ok", L"cancel",   // 2.3.0: settings windows (profile:<name> is checked apart)
    };
    return a;
}

// A button without button.action: a guess from its name ("Close", "Bag", "Map"...), else the Formalize settings.
std::wstring ButtonActionFromName(const std::wstring& name) {
    FZ_TRACE();
    std::wstring n = Lower(Trim(name));
    // 2.3.0: settings window buttons ("Reset", "Cancel", "OK")
    if (n.find(L"reset") != std::wstring::npos || n.find(L"default") != std::wstring::npos) return L"reset";
    if (n.find(L"cancel") != std::wstring::npos) return L"cancel";
    if (n == L"ok" || n.compare(0, 3, L"ok ") == 0 || (n.size() > 3 && n.compare(n.size() - 3, 3, L" ok") == 0)) return L"ok";
    struct Hint { const wchar_t* word; const wchar_t* action; };
    static const Hint hints[] = {
        {L"close", L"close"}, {L"settings", L"settings"}, {L"gear", L"settings"}, {L"option", L"settings"},
        {L"game menu", L"menu"}, {L"menu", L"menu"}, {L"character", L"character"}, {L"spellbook", L"spellbook"},
        {L"spell", L"spellbook"}, {L"talent", L"talents"}, {L"quest", L"questlog"}, {L"map", L"worldmap"},
        {L"social", L"social"}, {L"friend", L"social"}, {L"guild", L"guild"}, {L"group finder", L"lfg"},
        {L"lfg", L"lfg"}, {L"dungeon", L"lfg"}, {L"pvp", L"pvp"}, {L"collection", L"collections"},
        {L"mount", L"collections"}, {L"achievement", L"achievements"}, {L"calendar", L"calendar"}, {L"bag", L"bags"},
        {L"macro", L"macros"}, {L"keybind", L"keybinds"}, {L"binding", L"keybinds"}, {L"help", L"help"},
        {L"shop", L"shop"}, {L"store", L"shop"},
    };
    for (const Hint& h : hints) {
        if (n.find(h.word) != std::wstring::npos) return h.action;
    }
    return L"settings";
}

}  // namespace sx
