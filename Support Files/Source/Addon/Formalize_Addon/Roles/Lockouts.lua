-- Formalize: lockouts (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call, Num = X.Call, X.Num

X.Define("lockouts", {
    build = function(e)
        e.rows = X.Rows(e, math.max(1, math.floor(e.h / ((tonumber(e.opts.size) or 12) + 3))), 12)
        if RequestRaidInfo then pcall(RequestRaidInfo) end
    end,
    preview = function(e) e.rows.Fill({ "Molten Core  3d 4h", "Onyxia's Lair  1d 2h" }) end,
    events = { "UPDATE_INSTANCE_INFO", "PLAYER_ENTERING_WORLD" },
    update = function(e)
        local list = {}
        for i = 1, (Num(Call(GetNumSavedInstances)) or 0) do
            local name, _, reset, _, locked = Call(GetSavedInstanceInfo, i)
            if name and locked ~= false then list[#list + 1] = ("%s  %s"):format(name, X.Clock(Num(reset) or 0)) end
        end
        if #list == 0 then list[1] = "No lockouts" end
        e.rows.Fill(list)
    end,
})
