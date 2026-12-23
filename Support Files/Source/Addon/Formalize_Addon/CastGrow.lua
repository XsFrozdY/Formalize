-- Formalize: the cast background only shows while casting, and the frame grows and shrinks with it
-- (checklist 4.3, U1 6.3). Needs: a Unit Frame Widget with a Cast bar Component inside.
-- The cast bar Component (with its own background) already hides while its unit isn't casting
-- (Bindings.ShowCast). Here the frame's back shapes (shape Components that hold the cast bar and
-- other Components) follow: while idle they end where the rest of the frame ends (keeping their
-- own margin), and they grow back out over the cast bar when a cast starts, eased over 0.15 s.
-- Only our own layer frames are resized (never the secure unit button), so it works in combat.
-- Backs exported with stretch = fit are nine-sliced and keep their corners. Setting castbar.grow.
local S = Formalize
local R = S.Render
local B = S.Bindings
local G = {}
S.CastGrow = G
local C = S.Config

if C then
    C.Define("castbar.grow", { kind = "bool", default = true, label = "Unit frames grow and shrink with their cast bar", section = "castbar", combat = true })
end
G.TIME = 0.15
G.frames = setmetatable({}, { __mode = "k" })     -- cast layer frame -> data
G.list = {}

local function Rect(l)
    local x, y = tonumber(l.x) or 0, tonumber(l.y) or 0
    return { x, y, x + (tonumber(l.w) or 0), y + (tonumber(l.h) or 0) }
end
local function Union(a, b)
    if not a then return { b[1], b[2], b[3], b[4] } end
    return { math.min(a[1], b[1]), math.min(a[2], b[2]), math.max(a[3], b[3]), math.max(a[4], b[4]) }
end
local function Contains(o, i) return o[1] <= i[1] + 0.5 and o[2] <= i[2] + 0.5 and o[3] >= i[3] - 0.5 and o[4] >= i[4] - 0.5 end
local function IsCast(l)
    local k = tostring(l.kind or ""):lower()
    if k == "casticon" then return true end
    if type(l.source) == "string" and l.source:match("^uf%.[%w]+%.cast") then return true end
    if k == "text" and type(l.text) == "string" and l.text:match("^%s*{uf%.[%w]+%.cast[%.%w]*}%s*$") then return true end
    return false
end
local function IsShape(l)
    local k = tostring(l.kind or ""):lower()
    return k == "shape" or ((k == "" or k == "picture") and (l.svg or l.nine))
end

-- the grow plan of a parent frame, or nil
function G.Plan(f)
    if f.FormalizeCastParent or not f.FormalizeLayerFrames then return nil end
    local cast, castLayer, rest = nil, nil, nil
    local shapes = {}
    for _, lf in ipairs(f.FormalizeLayerFrames) do
        local l = lf.FormalizeLayerDef
        if l then
            if IsCast(l) then
                cast = Union(cast, Rect(l))
                if type(l.source) == "string" and l.source:match("%.cast$") then castLayer = castLayer or lf end
            elseif IsShape(l) then shapes[#shapes + 1] = lf
            else rest = Union(rest, Rect(l)) end
        end
    end
    if not cast or not castLayer then return nil end
    local backs = {}
    for _, lf in ipairs(shapes) do
        local r = Rect(lf.FormalizeLayerDef)
        if Contains(r, cast) and (not rest or Contains(r, rest)) then backs[#backs + 1] = { lf = lf, r = r }
        else rest = Union(rest, r) end
    end
    if #backs == 0 or not rest then return nil end
    local below = cast[2] >= rest[4] - 0.5
    local above = cast[4] <= rest[2] + 0.5
    if not below and not above then return nil end
    for _, b in ipairs(backs) do
        local r = b.r
        b.full = { y = r[2], h = r[4] - r[2] }
        if below then
            local margin = r[4] - cast[4]
            b.idle = { y = r[2], h = math.max(1, rest[4] + margin - r[2]) }
        else
            local margin = cast[2] - r[2]
            local top = rest[2] - margin
            b.idle = { y = top, h = math.max(1, r[4] - top) }
        end
    end
    return { frame = f, castLayer = castLayer, backs = backs, below = below, k = 1, target = 1 }
end

local function Apply(d, k)
    d.k = k
    for _, b in ipairs(d.backs) do
        local lf = b.lf
        if not ((InCombatLockdown and InCombatLockdown()) and lf.IsProtected and lf:IsProtected()) then
            local y = b.idle.y + (b.full.y - b.idle.y) * k
            local h = b.idle.h + (b.full.h - b.idle.h) * k
            local x = tonumber(lf.FormalizeLayerDef.x) or 0
            lf:ClearAllPoints()
            lf:SetPoint("TOPLEFT", d.frame, "TOPLEFT", x, -y)
            lf:SetHeight(h)
        end
    end
end

local driver = CreateFrame("Frame")
driver:Hide()
driver:SetScript("OnUpdate", function(self, dt)
    local busy = false
    for _, d in ipairs(G.list) do
        if d.k ~= d.target then
            local step = dt / G.TIME
            local k = d.k < d.target and math.min(d.target, d.k + step) or math.max(d.target, d.k - step)
            Apply(d, k)
            if k ~= d.target then busy = true end
        end
    end
    if not busy then self:Hide() end
end)

function G.Set(d, open, instant)
    if C and C.Get("castbar.grow") == false then open = true end
    d.target = open and 1 or 0
    if instant then Apply(d, d.target) elseif d.k ~= d.target then driver:Show() end
end

function G.Attach(f)
    local d = G.Plan(f)
    if not d then return end
    G.frames[d.castLayer] = d
    G.list[#G.list + 1] = d
    G.Set(d, false, true)   -- built idle; the first cast grows it
end

if R then
    local prev = R.AfterParent
    R.AfterParent = function(f)
        if prev then prev(f) end
        pcall(G.Attach, f)
    end
end
if B and B.ShowCast then
    local show = B.ShowCast
    B.ShowCast = function(w, on)
        show(w, on)
        local d = w.castFrame and G.frames[w.castFrame]
        if d then G.Set(d, on or S.unlocked) end
    end
end
if C and C.OnChange then
    C.OnChange("castbar.grow", function()
        for _, d in ipairs(G.list) do G.Set(d, d.castLayer:IsShown(), true) end
    end)
end
