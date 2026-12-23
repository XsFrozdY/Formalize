// The open project: the Structure tree plus document properties
// (resolution, aspect, in-game screen bounds).
#pragma once
#include "Doc/Node.h"
#include <functional>
#include <string>
#include <vector>

namespace fz {

struct ScreenSpec {
    int res = 1080;                  // screen height: 480, 720, 1080, 1440, 1920 and 2560 (upright), 2160, 4320, 8640
    std::string aspect = "16:9";
    int width = 1920, height = 1080;
    void Recalc();                   // width = height x aspect, rounded to even
    std::string Label() const;       // "1920 x 1080  |  In-game screen bounds (1080p, 16:9)"
};

class Document {
public:
    Document();

    std::vector<std::unique_ptr<Node>> roots;
    ScreenSpec screen;
    Json docExtra = Json::Object();  // unknown top-level keys
    std::map<std::string, std::string> docProps;

    void Clear();
    Node* Find(const std::string& id) const;
    void Walk(const std::function<void(Node*)>& fn) const;   // depth first, tree order
    std::vector<std::unique_ptr<Node>>& SiblingsOf(Node* n);

    // Creates an item of `level` inside `holder` (nullptr = top level) at `index` (-1 = end).
    Node* Create(Level level, Node* holder, int index = -1, const std::string& name = "");
    Node* Insert(std::unique_ptr<Node> n, Node* holder, int index = -1);
    std::unique_ptr<Node> Detach(Node* n);
    void Remove(Node* n);
    bool Move(Node* n, Node* newHolder, int index);           // keeps Stack level
    std::string UniqueName(Node* holder, const std::string& base, const Node* except = nullptr) const;
    std::string PathOf(const Node* n) const;                   // "Blade UI > Player Unit Frame > Health Bar"
    Node* WidgetOf(Node* n) const;                             // nearest Widget (or container) holding n
    void Touch(Node* n);                                       // marks as last used (stacking)
    // Lifts items that can't sit where they are to the nearest place that can hold them.
    void Repair();

    // Drawing order: Stack level, then last used, then tree order.
    std::vector<Node*> DrawOrder() const;

    Json ToJson() const;
    bool FromJson(const Json& j, std::string& error);

    uint64_t useCounter = 1;
};

double EffectiveOpacity(const Node* n);   // multiplied down the chain, honours Limit Break
bool EffectivelyVisible(const Node* n);

} // namespace fz
