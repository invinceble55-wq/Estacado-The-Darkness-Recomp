#include "video.h"
#include "engines.h"
#include "runtime_sync.h"
#include "runtime_guest_bulk_write.h"
#include "guest_dispatch.h"
#include <stdexcept>
#include <cstring>
#include "runtime_memory.h"
#include "runtime_guest_physical_range.h"
#include <array>
#include <algorithm>

namespace {
std::atomic<LinuxVideo*> active{};
thread_local bool delivering{};
}

LinuxVideo& LinuxVideo::Instance() {
    if (!active) throw std::logic_error("No active Linux GPU");
    return *active;
}
void LinuxVideo::Attach(void* gpu, Set ring, Set writeback, Set interrupt, Complete complete) {
    if (active || !gpu || !ring || !writeback || !interrupt || !complete)
        throw std::invalid_argument("Invalid Linux GPU binding");
    gpu_ = gpu;
    ring_ = ring;
    writeback_ = writeback;
    interrupt_ = interrupt;
    complete_ = complete;
    active = this;
}
LinuxVideo::~LinuxVideo() {
    if (active == this) {
        active = nullptr;
        g_runtime_pending_interrupt_count.store(0, std::memory_order_release);
    }
}
void LinuxVideo::Ring(uint32_t address, uint32_t exponent) {
    auto& v = Instance();
    if ((address & 3) || exponent > 26 || uint64_t(address) + (8ull << exponent) > 0x20000000ull)
        throw std::out_of_range("Bad GPU ring extent");
    v.ring_(v.gpu_, address, exponent);
}
void LinuxVideo::Writeback(uint32_t address, uint32_t exponent) {
    auto& v = Instance();
    if ((address & 3) || address >= 0x20000000u || exponent > 26)
        throw std::out_of_range("Bad GPU cursor address or interval");
    v.writeback_(v.gpu_, address, exponent);
}
void LinuxVideo::Register(uint32_t address, uint32_t data) {
    auto& v = Instance();
    if (address && !RuntimeGeneratedAddressInRange(address))
        throw std::out_of_range("Invalid GPU interrupt entry");
    v.interrupt_(v.gpu_, address, data);
}
void LinuxVideo::Enqueue(void* context, uint32_t address, uint32_t source,
                         uint32_t cpu, uint32_t data) noexcept {
    if (!address) return;
    auto& v = *static_cast<LinuxVideo*>(context);
    std::lock_guard lock(v.mutex_);
    if (v.count_ == v.queue_.size()) {
        v.overflow_ = true;
    } else {
        v.queue_[(v.head_ + v.count_++) % v.queue_.size()] = {address, source, cpu, data};
    }
    g_runtime_pending_interrupt_count.store(v.count_, std::memory_order_release);
    GetGuestDispatcherWaitCoordinator().Notify();
}
void LinuxVideo::Deliver(PPCContext& ctx, uint8_t* base) {
    if (!active || delivering || !ctx.r13.u32 ||
        !g_runtime_pending_interrupt_count.load(std::memory_order_acquire)) return;
    auto& v = Instance();
    std::unique_lock owner(v.execution_, std::try_to_lock);
    if (!owner) return;
    Event event;
    {
        std::lock_guard lock(v.mutex_);
        if (v.overflow_) throw std::overflow_error("GPU interrupt queue overflow");
        if (!v.count_) return;
        event = v.queue_[v.head_];
        v.head_ = (v.head_ + 1) % v.queue_.size();
        g_runtime_pending_interrupt_count.store(--v.count_, std::memory_order_release);
    }
    const auto pcr = ctx.r13.u32;
    if (event.cpu >= 6 || pcr > 0xffcffe00 || (pcr & 3))
        throw std::out_of_range("Invalid GPU interrupt CPU or PCR");
    // The callback gets its own register state. Even on an exception restore
    // the processor number and TLS word in the interrupted thread's KPCR.
    PPCContext call = ctx;
    struct Scope {
        uint8_t* p;
        uint32_t tls;
        uint8_t cpu;
        ~Scope() {
            std::memcpy(p, &tls, sizeof(tls));
            p[0x10c] = cpu;
            delivering = false;
        }
    } restore{base + pcr, 0, base[pcr + 0x10c]};
    delivering = true;
    std::memcpy(&restore.tls, restore.p, 4);
    std::memset(restore.p, 0, 4);
    restore.p[0x10c] = static_cast<uint8_t>(event.cpu);
    call.r3.u64 = event.source;
    call.r4.u64 = event.data;
    RuntimeIndirectDispatch(call, base, event.callback);
    v.complete_(v.gpu_);
}

PPC_FUNC(__imp__VdInitializeRingBuffer) { LinuxVideo::Ring(ctx.r3.u32, ctx.r4.u32); }
PPC_FUNC(__imp__VdEnableRingBufferRPtrWriteBack) { LinuxVideo::Writeback(ctx.r3.u32, ctx.r4.u32); }
PPC_FUNC(__imp__VdSetGraphicsInterruptCallback) { LinuxVideo::Register(ctx.r3.u32, ctx.r4.u32); }

namespace {
bool Storage(uint32_t a, uint32_t n = 4) {
    return a && !(a & 3) && a <= 0xffd00000u - n &&
           !IsRuntimeMmioAddress(a) && !IsRuntimeMmioAddress(a + n - 1);
}
void Require(bool valid, const char* message) {
    if (!valid) throw std::invalid_argument(message);
}
constexpr uint32_t stateTag = 0xbeef0000, token = 0xbeef0001;
}

PPC_FUNC(__imp__VdGetSystemCommandBuffer) {
    const auto state = ctx.r3.u32, output = ctx.r4.u32;
    Require(Storage(state, 0x94) && Storage(output) &&
            (output < state || output >= state + 0x94), "Invalid system command storage");
    RuntimeGeneratedMemset(base, base + state, 0, 0x94, __FILE__, __LINE__);
    PPC_STORE_U32(state, stateTag);
    PPC_STORE_U32(output, token);
}

// As on Windows, place the PM4 commands in guest memory. Only the title can
// publish the ring cursor. Submitting here would race its other register writes.
PPC_FUNC(__imp__VdSwap) {
    const auto dst = ctx.r3.u32, fetch = ctx.r4.u32, state = ctx.r6.u32;
    Require(Storage(dst, 256) && Storage(fetch, 24) && Storage(state) &&
            Storage(ctx.r1.u32, 0x60) && Storage(ctx.r8.u32) && Storage(ctx.r9.u32) &&
            Storage(ctx.r10.u32), "Invalid swap arguments");
    Require(PPC_LOAD_U32(state) == stateTag && ctx.r7.u32 == token, "Invalid swap token");
    const auto wp = PPC_LOAD_U32(ctx.r1.u32+0x54), hp = PPC_LOAD_U32(ctx.r1.u32+0x5c);
    Require(Storage(wp) && Storage(hp), "Invalid swap extents");
    const auto width = PPC_LOAD_U32(wp), height = PPC_LOAD_U32(hp);
    std::array<uint32_t, 64> packet;
    packet.fill(0x80000000u);
    packet[0] = 0x00054800; // Type 0, six texture fetch registers.
    for (unsigned i = 0; i < 6; ++i) packet[i+1] = PPC_LOAD_U32(fetch + 4*i);
    const uint32_t address = packet[2] & ~4095u, format = packet[2] & 63;
    Require((format == 6 || format == 54) && format == PPC_LOAD_U32(ctx.r9.u32) &&
            !PPC_LOAD_U32(ctx.r10.u32) && address == PPC_LOAD_U32(ctx.r8.u32) &&
            width == (packet[3] & 8191) + 1 && height == ((packet[3] >> 13) & 8191) + 1,
            "Inconsistent swap texture");
    uint32_t physical{};
    Require(RuntimeCanonicalGuestPhysicalRange(address, width * height * 4, physical),
            "Swap surface outside guest physical memory");
    packet[2] = physical | (packet[2] & 4095);
    packet[7] = 0xc0036400; // Type 3 XE_SWAP, four words.
    packet[8] = 0x50415753;
    packet[9] = physical;
    packet[10] = width;
    packet[11] = height;
    for (unsigned i = 0; i < packet.size(); ++i) PPC_STORE_U32(dst + i*4, packet[i]);
    LinuxGuestSwap();
}

PPC_FUNC(__imp__VdInitializeScalerCommandBuffer) {
    const uint32_t sp = ctx.r1.u32;
    Require(Storage(sp, 0x70), "Invalid scaler argument block");
    const auto dst = PPC_LOAD_U32(sp+0x64), size = ctx.r4.u32;
    Require(ctx.r3.u32 == ctx.r5.u32 && size && size == ctx.r6.u32 && size == ctx.r7.u32 &&
            ctx.r8.u32 == 7 && ctx.r10.u32 == 7, "Only identity scaling is supported");
    const uint32_t commands[] = {0x1973, 1, 0x1964, 0, 0x11960, ctx.r5.u32, size, 0x1973, 0};
    Require(Storage(ctx.r9.u32, 12) && Storage(PPC_LOAD_U32(sp+0x54), 12) &&
            Storage(dst, sizeof(commands)) && PPC_LOAD_U32(sp+0x6c) >= std::size(commands),
            "Invalid scaler storage");
    for (unsigned i = 0; i < std::size(commands); ++i) PPC_STORE_U32(dst + 4*i, commands[i]);
    ctx.r3.u64 = std::size(commands);
}

PPC_FUNC(__imp__VdPersistDisplay) {
    const uint32_t output = ctx.r4.u32;
    uint32_t page{};
    if (!Storage(ctx.r3.u32, 12) || !Storage(output) ||
        !GetGuestMemoryAccounting().ReservePhysicalPages(1, 1, 0,
          GuestMemoryAccounting::kPhysicalPages-1, 1, &page)) {
        ctx.r3.u64 = 0;
        return;
    }
    PPC_STORE_U32(output, 0xa0000000u + page * GuestMemoryAccounting::kPageSize);
    ctx.r3.u64 = 1;
}

// The host controls scanout and physical memory links. Preserve the kernel
// results and leave retraining outputs untouched on a virtual device.
PPC_FUNC(__imp__VdSetDisplayMode) {
    Require(!(ctx.r3.u32 & ~0x78000003u), "Unsupported display mode flags");
    ctx.r3.u64 = 0;
}
PPC_FUNC(__imp__VdRetrainEDRAMWorker) { ctx.r3.u64 = 0; }
PPC_FUNC(__imp__VdRetrainEDRAM) { ctx.r3.u64 = 0; }
PPC_FUNC(__imp__VdIsHSIOTrainingSucceeded) { ctx.r3.u64 = 1; }
