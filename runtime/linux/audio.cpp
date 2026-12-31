#include "runtime_audio.h"
#include "runtime_memory_access.h"
#include "runtime_threads.h"
#include "runtime_objects.h"
#include "runtime_function_trace.h"
#include "ppc_recomp_shared.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include "runtime_audio_pcm.inl"

namespace {
constexpr uint32_t invalid = 0x80070057u;
constexpr uint32_t failed = 0xc0000001u;
constexpr uint32_t prefix = 0x41550000;
constexpr uint32_t arguments = 0x7d0ff000u;
constexpr int queueLimit = 8 * kRuntimeXAudioHostFrameBytes;
// A full queue holds about 43 ms. Let one frame drain between polls.
constexpr uint32_t frameDelayMs = kRuntimeXAudioHostFrameDurationUs / 1000;
static_assert(frameDelayMs > 0);
struct Stream {
    SDL_AudioStream* audio{};
    std::atomic<bool> running{true};
    std::atomic<uint64_t> submitted{};
    std::mutex submitMutex;
    uint32_t callback{}, argument{}, workerHandle{};
    bool finished = false;
    ~Stream() {
        if (workerHandle) GetGuestObjects().Close(workerHandle);
        if (audio) SDL_DestroyAudioStream(audio);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
};

std::mutex streamsMutex;
std::condition_variable finished;
std::array<std::shared_ptr<Stream>, 8> streams;
thread_local Stream* current{};

bool Valid(uint32_t address, uint32_t size) {
    return address && !(address & 3) && address <= 0xffd00000u - size &&
           !IsRuntimeMmioAddress(address) && !IsRuntimeMmioAddress(address + size - 1);
}
std::shared_ptr<Stream> Find(uint32_t token) {
    std::lock_guard lock(streamsMutex);
    if (token - prefix >= streams.size()) return {};
    auto stream = streams[token - prefix];
    // Let a callback already in progress submit its last frame during shutdown.
    return stream && (stream->running || current == stream.get()) ? stream : nullptr;
}

// Only the guest worker invokes translated code. SDL drains its copied PCM
// asynchronously and never retains a guest pointer or calls into the game.
uint32_t Pump(PPCContext& ctx, uint8_t* base, uint32_t index, Stream& stream) {
    current = &stream;
    struct Exit {
        uint32_t index;
        ~Exit() {
            std::lock_guard lock(streamsMutex);
            current->finished = true;
            current->running = false;
            current = nullptr;
            streams[index].reset();
            finished.notify_all();
        }
    } exit{index};
    while (stream.running && !GuestRuntimeStopRequested()) {
        const int queued = SDL_GetAudioStreamQueued(stream.audio);
        if (queued < 0) throw std::runtime_error(SDL_GetError());
        if (queued > queueLimit - int(kRuntimeXAudioHostFrameBytes)) {
            SDL_Delay(frameDelayMs);
            continue;
        }
        const auto before = stream.submitted.load(std::memory_order_relaxed);
        ctx.r3.u64 = stream.argument;
        RuntimeIndirectDispatch(ctx, base, stream.callback);
        // SDL may drain one or more frames during the callback. A falling
        // backlog does not mean the client declined to supply a frame.
        if (stream.running && stream.submitted.load(std::memory_order_relaxed) == before)
            SDL_Delay(frameDelayMs);
    }
    return 0;
}
}

PPC_FUNC(__imp__XAudioRegisterRenderDriverClient) {
    const uint32_t pair = ctx.r3.u32, out = ctx.r4.u32;
    ctx.r3.u64 = invalid;
    if (!Valid(pair, 8) || !Valid(out, 4)) return;
    const auto callback = PPC_LOAD_U32(pair);
    if (!RuntimeGeneratedAddressInRange(callback)) return;
    std::unique_lock lock(streamsMutex);
    ctx.r3.u64 = failed;
    uint32_t index = 0;
    while (index < streams.size() && streams[index]) ++index;
    if (index == streams.size() || GuestRuntimeStopRequested()) return;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    auto stream = std::make_shared<Stream>();
    SDL_AudioSpec spec{SDL_AUDIO_S16, 2, 48000};
    stream->audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!stream->audio || !SDL_ResumeAudioStreamDevice(stream->audio)) return;
    stream->callback = callback;
    stream->argument = arguments + 4 * index;
    PPC_STORE_U32(stream->argument, PPC_LOAD_U32(pair + 4));
    PPC_STORE_U32(out, prefix + index);
    streams[index] = stream;
    try {
        stream->workerHandle = StartGuestHostThread(base, 128 * 1024, callback,
            [index, stream](PPCContext& worker, uint8_t* memory) {
                return Pump(worker, memory, index, *stream);
            }).handle;
    } catch (...) {
        streams[index].reset();
        PPC_STORE_U32(out, 0);
        throw;
    }
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XAudioUnregisterRenderDriverClient) {
    auto stream = Find(ctx.r3.u32);
    ctx.r3.u64 = invalid;
    if (!stream || !stream->running.exchange(false)) return;
    if (current != stream.get()) {
        std::unique_lock lock(streamsMutex);
        finished.wait(lock, [&] { return stream->finished; });
    }
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XAudioSubmitRenderDriverFrame) {
    const auto stream = Find(ctx.r3.u32);
    const auto samples = ctx.r4.u32;
    ctx.r3.u64 = invalid;
    if (!stream || !Valid(samples, kRuntimeXAudioFrameBytes)) return;
    // SDL may consume a partial frame. Reserve space for a complete one
    // and serialize concurrent submissions across the check and the copy.
    std::lock_guard lock(stream->submitMutex);
    const int backlog = SDL_GetAudioStreamQueued(stream->audio);
    if (backlog < 0 || backlog > queueLimit - int(kRuntimeXAudioHostFrameBytes)) {
        ctx.r3.u64 = failed;
        return;
    }
    std::array<int16_t, kRuntimeXAudioStereoSamples> pcm;
    RuntimeAudioConvertFrameToStereoPcm16(base + samples, pcm.data());
    if (!SDL_PutAudioStreamData(stream->audio, pcm.data(), sizeof(pcm))) {
        ctx.r3.u64 = failed;
        return;
    }
    stream->submitted.fetch_add(1, std::memory_order_relaxed);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XAudioGetVoiceCategoryVolumeChangeMask) {
    if (!Find(ctx.r3.u32) || !Valid(ctx.r4.u32, 4)) { ctx.r3.u64 = invalid; return; }
    PPC_STORE_U32(ctx.r4.u32, 0);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XAudioGetVoiceCategoryVolume) {
    if (!Valid(ctx.r4.u32, 4)) { ctx.r3.u64 = invalid; return; }
    PPC_STORE_U32(ctx.r4.u32, 0x3f800000);
    ctx.r3.u64 = 0;
}
