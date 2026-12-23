-- one raid member
function Style:raid(unit)
    local W, H, L = 84, 36
    if self.bowed then L = crescent_raid(self, unit)
    elseif self.base == "Halo" then
        local n, s, e = arc_band(18, 18, 9, 15, 40, 320, "round", "round")
        L = { flat("Backdrop", self:outline(0, 0, W, H), BG, nil, EDGE, 0.95), ubar("health", unit, n, s, e),
            label("Name Text", 34, 3, W - 4, 18, tok(unit, "name"), 9, "LEFT"), label("Health Percent", 34, 18, W - 6, 33, tok(unit, "health.percent"), 10, "LEFT", HEALTH) }
    else
        local n, s, e = self:run(self.base == "Crest" and 7 or 5, 18, W - (self.base == "Crest" and 7 or 4), 29)
        local pn, ps, pe = self:run(self.base == "Crest" and 5 or 5, 30, W - (self.base == "Crest" and 12 or self.base == "Plume" and 9 or 4), 33)
        if self.base == "Facet" then pn, ps, pe = rect(5, 30, W - 4, 33), { 5, 31.5 }, { W - 4, 31.5 } end
        L = { flat("Backdrop", self:outline(0, 0, W, H), BG, nil, EDGE, 0.95), ubar("health", unit, n, s, e), ubar("power", unit, pn, ps, pe),
            label("Name Text", 12, 3, W - 5, 16, tok(unit, "name"), 9, "LEFT"), label("Health Percent", 12, 17, W - 10, 30, tok(unit, "health.percent"), 9, "RIGHT") }
    end
    for _, q in ipairs(L) do if q.props["bar.heal"] then q.props["bar.preview"] = num(0.8) end end
    return finish(self, L, unit, { small = true, raid = true })
end
