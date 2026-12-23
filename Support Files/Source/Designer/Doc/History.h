// Undo / redo by whole-document snapshots. Every gesture is one step, and the
// last committed state is also the "last good state" the claw-back returns to
// when an action fails (checklist 0.7).
#pragma once
#include "Doc/Document.h"
#include <string>
#include <vector>

namespace fz {

class History {
public:
    explicit History(Document& d) : doc_(d) {}
    void Reset();                               // current state becomes the base
    bool Commit(const std::string& label);      // true when something changed
    bool Undo();
    bool Redo();
    void RollBack();                            // back to the last committed state
    bool CanUndo() const { return !undo_.empty(); }
    bool CanRedo() const { return !redo_.empty(); }
    std::string UndoLabel() const { return undo_.empty() ? "" : undo_.back().label; }
    std::string RedoLabel() const { return redo_.empty() ? "" : redo_.back().label; }
    bool Dirty() const { return current_ != saved_; }
    void MarkSaved() { saved_ = current_; }
    const std::string& Current() const { return current_; }

    bool hold = false;                          // no steps for now (Ui/UiMaker.h: thousands of actions, never undone)

private:
    struct Step { std::string state, label; };
    void Restore(const std::string& state);
    Document& doc_;
    std::string current_, saved_;
    std::vector<Step> undo_, redo_;
};

} // namespace fz
