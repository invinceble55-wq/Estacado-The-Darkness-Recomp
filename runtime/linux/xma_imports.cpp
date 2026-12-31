#include "xma_imports.h"
#include "runtime_guest_layout.h"
#include "ppc_recomp_shared.h"
#include <mutex>
#include <unordered_set>

namespace {
std::mutex decoderMutex;
LinuxXmaBridge* active = nullptr;
std::unordered_set<uint32_t> live;
constexpr uint32_t invalid = 0xc000000du;
constexpr uint32_t unavailable = 0xc0000001u;
constexpr uint32_t exhausted = 0xc0000017u;
}

LinuxXmaImports::LinuxXmaImports(LinuxXmaBridge& decoder) {
    std::lock_guard lock(decoderMutex);
    if (active) throw std::logic_error("XMA decoder already registered");
    active = &decoder;
}
LinuxXmaImports::~LinuxXmaImports() {
    std::lock_guard lock(decoderMutex);
    for (auto address : live) active->Release(address);
    live.clear();
    active = nullptr;
}

PPC_FUNC(__imp__XMACreateContext) {
    const uint32_t out = ctx.r3.u32;
    ctx.r3.u64 = invalid;
    if (!base || !out || (out & 3) || out >= 0xffd00000u || IsRuntimeMmioAddress(out)) return;
    std::lock_guard lock(decoderMutex);
    if (!active) { ctx.r3.u64 = unavailable; return; }
    const auto address = active->Allocate();
    if (!address) { ctx.r3.u64 = exhausted; return; }
    live.insert(address);
    RuntimeMmioStoreU32(base, out, address);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XMAReleaseContext) {
    const uint32_t address = ctx.r3.u32;
    ctx.r3.u64 = invalid;
    std::lock_guard lock(decoderMutex);
    if (!active || !live.erase(address)) return;
    active->Release(address);
    ctx.r3.u64 = 0;
}
