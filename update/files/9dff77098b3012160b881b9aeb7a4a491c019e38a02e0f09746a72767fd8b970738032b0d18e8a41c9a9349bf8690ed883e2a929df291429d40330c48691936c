-- Formalize: gold per hour and XP per hour on hover (checklist 4.12, 4.4). Native: works without any design.
--   * hovering any money display (Formalize's bag window, a design's text showing bags.money, the
--     game's backpack money) adds "Gold per hour" for this session, and each other character's
--     rate from their last session (kept in FormalizeBagsDB.chars[key].goldRate at logout)
--   * hovering an XP bar (a design's uf.player.xp bar, or the game's) shows "XP per hour" and the
--     time to level at that rate. Bars only take mouse-over (clicks still pass through, so turning
--     the camera over them still works).
local S = Formalize
local R = {}
S.Rates = R

local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c = pcall(fn, ...)
    if ok then return a, b, c end
end
local function Money(c)
    local D = S.Bags and S.Bags.Data
    local sign = c < 0 and "-" or ""
    c = math.abs(math.floor(c))
    if D and D.MoneyString then return sign .. D.MoneyString(c) end
    return ("%s%dg %ds %dc"):format(sign, math.floor(c / 10000), math.floor(c / 100) % 100, c % 100)
end
local function Clock(s)
    s = math.floor(s)
    if s >= 3600 then return ("%dh %dm"):format(math.floor(s / 3600), math.floor(s % 3600 / 60)) end
    return ("%dm"):format(math.max(1, math.floor(s / 60)))
end
local function Stats() return S.Journal and S.Journal.Stats and S.Journal.Stats() or nil end

-- Adds the gold lines to a tooltip. Returns how many were added.
function R.AddGold(tt)
    local n = 0
    local st = Stats()
    if st and st.seconds >= 60 then
        tt:AddDoubleLine("Gold per hour (this session)", Money(st.goldPerHour), 1, 0.82, 0, 1, 1, 1)
        n = n + 1
    end
    local D = S.Bags and S.Bags.Data
    if D then
        local me = D.CharKey()
        for _, ch in ipairs(D.Characters()) do
            local c = D.DB().chars[ch.key]
            if ch.key ~= me and c and tonumber(c.goldRate) then
                tt:AddDoubleLine(tostring(ch.name) .. " (last session)", Money(c.goldRate) .. "/h", 0.8, 0.8, 0.8, 0.8, 0.8, 0.8)
                n = n + 1
            end
        end
    end
    return n
end

-- Adds the XP lines. Returns XP per hour and seconds to level (or nil).
function R.AddXP(tt)
    local st = Stats()
    if not st or st.seconds < 60 then tt:AddLine("XP per hour: not enough time yet", 0.8, 0.8, 0.8) return nil end
    local cur, max = tonumber(Call(UnitXP, "player")) or 0, tonumber(Call(UnitXPMax, "player")) or 0
    local rate = st.xpPerHour
    tt:AddDoubleLine("XP per hour", tostring(math.floor(rate + 0.5)), 1, 0.82, 0, 1, 1, 1)
    local toLevel
    if rate > 0 and max > cur then
        toLevel = (max - cur) / rate * 3600
        tt:AddDoubleLine("Time to level", Clock(toLevel), 1, 0.82, 0, 1, 1, 1)
    end
    return rate, toLevel
end

local function Show(owner, title, add)
    if not GameTooltip then return end
    GameTooltip:SetOwner(owner, "ANCHOR_TOP")
    GameTooltip:SetText(title)
    add(GameTooltip)
    GameTooltip:Show()
end

-- Mouse-over only (clicks pass through).
local function Hover(f, title, add)
    if type(f) ~= "table" or f.FormalizeRateHover or not f.HookScript then return end
    f.FormalizeRateHover = true
    if f.EnableMouseMotion then pcall(f.EnableMouseMotion, f, true)
    elseif f.IsMouseEnabled and not f:IsMouseEnabled() and f.EnableMouse then pcall(f.EnableMouse, f, true) end
    f:HookScript("OnEnter", function(self) Show(self, title, add) end)
    f:HookScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
end

-- Every design bar / text that shows XP or money gets its hover.
function R.AttachAll()
    local n = 0
    for _, w in ipairs(S.Bindings and S.Bindings.all or {}) do
        local f = w.frame
        if f then
            if w.source == "uf.player.xp" then Hover(f, "Experience", R.AddXP); n = n + 1 end
            for _, part in ipairs(w.parts or {}) do
                if part.id == "bags.money" then Hover(f, "Money", R.AddGold); n = n + 1 break end
            end
        end
    end
    -- the game's own
    if MainMenuExpBar then Hover(MainMenuExpBar, "Experience", R.AddXP) end
    if ContainerFrame1MoneyFrame then Hover(ContainerFrame1MoneyFrame, "Money", R.AddGold) end
    return n
end

local prevApply = S.ApplyActive
if prevApply then
    S.ApplyActive = function(...)
        local r = { prevApply(...) }
        pcall(R.AttachAll)
        return unpack(r, 1, table.maxn(r))
    end
end

-- at logout: this session's gold rate for the other characters' tooltips
local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGOUT")
ev:SetScript("OnEvent", function()
    local st = Stats()
    local D = S.Bags and S.Bags.Data
    local c = D and D.CharData()
    if st and c and st.seconds >= 600 then c.goldRate = math.floor(st.goldPerHour) end
end)
