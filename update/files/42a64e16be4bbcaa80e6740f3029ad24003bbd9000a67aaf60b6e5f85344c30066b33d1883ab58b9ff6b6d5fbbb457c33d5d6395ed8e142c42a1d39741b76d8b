-- the slanted panel Facet and Crest share: x(base, y) follows the slant
function slanted_panel(S, unit, W, H, portrait_w)
    local s = H * 0.26
    local function x(base, y) return base - s * y / H end
    local L = { flat("Backdrop", poly({ s, 0 }, { W, 0 }, { W - s, H }, { 0, H }), BG, nil, EDGE, 0.96) }
    local m = math.max(3, H * 0.035)
    L[2] = pic(poly({ x(s + m, m), m }, { x(s + m + portrait_w, m), m }, { x(s + m + portrait_w, H - m), H - m }, { x(s + m, H - m), H - m }), unit)
    return L, x, s, m
end
