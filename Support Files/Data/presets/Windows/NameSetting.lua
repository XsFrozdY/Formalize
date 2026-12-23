function name_setting(layers)
    for _, L in ipairs(layers) do
        local v = L.props["text.value"] or ""
        if L.props.role == "text" and v:find("{uf%.[a-z0-9]+%.name}") then L.props["text.name"] = "setting" end
    end
    return layers
end
