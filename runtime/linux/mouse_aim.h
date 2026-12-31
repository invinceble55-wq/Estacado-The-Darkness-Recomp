#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Relative mouse counts become a short right-stick deflection. No pointer
// warping and no host events are generated. Guard with the keyboard mutex.
namespace linux_mouse {
class Aim {
 public:
    struct State { int16_t x{}, y{}; bool left{}, right{}; };
    void Reset() { *this = {}; }

    void Move(float dx, float dy, uint64_t now) {
        if (!std::isfinite(dx) || !std::isfinite(dy) || (!dx && !dy)) return;
        if (now - latest_ > kStale) x_ = y_ = 0.;
        latest_ = now;
        x_ = std::clamp(x_ + dx, -1024., 1024.);
        y_ = std::clamp(y_ - dy, -1024., 1024.);
    }
    void Button(bool rightTrigger, bool down) {
        (rightTrigger ? state_.right : state_.left) = down;
    }

    State Read(uint64_t now) {
        // A guest may poll repeatedly in a single simulation step. Preserve
        // the same sample between polls but never replay motion after a stall.
        if (now - latest_ > kStale) {
            x_ = y_ = 0.;
            state_.x = state_.y = 0;
            held_ = false;
        }
        if (held_ && now - start_ < kHold) return state_;
        const double length = std::hypot(x_, y_);
        if (length < .5) {
            state_.x = state_.y = 0;
            held_ = false;
            return state_;
        }
        // Preserve direction through the title's radial gamepad dead zone.
        const double gain = std::min(32767., 9000. + length * 820.) / length;
        state_.x = static_cast<int16_t>(std::lround(gain * x_));
        state_.y = static_cast<int16_t>(std::lround(gain * y_));
        x_ = y_ = 0.;
        held_ = true;
        start_ = now;
        return state_;
    }

 private:
    static constexpr uint64_t kHold = 12, kStale = 50;
    double x_{}, y_{};
    uint64_t start_{}, latest_{};
    bool held_{};
    State state_{};
};
}  // namespace linux_mouse
