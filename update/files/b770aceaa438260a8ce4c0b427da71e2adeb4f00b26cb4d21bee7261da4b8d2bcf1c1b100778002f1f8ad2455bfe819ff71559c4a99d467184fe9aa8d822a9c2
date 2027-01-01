-- Formalize: action bar layers (kind = "actionbar").
--
-- One layer is one Blizzard bar (`bar`):
--   1        action slots 1-12, keys ACTIONBUTTON1-12. Pages with stances, forms, stealth,
--            vehicles and Shift+number through a secure state driver on "actionpage".
--   2 .. 8   MultiBarBottomLeft (61-72), MultiBarBottomRight (49-60), MultiBarRight (25-36),
--            MultiBarLeft (37-48), MultiBar5/6/7 (145-156, 157-168, 169-180),
--            keys MULTIACTIONBAR1..7BUTTONn
--   "pet"    the pet bar (PETACTIONBUTTONn, or BONUSACTIONBUTTONn on clients that call it that)
--   "stance" the stance / form bar (SHAPESHIFTBUTTONn)
-- `buttons` (1-12) are laid out in `rows` rows inside the layer's box: square, centred,
-- with a small gap. Exports from before Formalize 0.4.0 have no `bar`: the action bar layers
-- of a parent are then bars 1, 2, 3... in order, and the old `count` (the parent's row
-- count, copied into every layer) is ignored.
--
-- The buttons are drawn here (not with ActionButtonTemplate, whose art has a fixed size, so no
-- Blizzard button art exists at all): the design's style kit `slot` behind the icon and
-- `slot.border` over it (S.Style, a flat dark square without a kit), icon, cooldown swipe,
-- count / charges, hotkey (setting actionbars.hotkeys), macro name (actionbars.macronames),
-- range and usable tint, checked state, tooltip, drag and drop (out of combat), empty buttons
-- hidden unless actionbars.showgrid or something is being dragged. While the bar is in use,
-- the bar's keys press these buttons (override bindings, set out of combat only).
--
-- Firing (setting actionbars.activation = down | up | both), see A.SetupClicks:
--   Modern clients (SecureActionButtonMixin): the secure OnClick decides itself whether the down
--   or the up half of a click acts (attribute useOnKeyDown, else the CVar ActionButtonUseKeyDown),
--   so the buttons are registered for BOTH halves ("AnyUp", "AnyDown") and act exactly once:
--     down = useOnKeyDown true (+ CVar 1), up = useOnKeyDown false (+ CVar 0),
--     both = useOnKeyDown true + pressAndHoldAction true + typerelease = the button's type: the
--            press runs "type", the release runs "typerelease" (Blizzard's press-and-hold path),
--            so a key press acts on press AND on release. (Mouse clicks the game marks as mouse
--            clicks act once, on release, in every mode: that is Blizzard's rule.)
--   Classic code (no down/up logic: every registered click acts): registered for the halves that
--   should act only: down = "AnyDown", up = "AnyUp", both = both.

local S = Formalize
local Game = S.Game
local A = {}
S.ActionBars = A

local FONT = "Fonts\\ARIALN.TTF"
local NUM_PET = 10
local NUM_STANCE = 10

local BARS = {
    [1] = { first = 1, commands = { "ACTIONBUTTON" }, paged = true },
    [2] = { first = 61, commands = { "MULTIACTIONBAR1BUTTON" } },
    [3] = { first = 49, commands = { "MULTIACTIONBAR2BUTTON" } },
    [4] = { first = 25, commands = { "MULTIACTIONBAR3BUTTON" } },
    [5] = { first = 37, commands = { "MULTIACTIONBAR4BUTTON" } },
    [6] = { first = 145, commands = { "MULTIACTIONBAR5BUTTON" } },
    [7] = { first = 157, commands = { "MULTIACTIONBAR6BUTTON" } },
    [8] = { first = 169, commands = { "MULTIACTIONBAR7BUTTON" } },
    pet = { commands = { "PETACTIONBUTTON", "BONUSACTIONBUTTON" }, pet = true, max = NUM_PET },
    stance = { commands = { "SHAPESHIFTBUTTON" }, stance = true, max = NUM_STANCE },
}
A.BARS = BARS
A.layers = setmetatable({}, { __mode = "k" })   -- every built bar layer -> its buttons (KeyBind.lua)

local function IsSecret(v) return S.Bindings and S.Bindings.IsSecret(v) end

A.bars = {}   -- every action bar layer built (lf with FormalizeActionButtons, FormalizeBarWidget)
A.petHeaders = {}   -- pet bar headers (visibility driver, see A.PetDriver)

-- Which bar a layer is. `index` = its place among the parent's action bar layers (1, 2...),
-- used for exports that have no `bar`.
function A.ResolveBar(l, index)
    local b = l.bar
    if type(b) == "string" then
        local low = b:lower()
        if low == "pet" or low == "stance" then return low end
        b = tonumber(b)
    end
    b = tonumber(b)
    if b then
        b = math.floor(b)
        if BARS[b] then return b end
        return 1
    end
    index = tonumber(index) or 1
    if index >= 1 and index <= 8 then return math.floor(index) end
    return 1
end

-- Number of buttons and rows for a layer (old exports: `count` is ignored).
function A.Shape(l, bar)
    local max = (BARS[bar] and BARS[bar].max) or 12
    local n = math.floor(tonumber(l.buttons) or max)
    if n < 1 then n = 1 elseif n > max then n = max end
    local rows = math.floor(tonumber(l.rows) or 1)
    if rows < 1 then rows = 1 elseif rows > n then rows = n end
    return n, rows
end

-- Square cells for n buttons in `rows` rows of ceil(n / rows), centred in w x h.
function A.Grid(w, h, n, rows)
    local cols = math.ceil(n / rows)
    local rough = math.min(w / cols, h / rows)
    local gap = math.max(1, math.floor(rough * 0.07 + 0.5))
    local size = math.floor(math.min((w - gap * (cols - 1)) / cols, (h - gap * (rows - 1)) / rows))
    if size < 6 then size = 6 end
    local gw, gh = cols * size + (cols - 1) * gap, rows * size + (rows - 1) * gap
    local ox, oy = (w - gw) / 2, (h - gh) / 2
    local cells = {}
    for i = 1, n do
        local r, c = math.floor((i - 1) / cols), (i - 1) % cols
        cells[i] = { x = ox + c * (size + gap), y = oy + r * (size + gap), size = size }
    end
    return cells, size
end

-- "SHIFT-BUTTON4" -> "sM4", "CTRL-NUMPAD1" -> "cN1"
function A.ShortKey(key)
    if type(key) ~= "string" or key == "" then return "" end
    local k = key:upper()
    k = k:gsub("ALT%-", "a"):gsub("CTRL%-", "c"):gsub("SHIFT%-", "s"):gsub("META%-", "m")
    k = k:gsub("MOUSEWHEELUP", "MwU"):gsub("MOUSEWHEELDOWN", "MwD"):gsub("MIDDLEMOUSE", "M3")
    k = k:gsub("BUTTON", "M"):gsub("NUMPADPLUS", "N+"):gsub("NUMPADMINUS", "N-")
    k = k:gsub("NUMPADMULTIPLY", "N*"):gsub("NUMPADDIVIDE", "N/"):gsub("NUMPADDECIMAL", "N."):gsub("NUMPAD", "N")
    k = k:gsub("SPACEBAR", "Spc"):gsub("SPACE", "Spc"):gsub("PAGEUP", "PU"):gsub("PAGEDOWN", "PD")
    k = k:gsub("INSERT", "Ins"):gsub("DELETE", "Del"):gsub("HOME", "Hm"):gsub("END", "End")
    k = k:gsub("BACKSPACE", "BS"):gsub("CAPSLOCK", "Caps"):gsub("ESCAPE", "Esc"):gsub("ENTER", "Ent")
    return k
end

-- Every key bound to command..i (first command name that has a key wins).
-- The key left of 1 (U1 4.6) has another name on every keyboard layout: ` (US / UK), § and ½
-- (Nordic), ^ (German), ² (French), º (Spanish), \ (Italian), | (Norwegian), < and > (some
-- ISO keyboards). A bar key bound to any of them is bound to all of them (with the same
-- modifiers), so the binding keeps working when the layout changes.
A.LEFT_OF_ONE = { "`", "\194\167", "\194\189", "^", "\194\178", "\194\186", "\\", "|" }
local leftOfOne = {}
for _, k in ipairs(A.LEFT_OF_ONE) do leftOfOne[k] = true end
function A.KeyVariants(key)
    if type(key) ~= "string" then return {} end
    local mods, base = key:match("^(.*%-)(.+)$")
    if not base then mods, base = "", key end
    if not leftOfOne[base] then return { key } end
    local out = {}
    for _, k in ipairs(A.LEFT_OF_ONE) do out[#out + 1] = mods .. k end
    return out
end

local function KeysFor(def, i)
    if not GetBindingKey then return {} end
    for _, cmd in ipairs(def.commands) do
        local keys = { GetBindingKey(cmd .. i) }
        if #keys > 0 then return keys end
    end
    return {}
end
-- the keys to bind: each bound key and, for the key left of 1, its names on the other layouts
local function BindKeysFor(def, i)
    local out, seen = {}, {}
    for _, key in ipairs(KeysFor(def, i)) do
        for _, k in ipairs(A.KeyVariants(key)) do
            if not seen[k] then seen[k] = true; out[#out + 1] = k end
        end
    end
    return out
end
A.BindKeysFor = function(bar, i) local def = BARS[bar] return def and BindKeysFor(def, i) or {} end

---------------------------------------------------------------------------
-- Firing: which half of a click (or key press) acts. See the top of this file.
---------------------------------------------------------------------------
-- Does this client's SecureActionButton decide down / up itself (ActionButtonUseKeyDown)?
function A.ModernClicks()
    return type(SecureActionButtonMixin) == "table" or type(SecureActionButton_ShouldUseOnKeyDown) == "function"
end

-- The setting actionbars.activation: "down", "up" or "both".
function A.Activation()
    local m
    if S.Config and S.Config.Get then
        local ok, v = pcall(S.Config.Get, "actionbars.activation")
        if ok then m = v end
    end
    if m ~= "up" and m ~= "both" then m = "down" end
    return m
end

-- Sets up how a secure button fires. kind = what its "type" does: "action", "pet", "spell" (key
-- bound buttons, follow `mode`, default the setting), or "mouse": a button only clicked with the
-- mouse, which acts once on release in every mode (`mouseButtons` = e.g. { "RightButton" }).
-- Out of combat only (attributes and click registration of secure buttons are protected).
function A.SetupClicks(b, kind, mode, mouseButtons)
    if not (b and b.RegisterForClicks) then return false end
    if InCombatLockdown() and b.IsProtected and b:IsProtected() then return false end
    local modern = A.ModernClicks()
    local set = b.SetAttribute and function(k, v) b:SetAttribute(k, v) end or function() end
    if kind == "mouse" then
        local list = {}
        for _, n in ipairs(mouseButtons or { "Any" }) do
            list[#list + 1] = n .. "Up"
            if modern then list[#list + 1] = n .. "Down" end
        end
        b:RegisterForClicks(unpack(list))
        if modern then set("useOnKeyDown", false) end
        return true
    end
    mode = mode or A.Activation()
    b.FormalizeClickKind = kind
    if not modern then
        if mode == "up" then b:RegisterForClicks("AnyUp")
        elseif mode == "both" then b:RegisterForClicks("AnyUp", "AnyDown")
        else b:RegisterForClicks("AnyDown") end
        return true
    end
    b:RegisterForClicks("AnyUp", "AnyDown")
    set("useOnKeyDown", mode ~= "up")
    if mode == "both" then
        set("pressAndHoldAction", true)
        if kind == "pet" then
            -- (only the key's left button: right-click toggles autocast)
            set("typerelease", nil)
            set("typerelease1", "pet")
        else
            set("typerelease1", nil)
            set("typerelease", kind)
        end
    else
        set("pressAndHoldAction", nil)
        set("typerelease1", nil)
        -- as Blizzard's buttons: the release of a held key ends a press-and-hold (empowered) spell
        set("typerelease", kind == "action" and "actionrelease" or nil)
    end
    return true
end

-- The game's own action buttons follow the same choice (down = 1, up = 0, both = 1).
function A.ApplyCVar(mode)
    if not SetCVar then return end
    mode = mode or A.Activation()
    pcall(SetCVar, "ActionButtonUseKeyDown", mode == "up" and "0" or "1")
end

---------------------------------------------------------------------------
-- The style kit (S.Style, Style.lua) of a design, used defensively
---------------------------------------------------------------------------
local function KitFor(layout)
    if S.Render and S.Render.Kit then
        local ok, kit = pcall(S.Render.Kit, layout)
        if ok and type(kit) == "table" then return kit end
        return nil
    end
    local St = S.Style
    if type(St) ~= "table" then return nil end
    if St.Get and type(layout) == "table" then
        local ok, kit = pcall(St.Get, layout.key)
        if ok and type(kit) == "table" then return kit end
    end
    if St.Active then
        local ok, kit = pcall(St.Active)
        if ok and type(kit) == "table" then return kit end
    end
    return nil
end

local function KitPart(frame, part, kit)
    local St = S.Style
    if type(St) ~= "table" or not St.Apply then return nil end
    local ok, art = pcall(St.Apply, frame, part, kit)
    if ok and art then return art end
    return nil
end

local function SetFont(fs, layout, kit, size)
    if S.Render and S.Render.KitFont then
        if pcall(S.Render.KitFont, fs, layout, kit, size, "OUTLINE", FONT) then return end
    end
    if not S.SetFont(fs, FONT, size, "OUTLINE") then S.SetFont(fs, "Fonts\\FRIZQT__.TTF", size, "OUTLINE") end
end

-- The flat square behind the icon: shown without a kit; with a kit only for special states
-- (equipped item, pet autocast) as a thin coloured ring.
local function Border(b, r, g, bl, a, special)
    if b.FormalizeKitted and not special then
        b.FormalizeBorder:SetColorTexture(0, 0, 0, 0)
    else
        b.FormalizeBorder:SetColorTexture(r, g, bl, a)
    end
end

---------------------------------------------------------------------------
-- Slot icons (contract 0.6 §3): the icon fills the kit slot's `inner` rectangle (exported in part
-- coordinates on the `slot` part), cropped (SetTexCoord 0.08-0.92) and masked with the slot's
-- `mask` when there is one. S.Style.PlaceSlotIcon does it when the style kit has it; otherwise
-- the rectangle is worked out here. Returns true when the icon was placed. (Also used by Bags.lua.)
---------------------------------------------------------------------------
function A.IconInsets(kit, w, h)
    local Y = S.Style
    if type(Y) == "table" and Y.SlotIconRect then
        local ok, l, t, r, b, exported = pcall(Y.SlotIconRect, kit, w, h)
        if ok and tonumber(l) and tonumber(t) and tonumber(r) and tonumber(b) then return l, t, r, b, exported end
    end
    local p = type(kit) == "table" and type(kit.parts) == "table" and kit.parts.slot or nil
    local i = p and p.inner
    local pw, ph = p and tonumber(p.w), p and tonumber(p.h)
    if type(i) == "table" and pw and ph and pw > 0 and ph > 0 then
        local x, y, iw, ih = tonumber(i.x or i[1]), tonumber(i.y or i[2]), tonumber(i.w or i[3]), tonumber(i.h or i[4])
        if x and y and iw and ih and iw > 0 and ih > 0 then
            return math.max(0, x / pw) * w, math.max(0, y / ph) * h,
                math.max(0, (pw - x - iw) / pw) * w, math.max(0, (ph - y - ih) / ph) * h, true
        end
    end
    return nil
end

function A.PlaceIcon(icon, button, kit, size, inset)
    if not kit then return false end
    local Y = S.Style
    if type(Y) == "table" and Y.PlaceSlotIcon then
        local ok = pcall(Y.PlaceSlotIcon, icon, button, kit)
        if ok then return true end
    end
    local l, t, r, b = A.IconInsets(kit, size, size)
    if not l then return false end
    icon:ClearAllPoints()
    icon:SetPoint("TOPLEFT", button, "TOPLEFT", l, -t)
    icon:SetPoint("BOTTOMRIGHT", button, "BOTTOMRIGHT", -r, b)
    local p = kit.parts and kit.parts.slot
    if p and type(p.mask) == "string" and button.CreateMaskTexture and icon.AddMaskTexture then
        pcall(function()
            local m = button:CreateMaskTexture()
            m:SetTexture(p.mask, "CLAMPTOBLACKADDITIVE", "CLAMPTOBLACKADDITIVE")
            m:SetAllPoints(button)
            icon:AddMaskTexture(m)
        end)
    end
    return true
end

---------------------------------------------------------------------------
-- One button
---------------------------------------------------------------------------
local count = 0

local function MakeButton(holder, size, secure, layout)
    count = count + 1
    local name = "FormalizeActionButton" .. count
    local b
    if secure then
        local ok, made = pcall(CreateFrame, "CheckButton", name, holder, "SecureActionButtonTemplate")
        if ok and made then b = made end
    end
    if not b then b = CreateFrame("CheckButton", name, holder) end
    b:SetSize(size, size)
    b.GetPopupDirection = function(self)
        local _, y = self:GetCenter()
        local _, middle = UIParent:GetCenter()
        return tonumber(y) and tonumber(middle) and y * self:GetEffectiveScale() > middle * UIParent:GetEffectiveScale() and "DOWN" or "UP"
    end
    if b.RegisterForClicks then b:RegisterForClicks("AnyUp") end   -- (A.SetupClicks sets the real choice)

    local kit = KitFor(layout)
    local inset = math.max(1, math.floor(size / 24 + 0.5))
    if kit then
        -- the kit's slot lies under the button's own textures (one frame level lower)
        local art = KitPart(b, "slot", kit)
        if art then
            b.FormalizeKitted = true
            b.FormalizeSlotArt = art
            if art.SetFrameLevel then
                pcall(art.SetFrameLevel, art, math.max(0, b:GetFrameLevel() - 1))
            elseif art.SetDrawLayer then
                pcall(art.SetDrawLayer, art, "BACKGROUND", -8)
            end
            inset = math.max(inset, math.floor(size * 0.08 + 0.5))
        end
    end
    local border = b:CreateTexture(nil, "BACKGROUND")
    border:SetAllPoints()
    b.FormalizeBorder = border
    Border(b, 0, 0, 0, 0.75)
    local icon = b:CreateTexture(nil, "ARTWORK")
    -- the icon is scaled into the kit slot's inner rectangle (no overlay faking a clipped icon)
    if not A.PlaceIcon(icon, b, kit, size, inset) then
        icon:SetPoint("TOPLEFT", b, "TOPLEFT", inset, -inset)
        icon:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -inset, inset)
    end
    if icon.SetTexCoord then icon:SetTexCoord(0.08, 0.92, 0.08, 0.92) end
    icon:Hide()
    b.FormalizeIcon = icon

    local okC, cd = pcall(CreateFrame, "Cooldown", name .. "Cooldown", b, "CooldownFrameTemplate")
    if not okC or not cd then okC, cd = pcall(CreateFrame, "Cooldown", name .. "Cooldown", b) end
    if okC and cd then
        cd:SetPoint("TOPLEFT", icon, "TOPLEFT")
        cd:SetPoint("BOTTOMRIGHT", icon, "BOTTOMRIGHT")
        b.FormalizeCooldown = cd
    end

    -- the kit's outline over the icon and the cooldown swipe
    if kit and b.FormalizeKitted then
        local edge = CreateFrame("Frame", nil, b)
        edge:SetAllPoints(b)
        edge:SetFrameLevel(b:GetFrameLevel() + 2)
        b.FormalizeSlotBorder = KitPart(edge, "slot.border", kit)
    end

    -- texts sit above the cooldown swipe
    local over = CreateFrame("Frame", nil, b)
    over:SetAllPoints(b)
    over:SetFrameLevel(b:GetFrameLevel() + 3)
    local fsize = math.max(7, math.floor(size * 0.3 + 0.5))
    local hotkey = over:CreateFontString(nil, "OVERLAY")
    SetFont(hotkey, layout, kit, fsize)
    hotkey:SetPoint("TOPRIGHT", b, "TOPRIGHT", -inset, -inset)
    hotkey:SetJustifyH("RIGHT")
    hotkey:SetTextColor(0.85, 0.85, 0.85, 1)
    b.FormalizeHotKey = hotkey
    local cnt = over:CreateFontString(nil, "OVERLAY")
    SetFont(cnt, layout, kit, fsize + 1)
    cnt:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -inset, inset)
    cnt:SetJustifyH("RIGHT")
    b.FormalizeCount = cnt
    local macro = over:CreateFontString(nil, "OVERLAY")
    SetFont(macro, layout, kit, math.max(7, fsize - 1))
    macro:SetPoint("BOTTOMLEFT", b, "BOTTOMLEFT", inset, inset)
    macro:SetPoint("BOTTOMRIGHT", b, "BOTTOMRIGHT", -inset, inset)
    macro:SetJustifyH("CENTER")
    if macro.SetWordWrap then macro:SetWordWrap(false) end
    b.FormalizeMacro = macro

    local hl = b:CreateTexture(nil, "HIGHLIGHT")
    hl:SetAllPoints(icon)
    hl:SetColorTexture(1, 1, 1, 0.18)
    local pushed = b:CreateTexture(nil, "OVERLAY")
    pushed:SetAllPoints(icon)
    pushed:SetColorTexture(0, 0, 0, 0.35)
    pushed:Hide()
    if b.SetPushedTexture then pcall(b.SetPushedTexture, b, pushed) end
    local checked = b:CreateTexture(nil, "OVERLAY")
    checked:SetAllPoints(icon)
    checked:SetColorTexture(1, 0.85, 0.3, 0.3)
    checked:Hide()
    if b.SetCheckedTexture then pcall(b.SetCheckedTexture, b, checked) end
    b.FormalizeCheckedTex = checked
    b.FormalizeKitOf = kit
    if S.Style and S.Style.MaskShape then
        for _, t in ipairs({ hl, pushed, checked }) do S.Style.MaskShape(t, b, kit) end
    end
    return b
end

-- What a value says as yes or no, or `other` while the game keeps it secret (then it may not even be tested).
local function Yes(v, other)
    if IsSecret(v) then return other end
    return v and true or false
end

local function Swipe(b, gcd)
    local cd = b.FormalizeCooldown
    if cd.SetSwipeColor and b.FormalizeGCD ~= gcd then pcall(cd.SetSwipeColor, cd, 0, 0, 0, gcd and 0.45 or 0.8) end
    b.FormalizeGCD = gcd
end
local function NoCooldown(b)
    local cd = b.FormalizeCooldown
    if cd.Clear then pcall(cd.Clear, cd) else pcall(cd.SetCooldown, cd, 0, 0) end
    b.FormalizeGCD = nil
end

-- In combat the game keeps the times secret and takes none of them back from an addon: a cooldown then runs from the
-- duration object the game makes (`make`), and whether one runs at all is said openly (isActive, isOnGCD).
-- Returns true when `info` said it.
local function ShowDuration(b, info, make, id)
    local cd = b.FormalizeCooldown
    if type(info) ~= "table" or not (cd and cd.SetCooldownFromDurationObject and make) then return false end
    local active = info.isActive
    if IsSecret(active) or type(active) ~= "boolean" then return false end
    if not active then NoCooldown(b) return true end
    local ok, dur = pcall(make, id)
    if not ok or type(dur) == "nil" then return false end
    Swipe(b, Yes(info.isOnGCD, false))
    return pcall(cd.SetCooldownFromDurationObject, cd, dur)
end

local function SetCooldown(b, start, duration, enable)
    local cd = b.FormalizeCooldown
    if not cd then return end
    if IsSecret(start) or IsSecret(duration) then return end   -- (what was running keeps running)
    start, duration = tonumber(start) or 0, tonumber(duration) or 0
    if enable == 0 or enable == false or duration <= 0 or start <= 0 then
        NoCooldown(b)
        return
    end
    -- every cooldown shows; the global cooldown (1.5 s or less) with a lighter swipe
    Swipe(b, duration <= A.GCD_MAX)
    pcall(cd.SetCooldown, cd, start, duration)
end
A.GCD_MAX = 1.5

-- The cooldown of a spell (stances, pet abilities) where the bar's own numbers are secret.
local function SpellCooldown(b, spellID, start, duration, enable)
    if (IsSecret(start) or IsSecret(duration)) and C_Spell and C_Spell.GetSpellCooldown and not IsSecret(spellID) and tonumber(spellID) then
        local ok, info = pcall(C_Spell.GetSpellCooldown, spellID)
        if ok and ShowDuration(b, info, C_Spell.GetSpellCooldownDuration, spellID) then return end
    end
    SetCooldown(b, start, duration, enable)
end

-- A second cooldown over the first, made when it is first needed: a charge coming back (its edge only) or a loss of
-- control (dark red).
local function Extra(b, key, setup)
    if b[key] then return b[key] end
    if not b.FormalizeCooldown then return nil end
    local ok, cd = pcall(CreateFrame, "Cooldown", nil, b, "CooldownFrameTemplate")
    if not ok or not cd then return nil end
    cd:SetAllPoints(b.FormalizeCooldown)
    if cd.SetHideCountdownNumbers then pcall(cd.SetHideCountdownNumbers, cd, true) end
    if cd.SetDrawBling then pcall(cd.SetDrawBling, cd, false) end
    if cd.EnableMouse then pcall(cd.EnableMouse, cd, false) end
    pcall(setup, cd)
    b[key] = cd
    return cd
end
local function ChargeLook(cd) cd:SetDrawSwipe(false) cd:SetDrawEdge(true) end
local function LossLook(cd) cd:SetSwipeColor(0.17, 0, 0, 0.64) cd:SetDrawEdge(false) end
local function ExtraDuration(b, key, look, slot, get, make)
    local info, dur
    if get and make then
        local ok, i = pcall(get, slot)
        if ok and type(i) == "table" and Yes(i.isActive, false) then
            local fine, d = pcall(make, slot)
            if fine then info, dur = i, d end
        end
    end
    if info and type(dur) ~= "nil" then
        local cd = Extra(b, key, look)
        if cd and cd.SetCooldownFromDurationObject then pcall(cd.SetCooldownFromDurationObject, cd, dur) end
        b[key .. "On"] = true
    elseif b[key .. "On"] then
        b[key .. "On"] = nil
        if b[key] and b[key].Clear then pcall(b[key].Clear, b[key]) end
    end
end

local function UpdateCooldown(b, slot, filled)
    local C = C_ActionBar
    if not b.FormalizeCooldown then return end
    if not filled then NoCooldown(b) end
    if C then
        ExtraDuration(b, "FormalizeCharge", ChargeLook, slot, filled and C.GetActionCharges, C.GetActionChargeDuration)
        ExtraDuration(b, "FormalizeLoss", LossLook, slot, filled and C.GetActionLossOfControlCooldownInfo, C.GetActionLossOfControlCooldownDuration)
    end
    if not filled then return end
    if C and C.GetActionCooldown then
        local ok, info = pcall(C.GetActionCooldown, slot)
        if ok and type(info) == "table" then
            if not ShowDuration(b, info, C.GetActionCooldownDuration, slot) then
                SetCooldown(b, info.startTime, info.duration, info.isEnabled)
            end
            return
        end
    end
    if GetActionCooldown then SetCooldown(b, GetActionCooldown(slot)) end
end

-- What the events say, for when asking gives a secret: attacking, shooting by itself, out of range.
A.outOfRange = {}
local attacking, shooting, petAttacking
function A.OnState(event)
    if event == "PLAYER_ENTER_COMBAT" then attacking = true
    elseif event == "PLAYER_LEAVE_COMBAT" then attacking = false
    elseif event == "START_AUTOREPEAT_SPELL" then shooting = true
    elseif event == "STOP_AUTOREPEAT_SPELL" then shooting = false
    elseif event == "PET_ATTACK_START" then petAttacking = true
    elseif event == "PET_ATTACK_STOP" then petAttacking = false end
end
local watched = {}
local function WatchRange(slot)
    if watched[slot] or not (C_ActionBar and C_ActionBar.EnableActionRangeCheck) then return end
    watched[slot] = true
    pcall(C_ActionBar.EnableActionRangeCheck, slot, true)
end
function A.OnRange(slot, inRange, checks)
    if IsSecret(slot) or IsSecret(inRange) or IsSecret(checks) or type(slot) ~= "number" then return end
    A.outOfRange[slot] = (checks and not inRange) or nil
end

-- An ability the game lights up (a proc) glows on its button: what the game says for the spell on it now, never for the
-- spell it comes from.
function A.Lit(slot)
    local is = C_SpellActivationOverlay and C_SpellActivationOverlay.IsSpellOverlayed or IsSpellOverlayed
    if not (is and GetActionInfo) then return false end
    local ok, kind, id, sub = pcall(GetActionInfo, slot)
    if not ok or IsSecret(kind) or IsSecret(id) then return false end
    if kind == "macro" and sub ~= "spell" then
        id = GetMacroSpell and id and GetMacroSpell(id) or nil
    elseif kind ~= "spell" and kind ~= "macro" then return false end
    if type(id) ~= "number" then return false end
    local fine, lit = pcall(is, id)
    return fine and Yes(lit, false)
end
function A.Glow(b, on)
    if (b.FormalizeGlowing or false) == on then return end
    b.FormalizeGlowing = on
    local t = b.FormalizeGlowTex
    if on and not t then
        t = b:CreateTexture(nil, "OVERLAY", nil, 4)
        t:SetAllPoints(b.FormalizeIcon or b)
        t:SetColorTexture(1, 0.79, 0.14, 0.42)
        if t.SetBlendMode then t:SetBlendMode("ADD") end
        if S.Style and S.Style.MaskShape then pcall(S.Style.MaskShape, t, b, b.FormalizeKitOf) end
        b.FormalizeGlowTex = t
        pcall(function()
            local g = t:CreateAnimationGroup()
            g:SetLooping("BOUNCE")
            local a = g:CreateAnimation("Alpha")
            a:SetFromAlpha(0.35) a:SetToAlpha(1) a:SetDuration(0.6) a:SetSmoothing("IN_OUT")
            b.FormalizeGlowAnim = g
        end)
    end
    if not t then return end
    t:SetShown(on)
    if b.FormalizeGlowAnim then pcall(b.FormalizeGlowAnim[on and "Play" or "Stop"], b.FormalizeGlowAnim) end
end

-- An empty button nobody sees takes no clicks from the world behind it. Out of combat only (the buttons are secure); bar 1
-- keeps its mouse, its buttons can fill in a fight when the page changes.
function A.Mouse(b, on)
    if b.FormalizeMouseOn == on or InCombatLockdown() or not b.EnableMouse then return end
    b.FormalizeMouseOn = on
    pcall(b.EnableMouse, b, on)
end

-- A button whose attack goes on by itself flashes softly while it does.
function A.Flash(b, on)
    on = on and true or false
    if (b.FormalizeFlashing or false) == on then return end
    b.FormalizeFlashing = on
    local t = b.FormalizeFlashTex
    if on and not t then
        t = b:CreateTexture(nil, "OVERLAY", nil, 5)
        t:SetAllPoints(b.FormalizeIcon or b)
        t:SetColorTexture(1, 0.12, 0.1, 0.45)
        if S.Style and S.Style.MaskShape then pcall(S.Style.MaskShape, t, b, b.FormalizeKitOf) end
        b.FormalizeFlashTex = t
        pcall(function()
            local g = t:CreateAnimationGroup()
            g:SetLooping("BOUNCE")
            local a = g:CreateAnimation("Alpha")
            a:SetFromAlpha(0) a:SetToAlpha(1) a:SetDuration(0.4) a:SetSmoothing("IN_OUT")
            b.FormalizeFlashAnim = g
        end)
    end
    if not t then return end
    t:SetShown(on)
    if b.FormalizeFlashAnim then pcall(b.FormalizeFlashAnim[on and "Play" or "Stop"], b.FormalizeFlashAnim) end
end

-- icon tint: out of range red, no mana blue, unusable grey
local function Tint(icon, usable, noMana, outOfRange)
    if outOfRange then icon:SetVertexColor(0.85, 0.2, 0.2)
    elseif usable then icon:SetVertexColor(1, 1, 1)
    elseif noMana then icon:SetVertexColor(0.45, 0.5, 1)
    else icon:SetVertexColor(0.4, 0.4, 0.4) end
end

-- Ammo on Auto Shot / Shoot / Throw: the ammo left (999 at most, then a dot: "999•").
A.RANGED_SPELLS = { [75] = true, [3018] = true, [5019] = true, [2764] = true, [2480] = true, [7918] = true, [7919] = true, [7920] = true }
function A.AmmoText(n)
    n = tonumber(n)
    if not n or n <= 0 then return "" end
    if n > 999 then return "999\226\128\162" end
    return tostring(math.floor(n))
end
-- The arrows or bullets you carry, for who shoots with them: a hunter, a warrior or a rogue with a bow, a crossbow or a gun.
-- { { id, name, icon, count, bullets } ... }, the fewest first, and the count of those; nil for everybody else.
local SHOOTERS = { HUNTER = true, WARRIOR = true, ROGUE = true }
local SHOOTS = { [2] = 2, [18] = 2, [3] = 3 }   -- bow, crossbow: arrows; gun: bullets
local function Instant(item)
    local fn = (type(_G.C_Item) == "table" and C_Item.GetItemInfoInstant) or _G.GetItemInfoInstant
    if type(fn) ~= "function" or not item then return nil end
    local ok, _, _, _, _, icon, class, sub = pcall(fn, item)
    if ok then return class, sub, icon end
end
function A.Ammo()
    local ok, _, class = pcall(UnitClass, "player")
    if not ok or not SHOOTERS[class or ""] then return nil end
    local takes
    for _, slot in ipairs({ 18, 16 }) do
        local good, item = pcall(GetInventoryItemID, "player", slot)
        local c, sub = Instant(good and item or nil)
        if c == 2 and SHOOTS[sub or -1] then takes = SHOOTS[sub] break end
    end
    if not takes then return nil end
    local D = S.Bags and S.Bags.Data
    local by, list = {}, {}
    if D then
        for bag = 0, D.NumBagSlots() + 1 do
            for slot = 1, tonumber((D.NumSlots(bag))) or 0 do
                local it = D.SlotInfo(bag, slot)
                local c, sub, icon = Instant(it and it.id)
                if c == 6 and (sub == 2 or sub == 3) then
                    local q = by[it.id]
                    if not q then
                        q = { id = it.id, name = D.NameFromLink(it.link) or "", icon = icon, count = 0, bullets = sub == 3, fits = sub == takes }
                        by[it.id] = q
                        list[#list + 1] = q
                    end
                    q.count = q.count + (tonumber(it.count) or 0)
                end
            end
        end
    end
    table.sort(list, function(a, b) if a.count ~= b.count then return a.count < b.count end return a.id < b.id end)
    return list, list[1] and list[1].count or 0
end
function A.AmmoCount()
    local worn, what = pcall(GetInventoryItemID, "player", 0)   -- slot 0: the ammo slot; empty, the game counts 1 in it
    local ok, n = pcall(GetInventoryItemCount, "player", 0)
    if ok and worn and what and tonumber(n) and n > 0 then return n end
    local list, least = A.Ammo()
    if list then return least end
    local ok2, item = pcall(GetInventoryItemID, "player", 0)
    if ok2 and item and GetItemCount then
        local ok3, c = pcall(GetItemCount, item)
        if ok3 and tonumber(c) then return c end
    end
    -- thrown weapons count themselves (ranged slot 18)
    local ok4, c = pcall(GetInventoryItemCount, "player", 18)
    if ok4 and tonumber(c) and c > 1 then return c end
    return nil
end
function A.IsRangedAction(slot)
    if not GetActionInfo then return false end
    local ok, kind, id = pcall(GetActionInfo, slot)
    return ok and kind == "spell" and A.RANGED_SPELLS[tonumber(id) or 0] == true
end

-- Pressed feedback (setting actionbars.pressed): a key press or click shows on the button for
-- a moment: 25 % darker, dimmed, or a white flash. Drawn on our own overlay texture and the
-- icon's alpha (both allowed in combat); nothing secure changes.
A.PRESS_HOLD, A.PRESS_FADE = 0.12, 0.18
function A.Pressed(b)
    local mode = (S.Config and S.Config.Get("actionbars.pressed")) or "dark"
    local ov = b.FormalizePressOverlay
    if mode == "none" or not ov then return end
    if mode == "flash" then ov:SetColorTexture(1, 1, 1, 1); b.FormalizePressPeak = 0.55
    elseif mode == "dark" then ov:SetColorTexture(0, 0, 0, 1); b.FormalizePressPeak = 0.25
    else ov:SetColorTexture(0, 0, 0, 1); b.FormalizePressPeak = 0 end
    b.FormalizePressMode, b.FormalizePressT = mode, 0
    if mode == "dim" and b.FormalizeIcon then b.FormalizeIcon:SetAlpha(0.5) end
    ov:SetAlpha(b.FormalizePressPeak)
    b.FormalizePressDriver:Show()
end
local function PressTick(self, dt)
    local b = self.button
    b.FormalizePressT = (b.FormalizePressT or 0) + dt
    local t = b.FormalizePressT - A.PRESS_HOLD
    local k = t <= 0 and 1 or math.max(0, 1 - t / A.PRESS_FADE)
    b.FormalizePressOverlay:SetAlpha((b.FormalizePressPeak or 0) * k)
    if b.FormalizePressMode == "dim" and b.FormalizeIcon then b.FormalizeIcon:SetAlpha(1 - 0.5 * k) end
    if k <= 0 then self:Hide() end
end
function A.AddPressFeedback(b)
    if b.FormalizePressOverlay or not b.CreateTexture then return end
    local ov = b:CreateTexture(nil, "OVERLAY", nil, 6)
    ov:SetAllPoints(b.FormalizeIcon or b)
    ov:SetColorTexture(0, 0, 0, 1)
    ov:SetAlpha(0)
    if S.Style and S.Style.MaskShape then S.Style.MaskShape(ov, b, b.FormalizeKitOf) end
    b.FormalizePressOverlay = ov
    local d = CreateFrame("Frame", nil, b)
    d.button = b
    d:Hide()
    d:SetScript("OnUpdate", PressTick)
    b.FormalizePressDriver = d
    if b.HookScript then b:HookScript("PreClick", function(self) pcall(A.Pressed, self) end) end
end

local function Locked()
    if LOCK_ACTIONBAR == "1" then return true end
    if GetCVar then
        local ok, v = pcall(GetCVar, "lockActionBars")
        if ok and v == "1" then return true end
    end
    return false
end
A.Locked = Locked

---------------------------------------------------------------------------
-- The bar
---------------------------------------------------------------------------
local function PageDriver()
    local s = ""
    if Game.GetOverrideBarIndex then s = s .. "[overridebar] " .. Game.GetOverrideBarIndex() .. "; " end
    if Game.GetVehicleBarIndex then
        s = s .. "[vehicleui] " .. Game.GetVehicleBarIndex() .. "; [possessbar] " .. Game.GetVehicleBarIndex() .. "; "
    end
    if Game.GetTempShapeshiftBarIndex then s = s .. "[shapeshift] " .. Game.GetTempShapeshiftBarIndex() .. "; " end
    return s .. "[bar:2] 2; [bar:3] 3; [bar:4] 4; [bar:5] 5; [bar:6] 6; "
        .. "[bonusbar:1] 7; [bonusbar:2] 8; [bonusbar:3] 9; [bonusbar:4] 10; [bonusbar:5] 11; " .. A.FormPages() .. "1"
end
-- A druid who takes the form they are already in (powershifting) loses the bonus bar, but not the form: bear and cat
-- have their page by the form too.
local FORM_PAGE = { [5487] = "[form:%d] 9; ", [9634] = "[form:%d] 9; ", [768] = "[form:%d,nostealth] 7; " }
function A.FormPages()
    if not (UnitClass and GetNumShapeshiftForms and GetShapeshiftFormInfo) then return "" end
    local _, class = UnitClass("player")
    if IsSecret(class) or class ~= "DRUID" then return "" end
    local s = ""
    for i = 1, tonumber((GetNumShapeshiftForms())) or 0 do
        local ok, _, _, _, _, id = pcall(A.StanceInfo, i)
        local clause = ok and not IsSecret(id) and FORM_PAGE[tonumber(id) or 0]
        if clause then s = s .. clause:format(i) end
    end
    return s
end
A.PageDriver = PageDriver

-- Headers that follow the page. The forms are known only after login and change when one is learned.
local paged = setmetatable({}, { __mode = "k" })
function A.FollowPage(hdr)
    if not RegisterStateDriver then return end
    local driver = PageDriver()
    if paged[hdr] == driver then return end
    if InCombatLockdown() then paged[hdr] = paged[hdr] or false return end
    if pcall(RegisterStateDriver, hdr, "page", driver) then paged[hdr] = driver end
end
function A.RefreshPages()
    if InCombatLockdown() then return end
    for hdr in pairs(paged) do A.FollowPage(hdr) end
end

local function CurrentPage(hdr)
    local p = tonumber(hdr:GetAttribute("actionpage"))
    if not p and Game.GetActionBarPage then p = Game.GetActionBarPage() end
    return p or 1
end

-- Slot of button i on a numbered bar right now.
function A.Slot(bar, hdr, i)
    local def = BARS[bar]
    if def.paged then return (CurrentPage(hdr) - 1) * 12 + i end
    return def.first + i - 1
end

-- A boolean setting (S.Config), or `default` without one.
local function Setting(key, default)
    if S.Config and S.Config.Get then
        local ok, v = pcall(S.Config.Get, key)
        if ok and v ~= nil then return v end
    end
    return default
end

-- Is something being dragged that could go on a button (spell, item, macro...)?
local function Dragging()
    if not GetCursorInfo then return false end
    local ok, what = pcall(GetCursorInfo)
    return ok and type(what) ~= "nil"
end

local function UpdateActionButton(b, slot)
    b.FormalizeSlotNow = slot
    local tex = Game.GetActionTexture and Game.GetActionTexture(slot)
    if type(tex) ~= "nil" then
        b.FormalizeIcon:SetTexture(tex)
        b.FormalizeIcon:Show()
        Border(b, 0, 0, 0, 0.8)
    else
        b.FormalizeIcon:Hide()
        Border(b, 0, 0, 0, 0.45)
    end
    -- empty buttons: shown with actionbars.showgrid, or while something is dragged (alpha only:
    -- the buttons are secure and may not be hidden in combat)
    local seen = type(tex) ~= "nil" or Setting("actionbars.showgrid", false) or Dragging()
    b:SetAlpha(seen and 1 or 0)
    A.Mouse(b, (seen or b.FormalizePaged) and true or false)
    local macroName = ""
    if type(tex) ~= "nil" and Setting("actionbars.macronames", false) and Game.GetActionText then
        local ok, t = pcall(Game.GetActionText, slot)
        if ok and type(t) == "string" then macroName = t end
    end
    if b.FormalizeMacro and not pcall(b.FormalizeMacro.SetText, b.FormalizeMacro, macroName) then b.FormalizeMacro:SetText("") end
    local filled = type(tex) ~= "nil"
    UpdateCooldown(b, slot, filled)
    local text = ""
    if filled then
        local shows = C_ActionBar and C_ActionBar.GetActionDisplayCount
        local stack = (Game.IsConsumableAction and Game.IsConsumableAction(slot)) or (Game.IsStackableAction and Game.IsStackableAction(slot))
        if A.IsRangedAction(slot) then
            text = A.AmmoText(A.AmmoCount())
        elseif shows then   -- (the game's own text, which may be secret: handed on, never looked at)
            local ok, t = pcall(shows, slot)
            if ok then text = t end
            if type(text) == "nil" then text = "" end
        elseif stack and Game.GetActionCount then
            local n = Game.GetActionCount(slot)
            if IsSecret(n) then text = n elseif tonumber(n) then text = n > 9999 and "*" or tostring(n) end
        elseif GetActionCharges then
            local ok, charges, maxCharges = pcall(GetActionCharges, slot)
            if ok and not IsSecret(maxCharges) and tonumber(maxCharges) and maxCharges > 1 then text = charges end
        end
    end
    if not pcall(b.FormalizeCount.SetText, b.FormalizeCount, text) then b.FormalizeCount:SetText("") end
    if b.SetChecked then
        local on, goes = false, false
        if filled then
            -- attacking and shooting go on by themselves: what the events said counts before what is asked
            if Game.IsAttackAction and Yes(Game.IsAttackAction(slot), false) then
                if attacking ~= nil then goes = attacking else goes = Game.IsCurrentAction and Yes(Game.IsCurrentAction(slot), false) or false end
            else
                on = Game.IsCurrentAction and Yes(Game.IsCurrentAction(slot), false) or false
                goes = Game.IsAutoRepeatAction and Yes(Game.IsAutoRepeatAction(slot), shooting and A.IsRangedAction(slot)) or false
                if shooting == false then goes = false end
            end
        end
        b:SetChecked(on or goes)
        A.Flash(b, goes)
    end
    A.Glow(b, filled and A.Lit(slot) or false)
    if filled then
        WatchRange(slot)
        local usable, noMana = true, false
        if Game.IsUsableAction then usable, noMana = Game.IsUsableAction(slot) end
        local range = Game.IsActionInRange and Game.IsActionInRange(slot)
        if IsSecret(range) or range == nil then range = nil if A.outOfRange[slot] then range = false end end
        if IsSecret(usable) then usable = true end
        if IsSecret(noMana) then noMana = false end
        Tint(b.FormalizeIcon, usable, noMana, range == false or range == 0)
        if Game.IsEquippedAction and Yes(Game.IsEquippedAction(slot), false) then Border(b, 0.1, 0.7, 0.2, 0.9, true) end
    end
end

-- GetPetActionInfo: modern = name, texture, isToken, isActive, autoCastAllowed, autoCastEnabled;
-- older clients = name, subtext, texture, isToken, isActive, autoCastAllowed, autoCastEnabled.
function A.PetInfo(i)
    if not GetPetActionInfo then return nil end
    local a, b, c, d, e, f, g = GetPetActionInfo(i)
    if type(a) == "nil" then return nil end
    local name, tex, token, active, allowed, enabled, spell
    if type(c) == "string" or type(c) == "number" then
        name, tex, token, active, allowed, enabled = a, c, d, e, f, g
    else
        name, tex, token, active, allowed, enabled, spell = a, b, c, d, e, f, g
    end
    tex = A.PetTexture(tex, token)
    if token and type(name) == "string" and type(_G[name]) == "string" then name = _G[name] end
    return name, tex, active, allowed, enabled, spell
end

-- Pet bar icons (U1 4.1, no green squares): Attack / Follow / Stay / the stances come as a token
-- ("PET_ATTACK_TEXTURE") naming a global; when the global is missing, the known path is used,
-- and anything still not a picture becomes the question mark (never an empty green square).
A.PET_TEXTURES = {
    PET_ATTACK_TEXTURE = 132152, PET_FOLLOW_TEXTURE = 132328, PET_WAIT_TEXTURE = 136106, PET_MOVE_TO_TEXTURE = 457329,
    PET_AGGRESSIVE_TEXTURE = "Interface\\Icons\\Ability_Racial_BloodRage", PET_DEFENSIVE_TEXTURE = 132110,
    PET_PASSIVE_TEXTURE = 132311, PET_ASSIST_TEXTURE = 524348, PET_DEFENSIVEASSIST_TEXTURE = 132110,
}
-- A file's number where the game knows it by its name.
local function Number(path)
    if type(path) ~= "string" or type(GetFileIDFromPath) ~= "function" then return path end
    local ok, id = pcall(GetFileIDFromPath, path)
    return ok and type(id) == "number" and id > 0 and id or path
end
-- Puts a picture on an icon. One that is not loaded yet is drawn as a green box, and the game doesn't draw it again by
-- itself once it is (only when something on the button changes, like the mouse over it): so the game is asked to load it
-- before it draws, and the icon is taken away for one moment afterwards, which makes it draw again.
local wanted = setmetatable({}, { __mode = "k" })   -- icon -> its picture
function A.SetIcon(icon, tex)
    local new = wanted[icon] ~= tex
    if not new then return end
    wanted[icon] = tex
    if icon.SetBlockingLoadsRequested then pcall(icon.SetBlockingLoadsRequested, icon, true) end
    icon:SetTexture(tex)
    if type(tex) == "nil" then return end
    local function again()
        if wanted[icon] ~= tex or not icon:IsShown() then return end
        icon:SetAlpha(0)
        S.After(0.05, function() icon:SetAlpha(1) end)
    end
    S.After(0.5, again)
    S.After(3, again)
    if not icon.IsObjectLoaded then return end
    local tries = 0
    local function look()
        if wanted[icon] ~= tex or tries >= 20 then return end
        local ok, there = pcall(icon.IsObjectLoaded, icon)
        if tries > 0 and (not ok or there) then return end
        tries = tries + 1
        icon:SetTexture(nil)
        icon:SetTexture(tex)
        S.After(tries < 5 and 0.2 or 1, look)
    end
    S.After(0.1, look)
end
A.UNKNOWN_ICON = 134400   -- (the question mark, by its number: every client has it)
function A.PetTexture(tex, token)
    if type(tex) == "number" then return tex end
    if type(tex) ~= "string" or tex == "" then return A.UNKNOWN_ICON end
    if not tex:find("[\\/]") then   -- a token, not a path
        local g = _G[tex]
        if type(g) == "number" then return g end   -- (newer clients: the picture's number)
        return A.PET_TEXTURES[tex] or (type(g) == "string" and g ~= "" and Number(g)) or A.UNKNOWN_ICON
    end
    return Number(tex)
end

-- GetShapeshiftFormInfo: modern = icon, active, castable, spellID; older = icon, name, active, castable.
function A.StanceInfo(i)
    if not GetShapeshiftFormInfo then return nil end
    local a, b, c, d, e = GetShapeshiftFormInfo(i)
    if type(a) == "nil" then return nil end
    if type(b) == "string" then return a, b, c, d, e end
    local name
    if d then
        if C_Spell and C_Spell.GetSpellName then name = C_Spell.GetSpellName(d)
        elseif GetSpellInfo then name = GetSpellInfo(d) end
    end
    return a, name, b, c, d
end

local function UpdatePetButton(b, i)
    local name, tex, active, allowed, enabled, spell = A.PetInfo(i)
    if name then
        b.FormalizeIcon:Show()
        A.SetIcon(b.FormalizeIcon, tex)
        local usable = not GetPetActionSlotUsable or Yes(GetPetActionSlotUsable(i), true)
        Tint(b.FormalizeIcon, usable, false, false)
        if GetPetActionCooldown then SpellCooldown(b, spell, GetPetActionCooldown(i)) end
    else
        b.FormalizeIcon:Hide()
        SetCooldown(b, 0, 0, 0)
    end
    active, allowed, enabled = Yes(active, false), Yes(allowed, false), Yes(enabled, false)
    local attack = name and IsPetAttackAction and Yes(IsPetAttackAction(i), false)
    if attack and petAttacking ~= nil then active = petAttacking end
    if b.SetChecked then b:SetChecked(active) end
    A.Flash(b, attack and active)
    b.FormalizeCount:SetText(enabled and "auto" or "")
    Border(b, allowed and 0.55 or 0, allowed and 0.45 or 0, 0, name and 0.8 or 0.45, allowed and true or false)
    -- right-click toggles autocast (attributes can only change out of combat)
    if b.SetAttribute and not InCombatLockdown() then
        if name and allowed then
            b:SetAttribute("type2", "macro")
            b:SetAttribute("macrotext2", "/petautocasttoggle " .. tostring(name))
        else
            b:SetAttribute("type2", nil)
        end
    end
end

local function UpdateStanceButton(b, i, numForms)
    if i > numForms then
        b.FormalizeIcon:Hide()
        if not InCombatLockdown() then b:Hide() end
        return
    end
    local icon, name, active, castable, spellID = A.StanceInfo(i)
    if not InCombatLockdown() then
        b:Show()
        if b.SetAttribute then
            b:SetAttribute("type", "spell")
            b:SetAttribute("spell", name or spellID)
        end
    end
    b.FormalizeIcon:SetTexture(icon)
    b.FormalizeIcon:SetShown(type(icon) ~= "nil")
    Tint(b.FormalizeIcon, Yes(castable, true) or type(castable) == "nil", false, false)
    if b.SetChecked then b:SetChecked(Yes(active, false)) end
    if GetShapeshiftFormCooldown then SpellCooldown(b, spellID, GetShapeshiftFormCooldown(i)) end
end

-- The pictures round a bar are there while the bar is on, whatever is on its buttons; one that stepped aside (a vehicle) or
-- was turned off takes them along.
local function BarArt(lf, buttons)
    local f = lf:GetParent()
    local p = f and f.FormalizeDef
    if type(p) ~= "table" or S.unlocked then return end
    local hdr = lf.FormalizeBarHeader
    local used = #buttons > 0 and (not hdr or hdr:IsShown()) and not lf.FormalizeUnchosen
    lf.FormalizeUsed = used
    S.Render.BackArt(lf, used)
    local any = false
    for _, q in ipairs(f.FormalizeLayerFrames or {}) do
        local k = tostring(q.FormalizeLayerDef and q.FormalizeLayerDef.kind or "shape"):lower()
        if k == "actionbar" then any = any or q.FormalizeUsed ~= false
        elseif k ~= "shape" and k ~= "text" then any = true end
    end
    for _, q in ipairs(f.FormalizeLayerFrames or {}) do
        local k = tostring(q.FormalizeLayerDef and q.FormalizeLayerDef.kind or "shape"):lower()
        local empty = not any or nil
        if (k == "shape" or k == "text") and q.FormalizeEmpty ~= empty then
            q.FormalizeEmpty = empty
            S.Render.LayerAlpha(q)
        end
    end
end
A.BarArt = BarArt

local function HotKeys(bar, buttons)
    local def = BARS[bar]
    local show = Setting("actionbars.hotkeys", true)
    for i, b in ipairs(buttons) do
        local keys = show and KeysFor(def, i) or {}
        b.FormalizeHotKey:SetText(A.ShortKey(keys[1]))
    end
end

local EVENTS = {
    ACTIONBAR_SLOT_CHANGED = true, ACTIONBAR_UPDATE_COOLDOWN = true, ACTIONBAR_UPDATE_STATE = true,
    ACTIONBAR_UPDATE_USABLE = true, UPDATE_BINDINGS = true, SPELL_UPDATE_CHARGES = true,
    SPELL_UPDATE_COOLDOWN = true, SPELL_UPDATE_USABLE = true, ACTIONBAR_PAGE_CHANGED = true,
    UPDATE_BONUS_ACTIONBAR = true, UPDATE_SHAPESHIFT_FORM = true, UPDATE_SHAPESHIFT_FORMS = true,
    PLAYER_ENTERING_WORLD = true, BAG_UPDATE = true, UNIT_INVENTORY_CHANGED = true,
    START_AUTOREPEAT_SPELL = true, STOP_AUTOREPEAT_SPELL = true, PLAYER_ENTER_COMBAT = true,
    PLAYER_LEAVE_COMBAT = true, UPDATE_VEHICLE_ACTIONBAR = true, UPDATE_OVERRIDE_ACTIONBAR = true,
    SPELL_ACTIVATION_OVERLAY_GLOW_SHOW = true, SPELL_ACTIVATION_OVERLAY_GLOW_HIDE = true,
    SPELL_UPDATE_ICON = true, LOSS_OF_CONTROL_ADDED = true, LOSS_OF_CONTROL_UPDATE = true, BAG_UPDATE_DELAYED = true,
    PLAYER_TARGET_CHANGED = true, ACTIONBAR_SHOWGRID = true, ACTIONBAR_HIDEGRID = true, UPDATE_MACROS = true,
}
local PET_EVENTS = {
    PET_BAR_UPDATE = true, PET_BAR_UPDATE_COOLDOWN = true, UNIT_PET = true, PET_UI_UPDATE = true,
    PLAYER_CONTROL_LOST = true, PLAYER_CONTROL_GAINED = true, UPDATE_BINDINGS = true,
    PLAYER_ENTERING_WORLD = true, PET_BAR_UPDATE_USABLE = true, UNIT_FLAGS = true, PET_ATTACK_START = true,
    PET_ATTACK_STOP = true,
}
local STANCE_EVENTS = {
    UPDATE_SHAPESHIFT_FORMS = true, UPDATE_SHAPESHIFT_FORM = true, UPDATE_SHAPESHIFT_COOLDOWN = true,
    UPDATE_SHAPESHIFT_USABLE = true, UPDATE_BINDINGS = true, PLAYER_ENTERING_WORLD = true,
    SPELL_UPDATE_COOLDOWN = true, LEARNED_SPELL_IN_TAB = true, SPELLS_CHANGED = true,
}

-- Builds the bar in lf. ctx.barIndex = place among the parent's action bar layers.
function A.Build(lf, layout, l, preview, ctx)
    local back = S.Render.MakeVector(lf, layout, l.svg, "BACKGROUND")
    if back then back:SetAllPoints(lf) end
    lf.FormalizeBackArt = back
    local bar = A.ResolveBar(l, ctx and ctx.barIndex)
    local n, rows = A.Shape(l, bar)
    local cells, size = A.Grid(lf:GetWidth(), lf:GetHeight(), n, rows)
    lf.FormalizeBar = bar
    if preview then
        for i = 1, n do
            local t = lf:CreateTexture(nil, "ARTWORK")
            t:SetSize(size, size)
            t:SetPoint("TOPLEFT", lf, "TOPLEFT", cells[i].x, -cells[i].y)
            t:SetColorTexture(0.1, 0.12, 0.15, 0.9)
        end
        return
    end
    local def = BARS[bar]
    -- the secure header holds the buttons; bar 1 pages through it, the pet bar hides through it
    local okH, hdr = pcall(CreateFrame, "Frame", nil, lf, "SecureHandlerStateTemplate")
    if not okH or not hdr then hdr = CreateFrame("Frame", nil, lf) end
    hdr:SetAllPoints(lf)
    lf.FormalizeBarHeader = hdr
    local buttons = {}
    A.layers[lf] = buttons
    for i = 1, n do
        local b = MakeButton(hdr, size, true, layout)
        b:SetPoint("TOPLEFT", hdr, "TOPLEFT", cells[i].x, -cells[i].y)
        b.FormalizeIndex = i
        if def.pet then
            b:SetAttribute("type", "pet")
            b:SetAttribute("action", i)
            A.SetupClicks(b, "pet")
        elseif def.stance then
            b:SetAttribute("type", "spell")
            A.SetupClicks(b, "spell")
        else
            A.SetupClicks(b, "action")
            b:SetAttribute("type", "action")
            if def.paged then
                b:SetID(i)
                b.FormalizePaged = true
                b:SetAttribute("useparent-actionpage", true)
                b:SetAttribute("actionpage", 1)
                if hdr.SetFrameRef then hdr:SetFrameRef("b" .. i, b) end
            else
                b:SetAttribute("action", def.first + i - 1)
            end
        end
        buttons[i] = b
        b.FormalizeBarLayer = lf
    end
    lf.FormalizeActionButtons = buttons

    local w = { name = l.name or l.id, frame = lf, poll = "fast" }
    local function refreshNumbered()
        for i, b in ipairs(buttons) do UpdateActionButton(b, A.Slot(bar, hdr, i)) end
    end
    if def.pet then
        w.events = PET_EVENTS
        w.update = function()
            for i, b in ipairs(buttons) do UpdatePetButton(b, i) end
            HotKeys(bar, buttons)
        end
        w.poll = nil
        -- shown only while there is a pet with an action bar (secure driver: works in combat)
        A.PetDriver(hdr, true)
        A.petHeaders[#A.petHeaders + 1] = hdr
        -- a parent that is only a pet bar takes no space at all without a pet
        local parent = lf:GetParent()
        if parent and A.OnlyKind(ctx and ctx.parentDef, "pet") then
            lf.FormalizeActivate = function(on) A.PetDriver(parent, on) end
        end
    elseif def.stance then
        w.events = STANCE_EVENTS
        w.update = function()
            local numForms = GetNumShapeshiftForms and GetNumShapeshiftForms() or 0
            if not InCombatLockdown() then
                if numForms > 0 then
                    if not hdr.FormalizeSide then hdr.FormalizeSide = true hdr:Show() A.SideDriver(hdr) end
                else
                    if hdr.FormalizeSide and UnregisterStateDriver then pcall(UnregisterStateDriver, hdr, "visibility") end
                    hdr.FormalizeSide = nil
                    hdr:Hide()
                end
            end
            for i, b in ipairs(buttons) do UpdateStanceButton(b, i, numForms) end
            HotKeys(bar, buttons)
        end
        w.poll = nil
    else
        w.events = EVENTS
        w.update = function()
            refreshNumbered()
            pcall(BarArt, lf, buttons)
            HotKeys(bar, buttons)
        end
        if not def.paged then A.SideDriver(hdr) end
        if def.paged and RegisterStateDriver then
            if hdr.SetAttribute then
                hdr:SetAttribute("_onstate-page", [[
                    local page = tonumber(newstate) or 1
                    self:SetAttribute("actionpage", page)
                    for i = 1, 12 do
                        local b = self:GetFrameRef("b" .. i)
                        if b then b:SetAttribute("actionpage", page) end
                        local k = self:GetFrameRef("k" .. i)   -- (KeyAction.lua)
                        if k then k:SetAttribute("actionpage", page) end
                    end
                ]])
            end
            A.FollowPage(hdr)
            hdr:HookScript("OnAttributeChanged", function(_, name)
                if name == "actionpage" then refreshNumbered() end
            end)
        end
    end

    -- tooltips and drag and drop
    for i, b in ipairs(buttons) do
        b:SetScript("OnEnter", function(self)
            if not GameTooltip then return end
            S.TooltipPos.Own(GameTooltip, self, "ANCHOR_RIGHT")
            local ok
            if def.pet then ok = pcall(GameTooltip.SetPetAction, GameTooltip, i)
            elseif def.stance then ok = pcall(GameTooltip.SetShapeshift, GameTooltip, i)
            else ok = pcall(GameTooltip.SetAction, GameTooltip, self.FormalizeSlotNow or A.Slot(bar, hdr, i)) end
            if ok then GameTooltip:Show() else GameTooltip:Hide() end
        end)
        b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
        if b.RegisterForDrag then b:RegisterForDrag("LeftButton", "RightButton") end
        if not def.stance then
            b:SetScript("OnDragStart", function(self)
                if InCombatLockdown() then return end
                if Locked() and not (IsModifiedClick and IsModifiedClick("PICKUPACTION")) then return end
                if def.pet then
                    if PickupPetAction then PickupPetAction(i) end
                elseif PickupAction then
                    PickupAction(self.FormalizeSlotNow or A.Slot(bar, hdr, i))
                end
                S.Bindings.Update(w)
            end)
            b:SetScript("OnReceiveDrag", function(self)
                if InCombatLockdown() then return end
                if def.pet then
                    if PickupPetAction then PickupPetAction(i) end
                elseif PlaceAction then
                    PlaceAction(self.FormalizeSlotNow or A.Slot(bar, hdr, i))
                end
                S.Bindings.Update(w)
            end)
        end
        b:HookScript("PostClick", function() S.Bindings.Update(w) end)
        A.AddPressFeedback(b)
        b:HookScript("PreClick", function(self, button, down) if S.KeyAction then S.KeyAction.PreClick(self, button, down) end end)
        b:HookScript("PostClick", function(self, button, down) if S.KeyAction then S.KeyAction.PostClick(self, button, down) end end)
    end

    S.Bindings.Register(w)
    lf.FormalizeBarWidget = w
    A.bars[#A.bars + 1] = lf
    -- the bar's keys press these buttons while the layer is in use
    lf.FormalizeBind = function(on) A.Bind(lf, on) end
end

-- Override bindings for the bar's keys (out of combat only). A bar another design provides
-- (the per-widget choice, S.BarChosen) takes no keys and is hidden (A.ApplyCollapse).
function A.Bind(lf, on)
    if not (SetOverrideBindingClick and ClearOverrideBindings) or InCombatLockdown() then return end
    local f = lf.GetParent and lf:GetParent()
    local layout = f and rawget(f, "FormalizeLayout")
    if layout and lf.FormalizeBar and S.BarChosen and not S.BarChosen(layout, lf.FormalizeBar) then
        lf.FormalizeUnchosen = true
        on = false
    else
        lf.FormalizeUnchosen = nil
    end
    ClearOverrideBindings(lf)
    lf.FormalizeBound = false
    if not on or not lf.FormalizeBar then return end
    local def = BARS[lf.FormalizeBar]
    for i, b in ipairs(lf.FormalizeActionButtons or {}) do
        local name = b.GetName and b:GetName()
        -- (a button that opens a row of spells, like a mage's portals, opens it into the screen)
        if b.SetAttribute then b:SetAttribute("flyoutDirection", b:GetPopupDirection()) end
        if name then
            for _, key in ipairs(BindKeysFor(def, i)) do
                SetOverrideBindingClick(lf, false, key, name, "LeftButton")
                lf.FormalizeBound = true
            end
        end
    end
end

---------------------------------------------------------------------------
-- Pet bar and stance bar visibility, layer `collapse` (contract 0.6 §5/§6)
---------------------------------------------------------------------------
-- (a vehicle or an override bar has its own abilities on bar 1: the pet and the other bars step aside, also in combat)
local PET_DRIVER = "[petbattle][vehicleui][overridebar][possessbar] hide; [@pet,exists] show; hide"
local SIDE_DRIVER = "[petbattle][vehicleui][overridebar] hide; show"
function A.SideDriver(hdr)
    if not RegisterStateDriver then return end
    if not pcall(RegisterStateDriver, hdr, "visibility", SIDE_DRIVER) then hdr:Show() end
end
local petWanted = setmetatable({}, { __mode = "k" })   -- frame -> true while it follows the pet

-- Has the player a pet with an action bar? (PetHasActionBar when the client has it.)
function A.HasPetBar()
    if not (UnitExists and UnitExists("pet")) then return false end
    if PetHasActionBar then
        local ok, v = pcall(PetHasActionBar)
        if ok and not v then return false end
    end
    return true
end

-- A frame shown only while there is a pet with an action bar: a secure state driver (so it
-- also shows in combat when a pet is summoned); a pet without an action bar hides it out of
-- combat. on = false: the frame no longer follows the pet (its parent was turned off).
function A.PetDriver(frame, on)
    if not frame then return end
    petWanted[frame] = on and true or nil
    if InCombatLockdown() then A.petPending = true return end
    if not on then
        if UnregisterStateDriver then pcall(UnregisterStateDriver, frame, "visibility") end
        return
    end
    local noBar = UnitExists and UnitExists("pet") and not A.HasPetBar()
    if RegisterStateDriver and not noBar then
        pcall(RegisterStateDriver, frame, "visibility", PET_DRIVER)
    else
        if UnregisterStateDriver then pcall(UnregisterStateDriver, frame, "visibility") end
        frame:SetShown(A.HasPetBar())
    end
end

function A.RefreshPetDrivers()
    if InCombatLockdown() then A.petPending = true return end
    A.petPending = false
    for frame in pairs(petWanted) do A.PetDriver(frame, true) end
end

-- Is every functional layer of parent definition p an action bar of this kind ("pet"/"stance")?
function A.OnlyKind(p, kind)
    if type(p) ~= "table" or type(p.layers) ~= "table" then return false end
    local index, found = 0, false
    for _, l in ipairs(p.layers) do
        local k = tostring(l.kind or "shape"):lower()
        if k == "actionbar" then
            index = index + 1
            if A.ResolveBar(l, index) ~= kind then return false end
            found = true
        elseif k ~= "shape" and k ~= "text" then
            return false
        end
    end
    return found
end

local function NumForms()
    if not GetNumShapeshiftForms then return 0 end
    local ok, n = pcall(GetNumShapeshiftForms)
    return ok and tonumber(n) or 0
end

-- Does an action bar layer have nothing on it (setting `collapse = "empty"`)?
local function LayerEmpty(lf)
    local bar = lf.FormalizeBar
    if bar == nil then return false end
    if bar == "pet" then return not A.HasPetBar() end
    if bar == "stance" then return NumForms() == 0 end
    if Setting("actionbars.showgrid", false) then return false end
    for i, _ in ipairs(lf.FormalizeActionButtons or {}) do
        local slot = A.Slot(bar, lf.FormalizeBarHeader, i)
        if Game.GetActionTexture and type((Game.GetActionTexture(slot))) ~= "nil" then return false end
    end
    return true
end

-- Is this layer removed right now (its `collapse` condition holds)?
function A.Collapsed(lf)
    local l = lf.FormalizeLayerDef
    local c = type(l) == "table" and tostring(l.collapse or "none"):lower() or "none"
    if lf.FormalizeUnchosen then return true end   -- (a bar another design provides)
    if c == "none" or c == "" then return false end
    if c == "nostance" then return NumForms() == 0 end
    if c == "nopet" then return not A.HasPetBar() end
    if c == "empty" then return LayerEmpty(lf) end
    return false
end

-- One parent: collapsed layers hidden; every layer whose top is at or below a collapsed layer's
-- bottom moves up by that layer's height plus the gap to the next layer below it; shapes that
-- span a collapsed layer (backgrounds) shrink by as much; the parent shrinks by the total.
-- Out of combat only (unit frames are secure).
function A.CollapseParent(f)
    local p = f.FormalizeDef
    if type(p) ~= "table" or f.FormalizeSkin or f.FormalizeSettings then return end
    local lfs = f.FormalizeLayerFrames or {}
    local any = false
    for _, lf in ipairs(lfs) do
        local l = lf.FormalizeLayerDef
        if lf.FormalizeUnchosen or lf.FormalizeCollapsed or (type(l) == "table" and l.collapse and l.collapse ~= "none") then any = true end
    end
    -- a parent that is only a stance bar: shown only with forms / stances / stealth
    if A.OnlyKind(p, "stance") then
        if f.FormalizeOn and not S.unlocked then f:SetShown(NumForms() > 0) end
    end
    if not any then return end
    local gone = {}
    for _, lf in ipairs(lfs) do
        if A.Collapsed(lf) then gone[#gone + 1] = lf end
    end
    -- how much each collapsed layer takes away
    local cuts = {}
    for _, c in ipairs(gone) do
        local l = c.FormalizeLayerDef
        local top, bottom = tonumber(l.y) or 0, (tonumber(l.y) or 0) + (tonumber(l.h) or 0)
        local gap
        for _, lf in ipairs(lfs) do
            local o = lf.FormalizeLayerDef
            local isGone = false
            for _, g in ipairs(gone) do if g == lf then isGone = true end end
            if not isGone and type(o) == "table" and (tonumber(o.y) or 0) >= bottom then
                local d = (tonumber(o.y) or 0) - bottom
                if not gap or d < gap then gap = d end
            end
        end
        cuts[#cuts + 1] = { top = top, bottom = bottom, amount = (bottom - top) + (gap or 0) }
    end
    local total = 0
    for _, c in ipairs(cuts) do total = total + c.amount end
    for _, lf in ipairs(lfs) do
        local l = lf.FormalizeLayerDef
        if type(l) == "table" then
            local isGone = false
            for _, g in ipairs(gone) do if g == lf then isGone = true end end
            local y, h = tonumber(l.y) or 0, tonumber(l.h) or tonumber(p.h) or 0
            local shift, shrink = 0, 0
            for _, c in ipairs(cuts) do
                if y >= c.bottom then shift = shift + c.amount
                elseif y <= c.top and y + h >= c.bottom and not isGone then shrink = shrink + c.amount end
            end
            local kind = tostring(l.kind or "shape"):lower()
            if kind ~= "shape" then shrink = 0 end
            if isGone then
                if lf:IsShown() then lf:Hide() end
                lf.FormalizeCollapsed = true
            else
                if lf.FormalizeCollapsed or lf.FormalizeUnchosenHidden then
                    lf.FormalizeCollapsed = nil
                    if not (l.hidden or lf.FormalizeDisabled or lf.FormalizeUnchosen) then lf:Show() end
                end
                if shift ~= (lf.FormalizeShift or 0) or shrink ~= (lf.FormalizeShrink or 0) then
                    lf.FormalizeShift, lf.FormalizeShrink = shift, shrink
                    lf:ClearAllPoints()
                    lf:SetPoint("TOPLEFT", f, "TOPLEFT", tonumber(l.x) or 0, -(y - shift))
                    lf:SetSize(tonumber(l.w) or tonumber(p.w) or 1, math.max(1, h - shrink))
                end
            end
        end
    end
    f.FormalizeCollapse = total
    f:SetHeight(math.max(1, (tonumber(p.h) or 100) - total))
    -- every layer collapsed (a pet bar without a pet): the parent takes no space
    local all = #gone > 0 and #gone == #lfs and not A.OnlyKind(p, "pet")
    if f.FormalizeOn and not S.unlocked and all then
        if f:IsShown() then f:Hide(); f.FormalizeHiddenByCollapse = true end
    elseif f.FormalizeHiddenByCollapse then
        f.FormalizeHiddenByCollapse = nil
        if f.FormalizeOn and not f.FormalizeWatched then f:Show() end
    end
end

-- Bars another design provides are hidden; then every parent in use collapses what it must.
function A.ApplyCollapse()
    if InCombatLockdown() then A.collapsePending = true return end
    A.collapsePending = false
    for _, layout in ipairs(S.layouts or {}) do
        for _, f in ipairs(layout.frames or {}) do
            if f.FormalizeOn then
                for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
                    if lf.FormalizeBar ~= nil and layout and S.BarChosen then
                        local chosen = S.BarChosen(layout, lf.FormalizeBar)
                        lf.FormalizeUnchosen = (not chosen) or nil
                        if not chosen and lf:IsShown() then
                            lf:Hide()
                            lf.FormalizeUnchosenHidden = true
                        elseif chosen and lf.FormalizeUnchosenHidden then
                            lf.FormalizeUnchosenHidden = nil
                            local l = lf.FormalizeLayerDef or {}
                            if not (l.hidden or lf.FormalizeDisabled) then lf:Show() end
                        end
                    end
                end
                local ok, err = pcall(A.CollapseParent, f)
                if not ok then S.Debug("Collapse: " .. tostring(err)) end
            end
        end
    end
end

local collapseEvents = CreateFrame("Frame")
for _, e in ipairs({ "UPDATE_SHAPESHIFT_FORMS", "SPELLS_CHANGED", "PLAYER_LEVEL_UP", "UNIT_PET", "PET_BAR_UPDATE",
                     "PLAYER_REGEN_ENABLED", "PLAYER_ENTERING_WORLD", "ACTIONBAR_SLOT_CHANGED" }) do
    pcall(collapseEvents.RegisterEvent, collapseEvents, e)
end
local collapseQueued = false
collapseEvents:SetScript("OnEvent", function(_, event, unit)
    if event == "UNIT_PET" and unit ~= "player" then return end
    if not S.built then return end
    if event == "PET_BAR_UPDATE" or event == "UNIT_PET" or (event == "PLAYER_REGEN_ENABLED" and A.petPending) then
        A.RefreshPetDrivers()
    end
    if InCombatLockdown() then A.collapsePending = true return end
    if event == "PLAYER_REGEN_ENABLED" and not A.collapsePending then return end
    -- several of these come at once: work once, a moment later
    if collapseQueued then return end
    collapseQueued = true
    S.After(0.1, function()
        collapseQueued = false
        pcall(A.ApplyCollapse)
    end)
end)

-- Settings: every bar built follows them.
local function RefreshBars()
    for _, lf in ipairs(A.bars) do
        if lf.FormalizeBarWidget then S.Bindings.Update(lf.FormalizeBarWidget) end
    end
end
A.RefreshBars = RefreshBars

-- actionbars.activation: every button fires again as chosen (out of combat: Config waits for that).
function A.ApplyActivation(mode)
    mode = mode or A.Activation()
    for _, lf in ipairs(A.bars) do
        for _, b in ipairs(lf.FormalizeActionButtons or {}) do
            if b.FormalizeClickKind then A.SetupClicks(b, b.FormalizeClickKind, mode) end
        end
    end
    A.ApplyCVar(mode)
end

if S.Config and S.Config.OnChange then
    S.Config.OnChange("actionbars.activation", function(v) A.ApplyActivation(v) end)
    S.Config.OnChange("actionbars.showgrid", RefreshBars)
    S.Config.OnChange("actionbars.hotkeys", RefreshBars)
    S.Config.OnChange("actionbars.macronames", RefreshBars)
end

-- Attack, shooting, range and new forms: what the events say (see A.OnState).
local states = CreateFrame("Frame")
for _, e in ipairs({ "PLAYER_ENTER_COMBAT", "PLAYER_LEAVE_COMBAT", "START_AUTOREPEAT_SPELL", "STOP_AUTOREPEAT_SPELL", "PET_ATTACK_START",
                     "PET_ATTACK_STOP", "ACTION_RANGE_CHECK_UPDATE", "UPDATE_SHAPESHIFT_FORMS", "PLAYER_REGEN_ENABLED", "PLAYER_ENTERING_WORLD" }) do
    pcall(states.RegisterEvent, states, e)
end
states:SetScript("OnEvent", function(_, event, ...)
    if event == "ACTION_RANGE_CHECK_UPDATE" then A.OnRange(...)   -- (drawn with the next look at the bar)
    elseif event == "UPDATE_SHAPESHIFT_FORMS" or event == "PLAYER_REGEN_ENABLED" or event == "PLAYER_ENTERING_WORLD" then A.RefreshPages()
    else
        A.OnState(event)
        RefreshBars()
    end
end)

-- Key bindings changed: bars in use take the new keys.
local watcher = CreateFrame("Frame")
watcher:RegisterEvent("UPDATE_BINDINGS")
watcher:RegisterEvent("PLAYER_REGEN_ENABLED")
watcher:RegisterEvent("PLAYER_LOGIN")
watcher:SetScript("OnEvent", function(_, event)
    if event == "PLAYER_LOGIN" then
        -- a choice the player made applies to the game's own buttons too (the CVar is per account)
        if S.Config and S.Config.IsSet and S.Config.IsSet("actionbars.activation") then A.ApplyCVar() end
        return
    end
    if not S.built or InCombatLockdown() then return end
    for _, layout in ipairs(S.layouts) do
        for _, f in ipairs(layout.frames or {}) do
            if f.FormalizeOn then
                for _, lf in ipairs(f.FormalizeLayerFrames or {}) do
                    if lf.FormalizeBind and lf.FormalizeBound ~= nil and not lf.FormalizeDisabled then lf.FormalizeBind(true) end
                end
            end
        end
    end
end)
