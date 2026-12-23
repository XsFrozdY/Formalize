#include "Doc/History.h"
#include "Core/Trace.h"

namespace fz {

static constexpr size_t kMaxSteps = 400;

void History::Reset() {
    FZ_TRACE();
    current_ = doc_.ToJson().Dump(false);
    saved_ = current_;
    undo_.clear();
    redo_.clear();
}

bool History::Commit(const std::string& label) {
    if (hold) return true;
    FZ_TRACE();
    std::string now = doc_.ToJson().Dump(false);
    if (now == current_) return false;
    undo_.push_back({ current_, label });
    if (undo_.size() > kMaxSteps) undo_.erase(undo_.begin());
    current_ = std::move(now);
    redo_.clear();
    return true;
}

void History::Restore(const std::string& state) {
    FZ_TRACE();
    Json j;
    std::string err;
    if (Json::Parse(state, j)) doc_.FromJson(j, err);
}

bool History::Undo() {
    FZ_TRACE();
    if (undo_.empty()) return false;
    redo_.push_back({ current_, undo_.back().label });
    current_ = undo_.back().state;
    undo_.pop_back();
    Restore(current_);
    return true;
}

bool History::Redo() {
    FZ_TRACE();
    if (redo_.empty()) return false;
    undo_.push_back({ current_, redo_.back().label });
    current_ = redo_.back().state;
    redo_.pop_back();
    Restore(current_);
    return true;
}

void History::RollBack() { Restore(current_); }

} // namespace fz
