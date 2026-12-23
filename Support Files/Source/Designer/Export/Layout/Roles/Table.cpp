// The addon export: which file reads which role.
#include "Role.h"

namespace sx {

bool RoleIn::Read() {
    FZ_TRACE();
    static const std::map<Role, bool (RoleIn::*)()> kAll = {
        { Role::Bar, &RoleIn::Bar },
        { Role::Text, &RoleIn::Text },
        { Role::Portrait, &RoleIn::Portrait },
        { Role::CastIcon, &RoleIn::CastIcon },
        { Role::Elite, &RoleIn::Elite },
        { Role::Map, &RoleIn::Map },
        { Role::ActionBar, &RoleIn::ActionBar },
        { Role::Aura, &RoleIn::Aura },
        { Role::Meter, &RoleIn::Meter },
        { Role::QuestList, &RoleIn::QuestList },
        { Role::Button, &RoleIn::Button },
        { Role::Extra, &RoleIn::Extra },
        { Role::Cooldowns, &RoleIn::Cooldowns },
        { Role::BagMoney, &RoleIn::BagTexts },
        { Role::BagCurrency, &RoleIn::BagTexts },
        { Role::BagSearch, &RoleIn::BagTexts },
        { Role::BagTools, &RoleIn::BagTexts },
        { Role::Custom, &RoleIn::Custom },
    };
    auto it = kAll.find(l.role);   // (chat, micro menu, bags, pictures: nothing of their own to read)
    return it == kAll.end() || (this->*it->second)();
}

}  // namespace sx
