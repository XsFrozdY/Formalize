// The top bar (Title + subtitle | Toolbar | Help / Options), the toolbar itself
// (Tools | Project | Utilities) and the status bar (checklist 1.1, 1.3-1.5).
#pragma once
#include "Ui/Panel.h"

namespace fz {

class TopBarPanel : public Panel {
public:
    TopBarPanel();
    double toolbarL = 0, toolbarR = 0;      // where the docked toolbar sits (DIPs)
    std::function<void()> onOptions;
    std::function<void()> onStore;
    std::function<bool()> optionsShown;
protected:
    void MouseDown(Vec2 p, int b, int mods) override;
    void Paint(Gfx& g, const Rect& content) override;
};

class ToolbarPanel : public Panel {
public:
    ToolbarPanel();
    double NeededWidth() const;
protected:
    void MouseDown(Vec2 p, int b, int mods) override;
    void Paint(Gfx& g, const Rect& content) override;
private:
    void ShowLoadMenu(const Rect& anchorScreen);
};

class StatusPanel : public Panel {
public:
    StatusPanel();
protected:
    void Paint(Gfx& g, const Rect& content) override;
};

} // namespace fz
