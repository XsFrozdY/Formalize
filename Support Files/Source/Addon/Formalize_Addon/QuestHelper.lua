-- Formalize: quest item helper (checklist 4.23). Native: works without any design.
-- For the quest you follow (the focused one, else the first tracked quest with a usable item):
--   * a button beside that quest in the quest list (Kinds\QuestList.lua gives it its place; without a list of ours,
--     beside the quest in the game's own list; nowhere else on the screen): a press targets the nearest mob the quest needs (/targetexact by the
--     objective's name) and uses the quest item on it; the player always presses (WoW requires
--     it). The button's macro is set out of combat only.
--   * a skull on the quest mob you target (when you may mark: solo, leader or assistant)
--   * a direction arrow to the quest's next waypoint (the game's quest point where the client has
--     one, else your map pin), turning as you turn, with the distance in yards where known
-- Settings: quests.helper (def true), quests.skull (def true)
local S = Formalize
local H = {}
S.QuestHelper = H
local C = S.Config

if C then
    C.Define("quests.helper", { kind = "bool", default = true, label = "Quest item helper (button, skull, arrow)", section = "general", combat = false })
    C.Define("quests.skull", { kind = "bool", default = true, label = "Quest item helper: skull on the quest mob", section = "general", combat = true })
end
local function Get(k, d) if C then local v = C.Get(k); if v ~= nil then return v end end return d end

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end
local function InCombat() return InCombatLockdown and InCombatLockdown() end

-- The quest to help with: { id, index, title, item = { link, icon }, mob = "Name" } or nil.
function H.Pick()
    local W = S.Widgets
    local ok, zones = pcall(W and W.ReadQuests or function() return {} end)
    if not ok then return nil end
    local focus = type(FormalizeDB) == "table" and type(FormalizeDB.questView) == "table" and FormalizeDB.questView.focus
    local best
    for _, z in ipairs(zones or {}) do
        for _, q in ipairs(z.quests or {}) do
            local link, icon
            if q.item then link, icon = q.item.link, q.item.texture or q.item.icon
            elseif GetQuestLogSpecialItemInfo and q.index then link, icon = Call(GetQuestLogSpecialItemInfo, q.index) end
            if link and not q.complete then
                local mob
                for _, o in ipairs(q.objectives or {}) do
                    if not o.done and type(o.name) == "string" and o.name ~= "" then mob = o.name:gsub("%s+slain$", "") break end
                end
                local entry = { quest = q, id = q.id, index = q.index, title = q.title, item = { link = link, icon = icon }, mob = mob }
                if focus and (q.id == focus or q.title == focus) then return entry end
                best = best or entry
            end
        end
    end
    return best
end

-- The macro a press runs.
function H.Macro(entry)
    if not entry then return nil end
    local name = type(entry.item.link) == "string" and entry.item.link:match("%[(.-)%]") or nil
    if not name then return nil end
    local lines = {}
    if entry.mob then lines[#lines + 1] = "/targetexact " .. entry.mob end
    lines[#lines + 1] = "/use " .. name
    return table.concat(lines, "\n")
end

-------------------------------------------------------------------- the button
local ok, btn = pcall(CreateFrame, "Button", "FormalizeQuestHelper", UIParent, "SecureActionButtonTemplate")
if not ok or not btn then btn = CreateFrame("Button", "FormalizeQuestHelper", UIParent) end
btn:SetSize(22, 22)
btn:SetPoint("RIGHT", UIParent, "BOTTOMLEFT", 0, 0)
if btn.RegisterForClicks then btn:RegisterForClicks("AnyUp", "AnyDown") end
btn:SetAttribute("type", "macro")
btn.icon = btn:CreateTexture(nil, "ARTWORK")
btn.icon:SetAllPoints(btn)
if S.Widgets and S.Widgets.ItemExtras then S.Widgets.ItemExtras(btn) end
btn:SetScript("OnEnter", function(self)
    local e = H.entry
    if not GameTooltip or not e then return end
    GameTooltip:SetOwner(self, "ANCHOR_LEFT")
    pcall(GameTooltip.SetHyperlink, GameTooltip, e.item.link)
    if e.mob then GameTooltip:AddLine("Used on: " .. e.mob, 1, 0.82, 0) end
    GameTooltip:Show()
end)
btn:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
btn:Hide()
btn.FormalizeClickBind = "CLICK FormalizeQuestHelper:LeftButton"
if S.KeyBind then table.insert(S.KeyBind.extra, btn) end
H.button = btn

-------------------------------------------------------------------- the arrow
local arrow = CreateFrame("Frame", nil, UIParent)
arrow:SetSize(20, 20)
arrow:SetPoint("RIGHT", btn, "LEFT", -2, 0)
arrow.tex = arrow:CreateTexture(nil, "ARTWORK")
arrow.tex:SetAllPoints(arrow)
arrow.tex:SetTexture("Interface\\Minimap\\MinimapArrow")
arrow.dist = arrow:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
arrow.dist:SetPoint("RIGHT", arrow, "LEFT", -2, 0)
arrow:Hide()
H.arrow = arrow

-- Is this the quest the button is for?
function H.Is(q)
    local e = H.entry
    if not e or not q or not H.Macro(e) then return false end
    if e.id and q.id then return e.id == q.id end
    return e.title ~= nil and e.title == q.title
end
-- Its place: x, y of its right middle, from the bottom left of the screen (nil: its quest is nowhere to be seen).
-- Not in combat: it is a button of the game's protected kind.
function H.PlaceAt(x, y)
    if InCombat() then return false end
    H.x, H.y = x, y
    if not x or not H.entry then btn:Hide() arrow:Hide() return false end
    btn:ClearAllPoints()
    btn:SetPoint("RIGHT", UIParent, "BOTTOMLEFT", x, y)
    btn:Show()
    return true
end
-- Beside its quest in the game's list, when that is the one shown.
local function InGameList(entry)
    if S.Widgets and S.Widgets.TrackerMuted and S.Widgets.TrackerMuted() then return nil end   -- (there, but not to be seen)
    for _, n in ipairs({ "QuestObjectiveTracker", "CampaignQuestObjectiveTracker" }) do
        local t = rawget(_G, n)
        if type(t) == "table" and t.GetExistingBlock and entry.id then
            local block = Call(t.GetExistingBlock, t, entry.id)
            if type(block) == "table" and Call(block.IsVisible, block) then
                local left, top = Call(block.GetLeft, block), Call(block.GetTop, block)
                if tonumber(left) and tonumber(top) then
                    local k = (block:GetEffectiveScale() or 1) / (UIParent:GetEffectiveScale() or 1)
                    return left * k - 26, top * k - 11
                end
            end
        end
    end
end
-- The lists again, or the game's: whoever shows the quest.
function H.Place()
    if InCombat() then return end
    local W = S.Widgets
    local state = W and W.questState
    if state and state.lf and state.lf:IsVisible() then
        W.LayoutQuestItems(state)
        return
    end
    if H.entry then H.PlaceAt(InGameList(H.entry)) else H.PlaceAt(nil) end
end

-- The point to head for: mapID, x, y (0-1) or nil.
function H.Waypoint(entry)
    if entry and entry.id and C_QuestLog and C_QuestLog.GetNextWaypoint then
        local mapID, x, y = Call(C_QuestLog.GetNextWaypoint, entry.id)
        if mapID and x then return mapID, x, y end
    end
    if entry and entry.id and QuestPOIGetIconInfo then
        local _, x, y = Call(QuestPOIGetIconInfo, entry.id)
        local mapID = S.PlayerMap()
        if x and mapID then return mapID, x, y end
    end
    if C_Map and C_Map.GetUserWaypoint then
        local p = Call(C_Map.GetUserWaypoint)
        if type(p) == "table" and p.position then
            local x, y = p.position.x, p.position.y
            if type(p.position.GetXY) == "function" then x, y = p.position:GetXY() end
            return p.uiMapID, x, y
        end
    end
end

-- The arrow's turn (radians, anticlockwise from straight up) and the distance in yards (or nil).
function H.Bearing(px, py, tx, ty, facing, mapID)
    local dx, dy = tx - px, ty - py   -- (map y grows south)
    local bearing = math.atan2 and math.atan2(-dx, -dy) or math.atan(-dx, -dy)   -- 0 north, anticlockwise
    local turn = (bearing - (facing or 0)) % (2 * math.pi)
    local yards
    if C_Map and C_Map.GetMapWorldSize and mapID then
        local w, h = Call(C_Map.GetMapWorldSize, mapID)
        if tonumber(w) and tonumber(h) and w > 0 then yards = math.sqrt((dx * w) ^ 2 + (dy * h) ^ 2) end
    end
    return turn, yards
end

function H.UpdateArrow(entry)
    if not H.x then arrow:Hide() return nil end   -- (it stands beside the button)
    local mapID, tx, ty = H.Waypoint(entry)
    local here = S.PlayerMap()
    if not mapID or mapID ~= here then arrow:Hide() H.turn = nil return nil end
    local pos = Call(C_Map.GetPlayerMapPosition, here, "player")
    if type(pos) ~= "table" then arrow:Hide() return nil end
    local px, py = pos.x, pos.y
    if type(pos.GetXY) == "function" then px, py = pos:GetXY() end
    if not px then arrow:Hide() return nil end
    local turn, yards = H.Bearing(px, py, tx, ty, Call(GetPlayerFacing), mapID)
    if arrow.tex.SetRotation then arrow.tex:SetRotation(turn) end
    arrow.dist:SetText(yards and (math.floor(yards + 0.5) .. " yd") or "")
    arrow:Show()
    H.turn, H.yards = turn, yards
    return turn, yards
end

-------------------------------------------------------------------- updating
function H.Update()
    if Get("quests.helper", true) == false then
        H.entry = nil
        H.Place()
        arrow:Hide()
        return nil
    end
    local entry = H.Pick()
    H.entry = entry
    if entry and S.Widgets and S.Widgets.ItemState then S.Widgets.ItemState(btn, entry.quest) end
    if not InCombat() then
        local macro = H.Macro(entry)
        btn:SetAttribute("macrotext", macro)
        if entry and macro then
            btn.icon:SetTexture(entry.item.icon)
        end
        H.Place()
    end
    if entry then pcall(H.UpdateArrow, entry) else arrow:Hide() end
    return entry
end

-- A skull on the quest mob you target.
function H.OnTarget()
    local e = H.entry
    if not e or not e.mob or Get("quests.skull", true) == false then return end
    local name = Call(UnitName, "target")
    if S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(name) then return end
    if name ~= e.mob or Call(UnitIsDead, "target") then return end
    local inGroup = Call(IsInGroup)
    if inGroup and not (Call(UnitIsGroupLeader, "player") or Call(UnitIsGroupAssistant, "player")) then return end
    if Call(GetRaidTargetIndex, "target") ~= 8 then Call(SetRaidTarget, "target", 8) end
    return true
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "QUEST_LOG_UPDATE", "PLAYER_ENTERING_WORLD", "PLAYER_REGEN_ENABLED", "PLAYER_TARGET_CHANGED", "BAG_UPDATE_DELAYED" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e)
    if e == "PLAYER_TARGET_CHANGED" then pcall(H.OnTarget) return end
    pcall(H.Update)
end)
local acc = 0
ev:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.1 then return end
    acc = 0
    if H.entry then pcall(H.UpdateArrow, H.entry) end
end)
