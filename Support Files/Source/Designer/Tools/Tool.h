// Canvas tools (checklist 1.3). Each tool is its own file; the canvas forwards
// input in world (design pixel) coordinates.
#pragma once
#include "App.h"
#include "Render/Gfx.h"
#include "Ui/Cursors.h"
#include <memory>
#include <string>

namespace fz {

class CanvasPanel;

struct ToolInput {
    Vec2 world;        // design px, snapped where the tool asks for it
    Vec2 raw;          // design px, never snapped
    Vec2 screen;       // canvas DIPs
    int button = 0;    // 0 left, 1 right, 2 middle
    int mods = 0;
};

class Tool {
public:
    virtual ~Tool() = default;
    virtual void Activate() {}
    virtual void Deactivate() {}
    virtual void Down(CanvasPanel&, const ToolInput&) {}
    virtual void Move(CanvasPanel&, const ToolInput&) {}
    virtual void Up(CanvasPanel&, const ToolInput&) {}
    virtual void DoubleClick(CanvasPanel&, const ToolInput&) {}
    virtual bool Key(CanvasPanel&, UINT /*vk*/, int /*mods*/, bool /*down*/) { return false; }
    virtual void DrawOverlay(CanvasPanel&, Gfx&) {}
    virtual CursorKind Cursor(CanvasPanel&, const ToolInput&) { return CursorKind::Arrow; }
    virtual std::wstring Hint() { return L""; }
    virtual std::wstring PointerLabel() { return L""; }   // small label next to the pointer
    virtual bool Undo() { return false; }                 // Ctrl+Z handled inside the tool
    virtual bool Busy() const { return false; }           // a gesture is in progress
};

std::unique_ptr<Tool> MakeTool(ToolId id);

} // namespace fz
