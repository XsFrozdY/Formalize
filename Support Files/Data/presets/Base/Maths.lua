floor, abs, sqrt, sin, cos, tan, asin, rad, deg, pi = math.floor, math.abs, math.sqrt, math.sin, math.cos, math.tan,
    math.asin, math.rad, math.deg, math.pi
function hypot(a, b) return sqrt(a * a + b * b) end
function clamp(v, a, b) if v < a then return a elseif v > b then return b end return v end
function round(v) return floor(v + 0.5) end

-- (Shared helpers are globals of this script: Lua 5.1 lets one function see only 60 outer locals.)
host_make_shape = make_shape
