#include "runtime_guest_bulk_write.h"
#include "guest_dispatch.h"
#include "video.h"
#include "runtime_guest_physical_range.h"
#include "runtime_mmio.h"
#include "runtime_interrupt_policy.inl"
#include <cstdio>
#include <stdexcept>

std::atomic<uint32_t> g_runtime_entry_slow_mask{};
std::atomic<uint32_t> g_runtime_pending_interrupt_count{};
std::atomic<uint32_t> g_runtime_view_fov_active{};

namespace {
LinuxGuestDispatch* active = nullptr;
std::atomic<bool> exitRequested{};

void CheckStop() {
    if (GuestRuntimeStopRequested()) throw GuestRuntimeStop{};
}
}

bool RuntimeGeneratedAddressInRange(uint32_t address) noexcept {
    return !(address & 3u) && address >= PPC_CODE_BASE && address < PPC_CODE_BASE + PPC_CODE_SIZE;
}

LinuxGuestDispatch::LinuxGuestDispatch(uint8_t* memory, const PPCFuncMapping* mappings,
                                       OnEntry entry, OnView view)
    : targets_((PPC_CODE_SIZE + 3) / 4), entry_(entry), view_(view), memory_(memory) {
    if (active || !memory || !mappings || !entry) throw std::invalid_argument("Guest binding");
    for (auto* row = mappings; row->guest || row->host; ++row) {
        if (!row->host || row->guest > UINT32_MAX || !RuntimeGeneratedAddressInRange(row->guest))
            throw std::invalid_argument("Invalid guest target");
        auto& target = targets_[(row->guest - PPC_CODE_BASE) / 4];
        if (target && target != row->host) throw std::invalid_argument("Duplicate guest target");
        target = row->host;
    }
    ResetGuestRuntimeStop();
    exitRequested = false;
    active = this;
    g_runtime_view_fov_active.store(view != nullptr, std::memory_order_relaxed);
}
LinuxGuestDispatch::~LinuxGuestDispatch() {
    active = nullptr;
    ResetGuestRuntimeStop();
    g_runtime_entry_slow_mask.store(0, std::memory_order_relaxed);
    g_runtime_pending_interrupt_count.store(0, std::memory_order_relaxed);
    g_runtime_view_fov_active.store(0, std::memory_order_relaxed);
}

LinuxVirtualMemory& LinuxGuestDispatch::VirtualMemory(uint8_t* memory) {
    if (!active || active->memory_ != memory) throw std::logic_error("Guest memory mismatch");
    return active->virtualMemory_;
}

namespace {
// The title passes two distinct, aligned in/out words. Reject aliases,
// including mirrored executable and physical pages, before writing either.
bool VirtualArgs(uint32_t addressPtr, uint32_t sizePtr) {
    auto backing = [](uint32_t p) -> uint64_t {
        if (!p || (p & 3) || p >= 0xffd00000 || IsRuntimeMmioAddress(p) ||
            (p >= LinuxVirtualMemory::first && p < LinuxVirtualMemory::limit)) return 0;
        uint32_t offset;
        if (RuntimeCanonicalGuestPhysicalRange(p, 4, offset)) return 0x100000000ull + offset;
        if (p >= 0x90000000 && p < 0xa0000000) return p - 0x10000000;
        return p;
    };
    const auto a = backing(addressPtr), b = backing(sizePtr);
    return a && b && a != b;
}
}

PPC_FUNC(__imp__NtAllocateVirtualMemory) {
    const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
    if (!VirtualArgs(a, b)) { ctx.r3.u64 = LinuxVirtualMemory::invalid; return; }
    uint32_t address = PPC_LOAD_U32(a), size = PPC_LOAD_U32(b);
    ctx.r3.u64 = LinuxGuestDispatch::VirtualMemory(base).Allocate(
        address, size, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32);
    if (ctx.r3.u32) return;
    // NOZERO allows the caller to receive unspecified bytes. Always clear
    // recycled guest pages before publishing, including debug allocations.
    RuntimeGeneratedMemset(base, base + address, 0, size, __FILE__, __LINE__);
    PPC_STORE_U32(b, size);
    PPC_STORE_U32(a, address);
}

PPC_FUNC(__imp__NtFreeVirtualMemory) {
    const uint32_t a = ctx.r3.u32, b = ctx.r4.u32;
    if (!VirtualArgs(a, b)) { ctx.r3.u64 = LinuxVirtualMemory::invalid; return; }
    const uint32_t address = PPC_LOAD_U32(a);
    uint32_t size = 0;
    ctx.r3.u64 = LinuxGuestDispatch::VirtualMemory(base).Release(
        address, size, ctx.r5.u32, ctx.r6.u32);
    if (!ctx.r3.u32) PPC_STORE_U32(b, size);
}

void RuntimeSetEntrySlowBit(uint32_t bit, bool enabled) noexcept {
    if (enabled) g_runtime_entry_slow_mask.fetch_or(bit, std::memory_order_relaxed);
    else g_runtime_entry_slow_mask.fetch_and(~bit, std::memory_order_relaxed);
}

bool LinuxExitRequested() noexcept { return exitRequested.load(); }

[[noreturn]] void LinuxRequestExit() {
    exitRequested = true;
    RequestGuestRuntimeStop();
    throw GuestRuntimeStop{};
}

// A dashboard or external title request ends this session. Never execute
// a guest-supplied path on the host.
PPC_FUNC(__imp__XamLoaderLaunchTitle) {
    std::fprintf(stderr, "LINUX_LEAVE_TITLE flags=%08x lr=%08x\n", ctx.r4.u32, unsigned(ctx.lr));
    LinuxRequestExit();
}

PPC_FUNC(__imp__XamLoaderTerminateTitle) {
    std::fprintf(stderr, "LINUX_TERMINATE_TITLE lr=%08x\n", unsigned(ctx.lr));
    LinuxRequestExit();
}

PPC_FUNC(__imp__HalReturnToFirmware) {
    std::fprintf(stderr, "LINUX_RETURN_TO_FIRMWARE routine=%u lr=%08x\n",
                 ctx.r3.u32, unsigned(ctx.lr));
    LinuxRequestExit();
}

PPC_FUNC(__imp__KeBugCheck) {
    char error[100];
    std::snprintf(error, sizeof(error), "Guest kernel bug check 0x%08x lr=%08x",
                  ctx.r3.u32, unsigned(ctx.lr));
    throw std::runtime_error(error);
}

void LinuxGuestDispatch::RequestStop() {
    RequestGuestRuntimeStop();
}

void RuntimeTraceThreadStarted(uint32_t id, uint32_t object, uint32_t entry,
                               uint32_t pcr, uint32_t teb, uint32_t tls) {
    std::fprintf(stderr, "LINUX_THREAD_START id=%u object=%08x entry=%08x pcr=%08x teb=%08x tls=%08x\n",
                 id, object, entry, pcr, teb, tls);
}

void RuntimeTraceImport(const char* name, PPCContext& ctx) {
    std::fprintf(stderr, "LINUX_IMPORT thread=%u name=%s lr=%08x\n",
                 CurrentGuestThreadId(), name, unsigned(ctx.lr));
}

void RuntimeTraceThreadTerminated(uint32_t id) {
    std::fprintf(stderr, "LINUX_THREAD_END id=%u\n", id);
}

void RuntimeDb16Cyc() {
    __builtin_ia32_pause();
    CheckStop();
}

void RuntimeFunctionEnter(PPCContext& ctx, uint8_t* base, uint32_t address) {
    CheckStop();
    if (!active || active->memory_ != base) throw std::logic_error("Guest memory mismatch");
    if (RuntimeInterruptDeliveryAllowedAtFunction(address)) LinuxVideo::Deliver(ctx, base);
    active->entry_(ctx, base, address);
}

void RuntimeScaleClientViewFov(PPCContext& ctx, uint8_t* base) noexcept {
    if (active && active->memory_ == base && active->view_) active->view_(ctx, base);
}

void RuntimeIndirectDispatch(PPCContext& ctx, uint8_t* base, uint32_t address) {
    CheckStop();
    if (!active || active->memory_ != base) throw std::logic_error("Guest memory mismatch");
    auto* target = RuntimeGeneratedAddressInRange(address)
        ? active->targets_[(address - PPC_CODE_BASE) / 4] : nullptr;
    if (!target) {
        std::fprintf(stderr, "LINUX_INVALID_TARGET thread=%u address=%08x lr=%08x sp=%08x r3=%08x r4=%08x\n",
                     CurrentGuestThreadId(), address, unsigned(ctx.lr), ctx.r1.u32, ctx.r3.u32, ctx.r4.u32);
        throw std::out_of_range("Unmapped guest function");
    }
    target(ctx, base);
}
