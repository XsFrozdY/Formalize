-- Formalize: leave flight / vehicle (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call
local Tip = X.Tip

X.Define("leaveflight", {
    build = function(e)
        local b = CreateFrame("Button", nil, e.lf)
        b:SetAllPoints()
        b:SetScript("OnClick", function()
            if Call(UnitOnTaxi, "player") then Call(TaxiRequestEarlyLanding)
            elseif Call(CanExitVehicle) then Call(VehicleExit) end
        end)
        Tip(b, function(t) t:AddLine(Call(UnitOnTaxi, "player") and "Land at the next flight point" or "Leave the vehicle") end)
        b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    end,
    events = { "PLAYER_CONTROL_LOST", "PLAYER_CONTROL_GAINED", "UNIT_ENTERED_VEHICLE", "UNIT_EXITED_VEHICLE", "VEHICLE_UPDATE" },
    poll = "slow",
    update = function(e)
        local show = Call(UnitOnTaxi, "player") or Call(CanExitVehicle)
        e.lf:SetAlpha(show and 1 or 0)
        e.lf:EnableMouse(show and true or false)
    end,
})
