-- Ready-made Effects: Light (Element > VFX, and the VFX menu).
function vfx_light()
local F = "9 VFX/4 Light/"
add_fx(F .. "1 Soft Glow", { { "Glow", "glow", { ["fx.radius"] = "16", ["fx.intensity"] = "0.8", ["fx.threshold"] = "35" } } })
add_fx(F .. "2 Glass Sweep", { { "Sweep", "shine", { ["fx.pause"] = "2.5", ["fx.width"] = "34", ["fx.intensity"] = "60" } } })
add_fx(F .. "3 Scanner", { { "Beam", "beam", { ["effect.color"] = "#35E0FF", ["fx.thick0"] = "2", ["fx.thick1"] = "6", ["fx.speed"] = "0.6" } } })
add_fx(F .. "4 Running Outline", { { "Outline", "gen.stroke", { ["effect.color"] = "#FFFFFF", ["fx.size"] = "3", ["fx.end"] = "20", ["fx.travel"] = "0.35" } } })
end
