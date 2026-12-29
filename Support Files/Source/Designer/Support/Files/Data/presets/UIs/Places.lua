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
function places_small(at)
    local function set(l, t) for n, q in pairs(t) do at(n, l, q[1], q[2], q[3], q[4]) end end
    set("*", { ["Action Bar 5"] = { 1230, 200, 80, false }, ["Action Bar 6"] = { 1180, 200, 80, false }, ["Action Bar 7"] = { 4, 200, 80, false }, ["Action Bar 8"] = { 50, 200, 80, false },
        ["Mini Map"] = { 1090, 4, 74 }, ["Quest Tracker"] = { 1172, 198, 66 }, Buffs = { 912, 6, 74 }, Debuffs = { 734, 6, 74 }, ["Boss Frames"] = { 900, 204, 78 }, ["Arena Frames"] = { 900, 204, 78 },
        ["Raid Frames"] = { 8, 190, 60 }, ["Info Strip"] = { 420, 4, 64 }, ["Raid Tools"] = { 420, 28, 74 }, ["Raid Cooldowns"] = { 160, 4, 85 }, ["Diminishing Returns"] = { 760, 152, 60 },
        ["Combo Points"] = { 540, 456, 100 }, ["Swing Timer"] = { 530, 480, 100 }, ["Reputation Bar"] = { 508, 493, 55 }, ["Totem Bar"] = { 676, 510, 50 }, ["Cooldown Tracker"] = { 513, 511, 50 },
        Durability = { 420, 58, 62 }, ["Focus Target"] = { 240, 380, 80 }, ["Focus Frame"] = { 240, 322, 68 }, Procs = { 240, 200, 50 }, ["Floating Text"] = { 345, 200, 34 },
        ["Name Plates"] = { 565, 168, 100 }, ["Flight Progress"] = { 535, 122, 70 }, ["Crafting Progress"] = { 535, 136, 70 } })
    set("Stacked Narrow", { Chat = { 2, 572, 64 }, Meter = { 1040, 572, 64 }, ["Action Bar 1"] = { 430, 676, 80 }, ["Action Bar 2"] = { 430, 631, 80 }, ["Action Bar 3"] = { 430, 586, 80 }, ["Action Bar 4"] = { 430, 541, 80 },
        ["Player Frame"] = { 176, 470, 80 }, ["Target Frame"] = { 864, 470, 80 }, ["Pet Frame"] = { 176, 432, 80 }, ["Target of Target"] = { 952, 432, 80 }, ["Micro Menu"] = { 246, 690, 54 }, ["Bag Bar"] = { 850, 690, 54 },
        ["Stance Bar"] = { 246, 574, 55 }, ["Pet Bar"] = { 246, 598, 55 }, Threat = { 850, 574, 55 }, ["Party Frames"] = { 2, 2, 85 } })
    set("Stacked Wide", { Chat = { 2, 580, 61 }, Meter = { 1050, 580, 61 }, ["Action Bar 1"] = { 236, 676, 80 }, ["Action Bar 2"] = { 642, 676, 80 }, ["Action Bar 3"] = { 236, 631, 80 }, ["Action Bar 4"] = { 642, 631, 80 },
        ["Player Frame"] = { 176, 470, 80 }, ["Target Frame"] = { 864, 470, 80 }, ["Pet Frame"] = { 176, 432, 80 }, ["Target of Target"] = { 952, 432, 80 }, ["Micro Menu"] = { 1148, 554, 40 }, ["Bag Bar"] = { 1148, 530, 40 },
        ["Stance Bar"] = { 440, 604, 58 }, ["Pet Bar"] = { 440, 580, 58 }, Threat = { 650, 606, 60 }, ["Party Frames"] = { 2, 2, 85 } })
    set("Blizzard", { Chat = { 2, 580, 61 }, Meter = { 1050, 580, 61 }, ["Action Bar 1"] = { 236, 676, 80 }, ["Action Bar 2"] = { 236, 631, 80 }, ["Action Bar 3"] = { 642, 631, 80 }, ["Action Bar 4"] = { 236, 586, 80 },
        ["Player Frame"] = { 4, 4, 80 }, ["Target Frame"] = { 256, 4, 80 }, ["Pet Frame"] = { 4, 103, 80 }, ["Target of Target"] = { 344, 120, 80 }, ["Party Frames"] = { 4, 142, 80 }, ["Focus Frame"] = { 256, 164, 80 }, ["Focus Target"] = { 448, 164, 80 },
        ["Raid Frames"] = { 150, 304, 60 }, ["Micro Menu"] = { 642, 680, 61 }, ["Bag Bar"] = { 846, 680, 61 }, ["Stance Bar"] = { 642, 604, 55 }, ["Pet Bar"] = { 642, 580, 55 }, Threat = { 448, 206, 45 },
        ["Info Strip"] = { 616, 176, 26, false }, ["Raid Cooldowns"] = { 616, 4, 48, false }, ["Raid Tools"] = { 616, 76, 38 }, Durability = { 616, 92, 58 }, ["Diminishing Returns"] = { 616, 120, 58 },
        ["Name Plates"] = { 740, 168, 100 }, ["Flight Progress"] = { 738, 131, 54 }, ["Crafting Progress"] = { 738, 141, 54 } })
end
