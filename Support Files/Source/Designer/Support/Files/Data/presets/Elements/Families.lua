---------------------------------------------------------------------- the Widgets of every style (Element menu)
function families()
    do   -- the curved bars round the character
        local S = look("Crescent", "Vesper", "#5FE0D0", "Curved bars on both sides of the character.")
        S.bowed = true
        local function el(where, i, file, name, ftype, layers, props) add(("1 Frames/%s/%d11 %s - Crescent"):format(where, i, file), name, ftype, name_setting(layers), "parent", props) end
        local U, G = "1 Unit Frames", "2 Group Frames"
        el(U, 0, "Player Frame", "Player Frame", "Player Frame", moved(crescent(S, "player", { xp = true }), 648, 366), { unit = "player" })
        el(U, 1, "Target Frame", "Target Frame", "Target Frame", moved(crescent(S, "target", { elite = true, flip = true }), 1082, 366), { unit = "target" })
        el(U, 2, "Target of Target", "Target of Target", "Target of Target Frame", moved(small_crescent(S, "targettarget", { flip = true }), 1282, 392), { unit = "targettarget" })
        el(U, 3, "Focus Frame", "Focus Frame", "Focus Frame", moved(small_crescent(S, "focus", { elite = true, flip = true }), 1282, 552), { unit = "focus" })
        el(U, 5, "Pet Frame", "Pet Frame", "Pet Frame", moved(small_crescent(S, "pet", {}), 546, 474), { unit = "pet" })
        el(G, 1, "Party Frames (one cell, 4 members)", "Party Frames", "Party Frames", moved(S:frame("party1", 168, 44, { small = true }), 2, 2), { ["group.count"] = "4" })
        el(G, 2, "Raid Frames (one cell, 40 members)", "Raid Frames", "Raid Frames", moved(S:raid("raid1"), 120, 267), { ["group.count"] = "40", ["group.when"] = "raid" })
        el(G, 3, "Boss Frames (one cell, 4 bosses)", "Boss Frames", "Boss Frames", moved(S:frame("boss1", 210, 46, { small = true, elite = true, cast = true, flip = true }), 1420, 290), { ["group.count"] = "4" })
        el(G, 4, "Arena Frames (one cell, 3 enemies)", "Arena Frames", "Arena Frames", moved(S:frame("arena1", 210, 46, { small = true, cast = true, flip = true }), 1420, 290), { ["group.count"] = "3" })
    end
    for k, S in ipairs(STYLES) do
        local n = S.name
        local function uf(i, file, name, ftype, unit, layers)
            add(("1 Frames/1 Unit Frames/%d%02d %s - %s"):format(i, k, file, n), name, ftype, name_setting(layers), "parent", { unit = unit })
        end
        uf(0, "Player Frame", "Player Frame", "Player Frame", "player", big_frame(S, "player", 375, 690))
        uf(1, "Target Frame", "Target Frame", "Target Frame", "target", big_frame(S, "target", 1171, 690))
        uf(2, "Target of Target", "Target of Target", "Target of Target Frame", "targettarget", moved(S:frame("targettarget", 190, 44, { small = true, flip = true }), 1355, 640))
        uf(3, "Focus Frame", "Focus Frame", "Focus Frame", "focus", moved(S:frame("focus", 230, 48, { small = true, elite = true, cast = true }), 640, 560))
        uf(4, "Focus Target", "Focus Target", "Focus Target Frame", "focustarget", moved(S:frame("focustarget", 170, 44, { small = true }), 880, 560))
        uf(5, "Pet Frame", "Pet Frame", "Pet Frame", "pet", moved(S:frame("pet", 190, 44, { small = true }), 375, 640))
        local function group(i, file, name, layers, props) add(("1 Frames/2 Group Frames/%d%02d %s - %s"):format(i, k, file, n), name, name, name_setting(layers), "parent", props) end
        group(1, "Party Frames (one cell, 4 members)", "Party Frames", moved(S:frame("party1", 168, 44, { small = true }), 2, 2), { ["group.count"] = "4" })
        group(2, "Raid Frames (one cell, 40 members)", "Raid Frames", moved(S:raid("raid1"), 120, 267), { ["group.count"] = "40", ["group.when"] = "raid" })
        group(3, "Boss Frames (one cell, 4 bosses)", "Boss Frames", moved(S:frame("boss1", 210, 46, { small = true, elite = true, cast = true, flip = true }), 1420, 290), { ["group.count"] = "4" })
        group(4, "Arena Frames (one cell, 3 enemies)", "Arena Frames", moved(S:frame("arena1", 210, 46, { small = true, cast = true, flip = true }), 1420, 290), { ["group.count"] = "3" })
        for j, t in ipairs({ { "Quest Progress", "quest.progress", rgb("#EDAE2E") }, { "Aura Time", "aura.time", mix(HEALTH, BG, 0.35) }, { "Meter Row", "meter.row", mix(S.accent, BG, 0.3) } }) do
            add(("2 Bars/5 Row Templates/%d%02d %s Bar - %s"):format(j, k, t[1], n), "Templates", "Custom", { S:tbar(t[1] .. " Bar", 100, 100, 300, j == 1 and 112 or 120, t[2], t[3]) }, "layers")
        end
        local W = "5 Widgets/"
        add((W .. "1 Maps/%02d Mini Map - %s"):format(k, n), "Mini Map", "Mini Map", minimap(S, 1666, 6, 252))
        add((W .. "1 Maps/1%02d World Map - %s"):format(k, n), "Map", "Map", world_map(S, 459, 170, 1002, 668))
        add((W .. "2 Quest Tracker/%02d Quest Tracker - %s"):format(k, n), "Quest Tracker", "Quest Tracker", quest_tracker(S, 1546, 267, 1804, 768))
        add((W .. "3 Chat/%02d Chat - %s"):format(k, n), "Chat", "Chat Widget", chat(S, 2, 852, 376, 1080))
        local function b(i, file, name, ftype, layers) add((W .. "4 Bars/%d%02d %s - %s"):format(i, k, file, n), name, ftype, layers) end
        b(30, "Action Bar 1", "Action Bars", "Action Bars", ab(S, 1, 710, 1026, 1210, 1080, "Action Bar 1"))
        local four = {}
        for i = 1, 4 do append(four, ab(S, i, 710, 1082 - 56 * i, 1210, 1136 - 56 * i, "Action Bar " .. i)) end
        b(31, "Action Bars 1 to 4 (stacked)", "Action Bars", "Action Bars", four)
        b(32, "Side Bars 5 and 6", "Side Bars", "Action Bars", append(ab(S, 6, 1807, 267, 1861, 767, "Action Bar 6"), ab(S, 5, 1863, 267, 1917, 767, "Action Bar 5")))
        b(33, "Pet Bar (only with a pet)", "Pet Bar", "Pet Bar", small_ab(S, "Pet Bar", "pet", 383, 890, 30, "nopet"))
        b(34, "Stance Bar (only with stances or forms)", "Stance Bar", "Stance Bar", small_ab(S, "Stance Bar", "stance", 383, 852, 30, "nostance"))
        b(35, "Micro Menu", "Micro Menu", "Micro Menu", micro_menu(S, 379, 1026, 706, 1080))
        b(36, "Bag Bar", "Bag Bar", "Bag Bar", bag_bar(S, 1214, 1026, 1542, 1080))
        b(37, "Cast Bar", "Cast Bar", "Cast Bar", cast_bar(S, 770, 800, 380, 24, "player"))
        b(38, "Reputation Bar", "Reputation Bar", "Reputation Bar", rep_bar(S, 720, 836, 480, 9))
        b(39, "Buffs as bars (12 rows)", "Buffs", "Buff Bar", aura_bars(S, "Buffs", 1420, 8, 1644, 12, 20))
        b(40, "Debuffs as bars (8 rows)", "Debuffs", "Debuff Bar", aura_bars(S, "Debuffs", 1186, 8, 1410, 8, 22, true))
        add((W .. "5 Meters/%02d Meter - %s"):format(k, n), "Meter", "Damage Meter", meter(S, 1546, 852, 1920, 1080, 8))
        add((W .. "5 Meters/%02d Threat - %s (under the target)"):format(20 + k, n), "Threat", "Threat Meter", threat(S, 1218, 852, 1538, 882), "parent", { ["show.when"] = "target" })
        add((W .. "6 Clock/%02d Clock - %s"):format(k, n), "Clock", "Clock", clock(S, 1716, 264))
        add(("6 Windows/1 Settings Window/%02d Settings Window - %s"):format(k, n), "Settings Window", "Settings Window",
            settings_window(S, "Formalize Settings", 2000, 100, SETTINGS_W, SETTINGS_H), "parent",
            { ["stack.level"] = "1", stretch = "none" })
        add(("6 Windows/2 Bag Window/%02d Bag Window - %s"):format(k, n), "Bag Window", "Bag Window", bag_window(S, 2000, 100, BAG_W, BAG_H), "parent", { ["stack.level"] = "2", stretch = "scroll" })
        add(("6 Windows/3 Custom Window/%02d Custom Window - %s"):format(k, n), "Custom Window", "Custom Window", chrome(S, 710, 300, 500, 380, "Window", 30, true, 15))
    end
end
