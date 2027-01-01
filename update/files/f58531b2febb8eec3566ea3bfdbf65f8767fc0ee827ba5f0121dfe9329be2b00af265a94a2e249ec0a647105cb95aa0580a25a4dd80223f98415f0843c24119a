-- the Widgets of one UI: { name, type, props, layers }
function ui_parents(S, U, title)
    local P, page = {}, U.page or FULL
    local function put(n, t, p, l)
        l = color_auto(name_setting(l))
        if not (OFF_PAGE[n]) and page[1] < 1920 then   -- a smaller page: drawn anywhere on it, then arranged
            local x0, y0, x1, y1 = bounds(l)
            l = moved(l, math.min(0, page[1] - 6 - x1), math.min(0, page[2] - 6 - y1))
        end
        P[#P + 1] = { n, t, p, l }
        return P[#P]
    end
    put("Player Frame", "Player Frame", { unit = "player" }, S.bowed and moved(crescent(S, "player", { xp = true }), 648, 366) or big_frame(S, "player", 400, 722))
    put("Target Frame", "Target Frame", { unit = "target" }, S.bowed and moved(crescent(S, "target", { elite = true, flip = true }), 1082, 366) or big_frame(S, "target", 1220, 722))
    put("Target of Target", "Target of Target Frame", { unit = "targettarget" }, S.bowed and moved(small_crescent(S, "targettarget", { flip = true }), 1282, 392) or moved(S:frame("targettarget", 190, 44, { small = true, flip = true }), 1355, 642))
    put("Threat", "Threat Meter", { ["show.when"] = "target" }, threat(S, 1222, 852, 1538, 882))
    put("Pet Frame", "Pet Frame", { unit = "pet" }, S.bowed and moved(small_crescent(S, "pet", {}), 546, 474) or moved(S:frame("pet", 190, 44, { small = true }), 375, 642))
    put("Focus Frame", "Focus Frame", { unit = "focus" }, S.bowed and moved(small_crescent(S, "focus", { elite = true, flip = true }), 1282, 552) or moved(S:frame("focus", 230, 48, { small = true, elite = true, cast = true }), 620, 560))
    put("Focus Target", "Focus Target Frame", { unit = "focustarget" }, moved(S:frame("focustarget", 170, 44, { small = true }), 860, 560))
    put("Party Frames", "Party Frames", { ["group.count"] = "4" }, moved(S:frame("party1", 168, 44, { small = true }), 2, 2))
    put("Raid Frames", "Raid Frames", { ["group.count"] = "40", ["group.column"] = "10", ["group.when"] = U.healer and "always" or "raid" }, moved(S:raid("raid1"), 150, 267))
    put("Boss Frames", "Boss Frames", { ["group.count"] = "4" }, moved(S:frame("boss1", 210, 46, { small = true, elite = true, cast = true, flip = true }), 1330, 290))
    put("Arena Frames", "Arena Frames", { ["group.count"] = "3", ["make.free"] = "1" }, moved(S:frame("arena1", 210, 46, { small = true, cast = true, flip = true }), 1330, 290))
    for i = 1, 4 do put("Action Bar " .. i, "Action Bars", {}, ab(S, i, 710, 1082 - 56 * i, 1210, 1136 - 56 * i, "Action Bar " .. i)) end
    for i, x in pairs({ [5] = 1863, [6] = 1807, [7] = 3, [8] = 59 }) do put("Action Bar " .. i, "Action Bars", {}, ab(S, i, x, 267, x + 54, 767, "Action Bar " .. i)) end
    table.sort(P, function(a, b) return a[1] < b[1] end)
    put("Stance Bar", "Stance Bar", {}, small_ab(S, "Stance Bar", "stance", 383, 852, 30, "nostance"))
    put("Pet Bar", "Pet Bar", {}, small_ab(S, "Pet Bar", "pet", 383, 890, 30, "nopet"))
    put("Micro Menu", "Micro Menu", {}, micro_menu(S, 379, 1026, 706, 1080))
    put("Bag Bar", "Bag Bar", {}, bag_bar(S, 1214, 1026, 1542, 1080))
    put("Mini Map", "Mini Map", {}, minimap(S, 1666, 6, 252))
    put("Buffs", "Buff Bar", {}, aura_bars(S, "Buffs", 1420, 8, 1644, 12, 20))
    put("Debuffs", "Debuff Bar", {}, U.healer and aura_icons("Debuffs", 1186, 8, 8, 44, true) or aura_bars(S, "Debuffs", 1186, 8, 1410, 8, 22, true))
    put("Quest Tracker", "Quest Tracker", {}, quest_tracker(S, 1546, 275, 1804, 768))   -- (from the bags' edge to the side bars)
    put("Procs", "Proc Overlay", { ["make.free"] = "1" }, { shape("Proc Overlay", make_shape("circle", 860, 330, 1060, 530), BG, S.accent, 1, VISUAL, { role = "procoverlay" }, see(BG, 0.15)) })
    put("Chat", "Chat Widget", {}, chat(S, 2, 852, 376, 1080))
    put("Meter", "Damage Meter", {}, meter(S, 1546, 852, 1920, 1080, 8))
    put("Reputation Bar", "Reputation Bar", {}, rep_bar(S, 732, 841, 456, 6))
    for i, e in ipairs(NEW) do
        local p = put(e[1], e[2], {}, new_widget(S, e, 700 + (i * 37) % 300, 330 + (i * 53) % 240))
        if e.free then p[3]["make.free"] = "1" end
        if e[7] == false then at_place(p, "*", nil, nil, nil, false) end
    end
    if U.pvp then put("Target Cast Bar", "Cast Bar", { unit = "target" }, cast_bar(S, 730, 650, 460, 34, "target")) end
    -- what this UI does its own way
    local byName = {}
    for _, p in ipairs(P) do byName[p[1]] = p end
    local function at(n, ...) at_place(assert(byName[n], n), ...) end
    -- (nothing ever stands round the middle of the screen: that is where the character is)
    if U.bowed then   -- round the character, the same in every layout
        at("Player Frame", "*", 648, 366, 100); at("Pet Frame", "*", 546, 474, 100)
        at("Target Frame", "*", 1082, 366, 100); at("Target of Target", "*", 1282, 392, 100); at("Focus Frame", "*", 1282, 552, 100)
        at("Focus Target", "*", 1240, 768, 100); at("Boss Frames", "*", 1384, 290, 74); at("Arena Frames", "*", 1384, 290, 74)
        at("Mounts and Toys", "*", 1384, 520, 70); at("Hearthstone", "*", 1384, 558, 90); at("Addon Box", "*", 1430, 558, 70)
    elseif U.healer then
        for _, l in ipairs({ "Stacked Narrow", "Stacked Wide" }) do at("Raid Frames", l, 125, 262, 104) end
        at("Raid Frames", "Blizzard", 150, 290, 104); at("Party Frames", "*", nil, nil, nil, false)
        for _, l in ipairs({ "Stacked Narrow", "Stacked Wide" }) do at("Debuffs", l, 1040, 40, 100) end; at("Debuffs", "Blizzard", 1186, 8, 62)
    elseif U.tank then
        byName["Threat List"] = put("Threat List", "Threat Meter", {}, { glass(S, "Threat List Plate", S:box(830, 610, 1090, 740), 0.92), label("Threat List Title", 842, 614, 1078, 630, "Threat", 12, "LEFT", S.accent),
            flat("Threat List", rect(838, 632, 1082, 734), WELL, { role = "threatmeter", ["threatmeter.mode"] = "global", ["threatmeter.rows"] = "5" }, nil, 0.4) })
        at("Threat List", "*", 1322, 568, 84); at("Cooldown Tracker", "*", 785, 746, 110); at("Name Plates", "*", 855, 242, 140)
        at("Floating Text", "*", 708, 80, 60); at("Procs", "*", 1114, 100, 34)
    elseif U.pvp then
        at("Arena Frames", "*", 1284, 290, 122); at("Diminishing Returns", "*", 1284, 560, 128); at("Target Cast Bar", "*", 772, 750, 74)
        at("Floating Text", "*", 708, 80, 60); at("Procs", "*", 1114, 100, 34)
    elseif U.context then
        at("Meter", "World", nil, nil, nil, false); at("Threat", "World", nil, nil, nil, false)
        at("Arena Frames", "PvP", 1284, 290, 122); at("Quest Tracker", "PvP", nil, nil, nil, false); at("Quest Tracker", "Raid", nil, nil, nil, false)
        at("Party Frames", "Dungeon", 130, 440, 125); at("Raid Frames", "Dungeon", nil, nil, nil, false)
    elseif U.places == "small" then places_small(at) end
    -- outside the page: the Settings Window, the Bag Window, the World Map and every window skin, shelf-packed
    local off = { { "Settings Window", "Settings Window", SETTINGS_W, SETTINGS_H }, { "Bag Window", "Bag Window", BAG_W, BAG_H }, { "World Map", "Map", 1002, 668 } }
    local skins = {}
    for _, s in ipairs(WINDOW_SKINS) do skins[#skins + 1] = { s[1], s[1], s[3], s[4], s[2] } end
    table.sort(skins, function(a, b) if a[4] ~= b[4] then return a[4] > b[4] end if a[3] ~= b[3] then return a[3] > b[3] end return a[1] < b[1] end)
    for _, s in ipairs(skins) do off[#off + 1] = s end
    local sizes = {}
    for i, o in ipairs(off) do sizes[i] = { o[3], o[4] } end
    local pos = offscreen_grid(sizes, page[1] + 60, 0, 3400, 40)
    for i, o in ipairs(off) do
        local n, t, w, h = o[1], o[2], o[3], o[4]
        local x, y = pos[i][1], pos[i][2]
        if t == "Settings Window" then put(n, t, { ["stack.level"] = "1", stretch = "none" }, settings_window(S, title .. " Settings", x, y, w, h))
        elseif t == "Bag Window" then put(n, t, { ["stack.level"] = "2", stretch = "scroll" }, bag_window(S, x, y, w, h))
        elseif t == "Map" then put(n, t, { ["stack.level"] = "3" }, world_map(S, x, y, w, h))
        else put(n, t, { ["stack.level"] = "3", stretch = "fit" }, chrome(S, x, y, w, h, o[5], h < 320 and 22 or 26, false)) end
    end
    if S.animated then move_ui(P) end
    return P
end

UI_PACKS = {
    { "UF Pack", "uf", { "Player Frame", "Target Frame", "Target of Target", "Focus Frame", "Focus Target", "Pet Frame", "Party Frames", "Raid Frames", "Boss Frames", "Arena Frames", "Threat", "Threat List", "Target Cast Bar", "Name Plates", "Combo Points", "Diminishing Returns" } },
    { "Action Bar Pack", "ab", { "Action Bar 1", "Action Bar 2", "Action Bar 3", "Action Bar 4", "Action Bar 5", "Action Bar 6", "Action Bar 7", "Action Bar 8", "Pet Bar", "Stance Bar", "Totem Bar" } },
    { "Widget Pack", "widget", { "Buffs", "Debuffs", "Quest Tracker", "Meter", "Procs", "Micro Menu", "Bag Bar", "Reputation Bar", "Info Strip", "Durability", "Cooldown Tracker", "Swing Timer", "Raid Cooldowns", "Raid Tools",
        "Floating Text", "Flight Progress", "Crafting Progress", "Addon Box", "Mounts and Toys", "Hearthstone", "Gold Tracker", "XP per Hour", "Reputation Tracker", "Lockouts", "Notes" } },
    { "Map Pack", "map", { "Mini Map" } },
    { "Chat Pack", "chat", { "Chat" } },
    { "Window Pack", "window", nil },   -- the Settings Window, the Bag Window, the World Map and every window skin
}
OFF_PAGE = { ["Settings Window"] = true, ["Bag Window"] = true, ["World Map"] = true }
for _, s in ipairs(WINDOW_SKINS) do OFF_PAGE[s[1]] = true end
