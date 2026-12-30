-- Formalize: flights (checklist 4.10 "Flight times" and "In-flight progress bar"). Native: works
-- without any design.
--   * Every route's time is learned on landing (FormalizeDB.flights["From>To"] = seconds); the
--     first time it is estimated from the distance on the flight map.
--   * While flying, a bar shows the time left, the route ("Goldshire > Sentinel Hill") and the
--     places passed along it (one tick per stop, the last one passed and the next one named),
--     with a Leave button (flights and vehicles).
--   * A design's own bar (source travel.flight, BarSources.lua) reads the same numbers; with one,
--     this bar isn't shown.
--   flight.native (bool, def true)
local S = Formalize
local F = { route = nil }
S.Flight = F
local C = S.Config

if C then
    C.Define("flight.native", { kind = "bool", default = true, label = "Flight progress bar when the design has none", section = "general", combat = true })
end

local function Now() return (GetTime and GetTime()) or 0 end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d = pcall(fn, ...)
    if ok then return a, b, c, d end
end

function F.Key(a, b) return tostring(a) .. ">" .. tostring(b) end
function F.Learned(key) return type(FormalizeDB) == "table" and type(FormalizeDB.flights) == "table" and tonumber(FormalizeDB.flights[key]) or nil end

-- The stops along the route to node `dest`: { { name, at = 0..1 of the way }, ... } (start first)
function F.Stops(dest)
    local hops = tonumber(Call(GetNumRoutes, dest)) or 0
    local nodes = {}
    for i = 1, (tonumber(Call(NumTaxiNodes)) or 0) do
        local x, y = Call(TaxiNodePosition, i)
        nodes[#nodes + 1] = { i = i, x = x, y = y, name = Call(TaxiNodeName, i) }
    end
    local function nameAt(x, y)
        local best, bd
        for _, n in ipairs(nodes) do
            if n.x and x then
                local d = (n.x - x) ^ 2 + (n.y - y) ^ 2
                if not bd or d < bd then best, bd = n, d end
            end
        end
        return best and best.name
    end
    local pts = {}
    for h = 1, hops do
        local sx, sy = Call(TaxiGetSrcX, dest, h), Call(TaxiGetSrcY, dest, h)
        if h == 1 and sx then pts[#pts + 1] = { x = sx, y = sy } end
        local dx, dy = Call(TaxiGetDestX, dest, h), Call(TaxiGetDestY, dest, h)
        if dx then pts[#pts + 1] = { x = dx, y = dy } end
    end
    if #pts < 2 then return nil, 0 end
    local total, along = 0, { 0 }
    for i = 2, #pts do
        total = total + math.sqrt((pts[i].x - pts[i - 1].x) ^ 2 + (pts[i].y - pts[i - 1].y) ^ 2)
        along[i] = total
    end
    local stops = {}
    for i, p in ipairs(pts) do stops[i] = { name = nameAt(p.x, p.y), at = total > 0 and along[i] / total or 0 } end
    return stops, total
end

-- Called when a flight is taken (the flight map's TakeTaxiNode).
function F.Take(dest)
    local from
    for i = 1, (tonumber(Call(NumTaxiNodes)) or 0) do
        if Call(TaxiNodeGetType, i) == "CURRENT" then from = i break end
    end
    local fromName, toName = Call(TaxiNodeName, from or 0), Call(TaxiNodeName, dest)
    local stops, dist = F.Stops(dest)
    local guess = 60
    if dist and dist > 0 then guess = math.max(20, dist * 900)
    else
        local fx, fy = Call(TaxiNodePosition, from or 0)
        local tx, ty = Call(TaxiNodePosition, dest)
        if fx and tx then guess = math.max(20, math.sqrt((tx - fx) ^ 2 + (ty - fy) ^ 2) * 900) end
    end
    local key = F.Key(fromName, toName)
    F.route = { key = key, from = fromName, to = toName, stops = stops, total = F.Learned(key) or guess, learned = F.Learned(key) ~= nil }
    return F.route
end

-- Progress: elapsed, total (or nil when not flying). Starts the clock on the first call in the air.
function F.Progress()
    local r = F.route
    if not (r and Call(UnitOnTaxi, "player")) then return nil end
    r.start = r.start or Now()
    return math.min(r.total, Now() - r.start), r.total
end

-- Landed: the route's real time is kept.
function F.Landed()
    local r = F.route
    if r and r.start then
        FormalizeDB.flights = FormalizeDB.flights or {}
        FormalizeDB.flights[r.key] = math.floor(Now() - r.start + 0.5)
    end
    F.route = nil
end

if hooksecurefunc and TakeTaxiNode then
    hooksecurefunc("TakeTaxiNode", function(index) pcall(F.Take, index) end)
end

-------------------------------------------------------------------- the native bar
local bar = CreateFrame("StatusBar", nil, UIParent)
bar:SetSize(260, 14)
bar:SetPoint("TOP", UIParent, "TOP", 0, -120)
bar:SetFrameStrata("MEDIUM")
if bar.SetStatusBarTexture then bar:SetStatusBarTexture("Interface\\Buttons\\WHITE8X8") end
if bar.SetStatusBarColor then bar:SetStatusBarColor(0.35, 0.7, 1, 1) end
bar.bg = bar:CreateTexture(nil, "BACKGROUND")
bar.bg:SetAllPoints(bar)
bar.bg:SetColorTexture(0.05, 0.06, 0.09, 0.8)
bar.route = bar:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
bar.route:SetPoint("BOTTOM", bar, "TOP", 0, 2)
bar.time = bar:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
bar.time:SetPoint("TOP", bar, "BOTTOM", 0, -3)
bar.place = bar:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
bar.place:SetPoint("TOP", bar.time, "BOTTOM", 0, -2)
bar.ticks = {}
bar.leave = CreateFrame("Button", nil, bar)
bar.leave:SetSize(44, 16)
bar.leave:SetPoint("LEFT", bar, "RIGHT", 6, 0)
bar.leave.fs = bar.leave:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
bar.leave.fs:SetPoint("CENTER")
bar.leave.fs:SetText("Leave")
bar.leave:SetScript("OnClick", function() F.Leave() end)
bar:Hide()
F.bar = bar

function F.Leave()
    if Call(UnitOnTaxi, "player") then Call(TaxiRequestEarlyLanding) return "flight" end
    if Call(CanExitVehicle) then Call(VehicleExit) return "vehicle" end
end

function F.DesignHasBar()
    for _, w in ipairs(S.Bindings and S.Bindings.all or {}) do
        if w.source == "travel.flight" and not (w.frame and w.frame.FormalizeDisabled) then return true end
    end
    return false
end

-- A design's own bar says nothing: what it needs to say stands over and under it.
local words
function F.DesignBar()
    for _, w in ipairs(S.Bindings and S.Bindings.all or {}) do
        if w.source == "travel.flight" and w.frame and not w.frame.FormalizeDisabled and (not w.layout or not S.IsActive or S.IsActive(w.layout))
            and w.frame.IsVisible and w.frame:IsVisible() then return w.frame end
    end
end
local function Words(bar)
    if not words then
        words = CreateFrame("Frame", nil, UIParent)
        for i, size in ipairs({ 12, 12, 11 }) do
            local fs = words:CreateFontString(nil, "OVERLAY")
            S.SetFont(fs, STANDARD_TEXT_FONT or "Fonts\\FRIZQT__.TTF", size, "OUTLINE")
            words[i] = fs
        end
        words[3]:SetTextColor(0.75, 0.78, 0.84)
        F.words = words
    end
    if words.bar ~= bar then
        words.bar = bar
        words:SetParent(bar)
        words:SetAllPoints(bar)
        words:SetFrameLevel(bar:GetFrameLevel() + 30)
        words[1]:ClearAllPoints(); words[1]:SetPoint("BOTTOM", bar, "TOP", 0, 4)
        words[2]:ClearAllPoints(); words[2]:SetPoint("TOP", bar, "BOTTOM", 0, -4)
        words[3]:ClearAllPoints(); words[3]:SetPoint("TOP", words[2], "BOTTOM", 0, -2)
    end
    return words
end

local function Clock(s)
    s = math.max(0, math.floor(s + 0.5))
    return ("%d:%02d"):format(math.floor(s / 60), s % 60)
end

-- "1:20 of 3:25 flown   2:05 left   39%"
function F.Said(cur, total, learned)
    return ("%s of %s flown   %s left%s   %d%%"):format(Clock(cur), Clock(total), Clock(total - cur), learned and "" or " (estimated)",
        math.floor((total > 0 and cur / total or 0) * 100 + 0.5))
end
-- The last stop passed and the next one, at 0..1 of the way.
function F.Places(frac)
    local passed, nextStop
    for _, st in ipairs(F.route and F.route.stops or {}) do
        if st.at <= frac then passed = st.name elseif not nextStop then nextStop = st.name end
    end
    return passed, nextStop
end
-- What the bar shows now (nil when hidden): { left, route, passed, next }
function F.Update()
    local cur, total = F.Progress()
    local wantBar = cur and not (C and C.Get("flight.native") == false) and not F.DesignHasBar()
    local own = cur and not wantBar and F.DesignBar()
    if words then words:SetShown(own and true or false) end
    if own then
        local r, t, done = F.route, Words(own), total > 0 and cur / total or 0
        local passed, nextStop = F.Places(done)
        t[1]:SetText(tostring(r.from) .. " > " .. tostring(r.to))
        t[2]:SetText(F.Said(cur, total, r.learned))
        t[3]:SetText((passed and ("Passed " .. passed) or "") .. (nextStop and ((passed and "   " or "") .. "Next " .. nextStop) or ""))
        t:Show()
    end
    if not wantBar then
        bar:Hide()
        F.shown = nil
        return nil
    end
    local r = F.route
    bar:SetMinMaxValues(0, total)
    bar:SetValue(cur)
    local routeText = tostring(r.from) .. " > " .. tostring(r.to)
    bar.route:SetText(routeText)
    bar.time:SetText(F.Said(cur, total, r.learned))
    local frac = total > 0 and cur / total or 0
    local passed, nextStop
    for _, t in pairs(bar.ticks) do t:Hide() end
    for i, st in ipairs(r.stops or {}) do
        if i > 1 and i < #r.stops then
            local t = bar.ticks[i]
            if not t then t = bar:CreateTexture(nil, "OVERLAY"); t:SetColorTexture(1, 1, 1, 0.7); t:SetSize(1, 14); bar.ticks[i] = t end
            t:ClearAllPoints()
            t:SetPoint("CENTER", bar, "LEFT", st.at * (bar:GetWidth() or 260), 0)
            t:Show()
        end
        if st.at <= frac then passed = st.name elseif not nextStop then nextStop = st.name end
    end
    bar.place:SetText((passed and ("Passed " .. passed) or "") .. (nextStop and ("   Next " .. nextStop) or ""))
    bar:Show()
    F.shown = { left = total - cur, route = routeText, passed = passed, nextStop = nextStop, estimated = not r.learned }
    return F.shown
end

local ev = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_CONTROL_GAINED", "PLAYER_ENTERING_WORLD" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function()
    if F.route and F.route.start and not Call(UnitOnTaxi, "player") then pcall(F.Landed); bar:Hide() end
end)
local acc = 0
ev:SetScript("OnUpdate", function(_, dt)
    acc = acc + (dt or 0)
    if acc < 0.2 then return end
    acc = 0
    if F.route then pcall(F.Update) end
end)
