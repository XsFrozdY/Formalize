-- Formalize: bulk crafting progress and an FPS counter (checklist 4.23). Native: works without any design.
--   * "Create all" / "Create 20": a bar with "Silk Bandage 3 / 20   1:12 left", the current
--     craft's progress, and the time left (crafts left x one craft's cast time); it ends when the
--     crafts are done or a craft is interrupted. The count comes from the craft call itself
--     (DoTradeSkill on older clients, C_TradeSkillUI.CraftRecipe on newer ones).
--   * FPS counter: "60 fps  42 ms" under the minimap (setting fps.counter, def true), left out
--     when the design already shows the frame rate (a text bound to system.fps).
--   craft.native (bool, def true)
local S = Formalize
local B = {}
S.CraftBar = B
local C = S.Config

if C then
    C.Define("craft.native", { kind = "bool", default = true, label = "Bulk crafting progress bar", section = "general", combat = true })
    C.Define("fps.counter", { kind = "bool", default = true, label = "FPS and latency under the minimap", section = "general", combat = true })
end

local function Get(k, d) if C then local v = C.Get(k); if v ~= nil then return v end end return d end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b, c, d, e, f = pcall(fn, ...)
    if ok then return a, b, c, d, e, f end
end
local function Now() return (GetTime and GetTime()) or 0 end

B.run = nil   -- { total, done, name, castTime }

function B.Start(count)
    count = tonumber(count) or 1
    if count < 2 then B.run = nil return end   -- one craft: the cast bar is enough
    B.run = { total = count, done = 0 }
end

if hooksecurefunc then
    if DoTradeSkill then hooksecurefunc("DoTradeSkill", function(_, n) B.Start(n) end) end
    if C_TradeSkillUI and C_TradeSkillUI.CraftRecipe then
        pcall(hooksecurefunc, C_TradeSkillUI, "CraftRecipe", function(_, n) B.Start(n) end)
    end
end

-- The current craft: name, fraction done, cast seconds (nil when not crafting)
function B.Casting()
    local name, _, _, startMs, endMs, isTrade = Call(UnitCastingInfo, "player")
    startMs, endMs = tonumber(startMs), tonumber(endMs)
    if not name or not isTrade or not startMs or not endMs or endMs <= startMs then return nil end
    return name, math.min(1, math.max(0, (Now() * 1000 - startMs) / (endMs - startMs))), (endMs - startMs) / 1000
end

-- What the bar shows: { text, value 0-1 } or nil.
function B.State()
    local r = B.run
    if not r then return nil end
    local name, frac, cast = B.Casting()
    if name then r.name, r.castTime = name, cast end
    if not r.name then return nil end
    frac = frac or 0
    local left = ((r.total - r.done) - frac) * (r.castTime or 0)
    left = math.max(0, left)
    local text = ("%s  %d / %d   %d:%02d left"):format(r.name, math.min(r.total, r.done + 1), r.total, math.floor(left / 60), math.floor(left % 60))
    return { text = text, value = (r.done + frac) / r.total, left = left }
end

local bar = CreateFrame("StatusBar", nil, UIParent)
bar:SetSize(240, 14)
bar:SetPoint("BOTTOM", UIParent, "BOTTOM", 0, 220)
if bar.SetStatusBarTexture then bar:SetStatusBarTexture("Interface\\Buttons\\WHITE8X8") end
if bar.SetStatusBarColor then bar:SetStatusBarColor(0.9, 0.7, 0.2, 1) end
if bar.SetMinMaxValues then bar:SetMinMaxValues(0, 1) end
bar.bg = bar:CreateTexture(nil, "BACKGROUND")
bar.bg:SetAllPoints(bar)
bar.bg:SetColorTexture(0.05, 0.06, 0.09, 0.8)
bar.text = bar:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
bar.text:SetPoint("BOTTOM", bar, "TOP", 0, 2)
bar:Hide()
B.bar = bar

function B.Update()
    local st = Get("craft.native", true) and B.State() or nil
    if st then
        bar:SetValue(st.value)
        bar.text:SetText(st.text)
        bar:Show()
    else
        bar:Hide()
    end
    B.shown = st
    return st
end

-------------------------------------------------------------------- FPS counter
local fps = CreateFrame("Frame", nil, UIParent)
fps:SetSize(110, 14)
fps:SetPoint("TOPLEFT", Minimap or UIParent, "BOTTOMLEFT", 0, -34)
fps.text = fps:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
fps.text:SetPoint("LEFT")
fps:Hide()
B.fps = fps

function B.DesignShowsFps()
    for _, w in ipairs(S.Bindings and S.Bindings.all or {}) do
        for _, part in ipairs(w.parts or {}) do
            if part.id == "system.fps" and not (w.frame and w.frame.FormalizeDisabled) then return true end
        end
    end
    return false
end

function B.FpsText()
    local rate = tonumber(Call(GetFramerate)) or 0
    local _, _, home, world = Call(GetNetStats)
    local ms = math.max(tonumber(home) or 0, tonumber(world) or 0)
    return ("%.0f fps  %d ms"):format(rate, ms)
end

function B.UpdateFps()
    local on = Get("fps.counter", true) and not B.DesignShowsFps()
    if on then fps.text:SetText(B.FpsText()); fps:Show() else fps:Hide() end
    B.fpsShown = on
    return on
end

-------------------------------------------------------------------- events
local ev = CreateFrame("Frame")
for _, e in ipairs({ "UNIT_SPELLCAST_SUCCEEDED", "UNIT_SPELLCAST_INTERRUPTED", "UNIT_SPELLCAST_FAILED", "TRADE_SKILL_CLOSE" }) do pcall(ev.RegisterEvent, ev, e) end
ev:SetScript("OnEvent", function(_, e, unit)
    if e ~= "TRADE_SKILL_CLOSE" and unit ~= "player" then return end
    local r = B.run
    if not r then return end
    if e == "UNIT_SPELLCAST_SUCCEEDED" then
        if r.name then
            r.done = r.done + 1
            if r.done >= r.total then B.run = nil end
        end
    elseif e == "UNIT_SPELLCAST_INTERRUPTED" or e == "TRADE_SKILL_CLOSE" then
        B.run = nil
    end
    pcall(B.Update)
end)
local acc, accF = 0, 0
ev:SetScript("OnUpdate", function(_, dt)
    acc, accF = acc + (dt or 0), accF + (dt or 0)
    if acc >= 0.1 then acc = 0; if B.run or bar:IsShown() then pcall(B.Update) end end
    if accF >= 1 then accF = 0; pcall(B.UpdateFps) end
end)
