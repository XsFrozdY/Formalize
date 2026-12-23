---------------------------------------------------------------------- the unit frame family
function tok(unit, what) return ("{uf.%s.%s}"):format(unit, what) end
function health_texts(unit) return tok(unit, "health.current") .. " / " .. tok(unit, "health.max"), tok(unit, "health.percent") end
function health_heal_text(unit)
    return tok(unit, "health.current") .. " " .. tok(unit, "heal") .. " " .. tok(unit, "absorb") .. " / " .. tok(unit, "health.max")
end
function power_texts(unit) return tok(unit, "power.current") .. " / " .. tok(unit, "power.max"), tok(unit, "power.percent") end
function xp_text() return tok("player", "xp.full") end

HP_PROPS = { ["bar.heal"] = "1", ["bar.absorb"] = "1", ["bar.bg"] = "1" }
CAST_PROPS = { ["bar.lag"] = "1", ["bar.spark"] = "1", ["bar.bg"] = "1" }
XP_PROPS = { ["bar.rested"] = "1", ["bar.bg"] = "1", ["bar.segments"] = "1" }
POWER_PROPS = { ["bar.bg"] = "1" }
function upd(t, u) for k, v in pairs(u) do t[k] = v end; return t end

function cast_icon(name, nodes, unit, props)
    local P = { role = "casticon", ["casticon.unit"] = unit }
    upd(P, props or {})
    return shape(name, nodes, rgb("#3A3020"), INK, 1.5, VISUAL, P)
end

function color_auto(layers)
    for _, L in ipairs(layers) do
        local s = L.props["bar.source"] or ""
        if s:match("^uf%.[a-z0-9]+%.health$") or s:match("^uf%.[a-z0-9]+%.power$") then L.props["bar.color"] = "auto" end
    end
    return layers
end
