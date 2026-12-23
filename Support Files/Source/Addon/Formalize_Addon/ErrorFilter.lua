-- Formalize: error-message filter (checklist 4.22). Native: works without any design.
-- A red error message ("Not enough energy", "Spell is not ready yet" ...) repeated too fast is
-- hidden for a while, then shown again. The game's own error frame does the showing: its event
-- is handed to it as it is (its own OnEvent), Formalize only decides whether it is shown now.
-- errors.filter off = Blizzard's standard behaviour (the error frame gets its event back).
--   errors.filter  (bool, def true)   errors.hold  seconds a repeated message stays hidden (def 5)
local S = Formalize
local E = {}
S.ErrorFilter = E
local C = S.Config

if C then
    C.Define("errors.filter", { kind = "bool", default = true, label = "Hide error messages repeated too fast", section = "errors", combat = true })
    C.Define("errors.hold", { kind = "number", default = 5, min = 1, max = 30, step = 1, label = "Hide repeats for (seconds)", section = "errors", combat = true })
end

local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret and S.Bindings.IsSecret(v) end
local last = {}       -- message -> time it was last shown
E.hidden = 0

-- Should this message be shown now?
function E.Pass(msg, now)
    if type(msg) ~= "string" or IsSecret(msg) then return true end
    now = now or (GetTime and GetTime() or 0)
    local hold = tonumber(C and C.Get("errors.hold")) or 5
    local t = last[msg]
    if t and now - t < hold then E.hidden = E.hidden + 1; return false end
    last[msg] = now
    return true
end

local taken = false
local own = CreateFrame("Frame")
own:SetScript("OnEvent", function(_, event, ...)
    if event ~= "UI_ERROR_MESSAGE" then return end
    local f = UIErrorsFrame
    if type(f) ~= "table" then return end
    local msg = select(2, ...)            -- (UI_ERROR_MESSAGE: messageType, message)
    if type(msg) ~= "string" then msg = select(1, ...) end
    if not E.Pass(msg) then return end
    local h = f.GetScript and f:GetScript("OnEvent")
    if h then pcall(h, f, event, ...) end
end)

function E.Apply()
    local f = UIErrorsFrame
    if type(f) ~= "table" or not f.UnregisterEvent then return end
    local want = not C or C.Get("errors.filter") ~= false
    if want and not taken then
        taken = true
        pcall(f.UnregisterEvent, f, "UI_ERROR_MESSAGE")
        pcall(own.RegisterEvent, own, "UI_ERROR_MESSAGE")
    elseif not want and taken then
        taken = false
        pcall(own.UnregisterEvent, own, "UI_ERROR_MESSAGE")
        pcall(f.RegisterEvent, f, "UI_ERROR_MESSAGE")
    end
end
function E.Taken() return taken end

if C and C.OnChange then C.OnChange("errors.filter", function() E.Apply() end) end
local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_LOGIN")
ev:SetScript("OnEvent", function() E.Apply() end)
