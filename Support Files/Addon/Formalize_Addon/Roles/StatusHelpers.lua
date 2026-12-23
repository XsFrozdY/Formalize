-- Formalize: what the status roles share. See Extras.lua.
local S = Formalize
local X = S.Extras

local function UnitOf(e)
    local u = e.opts.unit
    if type(u) ~= "string" or u == "" then u = e.unit end
    if type(u) ~= "string" or u == "" or u == "party" then u = (u == "party") and "party1" or "player" end
    return u
end

-- (used by the files beside this one)
X.UnitOf = UnitOf
