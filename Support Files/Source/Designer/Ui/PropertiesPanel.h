// The right panel "Options / Properties" (checklist 1.1, 1.5, 1.7-1.9): the
// settings of whatever is selected, or the program options, with a short
// explanation at the bottom.
#pragma once
#include "Ui/Panel.h"
#include "Ui/PropRows.h"
#include "Doc/Node.h"
#include <map>
#include <functional>
#include <string>

namespace fz {

// Quick type (1.9): fills an empty Widget or Window from a template ("Player Frame", "Settings Window",
// "Chat Widget", "Custom"); a Window gets a Widget to hold it. One undo removes it.
void ApplyQuickType(const std::string& nodeId, const std::string& type);

class PropertiesPanel : public Panel {
    friend struct SelfTestAccess;
public:
    PropertiesPanel();
    bool showOptions = false;
    void ShowSelected();                            // the Options make room (what was being typed there is kept)
    // Where a setting's row stands now (false: it isn't shown), and scrolling to it: for the tutorial.
    bool RowRect(const std::string& key, Rect& r) const;
    void Reveal(const std::string& key) { reveal_ = key; Invalidate(); }

    // Reads and writes a property of a node; "@..." keys are built-in fields.
    static std::string Get(const Node* n, const std::string& key);
    static void Set(Node* n, const std::string& key, const std::string& value);
    static bool When(const Node* n, const std::string& cond);
    static std::string Role(const Node* n);
    // "Make shape": gives the Component that kind of outline.
    static bool MakeKind(Node* n, const std::string& kind);
    // One of the shape list's own settings ("shape.radius", ...): rebuilds the outline, keeping the box.
    static void ShapeSetting(Node* n, const std::string& kind, const std::string& key, double value);

protected:
    void Paint(Gfx& g, const Rect& content) override;
    bool Locked() const override;
    void MouseWheel(Vec2 p, int delta, int mods) override;
    void HeaderExtras(Gfx& g, Rect& r) override;
    bool Key(UINT vk, int mods, bool down) override;

private:
    double DrawRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& area);
    // one setting each, in Ui/Rows/<Name>Row.cpp
    double HeadingRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double CheckRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double NumberRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double ChoiceRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double CatalogRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double TextRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double MultiTextRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double CodeRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double ColorRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double ChannelRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double EffectKindRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double RoleRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double QuickTypeRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double AnchorToRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double TextShowsRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double TextAddRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double ShapeKindRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double StrokeWidthRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double GradientStopsRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double CopyShapeRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double GeneratorsRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double PointsRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double EffectSettingsRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double LayoutsRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double LogicRow(Gfx& g, const PropRow& row, Node* n, double y, const Rect& a);
    double DrawOption(Gfx& g, const PropRow& row, double y, const Rect& area);
    // A number of a node with its keyframe diamond. channel "": it can't be animated.
    void ChannelField(Gfx& g, const Rect& r, const std::wstring& label, const std::string& nodeId, const std::string& channel, double value,
                    double lo, double hi, double step, const std::wstring& unit, std::function<void(Node*, double)> set, const std::wstring& tip, bool knob = false);
    void Commit(Node* n, const std::string& key, const std::string& value, bool final = true);
    void ChoiceMenu(Node* n, const std::string& key, const std::string& spec, const Rect& screen);
    std::wstring Explanation(const Node* n) const;

    std::map<std::string, Rect> rows_;
    Rect rowsArea_;
    std::string reveal_, keyFor_;   // keyFor_: the shortcut that waits for its new key
    double scroll_ = 0;
    double contentH_ = 0;
};

} // namespace fz
