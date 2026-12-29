// The addon export. Blizzard's windows and frames: which a design skins or stands in for.
#include "Parts.h"

namespace sx {

struct SkinDefault {
    const wchar_t* type;
    const wchar_t* frames;   // ';'-separated, the first that exists in game wins
};

const SkinDefault kSkinDefaults[] = {
    {L"Game Menu", L"GameMenuFrame"},
    {L"Character Window", L"CharacterFrame"},
    {L"Spellbook", L"PlayerSpellsFrame;SpellBookFrame"},
    {L"Talents", L"PlayerSpellsFrame;ClassTalentFrame;PlayerTalentFrame;TalentFrame"},
    {L"Quest Log", L"QuestLogFrame;QuestMapFrame;WorldMapFrame"},
    {L"Social Window", L"FriendsFrame"},
    {L"Guild Window", L"CommunitiesFrame;GuildFrame"},
    {L"Group Finder", L"PVEFrame;LFGParentFrame;LFDParentFrame"},
    {L"PvP Window", L"PVPUIFrame;PVPFrame;PVPParentFrame"},
    {L"Collections", L"CollectionsJournal"},
    {L"Achievements", L"AchievementFrame"},
    {L"Calendar", L"CalendarFrame"},
    // Bag Window: sUIte's own one-bag window since 2.3.0, no longer a skin
    {L"Bank", L"BankFrame"},
    {L"Mail", L"MailFrame"},
    {L"Merchant", L"MerchantFrame"},
    {L"Auction House", L"AuctionHouseFrame;AuctionFrame"},
    {L"Trade", L"TradeFrame"},
    {L"Gossip", L"GossipFrame"},
    {L"Quest Dialog", L"QuestFrame"},
    {L"Loot Window", L"LootFrame"},
    {L"Professions", L"ProfessionsFrame;TradeSkillFrame"},
    {L"Macros", L"MacroFrame"},
    {L"Game Settings", L"SettingsPanel;InterfaceOptionsFrame"},
    {L"Dungeon Journal", L"EncounterJournal"},
    {L"Dressing Room", L"DressUpFrame"},
    {L"Inspect", L"InspectFrame"},
    {L"Help", L"HelpFrame"},
    {L"Stable", L"StableFrame;PetStableFrame"},
    {L"Trainer", L"ClassTrainerFrame"},
    {L"Map", L"WorldMapFrame"},
    {L"Loot Roll", L"GroupLootFrame1;GroupLootContainer"},
    {L"Key Bindings", L"FormalizeKeyBindings;KeyBindingFrame;SettingsPanel"},
    {L"Loot History", L"GroupLootHistoryFrame;LootHistoryFrame"},
    // Formalize's own windows (4.x): designed like any window, the plain style-kit look otherwise.
    // A Formalize window is made the first time it opens; the skin waits for it.
    {L"Alt Overview", L"FormalizeAlts"},
    {L"Shopping List", L"FormalizeShopping"},
    {L"Raid and Group Tools", L"FormalizeRaidTools"},
    {L"Forever Bugs", L"FormalizeForeverBugs"},
    {L"Gear Profiles", L"FormalizeWardrobe"},
    {L"Gear Score", L"FormalizeGearScore"},
    {L"In-game Tests", L"FormalizeTestChecklist"},
    {L"Design Chooser", L"FormalizeDesignChooser"},
    {L"Prompts", L"FormalizeAsk;StaticPopup1"},
    // the rest of the game's windows, so a UI can replace every one of them
    {L"Legacy Window", L"LegacySystemFrame"},
    {L"Guild Bank", L"GuildBankFrame"},
    {L"Open Mail", L"OpenMailFrame"},
    {L"Book", L"ItemTextFrame"},
    {L"Flight Map", L"TaxiFrame;FlightMapFrame"},
    {L"Tabard Designer", L"TabardFrame"},
    {L"Petition", L"PetitionFrame"},
    {L"Ready Check", L"ReadyCheckFrame"},
    {L"Dungeon Ready", L"LFGDungeonReadyDialog"},
    {L"Colour Picker", L"ColorPickerFrame"},
    {L"AddOn List", L"AddonList"},
    {L"Chat Settings", L"ChatConfigFrame"},
    {L"Edit Mode", L"EditModeManagerFrame"},
    {L"Edit Mode Settings", L"EditModeSystemSettingsDialog"},
    {L"Raid Info", L"RaidInfoFrame"},
    {L"Channels", L"ChannelFrame"},
    {L"Item Socketing", L"ItemSocketingFrame"},
    {L"Barber Shop", L"BarberShopFrame"},
    {L"Report Player", L"ReportFrame"},
    {L"Quest Details", L"QuestLogPopupDetailFrame"},
    {L"Crafting", L"CraftFrame"},
    {L"Wardrobe", L"TransmogFrame;WardrobeFrame"},
    {L"Stack Split", L"StackSplitFrame"},
    {L"Stopwatch and Alarm", L"TimeManagerFrame"},
    {L"Friend Request", L"AddFriendFrame"},
    {L"Group Invite", L"LFGListInviteDialog;LFGInvitePopup"},
    {L"Recipes and Materials", L"FormalizeRecipes"},
    {L"Formalize Group Finder", L"FormalizeGroupFinder"},
    {L"Action Bar Setup", L"FormalizeBarLayout"},
};

// Window parents: their `stretch` defaults to "fit". Every type that skins a window is one.
bool IsWindowType(const std::wstring& type) {
    FZ_TRACE();
    const std::wstring t = Lower(Trim(type));
    if (t == L"settings window" || t == L"custom window" || t == L"bag window") return true;
    for (const SkinDefault& s : kSkinDefaults) if (Lower(s.type) == t) return true;
    return false;
}

std::vector<std::wstring> DefaultSkinFrames(const std::wstring& type) {
    FZ_TRACE();
    std::wstring t = Lower(Trim(type));
    for (const SkinDefault& s : kSkinDefaults) {
        if (Lower(s.type) == t) return Split(s.frames, L';');
    }
    return {};
}

static void AddUnique(std::vector<std::wstring>& list, std::initializer_list<const wchar_t*> names) {
    FZ_TRACE();
    for (const wchar_t* n : names) {
        if (std::find(list.begin(), list.end(), std::wstring(n)) == list.end()) list.push_back(n);
    }
}

// The Blizzard frames a parent replaces (EXPORT_FORMAT.md, "replaces"; only written when hide.others is on).
// Every name is listed; the addon skips names that don't exist on the client.
std::vector<std::wstring> ReplacedFrames(const OutParent& p) {
    FZ_TRACE();
    std::vector<std::wstring> out;
    if (p.settingsWindow || !p.skinFrames.empty()) return out;
    const std::wstring t = Lower(p.type);
    auto hasRole = [&](Role r) {
        for (const OutLayer& l : p.layers) {
            if (l.role == r) return true;
        }
        return false;
    };
    auto hasSource = [&](const wchar_t* source) {
        for (const OutLayer& l : p.layers) {
            if (l.role == Role::Bar && l.source == source) return true;
        }
        return false;
    };
    if (p.group == L"party") {
        AddUnique(out, {L"PartyFrame", L"PartyMemberFrame1", L"PartyMemberFrame2", L"PartyMemberFrame3",
                        L"PartyMemberFrame4", L"CompactPartyFrame"});
    } else if (p.group == L"raid") {
        AddUnique(out, {L"CompactRaidFrameContainer", L"CompactRaidFrameManager"});
    } else if (p.group == L"boss") {
        AddUnique(out, {L"BossTargetFrameContainer", L"Boss1TargetFrame", L"Boss2TargetFrame", L"Boss3TargetFrame",
                        L"Boss4TargetFrame", L"Boss5TargetFrame"});
    } else if (p.group == L"arena") {
        AddUnique(out, {L"ArenaEnemyFramesContainer", L"ArenaEnemyFrames"});
    } else if (p.unit == L"player") {
        AddUnique(out, {L"PlayerFrame"});
        if (hasSource(L"uf.player.cast")) AddUnique(out, {L"PlayerCastingBarFrame", L"CastingBarFrame"});
    } else if (p.unit == L"target") {
        AddUnique(out, {L"TargetFrame", L"ComboFrame"});
        if (hasSource(L"uf.target.cast")) AddUnique(out, {L"TargetFrameSpellBar"});
    } else if (p.unit == L"targettarget") {
        AddUnique(out, {L"TargetFrameToT"});
    } else if (p.unit == L"focus") {
        AddUnique(out, {L"FocusFrame"});
    } else if (p.unit == L"focustarget") {
        AddUnique(out, {L"FocusFrameToT"});
    } else if (p.unit == L"pet") {
        AddUnique(out, {L"PetFrame"});
    }
    const bool actionBars = t == L"action bars";
    if (actionBars) {
        AddUnique(out, {L"MainMenuBar", L"MainActionBar", L"MainMenuBarArtFrame", L"MultiBarBottomLeft",
                        L"MultiBarBottomRight", L"MultiBarRight", L"MultiBarLeft", L"MultiBar5", L"MultiBar6",
                        L"MultiBar7", L"StanceBar", L"StanceBarFrame", L"PetActionBar", L"PetActionBarFrame",
                        L"PossessBar", L"PossessBarFrame"});
    } else {
        // action bar layers in another parent: the Blizzard bars they take over
        for (const OutLayer& l : p.layers) {
            if (l.role != Role::ActionBar) continue;
            if (l.bar == L"1") AddUnique(out, {L"MainMenuBar", L"MainActionBar", L"MainMenuBarArtFrame"});
            else if (l.bar == L"2") AddUnique(out, {L"MultiBarBottomLeft"});
            else if (l.bar == L"3") AddUnique(out, {L"MultiBarBottomRight"});
            else if (l.bar == L"4") AddUnique(out, {L"MultiBarRight"});
            else if (l.bar == L"5") AddUnique(out, {L"MultiBarLeft"});
            else if (l.bar == L"6") AddUnique(out, {L"MultiBar5"});
            else if (l.bar == L"7") AddUnique(out, {L"MultiBar6"});
            else if (l.bar == L"8") AddUnique(out, {L"MultiBar7"});
            else if (l.bar == L"pet") AddUnique(out, {L"PetActionBar", L"PetActionBarFrame"});
            else if (l.bar == L"stance") AddUnique(out, {L"StanceBar", L"StanceBarFrame"});
        }
    }
    if (t == L"pet bar") AddUnique(out, {L"PetActionBar", L"PetActionBarFrame"});
    if (t == L"stance bar") AddUnique(out, {L"StanceBar", L"StanceBarFrame"});
    if (t == L"micro menu" || hasRole(Role::MicroMenu)) AddUnique(out, {L"MicroMenuContainer", L"MicroMenu", L"MicroButtonAndBagsBar"});
    if (hasRole(Role::Bags)) AddUnique(out, {L"BagsBar"});
    if (t == L"cast bar") AddUnique(out, {L"PlayerCastingBarFrame", L"CastingBarFrame"});
    if (t == L"xp bar" || hasSource(L"uf.player.xp")) {
        AddUnique(out, {L"MainStatusTrackingBarContainer", L"SecondaryStatusTrackingBarContainer",
                        L"StatusTrackingBarManager", L"MainMenuExpBar", L"ReputationWatchBar", L"MainMenuBarMaxLevelBar"});
    }
    if (t == L"reputation bar") AddUnique(out, {L"ReputationWatchBar", L"SecondaryStatusTrackingBarContainer"});
    if (t == L"mini map") {
        AddUnique(out, {L"MinimapBorder", L"MinimapBorderTop", L"MinimapZoneTextButton", L"MinimapCluster.BorderTop",
                        L"MiniMapWorldMapButton", L"MinimapToggleButton", L"MinimapZoomIn", L"MinimapZoomOut",
                        L"GameTimeFrame"});
    }
    if (t == L"chat widget" || hasRole(Role::Chat)) {
        // the real chat is moved in; only its side buttons are hidden
        AddUnique(out, {L"ChatFrameMenuButton", L"ChatFrameChannelButton", L"QuickJoinToastButton", L"ChatFrame1ButtonFrame"});
    }
    if (t == L"quest tracker") AddUnique(out, {L"ObjectiveTrackerFrame", L"QuestWatchFrame", L"WatchFrame"});
    if (t == L"buff bar") AddUnique(out, {L"BuffFrame"});
    if (t == L"debuff bar") AddUnique(out, {L"DebuffFrame"});
    return out;
}

}  // namespace sx
