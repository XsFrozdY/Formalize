---------------------------------------------------------------------- the data catalogues
-- Support Files\Data\text_sources.txt, bar_sources.txt, settings_sections.txt, setting_keys.txt, frame_types.txt:
-- The game's values first, then what Update 1 added. Line: Menu/Path/Label|id|extra.
CAT_UNITS = {
    { "player", "Player", "Aileena Falanaar", "<Moonsong>", "60", "Druid", "Night Elf", "" },
    { "target", "Target", "Gorthak Bloodfang", "<Warsong Raiders>", "61", "Warrior", "Orc", "Elite" },
    { "targettarget", "Target of Target", "Aileena Falanaar", "<Moonsong>", "60", "Druid", "Night Elf", "" },
    { "focus", "Focus", "Thaelis Dawnwhisper", "<Moonsong>", "59", "Priest", "Human", "" },
    { "focustarget", "Focus Target", "Zalinn Duskblade", "<Warsong Raiders>", "58", "Rogue", "Troll", "Rare" },
    { "pet", "Pet", "Nightpaw", "<Aileena's Pet>", "60", "Hunter", "Cat", "" },
}
for i, p in ipairs({ { "Thaelis Dawnwhisper", "Priest", "Human" }, { "Brakka Stonefist", "Warrior", "Orc" }, { "Ilyra Moonvale", "Mage", "Night Elf" }, { "Durn Ironbeard", "Paladin", "Dwarf" } }) do
    CAT_UNITS[#CAT_UNITS + 1] = { "party" .. i, "Party/Party Member " .. i, p[1], "<Moonsong>", "60", p[2], p[3], "" }
end
CAT_UNITS[#CAT_UNITS + 1] = { "raid", "Raid/Raid Member (each)", "Ilyra Moonvale", "<Moonsong>", "60", "Mage", "Night Elf", "" }
for i = 1, 5 do CAT_UNITS[#CAT_UNITS + 1] = { "boss" .. i, "Boss/Boss " .. i, ({ "Onyxia Flamewing", "Magra Stormclaw", "Vorn Ashmaw", "Selith Nightcoil", "Tharn Ironhide" })[i], "<Lair of Onyxia>", "??", "Warrior", "Dragon", "Boss" } end
for i = 1, 5 do CAT_UNITS[#CAT_UNITS + 1] = { "arena" .. i, "Arena/Arena Enemy " .. i, ({ "Raska Venomtooth", "Gruul Skullsplitter", "Sariel Darkwhisper", "Mokra Bonechewer", "Velen Frostgrave" })[i], "<Warsong Raiders>", "60", "Rogue", "Undead", "" } end

function cat_short(label) return label:match("([^/]*)$") end
function cat_unit_texts(u)
    local uid, label, name, guild, level, cls, race, classif = u[1], u[2], u[3], u[4], u[5], u[6], u[7], u[8]
    local p, s = "UF/" .. label .. "/", cat_short(label)
    local rows = {
        { s .. " Name", "name", name }, { s .. " Guild", "guild", guild ~= "" and guild or "<No Guild>" }, { s .. " Level", "level", level },
        { s .. " Class", "class", cls }, { s .. " Race", "race", race }, { s .. " Elite / Rare", "classification", classif ~= "" and classif or "Elite" },
        { s .. " Health #", "health", "9000 / 10000" }, { s .. " Health Current", "health.current", "9000" },
        { s .. " Health Max", "health.max", "10000" }, { s .. " Health %", "health.percent", "90%" },
        { s .. " Health # & %", "health.full", "9000 / 10000 (90%)" }, { s .. " Health Missing", "health.deficit", "-1000" },
        { s .. " Resource #", "power", "4200 / 6000" }, { s .. " Resource Current", "power.current", "4200" },
        { s .. " Resource Max", "power.max", "6000" }, { s .. " Resource %", "power.percent", "70%" },
        { s .. " Resource # & %", "power.full", "4200 / 6000 (70%)" },
        { s .. " Incoming Heal", "heal", "+250" }, { s .. " Incoming Heal %", "heal.percent", "93%" },
        { s .. " Shield", "absorb", "250" }, { s .. " Shield %", "absorb.percent", "95%" },
        { s .. " Cast Name", "cast", "Healing Touch" }, { s .. " Cast Time", "cast.time", "1.4" }, { s .. " Cast %", "cast.percent", "58%" },
        { s .. " Threat %", "threat", "100%" },
    }
    if uid == "player" then
        append(rows, { { "Player XP #", "xp", "27400 / 100000" }, { "Player XP %", "xp.percent", "27.4%" }, { "Player XP Bars (of 20)", "xp.bars", "5 bars in, 15 to go" }, { "Player Rested XP", "xp.rested", "+15000" },
            { "Player Rested XP %", "xp.rested.percent", "15%" }, { "Player XP # % and Rested # %", "xp.full", "27.4K / 100K (27.4%)  Rested 15K (15%)" },
            { "Player Gold", "money", "12g 34s 56c" }, { "Player Combo Points", "combo", "3" } })
    end
    if uid == "pet" then   -- Addition.md: the pet's owner and XP
        append(rows, { { "Pet Owner Name", "owner", "Aileena Falanaar" }, { "Pet XP #", "xp", "4100 / 10000" }, { "Pet XP %", "xp.percent", "41.0%" }, { "Pet XP Bars (of 20)", "xp.bars", "8 bars in, 12 to go" } })
    end
    local out = {}
    for _, r in ipairs(rows) do out[#out + 1] = { p .. r[1], ("uf.%s.%s"):format(uid, r[2]), r[3] } end
    return out
end
function cat_unit_bars(u)
    local uid, label = u[1], u[2]
    local p, s = "UF/" .. label .. "/", cat_short(label)
    local rows = { { s .. " Health", "health", "0.9" }, { s .. " Resource", "power", "0.7" }, { s .. " Cast Bar", "cast", "0.55" }, { s .. " Threat", "threat", "0.8" } }
    if uid == "player" then append(rows, { { "Player XP", "xp", "0.274" }, { "Player Rested XP", "xp.rested", "0.424" }, { "Player Reputation", "reputation", "0.6" } }) end
    if uid == "pet" then append(rows, { { "Pet XP", "xp", "0.41" } }) end
    local out = {}
    for _, r in ipairs(rows) do out[#out + 1] = { p .. r[1], ("uf.%s.%s"):format(uid, r[2]), r[3] } end
    return out
end
CAT_OTHER_TEXTS = {
    { "Chat/Active Tab Name", "chat.tab", "General" }, { "Chat/Channel Name", "chat.channel", "[1. General]" },
    { "Chat/Last Message", "chat.last", "[Thaelis Dawnwhisper]: lfg Deadmines" },
    { "Quest Log/Tracked Quest Title", "quest.title", "The Den" }, { "Quest Log/Tracked Objective", "quest.objective", "Gnarlpine Ursa slain: 4/8" },
    { "Quest Log/Quest Count", "quest.count", "12/25" },
    { "Map/Zone", "map.zone", "Teldrassil" }, { "Map/Subzone", "map.subzone", "Dolanaar" }, { "Map/Coordinates", "map.coords", "55.6, 59.8" },
    { "Minimap/Zone Text", "minimap.zone", "Dolanaar" }, { "Minimap/Clock", "clock.time", "21:37" },
    { "Damage Meter/My DPS", "meter.dps", "1234.5" }, { "Damage Meter/Top Player", "meter.top", "Aileena Falanaar 1234.5" },
    { "Damage Meter/Meter Title", "meter.title", "Damage - Current" },
    { "Threat Meter/My Threat %", "threat.percent", "87%" }, { "Threat Meter/Tank Name", "threat.tank", "Brakka Stonefist" },
    { "System/FPS", "system.fps", "60 fps" }, { "System/Latency", "system.latency", "45 ms" }, { "System/Time", "clock.time", "21:37" },
    { "System/Date", "clock.date", "11 Dec" }, { "Bags/Free Slots", "bags.free", "14/80" },
    { "Bags/Money", "bags.money", "12g 34s 56c" },
    { "Controls/Slider Value", "value", "1" }, { "Controls/List Row Label", "row.label", "Player Frame" },
}
CAT_OTHER_BARS = {
    { "Damage Meter/Row Value", "meter.row", "0.75" }, { "Threat Meter/My Threat", "threat.percent", "0.87" },
    { "Mirror/Breath", "mirror.breath", "0.5" }, { "Mirror/Fatigue", "mirror.fatigue", "0.5" },
    { "Quest Log/Quest Objective Progress (template)", "quest.progress", "0.3" },
    { "Buffs and Debuffs/Aura Time Left (template)", "aura.time", "0.6" },
}
function ch(...)
    local out = {}
    for _, p in ipairs({ ... }) do out[#out + 1] = p[1] .. "=" .. p[2] end
    return table.concat(out, ",")
end
