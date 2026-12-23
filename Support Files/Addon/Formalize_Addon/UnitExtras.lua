-- Formalize: unit frame behaviour the addon supplies itself (Addition.md).
--   Combat flash   entering combat flashes the whole Player Frame Widget, or, when the design has no
--                  Player Frame Widget, each of the player's own Components (testing parts on their own)
--   Cast icon      a "Cast" text (what is being cast) has the spell's icon built in, unless its Widget
--                  has a Cast Icon Component of its own
local S = Formalize
local R = S.Render

R.DefineSetting("unitframes.combatflash", { kind = "bool", default = true, label = "Flash when entering combat", section = "unitframes" })

-------------------------------------------------------------------- the cast icon
local castIcons = setmetatable({}, { __mode = "k" })   -- layer frame -> { tex, unit }
R.castIcons = castIcons

local function CastUnitOf(text)
    if type(text) ~= "string" then return nil end
    for u in text:gmatch("{uf%.([%w]+)%.cast}") do return u end
    return nil
end

function R.AfterParent(f)
    local p = f.FormalizeDef or {}
    for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
        if tostring(l.kind or ""):lower() == "casticon" then return end
    end
    local made = false
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local l = lf.FormalizeLayerDef
        local u = l and tostring(l.kind or ""):lower() == "text" and CastUnitOf(l.text)
        if u then
            if f.FormalizeCell and f.FormalizeUnit then u = f.FormalizeUnit end
            local size = math.max(8, (lf:GetHeight() or 16))
            local tex = lf:CreateTexture(nil, "ARTWORK")
            tex:SetSize(size, size)
            local just = tostring(l.justifyH or "LEFT"):upper()
            if just == "RIGHT" then tex:SetPoint("LEFT", lf, "RIGHT", 2, 0) else tex:SetPoint("RIGHT", lf, "LEFT", -2, 0) end
            tex:SetTexCoord(0.08, 0.92, 0.08, 0.92)
            tex:Hide()
            castIcons[lf] = { tex = tex, unit = u }
            made = true
        end
    end
    -- no cast name text either: the icon sits left of the cast bar itself (Quartz style)
    if made then return end
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local l = lf.FormalizeLayerDef
        local u = l and type(l.source) == "string" and l.source:match("^uf%.([%w]+)%.cast$")
        if u then
            if f.FormalizeCell and f.FormalizeUnit then u = f.FormalizeUnit end
            local size = math.max(8, (lf:GetHeight() or 16))
            local tex = lf:CreateTexture(nil, "ARTWORK")
            tex:SetSize(size, size)
            tex:SetPoint("RIGHT", lf, "LEFT", -2, 0)
            tex:SetTexCoord(0.08, 0.92, 0.08, 0.92)
            tex:Hide()
            castIcons[lf] = { tex = tex, unit = u, bar = true }
            return
        end
    end
end

local function UpdateCastIcons(unit)
    for lf, c in pairs(castIcons) do
        if not unit or c.unit == unit then
            local name, _, _, _, icon = S.Bindings.CastInfo(c.unit)
            if type(name) ~= "nil" and icon then c.tex:SetTexture(icon); c.tex:Show() else c.tex:Hide() end
        end
    end
end

-------------------------------------------------------------------- the combat flash
-- It has the Widget's own shape: the exporter draws its outline (p.flash). A design without that picture,
-- and Components that flash one by one, use the pictures they are made of.
local flashes = setmetatable({}, { __mode = "k" })   -- frame -> its red pictures

local function Overlay(frame)
    local list = flashes[frame]
    if list then return list end
    list = {}
    flashes[frame] = list
    local function add(over, layout, pic, l)
        local host = CreateFrame("Frame", nil, over)
        host:SetAllPoints(over)
        host:SetFrameLevel(math.max(over:GetFrameLevel() + 11, tonumber(over.FormalizeTopLevel) or 0))
        local t = R.OwnShape(host, over, layout, pic, l)
        if not t then return end
        t:SetVertexColor(1, 0.15, 0.1)
        if t.SetBlendMode then t:SetBlendMode("ADD") end
        t:SetAlpha(0)
        list[#list + 1] = t
    end
    local p = frame.FormalizeDef
    if p and type(p.flash) == "table" then add(frame, frame.FormalizeLayout, p.flash) return list end
    for _, lf in ipairs(p and frame.FormalizeLayerFrames or { frame }) do
        local l = lf.FormalizeLayerDef
        local pic = l and (type(l.glow) == "table" and l.glow or type(l.svg) == "string" and { svg = l.svg })
        if pic then add(lf, frame.FormalizeLayout or lf.FormalizeLayout or l.layout or {}, pic, l) end
    end
    return list
end

local function UsesPlayer(l)
    local s = tostring(l.text or "") .. " " .. tostring(l.source or "")
    return s:find("uf%.player%.") ~= nil or tostring((l.opts or {}).unit or "") == "player"
end

-- What flashes: every shown Player Frame Widget, else the player's own Components one by one.
function R.CombatFlashTargets()
    local whole, parts = {}, {}
    for _, layout in ipairs(S.layouts or {}) do
        for _, f in ipairs(layout.frames or {}) do
            local p = f.FormalizeDef or {}
            if f:IsShown() then
                if tostring(p.type or ""):lower() == "player frame" then whole[#whole + 1] = f
                else
                    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
                        local l = lf.FormalizeLayerDef
                        if l and (f.FormalizeUnit == "player" or UsesPlayer(l)) then parts[#parts + 1] = lf end
                    end
                end
            end
        end
    end
    if #whole > 0 then return whole, true end
    return parts, false
end

local driver = CreateFrame("Frame")
local started, targets = nil, {}
driver:SetScript("OnUpdate", function()
    if not started then return end
    local t = (GetTime() - started)
    local a = 0
    if t < 1.5 then a = 0.45 * math.abs(math.sin(t / 1.5 * math.pi * 3)) end   -- three pulses
    for _, f in ipairs(targets) do for _, t in ipairs(Overlay(f)) do t:SetAlpha(a) end end
    if t >= 1.5 then started = nil end
end)

function R.CombatFlash()
    if R.Setting("unitframes.combatflash", true) == false then return end
    targets = R.CombatFlashTargets()
    if #targets > 0 then started = GetTime() end
end

local ev = CreateFrame("Frame")
ev:RegisterEvent("PLAYER_REGEN_DISABLED")
for _, e in ipairs({ "UNIT_SPELLCAST_START", "UNIT_SPELLCAST_STOP", "UNIT_SPELLCAST_CHANNEL_START", "UNIT_SPELLCAST_CHANNEL_STOP",
                     "UNIT_SPELLCAST_INTERRUPTED", "UNIT_SPELLCAST_FAILED", "PLAYER_TARGET_CHANGED", "PLAYER_FOCUS_CHANGED" }) do
    pcall(ev.RegisterEvent, ev, e)
end
ev:SetScript("OnEvent", function(_, event, unit)
    if event == "PLAYER_REGEN_DISABLED" then pcall(R.CombatFlash) return end
    if event == "PLAYER_TARGET_CHANGED" then unit = nil end
    pcall(UpdateCastIcons, unit)
end)
