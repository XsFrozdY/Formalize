function update1()
---------------------------------------------------------------------- Update 1 Widgets (checklist 1.8)
-- name, role, width, height, settings, kind ("bar" = an Action Component with its own backing)
UPDATE1 = {
    { "5 Widgets/7 Information/", {
        { "FPS Counter", "fps", 90, 28 }, { "Status Indicator", "status", 90, 28 }, { "Mail Icon", "mail", 36, 36 },
        { "Ammo Count", "ammo", 70, 28 }, { "Bag Space", "bagspace", 90, 28 }, { "Gold Tracker", "gold", 200, 70 },
        { "Reputation Tracker", "reptracker", 260, 44 }, { "XP per Hour", "xphour", 200, 44 },
        { "Lockout List", "lockouts", 240, 120 }, { "Notes", "notes", 240, 160 } } },
    { "5 Widgets/8 Combat/", {
        { "Threat Meter", "threatmeter", 220, 100, { ["threatmeter.mode"] = "target", ["threatmeter.rows"] = "5" } },
        { "Floating Combat Text", "floattext", 160, 160 }, { "Proc Overlay", "procoverlay", 200, 200 },
        { "Combo Points", "combopips", 160, 20, { ["combopips.count"] = "5" } }, { "Totem Bar", "totems", 180, 54 },
        { "Durability", "durability", 200, 40 }, { "Raid Cooldowns", "raidcd", 240, 140, { ["raidcd.rows"] = "8" } },
        { "Diminishing Returns", "dr", 200, 90 }, { "Name Plate", "nameplate", 130, 14 } } },
    { "5 Widgets/9 Buttons/", {
        { "Addon Box", "addonbox", 130, 100 }, { "Pet Happiness", "pethappy", 32, 32 },
        { "Leave Flight", "leaveflight", 36, 36 }, { "Raid Tools", "raidtools", 300, 32 },
        { "Mounts and Toys", "mounts", 200, 40 }, { "Hearthstone", "hearth", 40, 40 } } },
    { "5 Widgets/4 Bars/", {
        { "21 Swing Timer", "swing", 240, 12, { ["bar.source"] = "swing.melee" }, "bar" },
        { "22 Auto Shot Timer", "swing", 240, 12, { ["bar.source"] = "swing.ranged" }, "bar" },
        { "23 Quest Timer", "timer", 240, 14, {}, "bar" },
        { "24 Profession Skill", "profbar", 240, 14, {}, "bar" },
        { "25 Pet XP", "bar", 200, 10, { ["bar.source"] = "pet.xp" }, "bar" },
        { "26 Pet Happiness Bar", "bar", 200, 10, { ["bar.source"] = "pet.happiness" }, "bar" },
        { "27 In-flight Progress", "bar", 300, 12, { ["bar.source"] = "travel.flight" }, "bar" },
        { "28 Crafting Progress", "bar", 240, 14, { ["bar.source"] = "craft.progress" }, "bar" },
        { "29 Totem Time", "bar", 200, 10, { ["bar.source"] = "totem.time" }, "bar" } } },
}
UP_FILL, UP_EDGE = BG, MANA
-- where the part's name is not its frame type's
UP_TYPE = { ["FPS Counter"] = "FPS / Status", ["Status Indicator"] = "FPS / Status", ["Mail Icon"] = "FPS / Status", ["Ammo Count"] = "FPS / Status",
    ["Lockout List"] = "Lockouts", ["Floating Combat Text"] = "Floating Text", ["Name Plate"] = "Name Plates", ["Leave Flight"] = "Flight Progress",
    ["In-flight Progress"] = "Flight Progress", ["Mounts and Toys"] = "Mount and Toy Bar", ["Auto Shot Timer"] = "Swing Timer", ["Profession Skill"] = "Profession Bars",
    ["Totem Time"] = "Totem Bar", ["Quest Timer"] = "Custom Element", ["Pet XP"] = "Custom Element", ["Pet Happiness"] = "Custom Element", ["Pet Happiness Bar"] = "Custom Element" }
for _, cat in ipairs(UPDATE1) do
    for _, e in ipairs(cat[2]) do
        local file, role, w, h, extra, kind = e[1], e[2], e[3], e[4], e[5], e[6]
        local name = file:gsub("^%d+ ", "")
        local x, y = 860, 500
        local L = {}
        if kind == "bar" then
            local back = param("Back", "rounded", x - 2, y - 2, x + w + 2, y + h + 2, BG, EDGE, 1, { role = "picture" }, nil, nil, nil, math.min(4, h / 2))
            L[#L + 1] = back
            local P = { role = role }
            upd(P, extra or {})
            local b = bar(name, rect(x, y, x + w, y + h), { x, y + h / 2 }, { x + w, y + h / 2 }, P["bar.source"] or "", UP_EDGE, nil, 0, nil, P)
            if not extra or not extra["bar.source"] then b.props["bar.source"] = nil end
            L[#L + 1] = b
        else
            local r = math.min(6, math.min(w, h) / 4)
            if role == "mail" or role == "pethappy" or role == "leaveflight" or role == "hearth" then r = math.min(w, h) / 2 end
            local P = { role = role }
            upd(P, extra or {})
            L[#L + 1] = param(name, "rounded", x, y, x + w, y + h, UP_FILL, EDGE, 1, P, nil, nil, nil, r)
        end
        add(cat[1] .. file, name, UP_TYPE[name] or name, L)
    end
end

end
