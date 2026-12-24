-- Ready-made Effects: Warnings (Element > VFX, and the VFX menu).
local function during(e, o) return upd({ ["anim.trigger"] = "during", ["anim.event"] = e }, o or {}) end
function vfx_warnings()
local F = "9 VFX/5 Warnings/"
add_fx(F .. "1 Low Health Alarm", { { "Alarm", "flash", during("lowhealth", { ["fx.low"] = "30" }) }, { "Beat", "pulse", during("lowhealth", { ["fx.amount"] = "5" }) } })
add_fx(F .. "2 Low Health Screen", { { "Screen", "flash", during("lowhealth", { ["effect.region"] = "unbound", ["effect.color"] = "#FF1E1E", ["effect.speed"] = "60" }) } })
add_fx(F .. "3 In Combat", { { "Heartbeat", "pulse", during("combat", { ["fx.amount"] = "4", ["effect.speed"] = "80" }) } })
add_fx(F .. "4 Target Is Casting", { { "Warning", "flash", { ["anim.trigger"] = "logic", ["anim.logic"] = "if~target~casting~~loop~1000~combat;and~target~hostile~~loop~1000~combat", ["fx.low"] = "35" } } })
end
