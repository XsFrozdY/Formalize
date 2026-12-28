// "Structure" (checklist 1.6): the tree of UIs, Windows, Widgets, Components and
// Effects. Eye, fold arrow with a count, Stack level, drag and drop, rename, and
// New / Remove buttons at the bottom.
#pragma once
#include "Ui/Panel.h"
#include "Doc/Node.h"
#include <string>
#include <vector>

namespace fz {

class StructurePanel : public Panel {
    friend struct SelfTestAccess;
public:
    StructurePanel();
    void ShowNewMenu(const Rect& anchorScreen);
    void MakeNew(const std::string& pick);   // what the menu does with its choice: "widget", "component.blank", ...

protected:
    void Paint(Gfx& g, const Rect& content) override;
    bool Locked() const override;
    void MouseDown(Vec2 p, int b, int mods) override;
    void MouseUp(Vec2 p, int b, int mods) override;
    void MouseMove(Vec2 p, int mods) override;
    void MouseWheel(Vec2 p, int delta, int mods) override;
    void DoubleClick(Vec2 p, int mods) override;
    bool Key(UINT vk, int mods, bool down) override;
    HCURSOR Cursor(Vec2 p) override;

private:
    struct Row { Node* node; int depth; Rect r; };
    enum class Drop { None, Before, Inside, After, Top };

    void BuildRows();
    Rect ListRect() const;
    int RowAt(Vec2 p) const;
    void Rename(Node* n);
    void ScrollTo(int row);
    void DropTarget(Vec2 p, Node*& holder, int& index, Drop& kind, int& row) const;
    void ContextMenu(Node* n, Vec2 p);

    std::vector<Row> rows_;
    double scroll_ = 0;
    double rowH_ = 24;
    std::string lastPrimary_;
    // dragging
    bool pressing_ = false, dragging_ = false, scrollDrag_ = false;
    Vec2 pressAt_{};
    std::string pressId_;
    Vec2 mouse_{};
};

} // namespace fz
