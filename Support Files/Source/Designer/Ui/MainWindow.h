// The Designer's main window (checklist 1.1): top bar, toolbar, Structure on the
// left, Canvas in the centre with the Timeline under it, Properties on the right
// (full height), status bar. Every section but the canvas can be collapsed and
// floated into its own OS window on any monitor, and docked back.
#pragma once
#include "Ui/Bars.h"
#include "Ui/CanvasPanel.h"
#include "Ui/PropertiesPanel.h"
#include "Ui/StructurePanel.h"
#include "Ui/TimelinePanel.h"
#include <windows.h>

namespace fz {

class MainWindow {
    friend struct SelfTestAccess;
public:
    bool Create(int nCmdShow);
    HWND hwnd() const { return hwnd_; }
    int Run();
    // Shortcuts, from any panel (also floating ones). Returns true when handled.
    bool Shortcut(UINT vk, int mods);

    TopBarPanel top;
    ToolbarPanel toolbar;
    StructurePanel tree;
    CanvasPanel canvas;
    TimelinePanel timeline;
    PropertiesPanel props;
    StatusPanel status;

private:
    static LRESULT CALLBACK Proc(HWND, UINT, WPARAM, LPARAM);
    LRESULT Handle(UINT, WPARAM, LPARAM);
    void Layout();
    void Float(Panel* p);
    void Dock(Panel* p);
    void PanelMoved(Panel* q, POINT cursor);
    void RestoreFloating();
    void ToggleCollapse(Panel* p);
    void SaveLayout();
    void LoadLayout();
    void UpdateTitle();
    void RefreshAll();
    int SplitterAt(POINT client) const;   // 0 none, 1 left, 2 right, 3 timeline
    Panel* Dockable(const std::string& section);
    float S() const { return scale_; }

    HWND hwnd_ = nullptr;
    float scale_ = 1.f;
    double leftW_ = 280, rightW_ = 340, timelineH_ = 180;   // DIPs
    int dragSplit_ = 0;
    POINT dragFrom_{};
    double dragStart_ = 0;
    // layout result in pixels, for splitter hit tests
    RECT leftR_{}, canvasR_{}, rightR_{}, timelineR_{};
};

} // namespace fz
