#include "guest_dispatch.h"
#include "guest_memory.h"
#include "runtime_audio.h"
#include <SDL3/SDL.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

namespace {
std::atomic<unsigned> callbacks{};
std::atomic<bool> failed{};
std::atomic<unsigned> silentPolls{};
void CloseFromCallback(PPCContext& ctx, uint8_t* base) {
    // A client can remain idle and then unregister itself while the
    // translated callback still owns its final frame.
    const unsigned poll = ++silentPolls;
    if (poll < 4) return;
    if (poll != 4 || PPC_LOAD_U32(ctx.r3.u32) != 456u) failed = true;
    const uint32_t handle = PPC_LOAD_U32(0x1010);
    ctx.r3.u64 = handle;
    __imp__XAudioUnregisterRenderDriverClient(ctx, base);
    if (ctx.r3.u32) failed = true;
    ctx.r3.u64 = handle;
    ctx.r4.u64 = 0x2000;
    __imp__XAudioSubmitRenderDriverFrame(ctx, base);
    if (ctx.r3.u32) failed = true;
}
void Render(PPCContext& ctx, uint8_t* base) {
    if (PPC_LOAD_U32(ctx.r3.u32) != 123u || !CurrentGuestThreadObject()) failed = true;
    ctx.r3.u64 = PPC_LOAD_U32(0x1010);
    ctx.r4.u64 = 0x2000;
    __imp__XAudioSubmitRenderDriverFrame(ctx, base);
    if (ctx.r3.u32) failed = true;
    ++callbacks;
}
}

int main(int argc, char** argv) {
    // Keep CTest independent of the desktop. An explicit diagnostic can
    // exercise a host backend with silence after the in-memory impulse check.
    const char* requested = "dummy";
    if (argc == 3 && !std::strcmp(argv[1], "--driver") && argv[2][0]) requested = argv[2];
    else if (argc != 1) return 1;
    if (!SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, requested, SDL_HINT_OVERRIDE)) return 1;
    LinuxGuestMemory space;
    auto* base = space.data();
    PPCContext ctx{};
    const PPCFuncMapping rows[] = {{0x820c0100, Render}, {0x820c0104, CloseFromCallback}, {0, nullptr}};
    LinuxGuestDispatch binding(base, rows, [](PPCContext&, uint8_t*, uint32_t) {});
    // A single impulse in the centre channel must reach both stereo samples.
    PPC_STORE_U32(0x2000 + 2*256*4, 0x3f800000);
    std::array<int16_t, kRuntimeXAudioStereoSamples> pcm{};
    RuntimeAudioConvertFrameToStereoPcm16(base + 0x2000, pcm.data());
    if (pcm[0] != 6553 || pcm[0] != pcm[1] || pcm[2]) return 2;
    PPC_STORE_U32(0x2000 + 2*256*4, 0);
    PPC_STORE_U32(0x1000, 0x820c0100);
    PPC_STORE_U32(0x1004, 123);
    ctx.r3.u64 = 0x1000;
    ctx.r4.u64 = 0x1010;
    __imp__XAudioRegisterRenderDriverClient(ctx, base);
    if (ctx.r3.u32) { std::fprintf(stderr, "%s\n", SDL_GetError()); return 3; }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (callbacks < 16 && std::chrono::steady_clock::now() < deadline && !failed)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    const auto token = PPC_LOAD_U32(0x1010);
    const auto driver = SDL_GetCurrentAudioDriver();
    const bool matched = driver && std::strcmp(driver, requested) == 0;
    ctx.r3.u64 = token;
    __imp__XAudioUnregisterRenderDriverClient(ctx, base);
    JoinGuestThreads();
    if (ctx.r3.u32 || !matched || failed || callbacks < 16) return 4;
    ctx.r3.u64 = token;
    ctx.r4.u64 = 0x2000;
    __imp__XAudioSubmitRenderDriverFrame(ctx, base);
    if (!ctx.r3.u32) return 5;
    PPC_STORE_U32(0x1000, 0x820c0104);
    PPC_STORE_U32(0x1004, 456);
    ctx.r3.u64 = 0x1000;
    ctx.r4.u64 = 0x1010;
    const auto start = std::chrono::steady_clock::now();
    __imp__XAudioRegisterRenderDriverClient(ctx, base);
    if (ctx.r3.u32) return 6;
    JoinGuestThreads();
    if (failed || silentPolls != 4 ||
        std::chrono::steady_clock::now() - start < std::chrono::milliseconds(10)) return 7;
    ctx.r3.u64 = PPC_LOAD_U32(0x1010);
    __imp__XAudioUnregisterRenderDriverClient(ctx, base);
    if (!ctx.r3.u32) return 8;
    std::puts("Inactive audio client, callback unregister and final silent frame passed");
    std::printf("SDL %s output, planar conversion, %u guest callbacks, queue and shutdown passed\n",
                requested, callbacks.load());
}
