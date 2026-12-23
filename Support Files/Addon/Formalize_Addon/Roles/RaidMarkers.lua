-- Formalize: ready check and raid markers (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call
local IconButton, Tip = X.IconButton, X.Tip

-- A ready check button, the eight raid markers for your target and a clear button, in a row.
X.Define("raidtools", {
    build = function(e)
        local n = 10
        local size = math.min(e.h - 4, (e.w - 4) / n - 2)
        local function Place(b, i) b:SetPoint("LEFT", e.lf, "LEFT", 2 + (i - 1) * (size + 2), 0) end
        local ready = IconButton(e, nil, size)
        if S.Style and S.Style.Icon then S.Style.Icon(ready.icon, "ready", "Interface\\RaidFrame\\ReadyCheck-Ready")
        else ready.icon:SetTexture("Interface\\RaidFrame\\ReadyCheck-Ready") end
        ready:SetScript("OnClick", function() Call(DoReadyCheck) end)
        Tip(ready, function(t) t:AddLine("Ready check") end)
        Place(ready, 1)
        for i = 1, 8 do
            local m = IconButton(e, nil, size)
            m.icon:SetTexture("Interface\\TargetingFrame\\UI-RaidTargetingIcon_" .. i)
            m:SetScript("OnClick", function() Call(SetRaidTarget, "target", i) end)
            Tip(m, function(t) t:AddLine(_G["RAID_TARGET_" .. i] or ("Marker " .. i)) end)
            Place(m, i + 1)
        end
        local clear = IconButton(e, nil, size)
        if S.Style and S.Style.Icon then S.Style.Icon(clear.icon, "clear", "Interface\\Buttons\\UI-GroupLoot-Pass-Up")
        else clear.icon:SetTexture("Interface\\Buttons\\UI-GroupLoot-Pass-Up") end
        clear:SetScript("OnClick", function() Call(SetRaidTarget, "target", 0) end)
        Tip(clear, function(t) t:AddLine("Clear marker") end)
        Place(clear, 10)
    end,
})
