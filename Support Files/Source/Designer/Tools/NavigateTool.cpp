// Navigate: drag to move the canvas (the canvas does the panning), wheel zooms.
#include "Tools/Tool.h"

namespace fz {

class NavigateTool : public Tool {
public:
    CursorKind Cursor(CanvasPanel&, const ToolInput&) override { return CursorKind::Pan; }
    std::wstring Hint() override { return L"Navigate: drag to move the canvas, roll the wheel to zoom. Nothing in the design changes."; }
};

std::unique_ptr<Tool> MakeNavigateTool() { return std::make_unique<NavigateTool>(); }

} // namespace fz
