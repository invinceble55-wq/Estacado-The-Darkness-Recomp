#include "../../runtime/runtime_rate_policy.h"

#include <cstdio>

#define CHECK(value) do { if (!(value)) { std::printf("FAIL line %d: %s\n", __LINE__, #value); ++failures; } } while (0)

namespace {
int failures = 0;

// A lift moving 0.68 units a step, 5 frames a step. `irregular` shows the
// position the title produces while walking: some steps are applied early.
struct Ride { double largest = 0.0, lag = 0.0; };
Ride RideLift(bool irregular, bool smoothed) {
    RuntimeFloorAxis axis;
    Ride ride;
    double last = 0.0;
    for (uint32_t frame = 0; frame < 1000; ++frame) {
        const uint32_t step = frame / 5;
        const double now = frame / 5.0, floor = now * 0.68;
        if (frame % 5 == 0 && !(irregular && step % 3 == 1)) axis.NoteCorrection(step, -0.68);
        double target = floor;
        if (irregular && step % 3 == 1) target = (step + 1) * 0.68;
        // Every step also gets a stale call: new step, last frame's fraction.
        if (smoothed && frame % 5 == 0 && frame) axis.Update(step, step + 0.8, target);
        const double shown = smoothed ? axis.Update(step, now, target) : target;
        if (frame > 100) {
            ride.largest = std::max(ride.largest, std::fabs(shown - last - 0.136));
            ride.lag = std::max(ride.lag, std::fabs(shown - floor));
        }
        last = shown;
    }
    return ride;
}

// The solver's motion: displacement of a free point after `seconds`.
double Fall(double dt, float gravity, float damping, float rate, bool scaled, double seconds) {
    float g = gravity, d = damping;
    if (scaled) {
        const RuntimeClothScale scale = RuntimeClothScaleFor(float(dt), rate, damping);
        g *= scale.gravity;
        d = scale.damping;
    }
    const double h = dt / RuntimeClothSubsteps(rate, float(dt));
    double x = 0.0, previous = 0.0;
    for (int i = 0, n = int(std::lround(seconds / dt)); i < n; ++i) {
        const double next = (2.0 - d) * x - (1.0 - d) * previous + g * 43200.0 * h * h * h;
        previous = x;
        x = next;
    }
    return x;
}
}  // namespace

int main() {
    // Ordinary movement passes through untouched, bit for bit.
    RuntimeFloorAxis still;
    for (uint32_t i = 0; i < 100; ++i) {
        const double target = std::sin(i * 0.7) * 30.0;
        CHECK(still.Update(i / 4, i / 4.0, target) == target);
        CHECK(!still.active());
    }
    // One mispredicted bump, rounding noise and a teleport are not a floor.
    still.NoteCorrection(25, 1.0);
    for (uint32_t i = 25; i < 30; ++i) {
        still.NoteCorrection(i, 0.003);
        still.NoteCorrection(i, 500.0);
    }
    CHECK(still.Update(30, 30.0, 7.0) == 7.0);

    CHECK(RideLift(true, false).largest > 0.5);
    CHECK(RideLift(true, true).largest < 0.12);
    CHECK(RideLift(true, true).lag < 1.1);
    CHECK(RideLift(false, true).largest < 0.01);

    // Never further from the title's position than the floor's steps allow,
    // and the hold ends without a jump after the ride.
    RuntimeFloorAxis jump;
    for (uint32_t s = 0; s < 8; ++s) { jump.NoteCorrection(s, 0.5); jump.Update(s, s, 0.5 * s); }
    CHECK(jump.active());
    CHECK(std::fabs(jump.Update(8, 8.0, 60.0) - 60.0) <= 0.5 * 1.6 + 1e-9);
    double last = jump.Update(8, 8.0, 60.0);
    for (uint32_t i = 1; i < 400; ++i) {
        const double shown = jump.Update(8 + i / 5, 8.0 + i / 5.0, 60.0);
        CHECK(std::fabs(shown - last) < 0.2);
        last = shown;
    }
    CHECK(!jump.active() && last == 60.0);

    CHECK(RuntimeCorrectionWeight(10, 10, 0.25) == 0.75);
    CHECK(RuntimeCorrectionWeight(11, 10, 0.0) == 0.0);
    CHECK(RuntimeCorrectionWeight(10, 11, 0.6) == 1.0);

    // At the title's own step nothing is scaled.
    const RuntimeClothScale same = RuntimeClothScaleFor(1.0f / 30.0f, 60.0f, 0.1f);
    CHECK(std::fabs(same.gravity - 1.0f) < 1e-4f && std::fabs(same.damping - 0.1f) < 1e-5f);
    // Same fall after one second at 30, 60, 144 and 240 FPS.
    for (float rate : {30.0f, 60.0f, 90.0f}) {
        const double title = Fall(1.0 / 30, 0.001f, 0.08f, rate, false, 1.0);
        for (double fps : {60.0, 144.0, 240.0}) {
            const double now = Fall(1.0 / fps, 0.001f, 0.08f, rate, true, 1.0);
            CHECK(std::fabs(now / title - 1.0) < 0.05);
            // Left unscaled, the same fall is far off.
            CHECK(std::fabs(Fall(1.0 / fps, 0.001f, 0.08f, rate, false, 1.0) / title - 1.0) > 0.2);
        }
    }
    CHECK(RuntimeClothStep(0.0005) == 0.0f);
    CHECK(RuntimeClothStep(0.007) == 0.007f);
    CHECK(RuntimeClothStep(0.0333) == float(kRuntimeTitleStep));
    CHECK(RuntimeClothStep(5.0) == float(kRuntimeTitleStep));
    CHECK(RuntimeClothStep(-1.0) == float(kRuntimeTitleStep));

    // A wait of 100 steps lasts 3.33 s at every simulation rate.
    CHECK(RuntimeScaledDeadline(1100, 1000, 100, 30.0f) == 1100);
    CHECK(RuntimeScaledDeadline(1100, 1000, 100, 60.0f) == 1200);
    CHECK(RuntimeScaledDeadline(1100, 1000, 100, 120.0f) == 1400);
    // Already scaled or not started in this step: unchanged.
    CHECK(RuntimeScaledDeadline(1200, 1000, 100, 60.0f) == 1200);
    CHECK(RuntimeScaledDeadline(1100, 1001, 100, 60.0f) == 1100);
    CHECK(RuntimeScaledDeadline(0xFFFFFFFFu, 1000, 100, 60.0f) == 0xFFFFFFFFu);

    if (!failures) std::puts("runtime_rate_policy: ok");
    return failures ? 1 : 0;
}
