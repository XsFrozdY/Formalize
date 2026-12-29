-- Formalize: mounts and toys (a role; see Extras.lua).
local S = Formalize
local X = S.Extras
local Call = X.Call
local IconButton, Tip = X.IconButton, X.Tip

-- Buttons for the mounts and toys named in mounts.list (else your favourite mounts).
local function MountByName(name)
    local MJ = C_MountJournal
    if not (MJ and MJ.GetMountIDs) then return nil end
    for _, id in ipairs(Call(MJ.GetMountIDs) or {}) do
        local mname, spell, icon, _, usable, _, fav, _, _, _, collected = Call(MJ.GetMountInfoByID, id)
        if collected and ((name and mname and mname:lower() == name:lower()) or (not name and fav)) then
            return { id = id, name = mname, spell = spell, icon = icon }
        end
    end
end
local function Favourites(max)
    local MJ, out = C_MountJournal, {}
    if not (MJ and MJ.GetMountIDs) then return out end
    for _, id in ipairs(Call(MJ.GetMountIDs) or {}) do
        local mname, spell, icon, _, _, _, fav, _, _, _, collected = Call(MJ.GetMountInfoByID, id)
        if collected and fav then out[#out + 1] = { id = id, name = mname, spell = spell, icon = icon } end
        if #out >= max then break end
    end
    return out
end
X.Define("mounts", {
    build = function(e)
        if e.preview then local t = X.Text(e, 11); t:SetPoint("CENTER"); t:SetText("Mounts and toys") return end
        X.OutOfCombat(function()
            local size = math.min(e.h - 4, 36)
            local max = math.max(1, math.floor((e.w - 2) / (size + 2)))
            local list = {}
            local named = tostring(e.opts.list or "")
            if named ~= "" then
                for name in named:gmatch("[^,]+") do
                    name = name:match("^%s*(.-)%s*$")
                    local m = MountByName(name)
                    if m then list[#list + 1] = m
                    else
                        local itemID = Call(GetItemInfoInstant, name)   -- a toy (an item) by name or id
                        if itemID then list[#list + 1] = { item = itemID, name = name, icon = select(5, Call(GetItemInfoInstant, itemID)) } end
                    end
                end
            else
                list = Favourites(max)
            end
            for i, m in ipairs(list) do
                if i > max then break end
                local b = IconButton(e, nil, size, "SecureActionButtonTemplate")
                b:RegisterForClicks("AnyUp", "AnyDown")
                b.icon:SetTexture(m.icon)
                if m.item then
                    b:SetAttribute("type", "toy"); b:SetAttribute("toy", m.item)
                    b:SetAttribute("type2", "item"); b:SetAttribute("item", "item:" .. m.item)
                else
                    local id = m.id   -- summoning a mount is not protected: a plain click
                    b:SetScript("PostClick", function() Call(C_MountJournal.SummonByID, id) end)
                end
                b:SetPoint("LEFT", e.lf, "LEFT", 2 + (i - 1) * (size + 2), 0)
                Tip(b, function(t) t:AddLine(tostring(m.name)) end)
            end
            local n = math.min(max, #list)
            if S.After then S.After(0, function() pcall(X.Fit, e.lf, n > 0 and n * (size + 2) + 2 or 0, e.h) end) end
        end)
    end,
})
