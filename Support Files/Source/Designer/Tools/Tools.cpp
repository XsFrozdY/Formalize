// Tool factory. Element and VFX open their menus from the toolbar; on the canvas
// they behave like Select so the inserted part can be moved straight away.
#include "Tools/Tool.h"
#include "Core/Trace.h"

namespace fz {

std::unique_ptr<Tool> MakeNavigateTool();
std::unique_ptr<Tool> MakeSelectTool();
std::unique_ptr<Tool> MakeDrawTool();
std::unique_ptr<Tool> MakeTextTool();
std::unique_ptr<Tool> MakePathingTool();
std::unique_ptr<Tool> MakeStretchTool();

std::unique_ptr<Tool> MakeTool(ToolId id) {
    FZ_TRACE();
    switch (id) {
    case ToolId::Navigate: return MakeNavigateTool();
    case ToolId::Draw: return MakeDrawTool();
    case ToolId::Text: return MakeTextTool();
    case ToolId::Pathing: return MakePathingTool();
    case ToolId::Stretch: return MakeStretchTool();
    case ToolId::Select:
    case ToolId::Element:
    case ToolId::Vfx:
    default: return MakeSelectTool();
    }
}

} // namespace fz
