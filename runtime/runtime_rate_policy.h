#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// Frame-rate faults of the title that only show above its 30 FPS. Both hooks
// live in runtime_rate_hooks.cpp; this header is the arithmetic, unit tested.

constexpr double kRuntimeTitleStep = 1.0 / 30.0;

// --- Moving floors -----------------------------------------------------------
//
// The client re-runs Jackie's movement from the newest server state in every
// rendered frame. When a server state arrives, the title keeps the difference
// between what it had predicted and what the server says (821C9E10: client data
// +900 step, +904..912 vector) and fades it out over that one step, for the
// view, the body and the weapon. On a lift that difference is the lift's whole
// step, so the fade IS the smooth ride. It only gets recorded when one of the
// predicted states ends exactly at the server's last consumed command. The
// original runs one frame per step, where that always holds; with several
// frames per step it often does not while walking (the prediction also moves
// onto the floor's next position part-way through a step), and the view then
// jumps by a full lift step in one frame.
//
// So while the title keeps correcting along an axis, that axis is followed by
// a constant-velocity tracker instead, never further from the title's own
// position than the size of those corrections. With no moving floor there are
// no corrections and nothing changes.
class RuntimeFloorAxis {
public:
    static constexpr uint32_t kHistory = 8;        // steps looked at
    static constexpr uint32_t kNeeded = 3;         // corrected steps among them
    static constexpr double kMinCorrection = 0.02; // units; below: rounding
    static constexpr double kMaxCorrection = 4.0;  // units; above: not a floor
    static constexpr double kLimitScale = 1.6;
    static constexpr double kRelease = 0.03;       // units per step
    static constexpr double kTime = 4.0;           // steps

    void Reset() noexcept { *this = {}; }

    void NoteCorrection(uint32_t step, double size) noexcept {
        size = std::fabs(size);
        if (!(size > kMinCorrection && size <= kMaxCorrection)) return;
        const uint32_t at = step % kHistory;
        size_[at] = size;
        step_[at] = step;
    }

    // `target`: the position the title would show; `now` in steps. Returns
    // the position to show.
    double Update(uint32_t step, double now, double target) noexcept {
        // The title predicts more than once in a frame, now and then with the
        // new step but the last frame's fraction (time then runs back): redo
        // the last update instead of adding to it.
        if (state_.started && now <= state_.now && now >= before_.now && before_.started)
            state_ = before_;
        before_ = state_;
        double elapsed = state_.started ? now - state_.now : 0.0;
        if (elapsed < 0.0 || elapsed > 4.0) {
            Reset();
            elapsed = 0.0;
        }
        state_.now = now;
        const double limit = Wanted(step);
        state_.limit = state_.started ? std::max({limit, state_.limit - kRelease * elapsed, 0.0})
                                      : limit;
        if (!state_.started || state_.limit == 0.0) {
            state_.started = true;
            state_.velocity = 0.0;
            return state_.shown = target;
        }
        if (elapsed > 0.0) {
            const double decay = std::exp(-elapsed / kTime);
            const double predicted = state_.shown + state_.velocity * elapsed;
            const double error = std::clamp(target - predicted, -state_.limit, state_.limit);
            state_.shown = predicted + (1.0 - decay * decay) * error;
            state_.velocity += (1.0 - decay) * (1.0 - decay) * error / elapsed;
        }
        return state_.shown = std::clamp(state_.shown, target - state_.limit, target + state_.limit);
    }

    bool active() const noexcept { return state_.limit > 0.0; }

private:
    double Wanted(uint32_t step) const noexcept {
        uint32_t count = 0;
        double largest = 0.0;
        for (uint32_t i = 0; i < kHistory; ++i) {
            if (size_[i] == 0.0 || step - step_[i] >= kHistory) continue;
            ++count;
            largest = std::max(largest, size_[i]);
        }
        return count >= kNeeded ? largest * kLimitScale : 0.0;
    }

    double size_[kHistory]{};
    uint32_t step_[kHistory]{};
    struct State {
        double now = 0.0, shown = 0.0, velocity = 0.0, limit = 0.0;
        bool started = false;
    };
    State state_, before_;
};

// The title's own fade of a correction (821DC6F8 / 821570E8 / 82165D20).
inline double RuntimeCorrectionWeight(uint32_t step, uint32_t corrected_step,
                                      double fraction) noexcept {
    return 1.0 - std::clamp(double(int32_t(step - corrected_step)) + fraction, 0.0, 1.0);
}

// The title writes a few waits as a bare number of world steps ("this step +
// 100"), which last as long as intended only at 30 steps a second. Returns the
// deadline that keeps the length; a deadline that is not such a wait started
// in this step stays as it is.
inline uint32_t RuntimeScaledDeadline(uint32_t deadline, uint32_t step, uint32_t waitSteps,
                                      float rate) {
    if (deadline != step + waitSteps || !(rate > 30.0f)) return deadline;
    return step + uint32_t(float(waitSteps) * rate / 30.0f + 0.5f);
}

// --- Cloth -------------------------------------------------------------------
//
// Both callers of the cloth step (821D21C0 for characters, 82437C30) measure
// the time since the last frame, then step the cloth by a constant 1/30 s
// whenever it is above 1 ms. At 144 FPS coats and hair therefore run 4.8 times
// too fast. The solver (8222ED88) takes any step, but one call moves each point
// by its last displacement less a damping share, minus gravity:
//   x' = (2 - d) x - (1 - d) x_previous - g * 43200 * h^3,   h = dt / substeps
// so with the real frame time d and g are scaled to keep the same motion per
// second.
struct RuntimeClothScale {
    float gravity = 1.0f;  // factor
    float damping = 0.0f;  // value
};

inline uint32_t RuntimeClothSubsteps(float substeps_per_second, float dt) noexcept {
    return uint32_t(std::max(1, int32_t(substeps_per_second * dt)));
}

inline RuntimeClothScale RuntimeClothScaleFor(float dt, float substeps_per_second,
                                              float damping) noexcept {
    const double share = double(dt) / kRuntimeTitleStep;
    const double title_h = kRuntimeTitleStep /
        RuntimeClothSubsteps(substeps_per_second, float(kRuntimeTitleStep));
    const double h = double(dt) / RuntimeClothSubsteps(substeps_per_second, dt);
    const double ratio = title_h / h;
    if (!(damping > 0.0f && damping < 1.0f))
        return {float(ratio * ratio * ratio * share * share), damping};
    // Same decay per second, and the same final falling speed.
    const double scaled = 1.0 - std::pow(1.0 - double(damping), share);
    return {float(ratio * ratio * ratio * share * scaled / double(damping)), float(scaled)};
}

// Steps shorter than this wait for the next frame, as in the title.
constexpr double kRuntimeClothMinStep = 0.001;

// Step for a cloth last advanced `elapsed` seconds ago: 0 = wait.
inline float RuntimeClothStep(double elapsed) noexcept {
    if (!(elapsed >= 0.0) || elapsed >= kRuntimeTitleStep * 0.97) return float(kRuntimeTitleStep);
    return elapsed > kRuntimeClothMinStep ? float(elapsed) : 0.0f;
}
