// How often something is drawn: the paints of the last second, averaged.
#pragma once
#include <deque>

namespace fz {

class FrameMeter {
public:
    static constexpr double kSpan = 1000, kIdle = 400;   // ms: averaged over; still for this long = idle
    void Mark(double ms) {
        if (!at_.empty() && ms - at_.back() > kIdle) at_.clear();   // it starts again: the pause is not part of it
        at_.push_back(ms);
        while (at_.size() > 2 && ms - at_.front() > kSpan) at_.pop_front();
    }
    // Frames a second; below 0 while nothing is being drawn (one paint alone is no rate either).
    double Rate(double now) const {
        if (at_.size() < 4 || now - at_.back() > kIdle || at_.back() - at_.front() < 100) return -1;
        return (double)(at_.size() - 1) * 1000 / (at_.back() - at_.front());
    }

private:
    std::deque<double> at_;
};

} // namespace fz
