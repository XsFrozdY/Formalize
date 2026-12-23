-- Formalize: /formalize test (checklist 4.20). Native: works without any design.
-- Fakes values inside the real client so every frame can be checked without a real fight:
--   * every frame is shown, also those whose unit doesn't exist (no target, no party)
--   * bars move: health and power run up and down (so the colour gradient, the low-health glow
--     and the sounds can be seen), cast bars cast over and over, other bars cycle
--   * texts show sample names, levels and numbers where the unit has none
-- The fakes go into Formalize's own reads (Bindings' bar and text updates); the game's functions
-- are never replaced (that would taint them). Blocked actions caught during the test are counted
-- and listed when it ends (the same log as /formalize taint): those only show up in the real
-- client. Combat ends the fakes at once; frames go back to normal when combat allows.
local S = Formalize
local T = { on = false }
S.Test = T

local function Now() return (GetTime and GetTime()) or 0 end
local function Call(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, a, b = pcall(fn, ...)
    if ok then return a, b end
end

-- 0..1 running up and down over `period` seconds (each source a little out of step)
local function Wave(period, phase)
    local t = (Now() - (T.started or 0)) / period + (phase or 0)
    return 0.5 + 0.5 * math.cos(t * 2 * math.pi)
end
local function Phase(s) local h = 0 for i = 1, #s do h = (h * 31 + s:byte(i)) % 997 end return h / 997 end

-- Fake bar values for a widget: cur, max, heal, absorb, pctFn, extra
function T.Bar(w)
    local src = tostring(w.source or "")
    local ph = Phase(src .. tostring(w.unit))
    if w.def and w.def.cast then
        local dur = 2.5
        local into = (Now() - (T.started or 0) + ph * dur) % (dur + 0.5)
        if into > dur then return 0, 1, nil, nil, nil, { casting = false } end
        return into, dur, nil, nil, nil, { casting = true, duration = dur, channel = false }
    end
    if src:find("health", 1, true) then
        local f = 0.05 + 0.95 * Wave(10, ph)
        return f * 1000, 1000, 120, 80
    end
    if src:find("power", 1, true) or src:find("mana", 1, true) then return Wave(6, ph) * 100, 100 end
    return Wave(8, ph) * 100, 100
end

local NAMES = { player = "Testname", target = "Training Dummy", focus = "Focus Dummy", pet = "Testpet", targettarget = "Testname" }
-- Fake text for a text id (nil: use the real value)
function T.Text(id, unit)
    if type(id) ~= "string" then return nil end
    local last = id:match("([%w_]+)$") or id
    if id:find("%.name$") then
        local u = unit or id:match("^uf%.([%w]+)%.") or "player"
        return "%s", NAMES[u] or (u:gsub("^%l", string.upper) .. " Test")
    end
    if last == "level" then return "%s", "60" end
    if last == "percent" then return "%s", ("%d%%"):format(math.floor(Wave(10, Phase(id)) * 100 + 0.5)) end
    if last == "current" or last == "health" or last == "power" then return "%s", tostring(math.floor(Wave(10, Phase(id)) * 1000)) end
    if last == "max" then return "%s", "1000" end
    if last == "guild" then return "%s", "<Test Guild>" end
    if last == "class" then return "%s", "Warrior" end
    return nil
end

-------------------------------------------------------------------- on / off
local shownByTest = {}
function T.Start()
    if InCombatLockdown and InCombatLockdown() then S.Print("Test mode can't start in combat.") return false end
    T.on, T.started = true, Now()
    T.taintBefore = S.taintLog and #S.taintLog or 0
    for _, f in ipairs(S.parents or {}) do
        if f.FormalizeWatched and UnregisterUnitWatch then pcall(UnregisterUnitWatch, f) end
        if not f:IsShown() then shownByTest[f] = true end
        f:Show()
    end
    if S.Bindings and S.Bindings.RefreshAll then pcall(S.Bindings.RefreshAll) end
    S.Print("Test mode: fake values on every frame. Type /formalize test again to stop.")
    return true
end

local function RestoreFrames()
    for _, f in ipairs(S.parents or {}) do
        if f.FormalizeWatched and RegisterUnitWatch then pcall(RegisterUnitWatch, f) end
    end
    for f in pairs(shownByTest) do if not f.FormalizeWatched then f:Hide() end end
    shownByTest = {}
    if S.Render and S.Render.ApplyAllShowWhen then pcall(S.Render.ApplyAllShowWhen) end
    if S.Bindings and S.Bindings.RefreshAll then pcall(S.Bindings.RefreshAll) end
end

function T.Stop(reason)
    if not T.on then return end
    T.on = false
    local blocked = (S.taintLog and #S.taintLog or 0) - (T.taintBefore or 0)
    if InCombatLockdown and InCombatLockdown() then
        if S.AfterCombat then S.AfterCombat(RestoreFrames) end
    else
        RestoreFrames()
    end
    S.Print("Test mode ended" .. (reason and (" (" .. reason .. ")") or "") .. ". Blocked actions during the test: " .. blocked
        .. (blocked > 0 and " (/formalize taint lists them)" or "") .. ".")
    T.blocked = blocked
end

function T.Toggle() if T.on then T.Stop() else T.Start() end end

local ev = CreateFrame("Frame")
pcall(ev.RegisterEvent, ev, "PLAYER_REGEN_DISABLED")
ev:SetScript("OnEvent", function() if T.on then T.Stop("combat started") end end)

if S.AddCommand then
    S.AddCommand({ "test" }, "test mode: fake values on every frame (again to stop)", function() T.Toggle() end)
end
