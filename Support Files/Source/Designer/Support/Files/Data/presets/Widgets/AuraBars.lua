function aura_bars(S, name, x0, y0, x1, count, row_h, debuff)
    local h = count * (row_h + 2) - 2
    local c = debuff and THREAT or HEALTH
    local A = shape(name, rect(x0, y0, x1, y0 + h), BG, BG, 0, VISUAL,
        { role = "aura", ["aura.filter"] = debuff and "HARMFUL" or "HELPFUL", ["aura.count"] = tostring(count), ["aura.style"] = "bars", ["auras.back"] = "none" }, see(BG, 0.25))
    -- (nothing behind the list: every bar brings its own empty part, so nothing shows where nothing is)
    -- a row: icon, name, bar, time (the words beside the bar, never on it)
    local w = x1 - x0 - row_h
    local B = S:tbar(name .. " Time Bar", x0 + row_h + w * 0.5, y0, x1 - 30, y0 + row_h, "aura.time", mix(c, BG, 0.35))
    if debuff and S.kept == nil then
        if S.complete then if S.animated then debuff_particles(B) end else B.props["aura.debuffs"] = "1" end
    end
    return { A, B }
end
