function pic(nodes, unit, kind)
    local P = { role = "portrait", ["portrait.unit"] = unit }
    if kind then P["shape.kind"] = kind end
    return shape("Portrait", nodes, rgb("#366E91"), BG, 0, VISUAL, P)
end
