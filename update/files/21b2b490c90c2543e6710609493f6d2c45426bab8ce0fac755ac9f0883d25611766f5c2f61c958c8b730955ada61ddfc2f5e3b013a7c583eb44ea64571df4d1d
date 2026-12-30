-- Formalize: layer kind "portrait". See Render.lua.
local S = Formalize
local R = S.Render
local AddToggle, MakeVector = R.AddToggle, R.MakeVector

-- "portrait": the unit's portrait. Shapes: circle (the game's round mask), circle-square and squircle (the
-- design's own mask picture, l.mask), square. A 3D portrait (l.model) is always a full square in the game, which
-- no mask cuts. So in any other shape the model stands in a box inside that shape, and what would show as a straight
-- cut under its shoulders fades into the portrait's ground, cut to the shape (the "lip"). While the game keeps a unit's
-- looks secret, or the unit is too far away to be drawn, the 2D picture takes its place.
local BOX = { circle = { 0.13, 0.04, 0.87, 0.88 }, circlesquare = { 0.06, 0.04, 0.94, 0.95 }, squircle = { 0.06, 0.04, 0.94, 0.95 } }
local LIP = { 0.035, 0.04, 0.055 }
local function Read(fn, ...)
    if type(fn) ~= "function" then return nil end
    local ok, v = pcall(fn, ...)
    if not ok or (issecretvalue and issecretvalue(v)) then return nil end
    return v
end
-- Can the unit be shown as a model now?
function R.ModelShows(unit)
    if type(C_Secrets) == "table" and Read(C_Secrets.ShouldUnitIdentityBeSecret, unit) == true then return false end
    if Read(UnitIsPlayer, unit) == true and Read(UnitIsConnected, unit) == false then return false end
    return Read(UnitIsVisible, unit) ~= false
end

-- Aims the camera at the face. Every load of a model puts the camera back, so this follows each of them.
local function Aim(model)
    if model.RefreshCamera then pcall(model.RefreshCamera, model) end
    if model.SetPortraitZoom then pcall(model.SetPortraitZoom, model, 1) end
    if model.SetPosition then pcall(model.SetPosition, model, 0, 0, 0) end
    if model.SetCamDistanceScale then pcall(model.SetCamDistanceScale, model, 1) end
end

local function BuildPortrait(lf, layout, l, unit, preview)
    local back = MakeVector(lf, layout, l.svg, "BACKGROUND")
    if back then back:SetAllPoints(lf) end
    local tex = lf:CreateTexture(nil, "ARTWORK")
    tex:SetAllPoints(lf)
    local model, lip
    local again   -- draws the unit once more (a model forgets it while it is hidden)
    if l.model then
        local ok, m = pcall(CreateFrame, "PlayerModel", nil, lf)
        if ok and m then
            model = m
            local w, h = lf:GetWidth(), lf:GetHeight()
            local box = BOX[l.shape or ""]
            if box then
                model:SetPoint("TOPLEFT", lf, "TOPLEFT", w * box[1], -h * box[2])
                model:SetPoint("BOTTOMRIGHT", lf, "TOPLEFT", w * box[3], -h * box[4])
            else model:SetAllPoints(lf) end
            model:SetFrameLevel(lf:GetFrameLevel() + 1)
            tex:Hide()
            model:HookScript("OnShow", function() if again then again() end end)
            model:HookScript("OnModelLoaded", Aim)
            -- a 3D portrait doesn't fade with the frame it is in: it is told how solid that is
            if model.SetModelAlpha then
                local since, last = 1, nil
                model:HookScript("OnUpdate", function(self, dt)
                    since = since + (dt or 0)
                    if since < 0.1 then return end
                    since = 0
                    local a = lf:GetEffectiveAlpha()
                    if issecretvalue and issecretvalue(a) then return end
                    if a ~= last then last = a self:SetModelAlpha(a) end
                end)
            end
        end
    end
    local maskFile
    if l.shape == "circle" then
        maskFile = "Interface\\CharacterFrame\\TempPortraitAlphaMask"
    elseif (l.shape == "circlesquare" or l.shape == "squircle") and l.mask and S.Style and S.Style.AssetPath then
        maskFile = S.Style.AssetPath(layout, l.mask)
    end
    if maskFile and lf.CreateMaskTexture and tex.AddMaskTexture then
        local ok = pcall(function()
            local mask = lf:CreateMaskTexture()
            mask:SetTexture(maskFile, "CLAMPTOBLACKADDITIVE", "CLAMPTOBLACKADDITIVE")
            mask:SetAllPoints(tex)
            tex:AddMaskTexture(mask)
        end)
        if not ok then S.Debug("Portrait masks are not available; showing a square portrait.") end
    end
    if model and maskFile and lf.CreateMaskTexture then
        lip = CreateFrame("Frame", nil, lf)
        lip:SetAllPoints(lf)
        lip:SetFrameLevel(lf:GetFrameLevel() + 2)
        pcall(function()
            local shade = lip:CreateTexture(nil, "ARTWORK")
            shade:SetPoint("BOTTOMLEFT", lip, "BOTTOMLEFT", 0, 0)
            shade:SetPoint("BOTTOMRIGHT", lip, "BOTTOMRIGHT", 0, 0)
            shade:SetHeight(lf:GetHeight() * 0.34)
            shade:SetColorTexture(1, 1, 1, 1)
            local r, g, b = LIP[1], LIP[2], LIP[3]
            shade:SetGradient("VERTICAL", CreateColor(r, g, b, 1), CreateColor(r, g, b, 0))   -- (from below)
            local cut = lip:CreateMaskTexture()
            cut:SetTexture(maskFile, "CLAMPTOBLACKADDITIVE", "CLAMPTOBLACKADDITIVE")
            cut:SetAllPoints(lf)
            shade:AddMaskTexture(cut)
        end)
        lip:Hide()
    end
    if l.line then
        local holder = CreateFrame("Frame", nil, lf)
        holder:SetAllPoints(lf)
        holder:SetFrameLevel(lf:GetFrameLevel() + 3)
        local line = MakeVector(holder, layout, l.line, "OVERLAY")
        if line then line:SetAllPoints(holder) end
    end
    -- (the target of a target is looked at 4 times a second: drawn again only for somebody else, or it flickers)
    local polled = unit == "targettarget" or unit == "focustarget"
    local who, at
    local shown   -- "model" or "picture"
    local drawing
    local function draw(w)
        if not UnitExists(w.unit) then
            tex:Hide()
            who, shown = nil, nil
            if model then model:Hide() end
            if lip then lip:Hide() end
            return
        end
        local as = model and R.ModelShows(w.unit) and "model" or "picture"
        -- (told when the pictures of the units are loaded: a model only needs it when it came out empty)
        if S.Bindings.event == "PORTRAITS_UPDATED" then
            if as == "model" and shown == "model" and model.GetModelFileID then
                local ok, file = pcall(model.GetModelFileID, model)
                if ok and type(file) ~= "nil" then return end
            end
            who = nil
        end
        if as ~= shown then who = nil end
        if polled then
            local guid = UnitGUID and UnitGUID(w.unit) or "?"
            if issecretvalue and issecretvalue(guid) then guid = "secret" end
            if guid == who and GetTime() - at < (guid == "secret" and 1 or 10) then return end
            who, at = guid, GetTime()
        end
        shown = as
        if as == "model" then
            drawing = true
            tex:Hide()
            model:Show()
            if model.ClearModel then pcall(model.ClearModel, model) end   -- (or the one before stays for a moment)
            model:SetUnit(w.unit)
            Aim(model)
            if lip then lip:Show() end
            drawing = nil
        else
            if model then model:Hide() end
            if lip then lip:Hide() end
            if SetPortraitTexture then
                SetPortraitTexture(tex, w.unit)
                tex:Show()
            end
        end
    end
    if preview then
        if model then pcall(model.SetUnit, model, "player") if lip then lip:Show() end else pcall(SetPortraitTexture, tex, "player") end
        return
    end
    local w = { name = l.name, unit = unit, units = { [unit] = true }, frame = lf, update = draw,
        clear = function() who, shown = nil, nil tex:Hide() if model then model:Hide() end if lip then lip:Hide() end end,
        events = { UNIT_PORTRAIT_UPDATE = true, UNIT_MODEL_CHANGED = true, PORTRAITS_UPDATED = true } }
    if model then
        w.events.UNIT_CONNECTION, w.events.PLAYER_ENTERING_WORLD, w.events.UNIT_PHASE = true, true, true
        again = function() if not drawing then who = nil pcall(draw, w) end end
    end
    S.Bindings.Register(w)
end


-- Builds one layer of this kind. c: { unit, preview, ctx, remap, w, h } (see R.Layer).
R.KINDS["portrait"] = function(lf, layout, l, c)
    local unit, preview, remap = c.unit, c.preview, c.remap
    BuildPortrait(lf, layout, l, remap(l.unit or unit or "player"), preview)
    if not preview then AddToggle(lf, "unitframes.portraits", l) end
end
