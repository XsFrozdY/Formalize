-- what every window shares: the plate, a title row with the close button, the content area
function chrome(S, x, y, w, h, title, th, close, title_size, inset, parts)
    th = th or 26
    local L = S:plate("Window", x, y, x + w, y + h, 0.98)
    local ty = y + (S.base == "Facet" and 9 or 5)
    local cs = math.min(24, th - 6)
    local cx1, cy0 = x + w - 14, ty + (th - cs) / 2
    L[#L + 1] = flat("Title Bar", S:box(x + 14, ty, x + w - 8, ty + th), RAISED)
    L[#L + 1] = label("Title Text", x + 26, ty, cx1 - cs - 8, ty + th, title, title_size or 13, "LEFT")
    L[#L + 1] = flat("Close", S:box(cx1 - cs, cy0, cx1, cy0 + cs), CLOSE_RED, close ~= false and { role = "button", ["button.action"] = "close" } or nil)
    L[#L + 1] = label("Close Text", cx1 - cs, cy0, cx1, cy0 + cs, "X", 11, "CENTER")
    local q = inset or { x + 14, ty + th + 6, x + w - 14, y + h - 10 }
    L[#L + 1] = flat("Content Inset", rect(q[1], q[2], q[3], q[4]), WELL, nil, EDGE)
    if parts then
        local P = { Window = "panel", ["Title Bar"] = "titlebar", Close = "close", ["Content Inset"] = "inset" }
        for _, q0 in ipairs(L) do if P[q0.name] then part(q0, P[q0.name]) end end
    end
    return L
end
WINDOW_SKINS = {
    { "Game Menu", "Game Menu", 200, 300 }, { "Character Window", "Character", 338, 424 }, { "Spellbook", "Spellbook", 338, 424 },
    { "Talents", "Talents", 384, 512 }, { "Legacy Window", "Progress Legacy", 700, 500 }, { "Quest Log", "Quest Log", 384, 512 },
    { "Social Window", "Social", 338, 424 }, { "Guild Window", "Guild & Communities", 814, 426 }, { "Group Finder", "Group Finder", 563, 428 },
    { "PvP Window", "Player vs. Player", 563, 428 }, { "Collections", "Collections", 703, 606 }, { "Achievements", "Achievements", 768, 500 },
    { "Calendar", "Calendar", 680, 520 }, { "Bank", "Bank", 386, 434 }, { "Mail", "Mail", 338, 424 },
    { "Merchant", "Merchant", 338, 424 }, { "Auction House", "Auction House", 800, 538 }, { "Trade", "Trade", 338, 424 },
    { "Gossip", "Gossip", 338, 424 }, { "Quest Dialog", "Quest", 338, 424 }, { "Loot Window", "Loot", 200, 250 },
    { "Professions", "Professions", 384, 512 }, { "Macros", "Macros", 338, 424 }, { "Game Settings", "Options", 1000, 700 },
    { "Dungeon Journal", "Dungeon Journal", 800, 496 }, { "Dressing Room", "Dressing Room", 338, 424 }, { "Inspect", "Inspect", 338, 424 },
    { "Help", "Help", 640, 512 }, { "Stable", "Stable", 338, 424 }, { "Trainer", "Trainer", 338, 424 },
    -- what the game and Formalize open besides those
    { "Loot Roll", "Loot Roll", 277, 84 },
    { "Loot History", "Loot History", 300, 360 },
    { "Key Bindings", "Key Bindings", 460, 520 },
    { "Alt Overview", "Characters", 560, 420 },
    { "Shopping List", "Shopping List", 420, 420 },
    { "Raid and Group Tools", "Group Tools", 330, 210 },
    { "Forever Bugs", "Forever Bugs", 560, 420 },
    { "Gear Profiles", "Gear Profiles", 340, 330 },
    { "Gear Score", "Gear Score", 700, 636 },
    { "In-game Tests", "In-game Tests", 640, 520 },
    { "Design Chooser", "Choose your design", 620, 460 },
    { "Prompts", "Formalize", 340, 140 },
    { "Guild Bank", "Guild Bank", 750, 428 },
    { "Open Mail", "Open Mail", 338, 424 },
    { "Book", "Book", 338, 424 },
    { "Flight Map", "Flight Map", 605, 440 },
    { "Tabard Designer", "Tabard Designer", 338, 424 },
    { "Petition", "Petition", 338, 424 },
    { "Ready Check", "Ready Check", 323, 97 },
    { "Dungeon Ready", "Dungeon Ready", 306, 286 },
    { "Colour Picker", "Colour Picker", 388, 210 },
    { "AddOn List", "AddOns", 500, 478 },
    { "Chat Settings", "Chat Settings", 640, 480 },
    { "Edit Mode", "Edit Mode", 424, 400 },
    { "Edit Mode Settings", "Edit Mode Settings", 383, 420 },
    { "Raid Info", "Raid Information", 345, 350 },
    { "Channels", "Chat Channels", 402, 440 },
    { "Item Socketing", "Item Socketing", 338, 424 },
    { "Barber Shop", "Barber Shop", 300, 400 },
    { "Report Player", "Report Player", 320, 300 },
    { "Quest Details", "Quest Details", 338, 496 },
    { "Crafting", "Crafting", 384, 512 },
    { "Wardrobe", "Wardrobe", 965, 606 },
    { "Stack Split", "Split Stack", 180, 120 },
    { "Stopwatch and Alarm", "Clock", 200, 240 },
    { "Friend Request", "Add Friend", 330, 260 },
    { "Group Invite", "Group Invite", 306, 240 },
    { "Recipes and Materials", "Recipes and Materials", 620, 520 },
    { "Formalize Group Finder", "Group Finder", 780, 560 },
    { "Action Bar Setup", "Action Bar Setup", 420, 214 },
}
