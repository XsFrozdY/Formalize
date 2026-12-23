-- Ready-made Effects: Cold and Storm (Element > VFX, and the VFX menu).
local function during(e, o) return upd({ ["anim.trigger"] = "during", ["anim.event"] = e }, o or {}) end
function vfx_cold_and_storm()
local F = "9 VFX/2 Cold and Storm/"
add_fx(F .. "1 Snowfall", { { "Snow", "rain", { ["fx.type"] = "snow", ["fx.amount"] = "50", ["fx.speed"] = "160", ["fx.size"] = "2", ["effect.color"] = "#F2F8FF" } } })
add_fx(F .. "2 Rain", { { "Rain", "rain", { ["fx.amount"] = "70", ["fx.speed"] = "420", ["fx.angle"] = "12" } } })
add_fx(F .. "3 Thunderstorm", { { "Rain", "rain", { ["fx.amount"] = "60", ["fx.speed"] = "480", ["fx.angle"] = "14", ["fx.opacity"] = "50" } }, { "Lightning", "lightning", { ["fx.amp"] = "10", ["fx.width"] = "5", ["fx.branch"] = "0.35" } } })
add_fx(F .. "4 Electric Charge", { { "Charge", "lightning", during("casting", { ["fx.amp"] = "8", ["fx.width"] = "4", ["fx.segments"] = "20", ["fx.branch"] = "0.15" }) } })
end
