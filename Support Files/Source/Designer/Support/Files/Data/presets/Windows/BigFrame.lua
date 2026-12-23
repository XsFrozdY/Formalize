-- the player's or the target's frame at its own size
function big_frame(S, unit, x, y)
    return moved(S:frame(unit, 300, 100, unit == "player" and { xp = true } or { elite = true, flip = true }), x, y)
end
