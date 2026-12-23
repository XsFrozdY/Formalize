NEW = {   -- name, type, layers(S, x, y), shown at first
    { "Info Strip", "FPS / Status", function(S, x, y)
        local L = S:plate("Plate", x, y, x + 440, y + 30, 0.88)
        for i, q in ipairs({ { "FPS", "fps", 8, 70 }, { "Status", "status", 84, 86 }, { "Bag Space", "bagspace", 176, 78 }, { "Ammo", "ammo", 260, 62 }, { "Mail", "mail", 406, 24 } }) do
            L[#L + 1] = flat(q[1], S:box(x + q[3], y + 4, x + q[3] + q[4], y + 26), WELL, { role = q[2] }, nil, 0.5)
        end
        L[#L + 1] = label("Latency Text", x + 326, y + 4, x + 402, y + 26, "{system.latency}", 11, "CENTER", SUB)
        return L
    end, true },
    { "Durability", "Durability", "durability", 200, 40, nil, true }, { "Cooldown Tracker", "Cooldown Tracker", "cooldowns", 318, 38, { ["cd.size"] = "34" }, true },
    { "Totem Bar", "Totem Bar", "totems", 180, 40, nil, true }, { "Combo Points", "Combo Points", "combopips", 200, 20, { ["combopips.count"] = "5" }, true },
    { "Swing Timer", "Swing Timer", "bar:swing:swing.melee", 220, 10, nil, true }, { "Raid Cooldowns", "Raid Cooldowns", "raidcd", 240, 140, { ["raidcd.rows"] = "8" }, true },
    { "Diminishing Returns", "Diminishing Returns", "dr", 200, 60, nil, true }, { "Raid Tools", "Raid Tools", "raidtools", 300, 32, nil, true },
    { "Floating Text", "Floating Text", "floattext", 160, 160, nil, true, free = true }, { "Name Plates", "Name Plates", "nameplate", 150, 18, nil, true, free = true },
    { "Flight Progress", "Flight Progress", "bar:bar:travel.flight", 300, 12, nil, true, free = true }, { "Crafting Progress", "Crafting Progress", "bar:bar:craft.progress", 300, 14, nil, true, free = true },
    { "Addon Box", "Addon Box", "addonbox", 130, 100, nil, false }, { "Mounts and Toys", "Mount and Toy Bar", "mounts", 200, 40, nil, false }, { "Hearthstone", "Hearthstone", "hearth", 40, 40, nil, false },
    { "Gold Tracker", "Gold Tracker", "gold", 200, 70, nil, false }, { "XP per Hour", "XP per Hour", "xphour", 200, 44, nil, false }, { "Reputation Tracker", "Reputation Tracker", "reptracker", 260, 44, nil, false },
    { "Lockouts", "Lockouts", "lockouts", 240, 120, nil, false }, { "Notes", "Notes", "notes", 240, 160, nil, false },
}
function new_widget(S, e, x, y)
    if type(e[3]) == "function" then return e[3](S, x, y) end
    local role, w, h = e[3], e[4], e[5]
    local r2, src = role:match("^bar:(%w+):(.+)$")
    if r2 then
        local n, a, b = S:run(x, y, x + w, y + h)
        local q = bar(e[1], n, a, b, src, S.accent, nil, 0, nil, { role = r2 ~= "bar" and r2 or nil, ["bar.bg"] = "1" })
        return { q, gloss(q) }
    end
    if role == "nameplate" then return { glass(S, e[1], S:box(x, y, x + w, y + h), 0.9, { role = role }) } end
    if role == "combopips" or role == "floattext" or role == "hearth" then
        return { flat(e[1], role == "hearth" and S:face(x, y, h) or S:box(x, y, x + w, y + h), BG, upd({ role = role }, e[6] or {}), nil, role == "floattext" and 0.01 or 0.35) }
    end
    if role == "raidcd" then   -- a list that comes and goes: a bar for each cooldown, no box round nothing
        return { flat(e[1], rect(x, y, x + w, y + h), BG, upd({ role = role }, e[6] or {}), nil, 0.01) }
    end
    return { glass(S, e[1] .. " Plate", S:box(x, y, x + w, y + h), 0.9), flat(e[1], rect(x + 4, y + 3, x + w - 4, y + h - 3), WELL, upd({ role = role }, e[6] or {}), nil, 0.35) }
end
