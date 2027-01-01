---------------------------------------------------------------------- the finish every unit frame gets
-- keyframes that play again and again (while `event` is on, when there is one): { channel = "ms:value:easing;..." }
function keys(q, trigger, event, channels)
    q.props["anim.mode"] = "loop"
    if trigger then q.props["anim.trigger"], q.props["anim.event"] = trigger, event end
    for c, v in pairs(channels) do q.props["anim." .. c] = v end
    return q
end
-- What moves in an Animated UI besides the unit frames: looping keyframes on the timeline, light on purpose. The map's
-- star turns, the sliders on its button slide; the coloured lines glow one after the other, like a wave.
local WAVE = { ["Chat"] = 0, ["Micro Menu"] = 500, ["Info Strip"] = 1000, ["Bag Bar"] = 1500, ["Threat"] = 2000, ["Meter"] = 2500, ["Quest Tracker"] = 3000 }
local GLOWS = { ["Backdrop Line"] = true, ["Backdrop Mark"] = true, ["Plate Line"] = true, ["Plate Mark"] = true }
function move_ui(P)
    for _, p in ipairs(P) do
        local at = WAVE[p[1]]
        for _, q in ipairs(p[4]) do
            if at and GLOWS[q.name] then
                keys(q, nil, nil, { opacity = ("0:100:0;%d:100:3;%d:35:3;%d:100:0;6000:100:0"):format(at + 100, at + 700, at + 1300) })
            elseif p[1] == "Mini Map" and q.name == "Map Orbit" then keys(q, nil, nil, { rotation = "0:0;24000:360" })
            elseif p[1] == "Mini Map" and q.name:find("^Map Ring") then keys(q, nil, nil, { opacity = "0:100:3;2000:55:3;4000:100:3" })
            elseif p[1] == "Mini Map" and q.name:find("^Slider Knob") then
                local far = tonumber(q.name:match("%d")) == 2 and -3 or 3
                keys(q, nil, nil, { x = ("0:0:3;1500:%d:3;3000:0:3;6000:0:4"):format(far) })
            end
        end
    end
end
-- a portrait lies on the background and under everything else
function under(L)
    for i = #L, 1, -1 do
        if L[i].props.role == "portrait" then
            local q, to = table.remove(L, i), 1
            while L[to] and (L[to].name == "Backdrop" or L[to].props["ui.part"] == "panel") do to = to + 1 end
            table.insert(L, math.min(to, i), q)
            return
        end
    end
end
function finish(S, L, unit, o)
    local out = {}
    for _, q in ipairs(L) do
        if q.name == "Backdrop" and S.base ~= "Thin" then
            local g = glass(S, "Backdrop", q.obj.nodes, 0.95)
            if not o.small then fx(g, "Shadow", "shadow", { ["effect.color"] = "#000000", ["fx.opacity"] = "70", ["fx.size"] = "8", ["fx.distance"] = "3" }) end
            out[#out + 1] = g
            if not o.small then out[#out + 1] = inner_line(S, "Backdrop Line", q.obj.nodes, 3) end
        elseif q.line then
            out[#out + 1] = q
            local _, y0, _, y1 = box_of(q.obj.nodes)
            if not o.raid and y1 - y0 >= 5 and not q.upright then out[#out + 1] = gloss(q) end
            if S.animated and q.name == "Health Bar" and unit == "player" and not o.small then fx(q, "Low Health", "flash", { ["effect.speed"] = "160", ["fx.low"] = "45", ["effect.on"] = "both", ["fx.follow"] = "health", ["fx.fstart"] = "100", ["fx.ffull"] = "20" }) end
            if S.animated and q.name == "Health Bar" then health_particles(q) end
            if S.animated and q.name == "Resource Bar" and unit == "player" then fx(q, "Full Resource", "pulse", { ["effect.speed"] = "70", ["fx.amount"] = "3", ["effect.on"] = "both", ["anim.trigger"] = "event", ["anim.event"] = "fullpower" }) gain_particles(q, "powergain", "#FFFFFF", "#8CEBFF") end
            if S.animated and q.name == "XP Bar" then fx(q, "Level Up", "flash", { ["effect.speed"] = "220", ["fx.low"] = "20", ["effect.on"] = "both", ["anim.trigger"] = "event", ["anim.event"] = "levelup" }) gain_particles(q, "xpgain", "#FFFFFF", "#FFB4FF") end
        else
            if q.props.role == "restedicon" then q.props["restedicon.look"] = S.animated and "animated" or "still" end
            if q.props.role == "portrait" then q.props["portrait.mode"] = S.animated and "3d" or "2d" end
            local rim = q.name:find("Rim$") or q.name == "Portrait Ring" or q.name == "Shield Plate"
            if rim and not o.small then
                does(q, "accent")
                fx(q, "Glow", "glow", { ["fx.radius"] = "9", ["fx.intensity"] = "0.8" })
                if S.animated and unit == "player" then keys(q, "during", "combat", { opacity = "0:100:3;600:40:3;1200:100:3" }) end
            end
            if S.animated and q.name == "Elite Icon" then keys(q, nil, nil, { rotation = "0:0;6000:72" }) end
            if S.animated and (q.name == "Accent Line" or q.name == "Backdrop Mark") then keys(q, nil, nil, { opacity = "0:100:3;1700:40:3;3400:100:3" }) end
            out[#out + 1] = q
        end
    end
    under(out)
    if S.animated and unit == "player" and not o.small and S.base ~= "Thin" and not S.bowed then   -- a glint that runs along the top edge
        local x0, y0, x1 = box_of(out[1].obj.nodes)
        local a, b = x0 + (x1 - x0) * 0.4, x1 - 58
        local g = beam("Glint", a, a + 40, y0 + 1.5, 2.5, lighter(S.accent, 0.6), 0.95)
        g.props["anim.mode"] = "loop"
        g.props["anim.x"] = ("0:0:3;2200:%d:0;6000:%d:0"):format(floor(b - a - 10), floor(b - a - 10))
        g.props["anim.opacity"] = "0:0:0;400:100:0;1700:100:0;2200:0:0;6000:0:0"
        out[#out + 1] = g
    end
    return out
end
