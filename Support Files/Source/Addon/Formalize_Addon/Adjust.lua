-- The player changes what a design set (checklist 0.9): everything a design sets is a starting
-- value. Positions and sizes were already the player's (unlock and drag; the settings window's
-- size per frame); this adds, per frame, its opacity, Stack level, "shown when", font, text size,
-- text colour, picture colour and each text's format. Unlock the frames (/formalize unlock) and
-- right-click one for its settings (the Widgets tab). Every row has "Reset to the design's default"; a row the
-- designer fixed (the frame's fixed settings name it: frame.size, frame.alpha, frame.stack,
-- frame.showWhen, frame.font, frame.textSize, frame.textColor, frame.color, frame.text) is greyed
-- out with the lock and "Locked by the designer".
-- Saved in FormalizeDB.adjust[frame key] = { alpha, turn, wide, high (width and height), stack, showWhen, font, textScale, textColor,
-- tint, formats = { [text id] = template } }.
local S = Formalize
local A = {}
S.Adjust = A

A.FIELDS = {
    size = "frame.size", alpha = "frame.alpha", stack = "frame.stack", showWhen = "frame.showWhen", font = "frame.font",
    turn = "frame.turn", wide = "frame.width", high = "frame.height", textScale = "frame.textSize", textColor = "frame.textColor", tint = "frame.color", formats = "frame.text",
}
A.SHOWN = { { "always", "Always" }, { "target", "With a target" }, { "combat", "In combat" }, { "group", "In a group" }, { "content", "When it has something to show" } }
A.FONTS = { { nil, "The design's font" }, { "Fonts\\FRIZQT__.TTF", "Friz Quadrata" }, { "Fonts\\ARIALN.TTF", "Arial Narrow" },
            { "Fonts\\MORPHEUS.TTF", "Morpheus" }, { "Fonts\\SKURRI.TTF", "Skurri" } }

local function DB()
    FormalizeDB.adjust = FormalizeDB.adjust or {}
    return FormalizeDB.adjust
end
local function Of(f, make)
    local t = DB()[f.FormalizeKey]
    if not t and make then t = {}; DB()[f.FormalizeKey] = t end
    return t
end
function A.Value(f, field)
    if field == "size" then return tonumber(FormalizeDB.parentScale and FormalizeDB.parentScale[f.FormalizeKey]) end
    local t = Of(f)
    return t and t[field]
end

-- The design that fixed this field of the frame, or nil (its `fixed` list names it).
function A.Fixed(f, field)
    local p = f.FormalizeDef
    local want = A.FIELDS[field]
    if type(p) ~= "table" or type(p.fixed) ~= "table" or not want then return nil end
    for _, k in ipairs(p.fixed) do
        if k == want then return tostring(f.FormalizeLayout and (f.FormalizeLayout.designName or f.FormalizeLayout.name) or "the design") end
    end
    return nil
end

local function Clean(f)
    local t = Of(f)
    if t and next(t) == nil then DB()[f.FormalizeKey] = nil end
    if t and t.formats and next(t.formats) == nil then t.formats = nil; Clean(f) end
end

local function Hex(c)
    if type(c) ~= "string" then return nil end
    local r, g, b = c:match("^#?(%x%x)(%x%x)(%x%x)")
    if not r then return nil end
    return tonumber(r, 16) / 255, tonumber(g, 16) / 255, tonumber(b, 16) / 255
end
local function ToHex(r, g, b)
    return string.format("#%02X%02X%02X", math.floor(r * 255 + 0.5), math.floor(g * 255 + 0.5), math.floor(b * 255 + 0.5))
end
A.Hex, A.ToHex = function(c) return Hex(c) end, ToHex

---------------------------------------------------------------------------
-- Applying a frame's changes (after every build, and at once when one changes)
---------------------------------------------------------------------------
local function TextLayers(f)
    local list = {}
    for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
        local l = lf.FormalizeLayerDef
        if lf.FormalizeFS and type(l) == "table" then list[#list + 1] = lf end
    end
    return list
end
A.TextLayers = TextLayers

function A.Textures(fr, out, depth)
    out = out or {}
    depth = depth or 0
    if depth > 6 or not fr then return out end
    for _, r in ipairs({ fr:GetRegions() }) do
        -- (drawn shapes are vector graphics, not textures: everything that takes a colour but a text)
        if r.SetVertexColor and not (r.IsObjectType and r:IsObjectType("FontString")) then out[#out + 1] = r end
    end
    for _, c in ipairs({ fr:GetChildren() }) do A.Textures(c, out, depth + 1) end
    return out
end

function A.TextId(lf)
    local l = lf.FormalizeLayerDef
    return tostring(l.id or l.name or "")
end

-- One text: what was changed for this text alone (the Components tab, Parts.lua) before what was
-- changed for all texts of its frame.
function A.ApplyTextPart(f, lf)
    local t, own = Of(f) or {}, lf.FormalizeOwn or {}
    do
        local fs, l = lf.FormalizeFS, lf.FormalizeLayerDef
        if not lf.FormalizeOrigFont then
            local path, size, flags = fs:GetFont()
            local r, g, b, a = fs:GetTextColor()
            lf.FormalizeOrigFont = { path = path, size = size or l.size or 14, flags = flags or "" }
            lf.FormalizeOrigColor = { r or 1, g or 1, b or 1, a or 1 }
        end
        local o = lf.FormalizeOrigFont
        local size = math.max(4, math.floor((o.size or 14) * (tonumber(own.size) or tonumber(t.textScale) or 1) + 0.5))
        local font, flags = own.font or t.font or o.path, own.outline or o.flags
        if not S.SetFont(fs, font, size, flags) then S.SetFont(fs, o.path, size, flags) end
        fs:SetJustifyH(tostring(own.align or l.justifyH or "CENTER"):upper())
        local hex = own.hex or t.textColor
        local r, g, b = Hex(hex)
        local oc = lf.FormalizeOrigColor
        if not r then r, g, b = oc[1], oc[2], oc[3] end
        fs:SetTextColor(r, g, b, oc[4])
        local w = lf.FormalizeTextW
        if w then w.baseColor = { r, g, b, oc[4] }; w.playerColor = hex ~= nil or nil end
        -- the text's format (a template with {tokens}, or plain text); bound values keep their own
        if not l.bind then
            local want = own.format or (t.formats and t.formats[A.TextId(lf)]) or l.text or ""
            if lf.FormalizeRemap then want = lf.FormalizeRemap(want) end   -- (a group's cell: its own member)
            if lf.FormalizeShownFormat ~= want then
                lf.FormalizeShownFormat = want
                if w and S.Bindings.SetTemplate then
                    S.Bindings.SetTemplate(w, want)
                elseif want:find("{", 1, true) and S.Bindings.AttachText then
                    fs:SetText("")
                    lf.FormalizeTextW = S.Bindings.AttachText(fs, lf, want, l.name or l.id, { nameFormat = l.nameFormat, fit = l.fit, color = { r, g, b, oc[4] } })
                    lf.FormalizeTextW.playerColor = hex ~= nil or nil
                else
                    fs:SetText(want)
                end
            elseif w and S.Bindings.Update then
                pcall(S.Bindings.Update, w)
            end
        end
    end
end

local function ApplyText(f) for _, lf in ipairs(TextLayers(f)) do A.ApplyTextPart(f, lf) end end

function A.TintPart(f, lf)
    local t = Of(f) or {}
    local r, g, b = Hex(t.tint)
    if lf.FormalizeOwn and lf.FormalizeOwn.hex then return end   -- (this shape has a colour of its own)
    do
        local l = lf.FormalizeLayerDef
        local kind = type(l) == "table" and tostring(l.kind or "shape"):lower() or ""
        if kind == "shape" or kind == "picture" then
            for _, tex in ipairs(A.Textures(lf)) do pcall(tex.SetVertexColor, tex, r or 1, g or 1, b or 1) end
        end
    end
end

local function ApplyTint(f) for _, lf in ipairs(f.FormalizeLayerFrames or {}) do A.TintPart(f, lf) end end

function A.ApplyFrame(f)
    local p = f.FormalizeDef
    if type(p) ~= "table" then return end
    local t = Of(f) or {}
    if InCombatLockdown() and f.IsProtected and f:IsProtected() then
        A.pending = true
        return
    end
    if f.FormalizeFadeAlpha and S.Fade then pcall(S.Fade.Update, 0) else pcall(f.SetAlpha, f, (tonumber(t.alpha) or tonumber(p.alpha) or 1) * (S.UiTab and S.UiTab.Alpha(f) or 1)) end
    if t.wide or t.high or f.FormalizeWidened then
        f.FormalizeWidened = (t.wide or t.high) and true or nil
        pcall(f.SetSize, f, (tonumber(p.w) or 100) * (tonumber(t.wide) or 1), (tonumber(p.h) or 100) * (tonumber(t.high) or 1))
    end
    local stack = t.stack ~= nil and tonumber(t.stack) or tonumber(p.stack)
    f.FormalizeStack = stack and stack >= 1 and math.floor(stack) or nil
    -- shown when: a frame that now has a condition joins the ones watched for it
    if t.showWhen and not f.FormalizeShowWhen and S.Render.conditional then
        f.FormalizeShowWhen = true
        S.Render.conditional[#S.Render.conditional + 1] = f
    end
    pcall(ApplyText, f)
    pcall(ApplyTint, f)
    if S.Parts then S.Parts.ApplyFrame(f) end   -- (turned: every part of it)
    if S.Render.ApplyShowWhen then pcall(S.Render.ApplyShowWhen, f) end
end

function A.ApplyAll()
    for _, f in ipairs(S.parents or {}) do pcall(A.ApplyFrame, f) end
    if S.Stack and S.Stack.Restack then pcall(S.Stack.Restack) end
end

-- "Shown when": the player's choice for the frame comes before the design's.
local keyOfDef = setmetatable({}, { __mode = "k" })
local prevShowWhen = S.Render.ShowWhenOf
S.Render.ShowWhenOf = function(p)
    local f = keyOfDef[p]
    local t = f and Of(f)
    if t and t.showWhen then return t.showWhen end
    return prevShowWhen(p)
end
-- (and what the design itself says, for the window and Reset)
function A.DesignShowWhen(f) return prevShowWhen(f.FormalizeDef) end

local prevApply = S.ApplyActive
if prevApply then
    S.ApplyActive = function(...)
        local r = { prevApply(...) }
        for _, f in ipairs(S.parents or {}) do if f.FormalizeDef then keyOfDef[f.FormalizeDef] = f end end
        pcall(A.ApplyAll)
        return unpack(r, 1, table.maxn(r))
    end
end

local combatEnd = CreateFrame("Frame")
combatEnd:RegisterEvent("PLAYER_REGEN_ENABLED")
combatEnd:SetScript("OnEvent", function()
    if A.pending then A.pending = nil; pcall(A.ApplyAll) end
end)

-- Changes one field (nil = back to the design's), then applies it.
function A.Set(f, field, value)
    if A.Fixed(f, field) then
        S.Print("That is locked by the designer.")
        return false
    end
    if InCombatLockdown() and f.IsProtected and f:IsProtected() then
        S.Print("This frame can't be changed in combat.")
        return false
    end
    if field == "size" then
        FormalizeDB.parentScale = FormalizeDB.parentScale or {}
        if value ~= nil then
            value = math.floor((tonumber(value) or 1) * 100 + 0.5) / 100
            if value < 0.5 then value = 0.5 elseif value > 2 then value = 2 end
            if value == 1 then value = nil end
        end
        FormalizeDB.parentScale[f.FormalizeKey] = value
        pcall(S.Render.Position, f)
        for _, other in ipairs(f.FormalizeLayout and f.FormalizeLayout.frames or {}) do
            if other ~= f and type(other.FormalizeDef and other.FormalizeDef.anchor) == "table" then pcall(S.Render.Position, other) end
        end
    else
        local t = Of(f, true)
        t[field] = value
        Clean(f)
        keyOfDef[f.FormalizeDef] = f
        A.ApplyFrame(f)
        if field == "turn" and S.Parts and S.Parts.AskReload then S.Parts.AskReload(f) end
        if field == "stack" and S.Stack and S.Stack.Restack then pcall(S.Stack.Restack) end
    end
    return true
end

function A.SetFormat(f, id, template)
    if A.Fixed(f, "formats") then S.Print("That is locked by the designer."); return false end
    local t = Of(f, true)
    t.formats = t.formats or {}
    t.formats[id] = template
    Clean(f)
    A.ApplyFrame(f)
    return true
end

-- Every change of the frame back to the design's.
function A.ResetFrame(f)
    DB()[f.FormalizeKey] = nil
    if FormalizeDB.parentScale then FormalizeDB.parentScale[f.FormalizeKey] = nil end
    pcall(S.Render.Position, f)
    A.ApplyFrame(f)
    if S.Stack and S.Stack.Restack then pcall(S.Stack.Restack) end
end

-- The game's colour picker: done("#RRGGBB") runs with every colour picked.
function A.PickColour(start, done)
    local r, g, b = Hex(start)
    r, g, b = r or 1, g or 1, b or 1
    local cp = ColorPickerFrame
    if not cp then return end
    local function picked()
        local nr, ng, nb = cp:GetColorRGB()
        done(ToHex(nr, ng, nb))
    end
    if cp.SetupColorPickerAndShow then
        cp:SetupColorPickerAndShow({ r = r, g = g, b = b, swatchFunc = picked, cancelFunc = function() done(start) end })
    else
        cp.func, cp.cancelFunc, cp.hasOpacity = picked, function() done(start) end, false
        if cp.SetColorRGB then cp:SetColorRGB(r, g, b) end
        cp:Show()
    end
end

-- The settings of one frame: the Widgets tab.
function A.Open(f)
    if f and f.FormalizeKey and S.Settings then return S.Settings.OpenFor(f.FormalizeKey) end
end

---------------------------------------------------------------------------
-- For the Designer's "Import from game" (checklist Part 3): when the game saves (log out or
-- /reload), every frame the player moved, resized or adjusted is written under the Designer's
-- permanent ID, as one plain line the Designer reads without running Lua:
--   FormalizeDB.forDesigner = { ["Wd000001"] = "dx=12;dy=-4;scale=1.2;alpha=0.8;stack=3;shown=combat" }
-- and the settings the player chose: FormalizeDB.forDesignerSettings = "key=value;key=value".
---------------------------------------------------------------------------
local function Num(v) return string.format("%.4g", v) end
local function Clean(v) return (tostring(v):gsub("[;=\r\n]", " ")) end

function A.ForDesigner()
    local out, seen = {}, {}
    for _, layout in ipairs(S.layouts or {}) do
        for _, f in ipairs(layout.frames or {}) do
            local p, key = f.FormalizeDef, f.FormalizeKey
            if type(p) == "table" and p.fzid and key and not seen[key] then
                seen[key] = true
                local parts = {}
                local off = FormalizeDB.offsets and FormalizeDB.offsets[key]   -- (the layout it was drawn in)
                if type(off) == "table" and ((off[1] or 0) ~= 0 or (off[2] or 0) ~= 0) then
                    parts[#parts + 1] = "dx=" .. Num(off[1] or 0)
                    parts[#parts + 1] = "dy=" .. Num(off[2] or 0)
                end
                local sc = tonumber(FormalizeDB.parentScale and FormalizeDB.parentScale[key])
                if sc and sc ~= 1 then parts[#parts + 1] = "scale=" .. Num(sc) end
                local t = Of(f)
                if type(t) == "table" then
                    if t.alpha ~= nil then parts[#parts + 1] = "alpha=" .. Num(t.alpha) end
                    if t.stack ~= nil then parts[#parts + 1] = "stack=" .. Num(t.stack) end
                    if t.showWhen ~= nil then parts[#parts + 1] = "shown=" .. Clean(t.showWhen) end
                end
                if #parts > 0 then out[p.fzid] = table.concat(parts, ";") end
            end
        end
    end
    FormalizeDB.forDesigner = out
    local list = {}
    if S.Config and S.Config.Chosen then
        for k, v in pairs(S.Config.Chosen()) do
            local tv = type(v)
            if tv == "string" or tv == "number" or tv == "boolean" then list[#list + 1] = Clean(k) .. "=" .. Clean(v) end
        end
    end
    table.sort(list)
    FormalizeDB.forDesignerSettings = table.concat(list, ";")
    return out
end

do
    local ev = CreateFrame("Frame")
    ev:RegisterEvent("PLAYER_LOGOUT")   -- (also fires on /reload, before the saved settings are written)
    ev:SetScript("OnEvent", function() pcall(A.ForDesigner) end)
end
