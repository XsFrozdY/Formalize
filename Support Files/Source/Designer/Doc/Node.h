// One item of the Structure tree (checklist 0.8): UI > Window > Widget >
// Component > Effect. Levels say what something is and what it can hold;
// the Stack level (not the tree order) decides what's drawn on top.
#pragma once
#include "Core/Json.h"
#include "Doc/Shape.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fz {

enum class Level { UI = 1, Window = 2, Widget = 3, Component = 4, Effect = 5 };
const char* LevelName(Level l);          // "UI", "Window", ...
const char* LevelKey(Level l);           // "ui", "window", ... (file format)
Level LevelFromKey(const std::string& k, Level fallback);

struct Node {
    std::string id;                      // permanent 8-character ID
    Level level = Level::Component;
    bool action = false;                 // Component: Action (bar) vs Visual
    bool support = false;                // Effect: Support Effect vs Effect
    std::string name;
    bool visible = true;
    bool folded = false;                 // not saved
    int stack = 0;                       // 0 = bottom, higher = on top
    uint64_t lastUsed = 0;               // same Stack level: last used on top
    std::string frameType;               // UI / Window / Widget frame type
    std::map<std::string, std::string> props;   // every other setting, as text
    std::unique_ptr<Shape> shape;        // Components (and Support Effects) only
    std::vector<std::unique_ptr<Node>> children;
    Node* parent = nullptr;
    Json extra = Json::Object();         // unknown keys from the file, saved again

    std::string Prop(const std::string& k, const std::string& def = "") const;
    double PropNum(const std::string& k, double def) const;
    bool PropBool(const std::string& k, bool def) const;
    void PutProp(const std::string& k, const std::string& v);

    // A Blank Action: a place to click with no picture of its own (role "blank"). Only Edit outlines it.
    bool Blank() const { return level == Level::Component && !action && Prop("role") == "blank"; }
    // Buttons and Blank Actions: clicked along the drawn line only, not all over the shape (button.area). Unset: a
    // Blank Action does so when its path is open; a button, as before there was a choice, is clicked all over.
    bool ClicksLine() const;
    static constexpr double kMinClick = 8;   // px: a thinner line is still this wide to click
    double ClickWidth() const { return shape && shape->strokeWidth > kMinClick ? shape->strokeWidth : kMinClick; }

    bool IsContainer() const { return level == Level::UI || level == Level::Window || level == Level::Widget; }
    std::string KindLabel() const;       // "Visual Component", "Support Effect", ...
    int IndexInParent() const;
    bool IsAncestorOf(const Node* n) const;
    int CountDescendants() const;

    Json ToJson() const;
    static std::unique_ptr<Node> FromJson(const Json& j);
    // newIds: every item gets a new ID and what names one of them by its ID follows (a particle's Support Effect);
    // ids: collects old -> new, for copies made together (Follow them afterwards).
    std::unique_ptr<Node> Clone(bool newIds, std::map<std::string, std::string>* ids = nullptr) const;
    void Follow(const std::map<std::string, std::string>& ids);
};

// What a level may hold. Levels may be skipped (decided 2026-12-21): a Widget may
// sit straight in a UI; a Component needs a Widget; an Effect needs a Component.
bool CanHold(Level holder, Level child);
Level ChildLevelOf(Level holder);        // the usual next level down

} // namespace fz
