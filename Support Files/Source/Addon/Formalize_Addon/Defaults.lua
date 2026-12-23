-- Design starting values and locks (checklist 0.8).
-- Everything a design sets is a starting value the player can change in game, unless the designer
-- fixed it ("Locked by the designer"). A design says so in two places:
--   * a Settings Window control: control = { bind = "<key>", default = "<value>", locked = true }
--   * any parent: startValues = { ["<key>"] = <value> }, fixed = { "<key>", ... }
-- Collected from the designs in use into S.Config (DesignDefault, Locked, Changed). Also the lock
-- badge and the "Reset to the design's default" button the settings windows put on their rows.
local S = Formalize
local D = {}
S.Defaults = D

local function Active(layout)
    if S.IsActive then
        local ok, on = pcall(S.IsActive, layout)
        if ok then return on and true or false end
    end
    return true
end

-- { key = value }, { key = design name } from every design in use.
function D.Collect()
    local values, fixed = {}, {}
    for _, layout in ipairs(S.layouts or {}) do
        if Active(layout) then
            local name = tostring(layout.designName or layout.name or "the design")
            if type(layout.ui) == "table" then   -- the UI's own (its "[Name] UI" tab, and any other setting it starts with)
                for k, v in pairs(type(layout.ui.start) == "table" and layout.ui.start or {}) do if values[k] == nil then values[k] = v end end
                for _, k in ipairs(type(layout.ui.fixed) == "table" and layout.ui.fixed or {}) do fixed[k] = fixed[k] or name end
            end
            for _, p in ipairs(type(layout.parents) == "table" and layout.parents or {}) do
                if type(p.startValues) == "table" then
                    for k, v in pairs(p.startValues) do if type(k) == "string" and values[k] == nil then values[k] = v end end
                end
                if type(p.fixed) == "table" then
                    for _, k in ipairs(p.fixed) do if type(k) == "string" then fixed[k] = fixed[k] or name end end
                end
                for _, l in ipairs(type(p.layers) == "table" and p.layers or {}) do
                    local c = type(l) == "table" and l.control
                    local key = type(c) == "table" and type(c.bind) == "string" and c.bind ~= "" and c.bind or nil
                    if key then
                        if c.default ~= nil and values[key] == nil then values[key] = c.default end
                        if c.locked then fixed[key] = fixed[key] or name end
                    end
                end
            end
        end
    end
    return values, fixed
end

function D.Apply()
    if not (S.Config and S.Config.SetDesignValues) then return end
    local values, fixed = D.Collect()
    S.Config.SetDesignValues(values, fixed)
end

local prevApply = S.ApplyActive
if prevApply then
    S.ApplyActive = function(...)
        pcall(D.Apply)
        local r = { prevApply(...) }
        pcall(D.Apply)
        if S.Settings and S.Settings.Refresh then pcall(S.Settings.Refresh) end
        return unpack(r, 1, table.maxn(r))
    end
end

---------------------------------------------------------------------------
-- The lock badge: a padlock drawn from flat pieces (no picture files), with the tooltip
-- "Locked by the designer".
---------------------------------------------------------------------------
D.LOCKED_TEXT = "Locked by the designer"

function D.LockBadge(parent, size)
    size = size or 14
    local b = CreateFrame("Frame", nil, parent)
    b:SetSize(size, size)
    local function piece(x, y, w, h, r, g, bl, a)
        local t = b:CreateTexture(nil, "OVERLAY")
        t:SetColorTexture(r, g, bl, a)
        t:SetPoint("TOPLEFT", b, "TOPLEFT", x * size, -y * size)
        t:SetSize(math.max(1, w * size), math.max(1, h * size))
        return t
    end
    -- shackle (an arch of three bars) over the body
    piece(0.28, 0.05, 0.10, 0.42, 0.82, 0.84, 0.88, 1)
    piece(0.62, 0.05, 0.10, 0.42, 0.82, 0.84, 0.88, 1)
    piece(0.28, 0.05, 0.44, 0.10, 0.82, 0.84, 0.88, 1)
    piece(0.14, 0.42, 0.72, 0.52, 0.95, 0.76, 0.25, 1)    -- body
    piece(0.46, 0.56, 0.08, 0.22, 0.25, 0.18, 0.05, 1)    -- keyhole
    b:EnableMouse(true)
    b:SetScript("OnEnter", function(self)
        if GameTooltip then
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
            GameTooltip:SetText(D.LOCKED_TEXT)
            if self.design then GameTooltip:AddLine("Fixed in " .. tostring(self.design) .. ": this look only works one way.", 0.8, 0.8, 0.8, true) end
            GameTooltip:Show()
        end
    end)
    b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    b:Hide()
    return b
end

-- Shows the badge (and greys out `frames`) when `key` is locked; returns whether it is.
function D.ShowLock(badge, key, frames)
    local C = S.Config
    local who = C and C.Locked and C.Locked(key)
    if badge then
        badge.design = who
        if who then badge:Show() else badge:Hide() end
    end
    for _, f in ipairs(frames or {}) do
        if f.SetAlpha then pcall(f.SetAlpha, f, who and 0.4 or 1) end
        if f.EnableMouse and f.IsObjectType and f:IsObjectType("Button") then pcall(f.EnableMouse, f, not who) end
    end
    return who ~= nil
end

-- A small "Reset" button: back to the design's starting value. Shown only when changed.
function D.ResetButton(parent, key, makeButton)
    local b
    if makeButton then b = makeButton(parent, "Reset", 46, 20)
    else
        b = CreateFrame("Button", nil, parent)
        b:SetSize(46, 20)
        local fs = b:CreateFontString(nil, "OVERLAY")
        pcall(fs.SetFont, fs, "Fonts\\FRIZQT__.TTF", 10, "")
        fs:SetPoint("CENTER")
        fs:SetText("Reset")
    end
    b:SetScript("OnClick", function() if S.Config and S.Config.Reset then S.Config.Reset({ key }) end end)
    b:SetScript("OnEnter", function(self)
        if GameTooltip then
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
            GameTooltip:SetText("Reset to the design's default")
            local C = S.Config
            if C and C.Label and C.DesignDefault then
                local ok, label = pcall(C.Label, key, C.DesignDefault(key))
                if ok and label then GameTooltip:AddLine(tostring(label), 0.8, 0.8, 0.8) end
            end
            GameTooltip:Show()
        end
    end)
    b:SetScript("OnLeave", function() if GameTooltip then GameTooltip:Hide() end end)
    b.key = key
    b:Hide()
    return b
end

function D.ShowReset(b)
    local C = S.Config
    if b and C and C.Changed and C.Changed(b.key) then b:Show() elseif b then b:Hide() end
end
