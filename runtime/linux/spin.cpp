#include "runtime_memory_access.h"
#include "runtime_source_memory_coordinator.h"
#include "runtime_objects.h"
#include "runtime_threads.h"
#include "ppc_recomp_shared.h"
#include <atomic>
#include <thread>
#include <stdexcept>

namespace {
uint8_t& Level(PPCContext& ctx, uint8_t* base) {
    const uint32_t pcr = ctx.r13.u32;
    if (!pcr || (pcr & 3) || pcr > 0xffcfff00 || IsRuntimeMmioAddress(pcr+0x18))
        throw std::runtime_error("Invalid guest PCR");
    return base[pcr+0x18];
}

void Spin(PPCContext& ctx, uint8_t* base, bool acquire, bool adjust) {
    const uint32_t address = ctx.r3.u32;
    if (!address || (address & 3) || address >= 0xffd00000 || IsRuntimeMmioAddress(address))
        throw std::runtime_error("Bad spin lock address");
    auto& irql = Level(ctx, base);
    const uint32_t owner = __builtin_bswap32(ctx.r13.u32);
    auto word = std::atomic_ref(*reinterpret_cast<uint32_t*>(base + address));
    if (acquire) {
        for (;;) {
            const auto value = word.load(std::memory_order_relaxed);
            if (value == owner) throw std::runtime_error("Recursive guest spin lock");
            if (GuestRuntimeStopRequested()) throw GuestRuntimeStop{};
            if (!value) {
                uint32_t zero = 0;
                RuntimeGuestSourceWriteScope scope(address, 4);
                if (word.compare_exchange_weak(zero, owner, std::memory_order_acquire)) {
                    RuntimeNotifyGuestPhysicalWrite(address, 4, __FILE__, __LINE__);
                    if (adjust) {
                        ctx.r3.u64 = irql;
                        if (irql < 2) irql = 2;
                    }
                    return;
                }
            }
            std::this_thread::yield();
        }
    }
    uint32_t expected = owner;
    RuntimeGuestSourceWriteScope scope(address, 4);
    if (!word.compare_exchange_strong(expected, 0, std::memory_order_release))
        throw std::runtime_error("Spin lock ownership mismatch");
    RuntimeNotifyGuestPhysicalWrite(address, 4, __FILE__, __LINE__);
    if (adjust && ctx.r4.u32 < 2) irql = ctx.r4.u8;
}
}
PPC_FUNC(__imp__KeRaiseIrqlToDpcLevel) {
    auto& level = Level(ctx, base);
    if (level > 2) throw std::runtime_error("IRQL above dispatch");
    ctx.r3.u64 = level;
    level = 2;
}
PPC_FUNC(__imp__KfLowerIrql) {
    auto& level = Level(ctx, base);
    if (ctx.r3.u8 > level) throw std::runtime_error("Cannot raise IRQL via KfLowerIrql");
    level = ctx.r3.u8;
}
PPC_FUNC(__imp__KfAcquireSpinLock) { Spin(ctx, base, true, true); }
PPC_FUNC(__imp__KfReleaseSpinLock) { Spin(ctx, base, false, true); }
PPC_FUNC(__imp__KeAcquireSpinLockAtRaisedIrql) { Spin(ctx, base, true, false); }
PPC_FUNC(__imp__KeReleaseSpinLockFromRaisedIrql) { Spin(ctx, base, false, false); }
PPC_FUNC(__imp__KeEnableFpuExceptions) {
    if (!GetGuestObjects().SetThreadFpuExceptionsEnabled(CurrentGuestThreadObject(), ctx.r3.u32 != 0))
        throw std::runtime_error("Missing guest FPU state");
}
PPC_FUNC(__imp__KiApcNormalRoutineNop) { ctx.r3.u64 = 0; }
