#include "Ui/Theme.h"
#include "Ui/WindowFrame.h"
#include "Core/Trace.h"

namespace fz {

namespace {
Color H(unsigned rgb) { return Color::Rgb(rgb); }

std::vector<Theme> Make() {
    FZ_TRACE();
    std::vector<Theme> v;
    Theme dark;
    dark.id = "dark"; dark.label = "Dark";
    dark.bg = H(0x10151D); dark.panel = H(0x18202B); dark.panel2 = H(0x1F2936); dark.header = H(0x141B24);
    dark.border = H(0x2E3B4C); dark.text = H(0xD3DCE6); dark.muted = H(0x8695A7);
    dark.accent = H(0x3A86D9); dark.accentHot = H(0x5AA2EE); dark.accentDim = H(0x1F4A78);
    dark.toolbar = H(0x141B24); dark.status = H(0x121821); dark.canvasBg = H(0x080B10); dark.page = H(0x1A2431); dark.grid = H(0x3A4E66);
    dark.bounds = H(0x6F8FB3); dark.boundsText = H(0x8DA3BD); dark.danger = H(0xD9534F); dark.ok = H(0x4CAF6A);
    dark.warn = H(0xE0A33A); dark.selection = H(0x4FA3FF); dark.handle = H(0xFFFFFF);
    v.push_back(dark);

    Theme light = dark;
    light.id = "light"; light.label = "Light";
    light.bg = H(0xE9EDF2); light.panel = H(0xF6F8FA); light.panel2 = H(0xE3E8EE); light.header = H(0xEDF1F5);
    light.border = H(0xC3CCD6); light.text = H(0x1F2A36); light.muted = H(0x66768A);
    light.accent = H(0x2F74C4); light.accentHot = H(0x3D88DD); light.accentDim = H(0xBBD3EE);
    light.toolbar = H(0xEDF1F5); light.status = H(0xE1E6EC); light.canvasBg = H(0xBFC8D3); light.page = H(0xF2F5F8); light.grid = H(0x9AA8B8);
    light.bounds = H(0x3E6EA6); light.boundsText = H(0x3E5A7A); light.selection = H(0x1F6FD1); light.handle = H(0x10151D);
    v.push_back(light);

    Theme vivid = dark;
    vivid.id = "vivid"; vivid.label = "Vivid";
    vivid.accent = H(0x2F8CFF); vivid.accentHot = H(0x5CA8FF); vivid.accentDim = H(0x1A4C99);
    vivid.bounds = H(0x58A6FF); vivid.selection = H(0x7CC4FF);
    v.push_back(vivid);

    Theme muted = dark;
    muted.id = "muted"; muted.label = "Muted";
    muted.accent = H(0x55759A); muted.accentHot = H(0x6A8AAF); muted.accentDim = H(0x2D3F55);
    muted.text = H(0xB9C2CC); muted.bounds = H(0x5D7088);
    v.push_back(muted);

    Theme faded = light;
    faded.id = "faded"; faded.label = "Faded";
    faded.bg = H(0xD5DAE0); faded.panel = H(0xE2E6EB); faded.panel2 = H(0xD0D6DD); faded.text = H(0x3A4652);
    faded.accent = H(0x6D8CAE); faded.accentHot = H(0x7E9CBD); faded.accentDim = H(0xC2CFDD);
    v.push_back(faded);

    Theme custom = dark;
    custom.id = "custom"; custom.label = "Custom";
    v.push_back(custom);
    return v;
}

std::vector<Theme>& All() { static std::vector<Theme> v = Make(); return v; }
size_t g_active = 0;
} // namespace

const Theme& T() { return All()[g_active]; }
const std::vector<Theme>& Themes() { return All(); }

void SetTheme(const std::string& id) {
    FZ_TRACE();
    for (size_t i = 0; i < All().size(); ++i)
        if (All()[i].id == id) { g_active = i; frame::ApplyAll(); return; }
    g_active = 0;
    frame::ApplyAll();
}

void SetCustomAccent(Color c) {
    FZ_TRACE();
    for (auto& t : All())
        if (t.id == "custom") {
            t.accent = c;
            t.accentHot = c.Mix(Color::Rgb(0xFFFFFF), 0.2f);
            t.accentDim = c.Mix(Color::Rgb(0x000000), 0.55f);
            t.selection = t.accentHot;
        }
}

} // namespace fz
