function offscreen_grid(sizes, x0, y0, max_w, gap)
    local out, x, y, row_h = {}, x0, y0, 0
    for _, s in ipairs(sizes) do
        if x > x0 and x + s[1] > x0 + max_w then x = x0; y = y + row_h + gap; row_h = 0 end
        out[#out + 1] = { x, y }
        x = x + s[1] + gap
        row_h = math.max(row_h, s[2])
    end
    return out
end

-- where a UI puts a Widget other than the ready-made layout does: "x;y;scale;shown" per layout ("*" = all)
function at_place(p, layout, x, y, scale, shown)
    p[3]["make.at." .. layout] = ("%s;%s;%s;%s"):format(x and num(x) or "", y and num(y) or "", scale and num(scale) or "", shown == nil and "" or shown and "1" or "0")
end
function places_vertical(at)
    for l, two in pairs({ Blizzard = true, ["Stacked Narrow"] = false, ["Stacked Wide"] = true }) do
        local bars = two and { { 36, 1632 }, { 544, 1632 }, { 36, 1576 }, { 544, 1576 } } or { { 290, 1632 }, { 290, 1576 }, { 290, 1520 }, { 290, 1464 } }
        for i, q in ipairs(bars) do at("Action Bar " .. i, l, q[1], q[2], 100) end
        local top = l == "Blizzard"
        at("Player Frame", l, 8, top and 8 or 1290, 100); at("Target Frame", l, top and 330 or 772, top and 8 or 1290, 100)
        at("Pet Frame", l, 8, top and 131 or 1242, 100); at("Target of Target", l, top and 440 or 882, top and 112 or 1242, 100)
        at("Party Frames", l, 8, top and 181 or 2, 100); at("Raid Frames", l, 120, top and 440 or 290, top and 78 or 88)
        at("Buffs", l, top and 590 or 590, top and 270 or 8, top and 85 or 100); at("Debuffs", l, 356, top and 270 or 8, top and 85 or 100)
        at("Stance Bar", l, 8, two and 1530 or 1470, 80); at("Pet Bar", l, 8, two and 1494 or 1512, 80)
        at("Threat", l, two and 380 or 798, two and 1534 or 1470, 85); at("Reputation Bar", l, 300, two and 1476 or 1444, 95)
    end
    at("Chat", "*", 2, 1692, 100); at("Meter", "*", 704, 1692, 100); at("Micro Menu", "*", 380, 1866, 97); at("Bag Bar", "*", 380, 1808, 97)
    at("Mini Map", "*", 824, 6, 100); at("Quest Tracker", "*", 806, 290, 100)
    for i, x in pairs({ [5] = 1023, [6] = 967, [7] = 3, [8] = 59 }) do at("Action Bar " .. i, "*", x, i > 6 and 480 or 290, 100) end
    at("Focus Frame", "*", 8, 1160, 100); at("Focus Target", "*", 8, 1110, 100)
    at("Boss Frames", "*", 584, 504, 100); at("Arena Frames", "*", 584, 504, 100)
    at("Info Strip", "*", 380, 1760, 72); at("Durability", "*", 380, 1696, 75); at("Cooldown Tracker", "*", 381, 1734, 60)
    at("Totem Bar", "*", 540, 1696, 80); at("Combo Points", "*", 440, 1390, 100); at("Swing Timer", "*", 430, 1418, 100)
    at("Raid Cooldowns", "*", 8, 985, 85); at("Diminishing Returns", "*", 440, 1316, 100); at("Raid Tools", "*", 390, 1240, 100)
    at("Procs", "*", 950, 1040, 60); at("Floating Text", "*", 836, 1040, 70); at("Flight Progress", "*", 390, 1280, 100); at("Crafting Progress", "*", 390, 1296, 100); at("Name Plates", "*", 430, 620, 100)
end
function places_small(at)
    local function set(l, t) for n, q in pairs(t) do at(n, l, q[1], q[2], q[3], q[4]) end end
    set("*", { ["Action Bar 5"] = { 1230, 200, 80, false }, ["Action Bar 6"] = { 1180, 200, 80, false }, ["Action Bar 7"] = { 4, 200, 80, false }, ["Action Bar 8"] = { 50, 200, 80, false },
        ["Mini Map"] = { 1090, 4, 74 }, ["Quest Tracker"] = { 1172, 198, 66 }, Buffs = { 912, 6, 74 }, Debuffs = { 734, 6, 74 }, ["Boss Frames"] = { 900, 204, 84 }, ["Arena Frames"] = { 900, 204, 84 },
        ["Raid Frames"] = { 8, 190, 60 }, ["Info Strip"] = { 420, 4, 64 }, ["Raid Tools"] = { 420, 28, 74 }, ["Raid Cooldowns"] = { 160, 4, 85 }, ["Diminishing Returns"] = { 760, 152, 60 },
        ["Combo Points"] = { 540, 456, 100 }, ["Swing Timer"] = { 530, 480, 100 }, ["Reputation Bar"] = { 508, 493, 55 }, ["Totem Bar"] = { 676, 510, 50 }, ["Cooldown Tracker"] = { 513, 511, 50 },
        Durability = { 420, 58, 62 }, ["Focus Target"] = { 240, 380, 80 }, ["Focus Frame"] = { 240, 322, 68 }, Procs = { 240, 200, 50 }, ["Floating Text"] = { 345, 200, 34 },
        ["Name Plates"] = { 565, 172, 100 }, ["Flight Progress"] = { 535, 146, 70 }, ["Crafting Progress"] = { 535, 160, 70 } })
    set("Stacked Narrow", { Chat = { 2, 572, 64 }, Meter = { 1040, 572, 64 }, ["Action Bar 1"] = { 430, 676, 80 }, ["Action Bar 2"] = { 430, 631, 80 }, ["Action Bar 3"] = { 430, 586, 80 }, ["Action Bar 4"] = { 430, 541, 80 },
        ["Player Frame"] = { 176, 470, 80 }, ["Target Frame"] = { 864, 470, 80 }, ["Pet Frame"] = { 176, 432, 80 }, ["Target of Target"] = { 952, 432, 80 }, ["Micro Menu"] = { 246, 690, 54 }, ["Bag Bar"] = { 850, 690, 54 },
        ["Stance Bar"] = { 246, 574, 55 }, ["Pet Bar"] = { 246, 598, 55 }, Threat = { 850, 574, 55 }, ["Party Frames"] = { 2, 2, 85 } })
    set("Stacked Wide", { Chat = { 2, 580, 61 }, Meter = { 1050, 580, 61 }, ["Action Bar 1"] = { 236, 676, 80 }, ["Action Bar 2"] = { 642, 676, 80 }, ["Action Bar 3"] = { 236, 631, 80 }, ["Action Bar 4"] = { 642, 631, 80 },
        ["Player Frame"] = { 176, 470, 80 }, ["Target Frame"] = { 864, 470, 80 }, ["Pet Frame"] = { 176, 432, 80 }, ["Target of Target"] = { 952, 432, 80 }, ["Micro Menu"] = { 1148, 554, 40 }, ["Bag Bar"] = { 1148, 530, 40 },
        ["Stance Bar"] = { 440, 604, 58 }, ["Pet Bar"] = { 440, 580, 58 }, Threat = { 650, 606, 60 }, ["Party Frames"] = { 2, 2, 85 } })
    set("Blizzard", { Chat = { 2, 580, 61 }, Meter = { 1050, 580, 61 }, ["Action Bar 1"] = { 236, 676, 80 }, ["Action Bar 2"] = { 236, 631, 80 }, ["Action Bar 3"] = { 642, 631, 80 }, ["Action Bar 4"] = { 236, 586, 80 },
        ["Player Frame"] = { 4, 4, 80 }, ["Target Frame"] = { 256, 4, 80 }, ["Pet Frame"] = { 4, 103, 80 }, ["Target of Target"] = { 344, 88, 80 }, ["Party Frames"] = { 4, 142, 80 }, ["Focus Frame"] = { 256, 128, 80 }, ["Focus Target"] = { 444, 128, 80 },
        ["Raid Frames"] = { 150, 304, 60 }, ["Micro Menu"] = { 642, 680, 61 }, ["Bag Bar"] = { 846, 680, 61 }, ["Stance Bar"] = { 642, 604, 55 }, ["Pet Bar"] = { 642, 580, 55 }, Threat = { 444, 168, 45 },
        ["Info Strip"] = { 616, 176, 26, false }, ["Raid Cooldowns"] = { 616, 4, 48, false }, ["Raid Tools"] = { 616, 76, 38 }, Durability = { 616, 92, 58 }, ["Diminishing Returns"] = { 616, 120, 58 },
        ["Name Plates"] = { 740, 173, 100 }, ["Flight Progress"] = { 738, 151, 54 }, ["Crafting Progress"] = { 738, 161, 54 } })
end
