#include "runtime_photo_camera.h"
#include "runtime_photo_bridge.h"
#include <cstdio>
#include "runtime_memory_access.h"
#include "ppc_recomp_shared.h"

#include <atomic>
#include <cstring>

namespace {
// The title draws character models on worker threads. Publish the same
// camera decision for all draw workers and both the body and its attachments.
std::atomic<bool> detached{false};
} // namespace

extern "C" PPC_FUNC(__imp__sub_8249ADF0);

PPC_FUNC(sub_8249ADF0) {
    const uint32_t view = ctx.r4.u32;
    bool away = false;
    if (RuntimePhotoPaused() && runtime_photo::MainView(uint32_t(ctx.lr), ctx.r1.u32, view)) {
        float m[16], c[6];
        for (unsigned i = 0; i < 16; ++i) {
            const uint32_t bits = PPC_LOAD_U32(view + 4*i);
            std::memcpy(&m[i], &bits, 4);
        }
        float zoom = 1.f;
        if (runtime_photo::Rigid(m) && RuntimePhotoView(c, zoom)) {
            if (runtime_photo::Transform(m, c)) {
                away = runtime_photo::Detached(c);
                for (unsigned i = 0; i < 16; ++i) {
                    uint32_t bits;
                    std::memcpy(&bits, &m[i], 4);
                    PPC_STORE_U32(view + 4*i, bits);
                }
            }
        }
    }
    if (ctx.lr == 0x8249B6F4u)
        detached.store(away, std::memory_order_release);
    __imp__sub_8249ADF0(ctx, base);
}

// The client fills a stack-local 416-byte view which the renderer writes
// back to the current camera. Undo the previous photo lens on this copy
// before the title builds or smooths the next frame, including on exit.
extern "C" PPC_FUNC(__imp__sub_8249A030);
PPC_FUNC(sub_8249A030) {
    static thread_local runtime_photo::Lens lens;
    const uint32_t view = ctx.r4.u32, client = ctx.r3.u32;
    if (!client || !runtime_photo::LensView(uint32_t(ctx.lr), ctx.r1.u32, view)) {
        __imp__sub_8249A030(ctx, base);
        return;
    }
    const uint32_t fov = view + kClientViewFovOffset;
    if (lens.Matches(client, PPC_LOAD_U32(fov))) {
        PPC_STORE_U32(fov, lens.original);
        PPC_STORE_U8(view + runtime_photo::kRebuildProjection, 1);
    }
    lens = {};
    __imp__sub_8249A030(ctx, base);
    float c[6], zoom = 1.f;
    if (!RuntimePhotoPaused() || !RuntimePhotoView(c, zoom)) return;
    uint32_t original = PPC_LOAD_U32(fov), applied;
    float degrees;
    std::memcpy(&degrees, &original, 4);
    const float scaled = runtime_photo::LensDegrees(degrees, zoom);
    std::memcpy(&applied, &scaled, 4);
    if (applied == original) return;
    lens = {client, original, applied};
    PPC_STORE_U32(fov, applied);
    PPC_STORE_U8(view + runtime_photo::kRebuildProjection, 1);
}

// In the character render function, +0xE4 compares this character's slot
// with the local viewport and puts a boolean in r28. That temporary gates
// first-person mesh suppression. Change only that comparison result at
// this call site, after the callee, leaving the player ID, rig, animations,
// other views and every other call to this shared routine alone.
extern "C" PPC_FUNC(__imp__sub_82196BF8);
PPC_FUNC(sub_82196BF8) {
    const bool external = ctx.lr == 0x82165E70u && ctx.r28.u32 == 1u &&
        RuntimePhotoPaused() && detached.load(std::memory_order_acquire);
    __imp__sub_82196BF8(ctx,base);
    if (external) ctx.r28.u64 = 0;
}

// The main loop's local world pump owns the title's nested pause counter.
// Take one reference and give exactly that reference back to the same world.
// Pausing here leaves the host renderer, UI and input polling alive.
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
