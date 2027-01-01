#pragma once

#include <array>
#include <atomic>
#include <cstdint>

// Keep a held Resume or Back button from activating the underlying menu.
// A fresh press once released is always delivered, including between polls.
struct RuntimeOverlayRelease {
    std::atomic<uint16_t> held{};
    uint16_t Filter(uint16_t buttons, bool open) {
        if (open) {
            held.store(buttons, std::memory_order_relaxed);
            return 0;
        }
        if (!held.load(std::memory_order_relaxed)) return buttons;
        return uint16_t(buttons & ~held.fetch_and(buttons, std::memory_order_relaxed));
    }
};

// Back + Start together opens the in-game settings overlay (#7; the GPU
// plugin polls XInput for the chord itself). The title must see neither
// button of the chord, also when one lands a little before the other: a fresh
// lone Back or Start press is held back for kWindowMs while the other may
// still arrive. A chord hides both until both are released. A lone press
// reaches the title once the window has passed; a tap released inside the
// window is shown for kTapHoldMs from its release, so the title still sees
// it. Other buttons pass unchanged. One filter per controller user; not
// thread-safe (the caller serializes).
template<uint16_t First, uint16_t Second, uint64_t WindowMs>
class RuntimePairFilter {
public:
    static constexpr uint16_t kStart = Second;
    static constexpr uint16_t kBack = First;
    static constexpr uint16_t kChord = kBack | kStart;
    static constexpr uint64_t kWindowMs = WindowMs;
    static constexpr uint64_t kTapHoldMs = 60;

    uint16_t Filter(uint16_t buttons, uint64_t nowMs) {
        const uint16_t held = buttons & kChord;
        const uint16_t others = buttons & uint16_t(~kChord);
        if (chord_) {
            if (!held) chord_ = false;
            return others;
        }
        if (held == kChord) {
            chord_ = true;
            ++chords_;
            buttons_ = {};
            return others;
        }
        uint16_t shown = 0;
        for (size_t index = 0; index < buttons_.size(); ++index) {
            const uint16_t bit = index == 0 ? kBack : kStart;
            Button& button = buttons_[index];
            const bool down = (held & bit) != 0;
            switch (button.state) {
            case State::kIdle:
                if (down) button = {State::kPending, nowMs};
                break;
            case State::kPending:
                if (!down) {
                    button = {State::kTap, nowMs};
                } else if (nowMs - button.sinceMs >= kWindowMs) {
                    button.state = State::kPassing;
                }
                break;
            case State::kPassing:
                if (!down) button = {};
                break;
            case State::kTap:
                if (down) {
                    button = {State::kPending, nowMs};  // a new press: released first
                } else if (nowMs - button.sinceMs >= kTapHoldMs) {
                    button = {};
                }
                break;
            }
            if (button.state == State::kPassing || button.state == State::kTap) shown |= bit;
        }
        return others | shown;
    }

    bool InChord() const { return chord_; }
    uint64_t Chords() const { return chords_; }

private:
    enum class State : uint8_t { kIdle, kPending, kPassing, kTap };
    struct Button {
        State state = State::kIdle;
        uint64_t sinceMs = 0;
    };
    std::array<Button, 2> buttons_{};  // Back, Start
    bool chord_ = false;
    uint64_t chords_ = 0;
};

using RuntimeOverlayChordFilter = RuntimePairFilter<0x0020,0x0010,100>;
using RuntimePhotoChordFilter = RuntimePairFilter<0x0040,0x0080,65>;
