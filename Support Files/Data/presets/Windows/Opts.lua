function opts(...)
    local out = {}
    for i, p in ipairs({ ... }) do out[i] = p[1] .. "=" .. p[2] end
    return table.concat(out, "|")
end
OPTIONS = {
    ["actionbars.activation"] = opts({ "down", "Activate on down-press" }, { "up", "Activate on release" }, { "both", "Activate on both" }),
    ["names.format"] = opts({ "full", "First and second name" }, { "first", "First name only" }, { "last", "Second name only" }),
    ["threat.show"] = opts({ "always", "Always Visible" }, { "target", "Target Visible" }),
    ["meter.mode"] = opts({ "damage", "Current Damage" }, { "dps", "Current DPS" }, { "taken", "Current Damage Taken" }, { "healing", "Current Healing" },
        { "hps", "Current HPS" }, { "mitigation", "Current Mitigation" }, { "utility", "Current Utility" }, { "impaired", "Time Spent Movement Impaired" }),
    ["meter.segment"] = opts({ "current", "Current fight" }, { "overall", "Overall" }),
    ["buffs.style"] = opts({ "bars", "Bars" }, { "icons", "Icons" }),
    ["buffs.sort"] = opts({ "time", "Time left" }, { "name", "Name" }, { "added", "Order added" }),
    ["raid.when"] = opts({ "raid", "In raids only" }, { "always", "In groups and raids" }),
    ["bags.separate"] = opts({ "none", "Everything in one window" }, { "reagent", "Separate reagent bag" }, { "keys", "Separate keys" }, { "both", "Separate reagents and keys" }),
    ["bags.sort"] = opts({ "az", "A-Z" }, { "za", "Z-A" }, { "most", "Most items" }, { "least", "Least items" }, { "quality", "Quality" }, { "ilvl", "Item level" },
        { "type", "Type" }, { "recent", "Newest first" }),
    ["bags.location"] = opts({ "bags", "Bags" }, { "bank", "Bank" }, { "reagentbank", "Reagent bank" }, { "keys", "Keys" }, { "all", "All" }),
}

-- the pages of the Settings Window: { section, description, { { kind, key, label, knob position } ... } }
SETTINGS_PAGES = {
    { "General", "The size and opacity of every Formalize frame.", { { "slider", "general.scale", "Scale", 0.5 }, { "slider", "general.opacity", "Opacity", 1.0 } } },
    { "Unit Frames", "What the unit frames show.", {
        { "toggle", "unitframes.incomingheal", "Incoming heals on health bars" }, { "toggle", "unitframes.shield", "Shields on health bars" },
        { "toggle", "unitframes.emptybehind", "Empty bar behind every bar" }, { "toggle", "unitframes.classcolors", "Class colours" },
        { "toggle", "unitframes.portraits", "Portraits" }, { "toggle", "unitframes.elite", "Elite, rare and boss icons" },
        { "toggle", "unitframes.guild", "Guild names" }, { "toggle", "unitframes.powercolor", "Resource bars in power colours" },
        { "toggle", "unitframes.healthgradient", "Health bars green to yellow to red" }, { "dropdown", "raid.when", "Raid frames" } } },
    { "Names", "How names are written on every frame.", { { "dropdown", "names.format", "Names" }, { "preview", false, "Preview" } } },
    { "Cast Bars", "The player's, target's and every other cast bar.", {
        { "toggle", "castbar.lag", "Lag bar (latency)" }, { "toggle", "castbar.spark", "Spark" }, { "toggle", "castbar.icon", "Spell icon" } } },
    { "XP Bar", "The XP bar inside the player frame.", {
        { "toggle", "xp.rested", "Rested XP" }, { "toggle", "xp.text", "XP text" }, { "toggle", "xp.segments", "20 segments" } } },
    { "Action Bars", "How the action buttons cast and what they show.", {
        { "dropdown", "actionbars.activation", "Cast" }, { "toggle", "actionbars.showgrid", "Always show empty slots" },
        { "toggle", "actionbars.hotkeys", "Key bindings on buttons" }, { "toggle", "actionbars.macronames", "Macro names on buttons" },
        { "toggle", "cooldowns.enabled", "Formalize cooldown tracker" } } },
    { "Buffs & Debuffs", "Buff and debuff bars or icons.", { { "dropdown", "buffs.style", "Style" }, { "dropdown", "buffs.sort", "Sort auras by" } } },
    { "Threat", "The threat bar under the target frame.", { { "dropdown", "threat.show", "Threat" } } },
    { "Meter", "The meter: click its title in game to switch the mode too.", {
        { "dropdown", "meter.mode", "Mode" }, { "dropdown", "meter.segment", "Fight" }, { "slider", "meter.rows", "Rows", 0.3 } } },
    { "Chat", "Formalize's own chat window.", { { "toggle", "chat.fade", "Fade old messages" }, { "toggle", "chat.timestamps", "Timestamps" },
        { "slider", "chat.fontsize", "Font size", 0.375 } } },
    { "Quest Tracker", "The quest list.", { { "toggle", "quest.bars", "Progress bars for objectives" }, { "toggle", "quest.zones", "Zone headings" } } },
    { "Micro Menu", "Achievements, Housing and the Adventure Guide are never shown.", { { "toggle", "micromenu.shop", "Shop button" } } },
    { "Bags", "Formalize's one-bag window.", {
        { "toggle", "bags.onebag", "All bags in one window" }, { "dropdown", "bags.separate", "Separate" },
        { "dropdown", "bags.location", "Show" }, { "dropdown", "bags.sort", "Sort items by" },
        { "toggle", "bags.sections", "Sort into sections" }, { "value", "bags.sectionorder", "Section order" },
        { "toggle", "bags.virtualstack", "One slot per item (stacks added up)" }, { "toggle", "bags.autofill", "Fill special bags first" },
        { "toggle", "bags.slotcolors", "Colour rings on special bag slots" }, { "toggle", "bags.newglow", "Glow on new items" },
        { "toggle", "bags.junkbutton", "Sell junk button at vendors" }, { "toggle", "bags.itemlevel", "Item level on equipment" },
        { "toggle", "bags.quality", "Quality colour borders" }, { "slider", "bags.columns", "Columns", 0.33 },
        { "slider", "bags.slotsize", "Slot size", 0.4 }, { "value", "bags.character", "Character" } } },
    { "Frames", "Every frame of the designs in use: show it and set its size.", { { "list", "frames" } } },
    { "Profiles", "Saved setups: pick one to use it.", { { "list", "profiles" } } },
}
KIT_PAGE = "Style Kit"   -- a page without a tab: the kit parts only the export reads
ROW_H = 28
