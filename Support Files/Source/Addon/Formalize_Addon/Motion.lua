-- Formalize: reduce motion and performance mode (checklist 4.24). Native: works without any design.
--   motion.reduce  "full" (as designed) | "slow" (animations and effects at 40 % speed) |
--                  "off" (animations hold still, pulsing / flashing / spinning effects off, the
--                  threat glow steady instead of pulsing)
--   perf.mode      lower update rates on weak PCs: bars that update every frame do so 10 times a
--                  second, "4 times a second" bars twice, once-a-second ones every 2 s; animations
--                  draw at 20 frames a second; effects off (as with motion "off")
local S = Formalize
local M = {}
S.Motion = M
local C = S.Config

if C then
    C.Define("motion.reduce", { kind = "choice", default = "full", label = "Animations", section = "general", combat = true,
        choices = { { value = "full", label = "As designed" }, { value = "slow", label = "Slower" }, { value = "off", label = "Off (reduce motion)" } } })
    C.Define("perf.mode", { kind = "bool", default = false, label = "Performance mode (for weaker PCs)", section = "general", combat = true })
end

function M.Perf() return C and C.Get("perf.mode") == true or false end

-- How fast animation time runs: 1, 0.4 or 0 (held still).
function M.Speed()
    local v = C and C.Get("motion.reduce") or "full"
    if v == "off" then return 0 end
    if v == "slow" then return 0.4 end
    return 1
end

-- Whether pulsing / flashing / spinning effects run at all.
function M.Effects() return M.Speed() > 0 and not M.Perf() end

-- Poll intervals in seconds for "frame", "fast", "slow".
function M.Intervals()
    if M.Perf() then return 0.1, 0.5, 2 end
    return 0.03, 0.25, 1
end

-- The least time between two animation frames (seconds).
function M.FrameGap() return M.Perf() and 0.05 or 0 end
