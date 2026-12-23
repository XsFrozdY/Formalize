-- Formalize: colour palettes (checklist 4.7 "Debuff colours" and 4.24 "Colour-blind palettes").
-- One place for the colours that carry meaning: debuff types, the health gradient and class
-- colours in the meter. The player picks a palette (colors.palette):
--   normal        magic blue, poison green, disease yellow, bleed red, curse purple, other grey;
--                 health green > lime > yellow > orange > red
--   deuteranopia  red and green apart are hard to tell: blue / orange / yellow instead
--   protanopia    the same, with brighter reds turned to orange
--   tritanopia    blue and yellow are hard to tell: red / teal / pink instead
local S = Formalize
local P = {}
S.Palette = P
local C = S.Config

if C then
    C.Define("colors.palette", { kind = "choice", default = "normal", label = "Colour palette", section = "general", combat = true,
        choices = { { value = "normal", label = "Normal" }, { value = "deuteranopia", label = "Colour-blind: deuteranopia (green)" },
            { value = "protanopia", label = "Colour-blind: protanopia (red)" }, { value = "tritanopia", label = "Colour-blind: tritanopia (blue)" } } })
end

local DEBUFF = {
    normal = { Magic = { 0.427, 0.725, 0.745 }, Poison = { 0.369, 0.839, 0.18 }, Disease = { 0.761, 0.604, 0.227 }, Bleed = { 0.722, 0.059, 0.094 },   -- (Damage.lua)
               Curse = { 0.635, 0.294, 0.91 }, none = { 0.55, 0.55, 0.55 } },
    deuteranopia = { Magic = { 0.25, 0.55, 1 }, Poison = { 0, 0.75, 0.8 }, Disease = { 0.95, 0.9, 0.3 }, Bleed = { 1, 0.5, 0 },
                     Curse = { 0.85, 0.45, 1 }, none = { 0.55, 0.55, 0.55 } },
    protanopia = { Magic = { 0.25, 0.55, 1 }, Poison = { 0, 0.75, 0.8 }, Disease = { 0.95, 0.9, 0.3 }, Bleed = { 1, 0.6, 0.1 },
                   Curse = { 0.85, 0.45, 1 }, none = { 0.55, 0.55, 0.55 } },
    tritanopia = { Magic = { 0, 0.75, 0.75 }, Poison = { 0.2, 0.55, 0.25 }, Disease = { 1, 0.45, 0.7 }, Bleed = { 0.85, 0.1, 0.1 },
                   Curse = { 0.55, 0.3, 0.8 }, none = { 0.55, 0.55, 0.55 } },
}
local HEALTH = {
    normal = { green = { 0.25, 0.75, 0.25 }, lime = { 0.62, 0.85, 0.23 }, yellow = { 0.9, 0.78, 0.1 }, orange = { 0.9, 0.54, 0.12 }, red = { 0.85, 0.23, 0.17 } },
    deuteranopia = { green = { 0.2, 0.5, 1 }, lime = { 0.45, 0.7, 1 }, yellow = { 0.95, 0.9, 0.35 }, orange = { 1, 0.6, 0.1 }, red = { 0.8, 0.35, 0 } },
    protanopia = { green = { 0.2, 0.5, 1 }, lime = { 0.45, 0.7, 1 }, yellow = { 0.95, 0.9, 0.35 }, orange = { 1, 0.65, 0.15 }, red = { 0.85, 0.45, 0 } },
    tritanopia = { green = { 0, 0.7, 0.7 }, lime = { 0.4, 0.8, 0.8 }, yellow = { 1, 0.7, 0.8 }, orange = { 1, 0.45, 0.55 }, red = { 0.85, 0.1, 0.15 } },
}
-- class colours that a colour-blind eye mixes up (hunter / monk / druid / rogue / shaman), moved apart
local CLASS = {
    deuteranopia = { HUNTER = { 0.4, 0.75, 1 }, MONK = { 0, 0.85, 0.85 }, DRUID = { 1, 0.55, 0 }, ROGUE = { 1, 0.95, 0.4 }, DEATHKNIGHT = { 0.85, 0.3, 0.35 } },
    protanopia = { HUNTER = { 0.4, 0.75, 1 }, MONK = { 0, 0.85, 0.85 }, DRUID = { 1, 0.6, 0.1 }, ROGUE = { 1, 0.95, 0.4 }, DEATHKNIGHT = { 0.9, 0.4, 0.4 } },
    tritanopia = { SHAMAN = { 0, 0.6, 0.6 }, MAGE = { 0.6, 0.95, 0.95 }, ROGUE = { 1, 0.55, 0.7 }, PALADIN = { 1, 0.6, 0.75 } },
}

function P.Name()
    local v = C and C.Get("colors.palette") or "normal"
    return DEBUFF[v] and v or "normal"
end
function P.IsNormal() return P.Name() == "normal" end

-- r, g, b of a debuff type ("Magic", "Poison", ..., anything else: grey)
function P.Debuff(dtype)
    local t = DEBUFF[P.Name()]
    local c = (type(dtype) == "string" and t[dtype]) or t.none
    return c[1], c[2], c[3]
end

-- The table Render's gradient reads (changed in place, so its colour curves follow)
function P.Health() return HEALTH[P.Name()] end

-- r, g, b for a class (the game's colour unless the palette moves it)
function P.Class(class, r, g, b)
    local t = CLASS[P.Name()]
    local c = t and type(class) == "string" and t[class]
    if c then return c[1], c[2], c[3] end
    return r, g, b
end

-- Applies the palette: the health colours Render uses, its colour curves, every bar redrawn.
local applied = "normal"   -- the palette the bars were last drawn with
function P.Apply()
    local name = P.Name()
    if name == applied then return false end
    applied = name
    local R = S.Render
    if R and R.HEALTH_RGB then
        for k, c in pairs(P.Health()) do R.HEALTH_RGB[k] = { c[1], c[2], c[3] } end
        if R.ResetHealthCurves then R.ResetHealthCurves() end
    end
    if S.Bindings and S.Bindings.RefreshAll and S.built then pcall(S.Bindings.RefreshAll) end
    return true
end

if C and C.OnChange then C.OnChange("colors.palette", function() pcall(P.Apply) end) end
local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGIN")
ev:SetScript("OnEvent", function(_, e) if e == "PLAYER_LOGIN" then pcall(P.Apply) end end)
