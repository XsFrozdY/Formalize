function actionbar_layer(name, x0, y0, x1, y1, bar_id, buttons, rows, S)
    return flat(name, S and S:box(x0, y0, x1, y1) or rect(x0, y0, x1, y1), rgb("#2C2C2C"),
        { role = "actionbar", ["actionbar.bar"] = tostring(bar_id), ["actionbar.buttons"] = tostring(buttons or 12), ["actionbar.rows"] = tostring(rows or 1) }, EDGE)
end
