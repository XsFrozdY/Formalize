-- Ready-made Effects: What is Going On (Element > VFX, and the VFX menu). Particles that play while something
-- happens to the bar's unit. Their shape is the Support Effect that comes with them: change it as you like.
local function some(L, keep)
    local out, shape = {}, {}
    for _, e in ipairs(L.fx) do if not e.support and (not keep or keep[e.name]) then shape[(e.props["fx.graphic"] or ""):sub(2)] = true end end
    for _, e in ipairs(L.fx) do if e.support and shape[e.name] or not e.support and (not keep or keep[e.name]) then out[#out + 1] = e end end
    return upd(copy(L), { fx = out })
end
function vfx_going_on()
    local F = "9 VFX/7 What is Going On/"
    local function a_bar(source, color) return bar("Bar", rect(100, 100, 300, 122), { 100, 111 }, { 300, 111 }, source, color) end
    local hp = a_bar("uf.player.health", HEALTH_BAR)
    health_particles(hp)
    add_fx(F .. "01 Healing and Damage over Time (all)", some(hp))
    for i, n in ipairs({ "Healing over time", "Incoming heal", "Heal interrupted", "Disease", "Bane and Curse", "Poison", "Bleed", "Spell", "Undispellable" }) do
        add_fx((F .. "%02d %s"):format(i + 1, n), some(hp, { [n] = true }))
    end
    local power, xp = a_bar("uf.player.power", MANA_BAR), a_bar("uf.player.xp", XP_BAR)
    gain_particles(power, "powergain", "#FFFFFF", "#8CEBFF")
    gain_particles(xp, "xpgain", "#FFFFFF", "#FFB4FF")
    add_fx(F .. "11 Resource gained", some(power))
    add_fx(F .. "12 XP gained", some(xp))
    add_fx(F .. "13 Flash that grows as health falls", { { "Low Health", "flash", { ["effect.speed"] = "160", ["fx.low"] = "45", ["effect.on"] = "both", ["fx.follow"] = "health", ["fx.fstart"] = "100", ["fx.ffull"] = "20" } } })
end
