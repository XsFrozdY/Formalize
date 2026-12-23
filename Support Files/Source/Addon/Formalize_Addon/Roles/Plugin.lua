-- Formalize: plugin (a role; see Extras.lua).
local S = Formalize
local X = S.Extras

-- "Addon plugin part": a part an addon plugin (.fapi) draws (Plugin.LayerKind, Sandbox.lua);
-- opts.kind names it. Until that plugin is there, only the design's own picture shows.
X.Define("plugin", {
    build = function(e)
        if S.Sandbox and S.Sandbox.BuildPluginPart then S.Sandbox.BuildPluginPart(e) end
    end,
})
