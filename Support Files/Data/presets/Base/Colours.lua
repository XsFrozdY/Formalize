---------------------------------------------------------------------- colours (r | g<<8 | b<<16)
function rgb(h)
    h = h:gsub("#", "")
    return tonumber(h:sub(1, 2), 16) + tonumber(h:sub(3, 4), 16) * 256 + tonumber(h:sub(5, 6), 16) * 65536
end
function chan(c) return c % 256, floor(c / 256) % 256, floor(c / 65536) % 256 end
function hexc(c) local r, g, b = chan(c); return ("#%02X%02X%02X"):format(r, g, b) end
function mix(a, b, t)
    local ar, ag, ab = chan(a)
    local br, bg, bb = chan(b)
    return round(ar + (br - ar) * t) + round(ag + (bg - ag) * t) * 256 + round(ab + (bb - ab) * t) * 65536
end
function lighter(c, t) return mix(c, rgb("#FFFFFF"), t or 0.35) end
function darker(c, t) return mix(c, rgb("#000000"), t or 0.45) end

-- flat panels, bright flat bars
INK = rgb("#0C0C0C")
BG, RAISED, WELL, EDGE = rgb("#1E1E1E"), rgb("#2C2C2C"), rgb("#121212"), rgb("#3C3C3C")
GOLD, ENERGY = rgb("#FFD24A"), rgb("#FFE14A")
HEALTH, MANA, XP, CAST = rgb("#4DFF82"), rgb("#4ABBFF"), rgb("#E04AFF"), rgb("#4AFFFF")
-- the bars themselves are deeper than the words beside them: what plays on them stands out
HEALTH_BAR, MANA_BAR, XP_BAR = rgb("#4F9638"), rgb("#2F64B4"), rgb("#8C2FB0")
RESTED, REP, THREAT = rgb("#7048FF"), rgb("#4DFFC8"), rgb("#FF5A4A")
WHITE, SUB, LEVEL, DIM = rgb("#FFFFFF"), rgb("#B4B4B4"), rgb("#FFD24A"), rgb("#8A8A8A")

VISUAL, ACTION = "visual", "action"
STRAIGHT, PREV, NEXT, EXCL, NONEXCL = 0, 1, 2, 3, 4

function num(v)
    local s = ("%.3f"):format(v):gsub("0+$", ""):gsub("%.$", "")
    if s == "-0" or s == "" then return "0" end
    return s
end
