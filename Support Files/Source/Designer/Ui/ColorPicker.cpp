#include "Ui/ColorPicker.h"
#include "Core/Trace.h"
#include "Core/Settings.h"
#include <commdlg.h>

namespace fz {

bool PickColor(HWND owner, Color start, Color& out) {
    FZ_TRACE();
    if (g_colorTestOn) { g_colorTestOn = false; out = g_colorTestPick; return true; }
    static COLORREF custom[16] = {};
    static bool loaded = false;
    if (!loaded) {
        const Json& j = settings::Root().Get("customColors");
        for (size_t i = 0; i < 16 && i < j.size(); ++i) custom[i] = (COLORREF)j[i].AsNumber(0);
        loaded = true;
    }
    CHOOSECOLORW cc{ sizeof cc };
    cc.hwndOwner = owner;
    cc.rgbResult = RGB((int)(start.r * 255 + 0.5f), (int)(start.g * 255 + 0.5f), (int)(start.b * 255 + 0.5f));
    cc.lpCustColors = custom;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&cc)) return false;
    out = Color{ GetRValue(cc.rgbResult) / 255.f, GetGValue(cc.rgbResult) / 255.f, GetBValue(cc.rgbResult) / 255.f, start.a };
    Json arr = Json::Array();
    for (auto c : custom) arr.Push(Json((double)c));
    settings::Set("customColors", arr);
    return true;
}

} // namespace fz
