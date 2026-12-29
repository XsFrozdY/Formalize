-- a unit frame of a style: o.small (party, pet, target of target), o.xp (the player), o.elite, o.cast (a small
-- frame with a cast bar under it), o.flip (portrait to the right)
function Style:frame(unit, W, H, o)
    o = o or {}
    local L = FRAME[self.bowed and "Crescent" or self.base](self, unit, W, H, o)
    if o.xp then
        if self.base == "Halo" or self.base == "Plume" then xp_strip(self, L, H + 4, H - 19, W, H + 6)   -- beside the rings
        else xp_strip(self, L, 0, H + 2, W, H + 27) end
    end
    if unit == "target" and not o.small then
        if self.base == "Halo" or self.base == "Plume" then buff_strip(L, H + 8, H - 17, W - 4, 21)
        else buff_strip(L, 4, H + 4, W - 4, 21) end
    end
    if o.small and o.cast then
        append(L, { glass(self, "Cast Plate", self:box(0, H + 2, W, H + 22), 0.96), self:tbar("Cast Bar", 6, H + 15, W - 6, H + 20, ("uf.%s.cast"):format(unit), CAST, CAST_PROPS),
            label("Cast Name Text", 10, H + 2, W - 44, H + 14, tok(unit, "cast"), 9, "LEFT"), label("Cast Time Text", W - 42, H + 2, W - 9, H + 14, tok(unit, "cast.time"), 9, "RIGHT") })
    end
    L = finish(self, L, unit, o)
    if o.flip then L = mirrored(L, W / 2) end
    return L
end
