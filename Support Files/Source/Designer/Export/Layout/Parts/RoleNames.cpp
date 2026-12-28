// The addon export. The roles by name.
#include "Parts.h"

namespace sx {

// The Update 1 roles: each is built by the addon's Extras*.lua under its own name.
const std::set<std::wstring>& ExtraRoles() {
    static const std::set<std::wstring> r = {
        L"plugin", L"pvpicon", L"restedicon", L"fps", L"status", L"mail", L"addonbox", L"pethappy", L"ammo", L"leaveflight", L"threatmeter", L"floattext",
        L"nameplate", L"procoverlay", L"combopips", L"totems", L"durability", L"bagspace", L"gold", L"reptracker",
        L"xphour", L"raidcd", L"dr", L"raidtools", L"mounts", L"hearth", L"lockouts", L"notes",
    };
    return r;
}

Role RoleFrom(const std::wstring& r) {
    FZ_TRACE();
    std::wstring s = Lower(Trim(r));
    if (s == L"text") return Role::Text;
    if (s == L"portrait") return Role::Portrait;
    if (s == L"elite") return Role::Elite;
    if (s == L"map" || s == L"minimap") return Role::Map;
    if (s == L"actionbar") return Role::ActionBar;
    if (s == L"aura") return Role::Aura;
    if (s == L"meter") return Role::Meter;
    if (s == L"custom") return Role::Custom;
    if (s == L"bar") return Role::Bar;
    if (s == L"casticon") return Role::CastIcon;
    if (s == L"chat") return Role::Chat;
    if (s == L"chatinput") return Role::ChatInput;
    if (s == L"questlist") return Role::QuestList;
    if (s == L"button" || s == L"blank") return Role::Button;
    if (s == L"micromenu") return Role::MicroMenu;
    if (s == L"bags") return Role::Bags;
    if (s == L"bagitems") return Role::BagItems;
    if (s == L"bagsearch") return Role::BagSearch;
    if (s == L"bagmoney") return Role::BagMoney;
    if (s == L"bagcurrency") return Role::BagCurrency;
    if (s == L"bagbar") return Role::BagBar;
    if (s == L"bagtools") return Role::BagTools;
    if (s == L"cooldowns") return Role::Cooldowns;   // 2.4.0
    if (ExtraRoles().count(s)) return Role::Extra;
    return Role::Picture;
}

const wchar_t* RoleLabel(Role r) {
    FZ_TRACE();
    switch (r) {
        case Role::Bar: return L"bar";
        case Role::Text: return L"text";
        case Role::Portrait: return L"portrait";
        case Role::Elite: return L"elite icon";
        case Role::Map: return L"minimap";
        case Role::ActionBar: return L"action bar";
        case Role::Aura: return L"auras";
        case Role::Meter: return L"meter";
        case Role::Custom: return L"custom code";
        case Role::CastIcon: return L"cast icon";
        case Role::Chat: return L"chat (the real chat moves here)";
        case Role::ChatInput: return L"chat input line";
        case Role::QuestList: return L"quest list";
        case Role::Button: return L"button";
        case Role::MicroMenu: return L"micro menu (the real micro buttons move here)";
        case Role::Bags: return L"bag buttons (the real bag buttons move here)";
        case Role::BagItems: return L"bag window items";
        case Role::BagSearch: return L"bag window search box";
        case Role::BagMoney: return L"bag window money";
        case Role::BagCurrency: return L"bag window currencies";
        case Role::BagBar: return L"bag window bag slots";
        case Role::BagTools: return L"bag window toolbar";
        case Role::Cooldowns: return L"cooldowns (your spells on cooldown)";
        case Role::Extra: return L"extra";
        default: return L"picture";
    }
}

}  // namespace sx
