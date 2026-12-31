#include "runtime_guest_bulk_write.h"
#include "guest_dispatch.h"
#include "video.h"
#include <cstdio>
#include <cstring>
#include <chrono>
#include <thread>
#include "runtime_sync.h"
#include "runtime_objects.h"
#include "runtime_memory.h"
#include <stdexcept>

void TestGuestVideo(uint8_t* base, uint32_t ring, uint32_t cursor) {
    const PPCFuncMapping rows[] = {
        {0x820c0100, [](PPCContext& irq, uint8_t* memory) {
            auto* pcr = memory + irq.r13.u32;
            if (irq.r3.u32 || irq.r4.u32 != 0xabcdef || pcr[0x10c] != 2 ||
                pcr[0] || pcr[1] || pcr[2] || pcr[3])
                throw std::runtime_error("Incorrect vblank context");
            memory[0x5400] = 1;
            irq.r3.u64 = 0x5480;
            irq.r4.u64 = irq.r5.u64 = 0;
            __imp__KeSetEvent(irq, memory);
            uint32_t handle = 0;
            std::memcpy(&handle, memory + 0x54b0, sizeof(handle));
            if (handle && !GetGuestObjects().SetEvent(handle, nullptr))
                throw std::runtime_error("Vblank failed to signal handle");
            irq.r10.u64 = 0;
        }}, {0, nullptr}};
    LinuxGuestDispatch dispatch(base, rows, [](PPCContext&, uint8_t*, uint32_t) {});
    PPCContext ctx{};
    const auto pcr = InitializeMainGuestThread(base);
    ctx.r13.u64 = pcr;
    const auto tls = PPC_LOAD_U32(pcr);
    const auto cpu = base[pcr + 0x10c];
    ctx.r3.u64 = 0x1ffffffc;
    ctx.r4.u64 = 9;
    try {
        __imp__VdInitializeRingBuffer(ctx, base);
        throw std::runtime_error("Invalid ring accepted");
    } catch (const std::out_of_range&) {}
    ctx.r3.u64 = ring;
    __imp__VdInitializeRingBuffer(ctx, base);
    ctx.r3.u64 = cursor;
    ctx.r4.u64 = 0;
    __imp__VdEnableRingBufferRPtrWriteBack(ctx, base);
    std::memset(base + 0x54b0, 0, sizeof(uint32_t));
    GetGuestDispatcherEvents().Initialize(base, 0x5480, 1, false);
    ctx.r3.u64 = 0x820c0100;
    ctx.r4.u64 = 0xabcdef;
    ctx.r10.u64 = 42;
    __imp__VdSetGraphicsInterruptCallback(ctx, base);
    // Hold an actual vblank through the save and restore helpers. A callback
    // here could overwrite a spill before the interrupted function restores it.
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!g_runtime_pending_interrupt_count.load() && std::chrono::steady_clock::now() < until)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    if (!g_runtime_pending_interrupt_count.load()) throw std::runtime_error("Vblank missing");
    for (uint32_t ip : {0x828999f0u, 0x82899a84u, 0x8289a190u, 0x8289a220u,
                        0x829b8c70u, 0x829b8efcu, 0x829b8f08u, 0x829b9194u})
        RuntimeFunctionEnter(ctx, base, ip);
    if (base[0x5400]) throw std::runtime_error("Interrupt inside a register helper");
    PPC_STORE_U64(0x54a0, uint64_t(-20000000ll));
    ctx.r3.u64 = 0x5480;
    ctx.r4.u64 = ctx.r5.u64 = ctx.r6.u64 = 0;
    ctx.r7.u64 = 0x54a0;
    __imp__KeWaitForSingleObject(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x5484))
        throw std::runtime_error("No vblank wakeup during guest wait");
    // Only the interrupt handler on this same thread can signal this handle.
    // No dispatcher event, timeout or spurious wake may complete the wait.
    const uint32_t handle = GetGuestObjects().CreateEvent(false, false).handle;
    std::memcpy(base + 0x54b0, &handle, sizeof(handle));
    ctx.r3.u64 = handle;
    ctx.r4.u64 = ctx.r5.u64 = 0;
    ctx.r6.u64 = 0x54a0;
    __imp__NtWaitForSingleObjectEx(ctx, base);
    std::memset(base + 0x54b0, 0, sizeof(handle));
    if (ctx.r3.u32 || GetGuestObjects().WaitForSingleObject(handle, true, 0) != 0x102 ||
        !GetGuestObjects().Close(handle))
        throw std::runtime_error("Vblank did not complete the auto-reset NT handle wait");
    std::puts("Guest CPU 2 vblank signalled an NT event during a handle wait");
    ctx.r3.u64 = ctx.r4.u64 = 0;
    __imp__VdSetGraphicsInterruptCallback(ctx, base);
    if (!base[0x5400] || ctx.r10.u32 != 42 || !tls || PPC_LOAD_U32(pcr) != tls ||
        base[pcr + 0x10c] != cpu) throw std::runtime_error("Vblank delivery or context restoration failed");
    std::puts("Guest GPU ring setup and CPU 2 vblank interrupt passed");
    const auto used = GetGuestMemoryAccounting().used_physical_pages();
    ctx.r3.u64 = 0x6100;
    ctx.r4.u64 = 0x61a0;
    __imp__VdPersistDisplay(ctx, base);
    if (ctx.r3.u32 != 1 || GetGuestMemoryAccounting().used_physical_pages() != used+1)
        throw std::runtime_error("Display persistence allocation failed");
    ctx.r4.u64 = PPC_LOAD_U32(0x61a0);
    __imp__MmFreePhysicalMemory(ctx, base);
    if (GetGuestMemoryAccounting().used_physical_pages() != used)
        throw std::runtime_error("Display persistence token leaked");
    ctx.r1.u64 = 0x6000;
    ctx.r3.u64 = ctx.r5.u64 = 0;
    ctx.r4.u64 = ctx.r6.u64 = ctx.r7.u64 = 0x050002d0;
    ctx.r8.u64 = ctx.r10.u64 = 7;
    ctx.r9.u64 = 0x6200;
    PPC_STORE_U32(0x6054, 0x6210);
    PPC_STORE_U32(0x6064, 0x6300);
    PPC_STORE_U32(0x606c, 9);
    __imp__VdInitializeScalerCommandBuffer(ctx, base);
    if (ctx.r3.u32 != 9 || PPC_LOAD_U32(0x6310) != 0x11960 ||
        PPC_LOAD_U32(0x6318) != 0x050002d0) throw std::runtime_error("Bad identity scaler");
    ctx.r3.u64 = 0x6100;
    ctx.r4.u64 = 0x61a0;
    __imp__VdGetSystemCommandBuffer(ctx, base);
    // Supply a linear RGBA8 source at a different alias from the GPU view.
    constexpr uint32_t surface = 0xc0400000, width = 1280, height = 720;
    const auto half = width * height * 2;
    RuntimeGeneratedMemset(base, base+surface, 0x20, half, __FILE__, __LINE__);
    RuntimeGeneratedMemset(base, base+surface+half, 0xd0, half, __FILE__, __LINE__);
    PPC_STORE_U32(0x6400, ((width / 32) << 22) | 2);
    PPC_STORE_U32(0x6404, surface | 6);
    PPC_STORE_U32(0x6408, ((height-1)<<13) | (width-1));
    PPC_STORE_U32(0x640c, 0x688 << 1);
    PPC_STORE_U32(0x6410, 0);
    PPC_STORE_U32(0x6414, 1 << 9);
    PPC_STORE_U32(0x6500, surface);
    PPC_STORE_U32(0x6504, 6);
    PPC_STORE_U32(0x6508, 0);
    PPC_STORE_U32(0x650c, width);
    PPC_STORE_U32(0x6510, height);
    PPC_STORE_U32(0x6054, 0x650c);
    PPC_STORE_U32(0x605c, 0x6510);
    const auto dst = 0xa0000000u + ring;
    ctx.r3.u64 = dst;
    ctx.r4.u64 = 0x6400;
    ctx.r5.u64 = 0;
    ctx.r6.u64 = 0x6100;
    ctx.r7.u64 = PPC_LOAD_U32(0x61a0);
    ctx.r8.u64 = 0x6500;
    ctx.r9.u64 = 0x6504;
    ctx.r10.u64 = 0x6508;
    for (auto invalid : {0xffd00000u, 0x6510u}) {
        PPC_STORE_U32(0x6054, invalid);
        try {
            __imp__VdSwap(ctx, base);
            throw std::runtime_error("Invalid swap accepted");
        } catch (const std::invalid_argument&) {}
        if (PPC_LOAD_U32(dst)) throw std::runtime_error("Rejected swap wrote partial commands");
    }
    PPC_STORE_U32(0x6054, 0x650c);
    __imp__VdSwap(ctx, base);
    if (PPC_LOAD_U32(dst+8) != 0x400006 || PPC_LOAD_U32(dst+28) != 0xc0036400 ||
        PPC_LOAD_U32(dst+36) != 0x400000 || PPC_LOAD_U32(dst+252) != 0x80000000 ||
        PPC_LOAD_U32(0x6404) != (surface|6)) throw std::runtime_error("Swap packet mismatch");
    // The same fetch descriptor will be submitted after changing the source.
    ctx.r3.u64 = dst + 256;
    __imp__VdSwap(ctx, base);
}

void ReverseGuestFrame(uint8_t* base) {
    // Write through a different alias to exercise dirty page invalidation.
    constexpr uint32_t surface = 0xa0400000, half = 1280*720*2;
    RuntimeGeneratedMemset(base, base+surface, 0xd0, half, __FILE__, __LINE__);
    RuntimeGeneratedMemset(base, base+surface+half, 0x20, half, __FILE__, __LINE__);
}
