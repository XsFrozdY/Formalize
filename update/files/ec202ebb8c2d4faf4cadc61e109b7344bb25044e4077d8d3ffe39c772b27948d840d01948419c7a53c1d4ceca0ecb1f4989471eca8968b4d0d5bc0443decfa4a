-- Formalize: what the info roles share. See Extras.lua.
local S = Formalize
local X = S.Extras
local Call = X.Call

function X.CharKey()
    return tostring(Call(UnitName, "player") or "?") .. "-" .. tostring(Call(GetRealmName) or "?")
end
