// Moving floors and cloth above 30 FPS (runtime_rate_policy.h): the hooks into
// the title. DARKNESS_FLOOR_SMOOTHING=0 / DARKNESS_CLOTH_FRAME_STEP=0 restore
// the title's own behaviour; DARKNESS_RATE_TRACE=1 logs a line per second.

#include "runtime_rate_policy.h"
#include "runtime_simulation_rate.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <unordered_map>

#include "runtime_function_trace.h"
#include "runtime_memory_access.h"
#include "ppc_recomp_shared.h"

extern "C" PPC_FUNC(__imp__sub_8211B688);
extern "C" PPC_FUNC(__imp__sub_8211B788);
extern "C" PPC_FUNC(__imp__sub_821C9E10);
extern "C" PPC_FUNC(__imp__sub_824377A8);
extern "C" PPC_FUNC(__imp__sub_82437C30);
extern "C" PPC_FUNC(__imp__sub_8222ED88);
extern "C" PPC_FUNC(__imp__sub_8242F490);
extern "C" PPC_FUNC(__imp__sub_82318DA0);
extern "C" PPC_FUNC(__imp__sub_82318E58);
extern "C" PPC_FUNC(__imp__sub_821E9E20);

namespace {

bool Enabled(const char* name) noexcept {
    const char* value = std::getenv(name);
    return !(value && value[0] == '0' && !value[1]);
}

bool Trace() noexcept {
    static const bool on = [] {
        const char* value = std::getenv("DARKNESS_RATE_TRACE");
        return value && value[0] == '1';
    }();
    return on;
}

float LoadF32(uint8_t* base, uint32_t address) noexcept {
    PPCRegister value;
    value.u32 = PPC_LOAD_U32(address);
    return value.f32;
}

void StoreF32(uint8_t* base, uint32_t address, float number) noexcept {
    PPCRegister value;
    value.f32 = number;
    PPC_STORE_U32(address, value.u32);
}

// Client data: the correction the view, body and weapon add to the position.
constexpr uint32_t kCorrectionStep = 900, kCorrectionVector = 904;
constexpr uint32_t kEntityData = 396, kEntityPosition = 128;
constexpr uint32_t kClientStep = 408, kClientFraction = 464;

struct FloorState {
    uint32_t data = 0;
    uint32_t step = 0;       // the title's own correction
    float vector[3]{};
    bool ours = false;       // the client data holds our offset, not the title's
    bool traced = false;
    RuntimeFloorAxis axis[3];
};
std::mutex g_floor_mutex;
FloorState g_floor;

void UpdateFloor(uint8_t* base, uint32_t data, uint32_t position, uint32_t step,
                 float fraction) noexcept {
    std::lock_guard<std::mutex> lock(g_floor_mutex);
    FloorState& state = g_floor;
    if (state.data != data) return;  // nothing corrected yet
    const double weight = RuntimeCorrectionWeight(step, state.step, fraction);
    float offset[3];
    bool active = false;
    for (uint32_t i = 0; i < 3; ++i) {
        const double raw = LoadF32(base, position + i * 4);
        const double target = raw + state.vector[i] * weight;
        offset[i] = float(state.axis[i].Update(step, double(step) + fraction, target) - raw);
        active |= state.axis[i].active();
    }
    if (active) {
        // A correction dated to the next step has full weight all through this one.
        PPC_STORE_U32(data + kCorrectionStep, step + 1);
        for (uint32_t i = 0; i < 3; ++i) StoreF32(base, data + kCorrectionVector + i * 4, offset[i]);
    } else if (state.ours) {
        PPC_STORE_U32(data + kCorrectionStep, state.step);
        for (uint32_t i = 0; i < 3; ++i)
            StoreF32(base, data + kCorrectionVector + i * 4, state.vector[i]);
    }
    if (Trace() && active != state.traced)
        std::fprintf(stderr, "RUNTIME_FLOOR_SMOOTHING active=%d step=%u\n", active ? 1 : 0, step);
    state.traced = active;
    state.ours = active;
}

// Elapsed time of the running 82437C30 call; that caller has no clock of its own.
thread_local double t_cloth_elapsed = -1.0;
std::mutex g_cloth_mutex;
std::unordered_map<uint32_t, double> g_cloth_times;

void TraceCloth(float dt) noexcept {
    static thread_local uint32_t calls = 0, steps = 0;
    static thread_local double total = 0.0;
    ++calls;
    if (dt > 0.0f) ++steps;
    total += dt;
    if (calls >= 1000) {
        std::fprintf(stderr, "RUNTIME_CLOTH calls=%u steps=%u mean_step_ms=%.3f\n", calls, steps,
                     steps ? total / steps * 1000.0 : 0.0);
        calls = steps = 0;
        total = 0.0;
    }
}

}  // namespace

// A server state replaced a predicted one: r3 client data, r4 client.
PPC_FUNC(sub_821C9E10) {
    const uint32_t data = ctx.r3.u32;
    __imp__sub_821C9E10(ctx, base);
    std::lock_guard<std::mutex> lock(g_floor_mutex);
    if (g_floor.data != data) {
        g_floor = {};
        g_floor.data = data;
    }
    g_floor.step = PPC_LOAD_U32(data + kCorrectionStep);
    for (uint32_t i = 0; i < 3; ++i) {
        g_floor.vector[i] = LoadF32(base, data + kCorrectionVector + i * 4);
        g_floor.axis[i].NoteCorrection(g_floor.step, g_floor.vector[i]);
    }
    g_floor.ours = false;
}

// Prediction: r3 entity, r4 client, r5 mode (0 = up to the present, per frame).
PPC_FUNC(sub_8211B788) {
    static const bool enabled = Enabled("DARKNESS_FLOOR_SMOOTHING");
    const uint32_t entity = ctx.r3.u32, client = ctx.r4.u32, mode = ctx.r5.u32;
    __imp__sub_8211B788(ctx, base);
    if (!enabled || mode != 0 || !entity || !client) return;
    const uint32_t data = PPC_LOAD_U32(entity + kEntityData);
    if (!data) return;
    PPCContext call = ctx;
    call.r3.u64 = entity;
    __imp__sub_8211B688(call, base);  // the newest predicted state
    const uint32_t newest = call.r3.u32;
    if (!newest) return;
    UpdateFloor(base, data, newest + kEntityPosition, PPC_LOAD_U32(client + kClientStep),
                LoadF32(base, client + kClientFraction));
}

// Cloth step from a caller that measured f1 seconds.
PPC_FUNC(sub_82437C30) {
    struct RestoreElapsed {
        double saved;
        ~RestoreElapsed() { t_cloth_elapsed = saved; }
    } guard{t_cloth_elapsed};
    t_cloth_elapsed = ctx.f1.f64;
    __imp__sub_82437C30(ctx, base);
}

// Queues one cloth step: r3 cloth, f1 step (0 or 1/30). Cloth +560 holds the
// client time the character path (821D21C0) just stored.
PPC_FUNC(sub_824377A8) {
    static const bool enabled = Enabled("DARKNESS_CLOTH_FRAME_STEP");
    if (enabled) {
        if (t_cloth_elapsed >= 0.0) {
            if (ctx.f1.f64 > 0.0) ctx.f1.f64 = RuntimeClothStep(t_cloth_elapsed);
        } else {
            const uint32_t cloth = ctx.r3.u32;
            PPCRegister stored;
            stored.u64 = PPC_LOAD_U64(cloth + 560);
            const double now = stored.f64;
            std::lock_guard<std::mutex> lock(g_cloth_mutex);
            if (g_cloth_times.size() > 4096) g_cloth_times.clear();
            const auto [entry, fresh] = g_cloth_times.try_emplace(cloth, now);
            if (!fresh) {
                const double elapsed = now - entry->second;
                ctx.f1.f64 = elapsed == 0.0 ? 0.0 : double(RuntimeClothStep(elapsed));
                if (ctx.f1.f64 > 0.0) entry->second = now;
            }
        }
        if (Trace()) TraceCloth(float(ctx.f1.f64));
    }
    __imp__sub_824377A8(ctx, base);
}

// The solver job: *r3 = parameter block; +36 = address of the cloth's settings
// (12 words: +16 gravity, +20 damping, +28 substeps per second), +340 step,
// +348 substep rate that replaces the settings' one unless negative.
PPC_FUNC(sub_8222ED88) {
    static const bool enabled = Enabled("DARKNESS_CLOTH_FRAME_STEP");
    if (!enabled) {
        __imp__sub_8222ED88(ctx, base);
        return;
    }
    const uint32_t block = PPC_LOAD_U32(ctx.r3.u32);
    const float dt = LoadF32(base, block + 340);
    if (!(dt > 0.0f) || dt >= float(kRuntimeTitleStep) * 0.97f) {
        __imp__sub_8222ED88(ctx, base);
        return;
    }
    const uint32_t settings = PPC_LOAD_U32(block + 36);
    const float rate_override = LoadF32(base, block + 348);
    const float rate = rate_override < 0.0f ? LoadF32(base, settings + 28) : rate_override;
    const float damping = LoadF32(base, settings + 20);
    const RuntimeClothScale scale = RuntimeClothScaleFor(dt, rate, damping);
    // A scaled copy on the guest stack; the shared settings stay untouched.
    const uint64_t stack = ctx.r1.u64;
    ctx.r1.u64 = stack - 192;
    PPC_STORE_U32(ctx.r1.u32, uint32_t(stack));
    const uint32_t copy = ctx.r1.u32 + 96;
    for (uint32_t i = 0; i < 48; i += 4) PPC_STORE_U32(copy + i, PPC_LOAD_U32(settings + i));
    StoreF32(base, copy + 16, LoadF32(base, settings + 16) * scale.gravity);
    StoreF32(base, copy + 20, scale.damping);
    PPC_STORE_U32(block + 36, copy);
    if (Trace()) {
        static thread_local uint32_t logged = 0;
        if (logged < 8 && ++logged)
            std::fprintf(stderr, "RUNTIME_CLOTH_STEP dt=%.5f rate=%.2f gravity=%g*%.3f damping=%g->%g iterations=%g\n",
                         dt, rate, LoadF32(base, settings + 16), scale.gravity, damping,
                         scale.damping, LoadF32(base, settings + 24));
    }
    try {
        __imp__sub_8222ED88(ctx, base);
    } catch (...) {
        PPC_STORE_U32(block + 36, settings);
        ctx.r1.u64 = stack;
        throw;
    }
    PPC_STORE_U32(block + 36, settings);
    ctx.r1.u64 = stack;
}

namespace {
std::atomic<uint32_t> configuredSimulationRate{30};

// Steps per second. DARKNESS_SIMULATION_RATE overrides display.simulation_rate
// (developer checks).
float SimulationRate() {
    static const float overridden = [] {
        const char* value = std::getenv("DARKNESS_SIMULATION_RATE");
        const float wanted = value ? float(std::atof(value)) : 0.0f;
        return wanted >= 30.0f && wanted <= 240.0f ? wanted : 0.0f;
    }();
    return overridden > 0.0f ? overridden
                             : float(configuredSimulationRate.load(std::memory_order_relaxed));
}

// One wait stored at `deadline`, counted in the steps of `world`.
void ScaleWait(uint8_t* base, uint32_t world, uint32_t deadline, uint32_t waitSteps) {
    const uint32_t stored = PPC_LOAD_U32(deadline);
    const uint32_t scaled = RuntimeScaledDeadline(stored, PPC_LOAD_U32(world + 408), waitSteps,
                                                  LoadF32(base, world + 416));
    if (scaled != stored) PPC_STORE_U32(deadline, scaled);
}
}  // namespace

void ConfigureRuntimeSimulationRate(uint32_t rate) {
    configuredSimulationRate.store(rate, std::memory_order_relaxed);
}

// World constructor: reads the title's own SERVER_REFRESHRATE option (absent:
// 30) into the step (+412), the rate (+416) and the step the clock advances by
// (+420). Movement, animation, physics and script timing all use these.
PPC_FUNC(sub_8242F490) {
    const uint32_t world = ctx.r3.u32;
    __imp__sub_8242F490(ctx, base);
    const float rate = SimulationRate();
    if (rate == 30.0f) return;  // Preserve the original constructor at the default.
    StoreF32(base, world + 412, 1.0f / rate);
    StoreF32(base, world + 416, rate);
    StoreF32(base, world + 420, 1.0f / rate);
    std::fprintf(stderr, "RUNTIME_SIMULATION_RATE world=0x%08X rate=%g\n", world, rate);
}

// Object r3 (+636 world): message 272 and the per-step update keep it active
// for 100 steps (+676) when it has no wait of its own (+672 is -1).
PPC_FUNC(sub_82318DA0) {
    const uint32_t object = ctx.r3.u32;
    __imp__sub_82318DA0(ctx, base);
    const uint32_t world = PPC_LOAD_U32(object + 636);
    if (world && PPC_LOAD_U32(object + 672) == 0xFFFFFFFFu) {
        ScaleWait(base, world, object + 676, 100);
    }
}

PPC_FUNC(sub_82318E58) {
    const uint32_t object = ctx.r3.u32;
    __imp__sub_82318E58(ctx, base);
    const uint32_t world = PPC_LOAD_U32(object + 636);
    if (world && PPC_LOAD_U32(object + 672) == 0xFFFFFFFFu) {
        ScaleWait(base, world, object + 676, 100);
    }
}

// Object r3 (+60 world): waits 20 steps before it may start again (+532).
PPC_FUNC(sub_821E9E20) {
    const uint32_t object = ctx.r3.u32;
    __imp__sub_821E9E20(ctx, base);
    const uint32_t world = PPC_LOAD_U32(object + 60);
    if (world) ScaleWait(base, world, object + 532, 20);
}


// The main loop's local world pump owns the title's nested pause counter.
// Take one reference and give exactly that reference back to the same world.
// Pausing here leaves the host renderer, UI and input polling alive.
#include "runtime_graphics.h"
extern "C" PPC_FUNC(__imp__sub_820F58F0);
extern "C" PPC_FUNC(__imp__sub_820F5758);
extern "C" PPC_FUNC(__imp__sub_820F57E0);

PPC_FUNC(sub_820F58F0) {
    static thread_local uint32_t owner = 0, world = 0;
    const uint32_t game = ctx.r3.u32;
    const uint32_t scene = PPC_LOAD_U32(game + 3660);
    const uint32_t depth = PPC_LOAD_U32(game + 3716);
    if (owner && (game != owner || scene != world || !depth)) {
        owner = world = 0;
        g_runtimePhotoPaused.store(false, std::memory_order_release);
    }
    const bool wanted = scene && RuntimePhotoActive();
    if (wanted && !owner) {
        PPCContext pause = ctx;
        __imp__sub_820F5758(pause, base);
        if (PPC_LOAD_U32(game + 3716) == depth + 1) {
            owner = game;
            world = scene;
            g_runtimePhotoPaused.store(true, std::memory_order_release);
            std::fprintf(stderr,"PHOTO_WORLD paused=1 depth=%u tick=%u\n", depth+1, PPC_LOAD_U32(scene+408));
        }
    } else if (!wanted && owner) {
        g_runtimePhotoPaused.store(false, std::memory_order_release);
        PPCContext resume = ctx;
        __imp__sub_820F57E0(resume, base);
        std::fprintf(stderr,"PHOTO_WORLD paused=0 depth=%u tick=%u\n", PPC_LOAD_U32(game+3716), PPC_LOAD_U32(scene+408));
        owner = world = 0;
    }
    __imp__sub_820F58F0(ctx,base);
}
