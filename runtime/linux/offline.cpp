#include "guest_dispatch.h"
#include "runtime_memory_access.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <sys/random.h>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace {
bool ValidGuestRange(uint32_t address, uint32_t bytes) {
    return address && bytes <= 0xffd00000u && address <= 0xffd00000u - bytes &&
           !(address < 0x80000000u && address + bytes > 0x7fc80000u);
}

void FillOfflineSessionBytes(uint8_t* bytes, uint32_t length) {
    while (length) {
        const auto n = getrandom(bytes, length, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) throw std::runtime_error("Offline session random source unavailable");
        bytes += n;
        length -= uint32_t(n);
    }
}
}

#include "runtime_offline_network.inl"

// There is no signed-in online account or voice channel on the offline adapter.
PPC_FUNC(__imp__XamUserCreateStatsEnumerator) { ctx.r3.u64 = 0x65b; }
PPC_FUNC(__imp__XamVoiceCreate) {
    if (ValidGuestRange(ctx.r5.u32, 4)) PPC_STORE_U32(ctx.r5.u32, 0);
    ctx.r3.u64 = 5;
}
PPC_FUNC(__imp__XamVoiceHeadsetPresent) { ctx.r3.u64 = 0; }
PPC_FUNC(__imp__XamVoiceClose) { ctx.r3.u64 = 0; }
PPC_FUNC(__imp__XamVoiceSubmitPacket) { ctx.r3.u64 = 0x80004005u; }
