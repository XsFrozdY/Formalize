-- Ready-made Effects: Magic (Element > VFX, and the VFX menu).
local function on(e, o) return upd({ ["anim.trigger"] = "event", ["anim.event"] = e }, o or {}) end
function vfx_magic()
local F = "9 VFX/3 Magic/"
add_fx(F .. "1 Stardust", { { "Stars", "particles", { ["fx.kind"] = "star", ["fx.rate"] = "12", ["fx.life"] = "1.8", ["fx.rx"] = "70", ["fx.ry"] = "14", ["fx.velocity"] = "16", ["fx.spread"] = "360", ["fx.gravity"] = "0", ["fx.size0"] = "8", ["fx.size1"] = "1", ["effect.color"] = "#FFF4C8", ["fx.colorb"] = "#B98CFF" } } })
add_fx(F .. "2 Arcane Swirl", { { "Swirl", "twirl", { ["fx.angle"] = "40", ["fx.turn"] = "0.2" } }, { "Glow", "glow", { ["fx.radius"] = "14", ["fx.intensity"] = "0.8" } } })
add_fx(F .. "3 Runic Trace", { { "Trace", "trail", { ["fx.count"] = "2", ["fx.speed"] = "0.3", ["fx.length"] = "30", ["fx.size"] = "4", ["effect.color"] = "#FFFFFF", ["fx.colorb"] = "#8A5BFF" } } })
add_fx(F .. "4 Proc Burst", { { "Burst", "burst", on("proc", { ["fx.count"] = "50", ["fx.every"] = "2", ["fx.life"] = "0.9", ["fx.velocity"] = "130", ["fx.gravity"] = "0", ["fx.kind"] = "star", ["fx.size0"] = "7" }) }, { "Pop", "pulse", on("proc", { ["fx.amount"] = "10" }) } })
add_fx(F .. "5 Level Up", { { "Burst", "burst", on("levelup", { ["fx.count"] = "90", ["fx.every"] = "2", ["fx.life"] = "1.3", ["fx.velocity"] = "190", ["effect.color"] = "#FFF2B0", ["fx.colorb"] = "#FFB020" }) }, { "Shine", "shine", on("levelup", { ["fx.pause"] = "0" }) } })
end
