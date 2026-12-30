-- Formalize: the kill count the guild line shows for a mob (Addition.md): every killing blow by
-- you, your pet or your group, per creature, kept in FormalizeDB.kills (saved between sessions).
local S = Formalize
local B = S.Bindings

local f = CreateFrame("Frame")
S.CombatLog(f)   -- (not on clients that refuse it to addons)
f:SetScript("OnEvent", function()
    local read = S.Api("CombatLogGetCurrentEventInfo")
    if not read then return end
    local ok, _, sub, _, sourceGUID, _, sourceFlags, _, destGUID = pcall(read)
    if not ok or sub ~= "PARTY_KILL" then return end
    pcall(B.CountKill, sourceGUID, destGUID, sourceFlags)
end)
