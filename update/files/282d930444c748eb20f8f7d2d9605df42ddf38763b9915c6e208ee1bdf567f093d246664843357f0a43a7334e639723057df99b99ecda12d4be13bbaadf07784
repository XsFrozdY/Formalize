-- one window for every bag: tools and money on top, the items, then the bag slots, currencies and the search
function bag_window(S, x, y, w, h)
    local top = y + (S.base == "Facet" and 9 or 5) + 34
    local cx0, cx1 = x + 16, x + w - 16
    local L = chrome(S, x, y, w, h, "Bags", 28, true, 14, { cx0, top + 34, cx1, y + h - 82 })
    L[#L + 1] = label("Free Slots Text", x + w - 160, top - 34, x + w - 48, top - 6, "{bags.free}", 11, "RIGHT", SUB)
    L[#L + 1] = flat("Tools", rect(cx0, top, cx1 - 176, top + 28), RAISED, { role = "bagtools" }, nil, 0.6)
    L[#L + 1] = flat("Money", rect(cx1 - 168, top, cx1, top + 28), RAISED, { role = "bagmoney" }, nil, 0.6)
    L[#L + 1] = flat("Items", rect(cx0 + 4, top + 38, cx1 - 4, y + h - 86), WELL, { role = "bagitems" }, nil, 0.4)
    L[#L + 1] = flat("Bag Slots", rect(cx0, y + h - 76, cx0 + 210, y + h - 42), RAISED, { role = "bagbar" }, nil, 0.6)
    L[#L + 1] = flat("Currencies", rect(cx0 + 218, y + h - 76, cx1, y + h - 42), RAISED, { role = "bagcurrency" }, nil, 0.6)
    L[#L + 1] = flat("Search", S:box(cx0, y + h - 36, cx1, y + h - 10), WELL, { role = "bagsearch" }, EDGE)
    return L
end

SETTINGS_SECTIONS = { "settings.unit.frames.player.frame", "settings.unit.frames.target.frame", "settings.unit.frames.target.of.target",
    "settings.unit.frames.focus.frame", "settings.unit.frames.pet.frame", "settings.unit.frames.party.frames",
    "settings.unit.frames.raid.frames", "settings.unit.frames.portraits", "settings.unit.frames.elite.icons",
    "settings.bars.action.bars", "settings.bars.pet.bar", "settings.bars.stance.bar", "settings.bars.micro.menu", "settings.bars.bag.bar",
    "settings.bars.cast.bar", "settings.bars.xp.bar", "settings.bars.buff.bars", "settings.bars.debuff.bars",
    "settings.maps.mini.map", "settings.maps.map", "settings.maps.zone.text", "settings.maps.coordinates", "settings.maps.clock",
    "settings.widgets.chat", "settings.widgets.quest.tracker", "settings.widgets.damage.meter",
    "settings.widgets.threat.meter", "settings.windows.skins",
    "settings.general.scale", "settings.general.fonts", "settings.general.colours", "settings.general.profiles", "settings.general.keybindings" }
