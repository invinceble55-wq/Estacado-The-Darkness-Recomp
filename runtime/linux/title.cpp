#include "title.h"
#include "runtime_objects.h"
#include "runtime_title_notifications.h"
#include <algorithm>
#include <sys/random.h>
#include <cerrno>
#include <cstdio>
#include "runtime_threads.h"
#include <atomic>
#include "runtime_modules.h"
#include "runtime_memory_access.h"
#include "ppc_recomp_shared.h"
#include <cstring>
#include <stdexcept>

namespace {
const LinuxTitle* current;
constexpr uint32_t exec = 0x40006, entry = 0x10100, image = 0x10201, flags = 0x30000;

bool Valid(uint32_t address, uint32_t bytes) {
    return address && !(address & 3) && address <= 0xffd00000u - bytes &&
           !IsRuntimeMmioAddress(address) && !IsRuntimeMmioAddress(address + bytes - 1);
}
uint32_t Read(const uint8_t* p) {
    uint32_t x;
    std::memcpy(&x, p, 4);
    return __builtin_bswap32(x);
}
uint32_t Lookup(const uint8_t* p, uint32_t size, uint32_t guest, uint32_t key) {
    if (size < 24 || Read(p) != 0x58455832 || Read(p+8) != size) return 0;
    uint32_t count = Read(p + 20);
    if (count > (size-24)/8) return 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t pos = 24 + 8*i;
        if (Read(p+pos) != key) continue;
        uint32_t val = Read(p+pos+4), kind = key & 255;
        if (!kind) return val;
        if (kind == 1) return guest + pos + 4;
        if (val < 24+count*8 || val > size-4 || (val & 3)) return 0;
        uint32_t bytes = kind == 255 ? Read(p+val) : 4*kind;
        return bytes >= 4 && bytes <= size-val ? guest+val : 0;
    }
    return 0;
}
}

LinuxTitle::LinuxTitle(uint8_t* base, uint32_t address, std::span<const uint8_t> header,
                       uint32_t language)
    : base_(base), address_(address), size_(uint32_t(header.size())), language_(language) {
    if (current || !base || header.size() < 24 || header.size() > (1u<<20) ||
        !Valid(address, size_) || address >= 0x7d000000u || size_ > 0x7d000000u-address ||
        !language || language > 16)
        throw std::invalid_argument("Invalid title binding");
    const auto* p = header.data();
    auto field = [&](uint32_t key) { return Lookup(p, size_, address, key); };
    const uint32_t execution = field(exec);
    if (!execution || !field(image) || Read(p+(field(image)-address)) != 0x82000000 ||
        field(entry) != 0x828aa3e8 || Read(p+(execution-address)+12) != 0x545407ee)
        throw std::invalid_argument("Unexpected title, entry point or execution record");
    ConfigureExecutableSystemFlags(p, size_);
    if (!PublishExecutableExecutionInfo(base, kExecutableExecutionInfoGuestAddress)) {
        ConfigureExecutableSystemFlags(nullptr, 0);
        throw std::invalid_argument("Cannot publish title execution record");
    }
    std::memmove(base + address, p, size_);
    current = this;
}
LinuxTitle::~LinuxTitle() {
    current = nullptr;
    ConfigureExecutableSystemFlags(nullptr, 0);
    std::memset(base_ + kExecutableExecutionInfoGuestAddress, 0, kExecutableExecutionInfoBytes);
    std::memset(base_ + address_, 0, size_);
}
const LinuxTitle* LinuxTitle::Active(uint8_t* base) {
    return current && current->base_ == base ? current : nullptr;
}
uint32_t LinuxTitle::Field(uint32_t key) const {
    return Lookup(base_ + address_, size_, address_, key);
}

PPC_FUNC(__imp__XamGetExecutionId) {
    const auto out = ctx.r3.u32;
    if (!Valid(out, 4)) { ctx.r3.u64 = 0xc000000d; return; }
    if (!LinuxTitle::Active(base)) { ctx.r3.u64 = 0xc0000225; return; }
    PPC_STORE_U32(out, kExecutableExecutionInfoGuestAddress);
    ctx.r3.u64 = 0;
}
PPC_FUNC(__imp__RtlImageXexHeaderField) {
    const auto* t = LinuxTitle::Active(base);
    ctx.r3.u64 = t && ctx.r3.u32 == t->Address() ? t->Field(ctx.r4.u32) : 0;
}
PPC_FUNC(__imp__XexCheckExecutablePrivilege) {
    const auto* t = LinuxTitle::Active(base);
    ctx.r3.u64 = t && ctx.r3.u32 < 32 && ((t->Field(flags) >> ctx.r3.u32) & 1);
}
PPC_FUNC(__imp__KeGetCurrentProcessType) { ctx.r3.u64 = 1; }
PPC_FUNC(__imp__XGetLanguage) {
    auto* t = LinuxTitle::Active(base);
    if (!t) throw std::logic_error("No title language");
    ctx.r3.u64 = t->Language();
}
PPC_FUNC(__imp__ExGetXConfigSetting) {
    auto* t = LinuxTitle::Active(base);
    const uint16_t key = ctx.r4.u16;
    uint32_t out = ctx.r5.u32, required = ctx.r7.u32;
    if (!t || ctx.r3.u16 != 3 || (!key || (key > 7 && key != 9 && key != 10 && key != 12)) ||
        (required && (!Valid(required & ~3u, 4) || (required & 1)))) {
        ctx.r3.u64 = 0xc000000d;
        return;
    }
    if (required) PPC_STORE_U16(required, 4);
    if (!out || ctx.r6.u16 < 4) { ctx.r3.u64 = 0xc0000023; return; }
    if (!Valid(out, 4)) { ctx.r3.u64 = 0xc000000d; return; }
    PPC_STORE_U32(out, (key == 9 ? t->Language() : key == 10 ? 0x40000 : key == 12 ? 0x40 : 0));
    ctx.r3.u64 = 0;
}
// Static imports only. Let the title take its normal fallback for DLL probes.
PPC_FUNC(__imp__XexGetModuleHandle) {
    if (Valid(ctx.r4.u32, 4)) PPC_STORE_U32(ctx.r4.u32, 0);
    ctx.r3.u64 = 0xc0000135;
}
PPC_FUNC(__imp__XexGetProcedureAddress) {
    if (Valid(ctx.r5.u32, 4)) PPC_STORE_U32(ctx.r5.u32, 0);
    ctx.r3.u64 = 0xc0000008;
}

// A standalone launch has no payload from a previous title. The caller
// owns its buffer and expects it to remain untouched on ERROR_NOT_FOUND.
PPC_FUNC(__imp__XamLoaderGetLaunchData) { ctx.r3.u64 = 0x490; }
// There is no next process to receive a launch payload in standalone mode.
PPC_FUNC(__imp__XamLoaderSetLaunchData) { ctx.r3.u64 = 0; }

PPC_FUNC(__imp__NetDll_XNetRandom) {
    const auto address = ctx.r4.u32, count = ctx.r5.u32;
    if (count && (!address || address >= 0xffd00000 || count > 0xffd00000-address ||
        (address < 0x80000000 && address+count > 0x7fc80000)))
        throw std::invalid_argument("Invalid guest random buffer");
    uint32_t done = 0;
    while (done < count) {
        const auto n = getrandom(base + address + done, count-done, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) throw std::runtime_error("Host random source unavailable");
        done += n;
    }
    if (done) RuntimeNotifyGuestPhysicalWrite(address, count, __FILE__, __LINE__);
    ctx.r3.u64 = 0;
}

// The offline guide closes without changing the signed-in profile. Sending
// SIGNINCHANGED here would make the game restart for a spurious user switch.
static void CloseOfflineGuide(PPCContext& ctx) {
    constexpr uint32_t systemUi = 0x00000009;
    GetGuestObjects().BroadcastNotification(systemUi, 1);
    GetGuestObjects().BroadcastNotification(systemUi, 0);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XamShowSigninUI) { CloseOfflineGuide(ctx); }
PPC_FUNC(__imp__XamShowAchievementsUI) { CloseOfflineGuide(ctx); }
PPC_FUNC(__imp__XamShowFriendsUI) { CloseOfflineGuide(ctx); }
PPC_FUNC(__imp__XamShowFriendRequestUI) { CloseOfflineGuide(ctx); }
PPC_FUNC(__imp__XamShowGamerCardUIForXUID) { CloseOfflineGuide(ctx); }
PPC_FUNC(__imp__XamShowPlayerReviewUI) { CloseOfflineGuide(ctx); }

PPC_FUNC(__imp__XamNotifyCreateListener) {
    ctx.r3.u64 = GetGuestObjects().CreateNotifyListener(ctx.r3.u64, std::min(10u,ctx.r4.u32)).handle;
}
PPC_FUNC(__imp__XNotifyPositionUI) {
    static std::atomic<uint32_t> position{};
    position.store(ctx.r3.u32, std::memory_order_relaxed);
}
PPC_FUNC(__imp__XNotifyGetNext) {
    const auto out = ctx.r5.u32, param = ctx.r6.u32;
    if (!Valid(out,4) || (param && !Valid(param,4))) { ctx.r3.u64 = 0; return; }
    uint32_t id{}, value{};
    const bool ready = GetGuestObjects().DequeueNotification(ctx.r3.u32, ctx.r4.u32, &id, &value);
    PPC_STORE_U32(out, ready ? id : 0);
    if (param) PPC_STORE_U32(param, ready ? value : 0);
    ctx.r3.u64 = ready;
}

PPC_FUNC(__imp__ExRegisterTitleTerminateNotification) {
    const auto a = ctx.r3.u32;
    if (!Valid(a, 8)) throw std::invalid_argument("Invalid termination notification");
    const auto callback = PPC_LOAD_U32(a);
    if (ctx.r4.u32) GetRuntimeTitleTerminateNotifications().Register(callback, PPC_LOAD_U32(a+4));
    else GetRuntimeTitleTerminateNotifications().Remove(callback);
}

// Match the unattached Windows debugger path. Count repeated sites without
// flooding the log, and never pass guest format strings to host printf.
PPC_FUNC(__imp__DbgBreakPoint) {
    static std::atomic<unsigned> count{};
    if (++count <= 32) std::fprintf(stderr, "GUEST_BREAK thread=%u lr=%08x\n",
                                 CurrentGuestThreadId(), unsigned(ctx.lr));
}
PPC_FUNC(__imp__DbgPrint) {
    const auto start = ctx.r3.u32;
    char text[513]{};
    if (start && start <= 0xffd00000 - 512) {
        for (unsigned i = 0; i < 512 && !IsRuntimeMmioAddress(start+i); ++i) {
            auto ch = base[start+i];
            if (!ch) break;
            text[i] = ch >= 32 && ch < 127 ? char(ch) : ' ';
        }
    }
    static std::atomic<unsigned> count{};
    if (++count <= 128) std::fprintf(stderr, "GUEST_DBGPRINT lr=%08x text=%s\n", unsigned(ctx.lr), text);
    ctx.r3.u64 = 0;
}
