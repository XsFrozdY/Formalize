-- Formalize: what the combat roles share. See Extras.lua.
local S = Formalize
local X = S.Extras
local Call = X.Call

local function CombatLog()
    if CombatLogGetCurrentEventInfo then return Call(CombatLogGetCurrentEventInfo) end
    if C_CombatLog and C_CombatLog.GetCurrentEventInfo then return Call(C_CombatLog.GetCurrentEventInfo) end
end

-- (used by the files beside this one)
X.CombatLog = CombatLog
