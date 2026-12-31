#include "guest_memory.h"
#include "runtime_objects.h"
#include "runtime_sync.h"
#include <thread>
#include "runtime_filesystem.h"
#include <cstdlib>
#include <cstring>
#include "guest_dispatch.h"
#include <stdexcept>
#include <cstdio>
#include <fstream>

int main() {
    LinuxGuestMemory space;
    auto* base = space.data();
    volatile auto* bytes = base;
    bytes[0x80001000] = 42;
    if (bytes[0x90001000] != 42 || bytes[0x1000] != 0) return 1;
    bytes[0x7f001000] = 12;
    if (bytes[0xa0001000] != 12 || bytes[0xc0001000] != 12 ||
        bytes[0xe0000000] != 12 || bytes[0xe0001000] != 0) return 2;
    // The three ABI buffers form one message. The requested output length
    // may be shorter than the digest or larger than the fixed 20-byte result.
    {
        PPCContext digest{};
        constexpr uint8_t abc[] = {0xa9,0x99,0x3e,0x36,0x47,0x06,0x81,0x6a,0xba,0x3e,
                                   0x25,0x71,0x78,0x50,0xc2,0x6c,0x9c,0xd0,0xd8,0x9d};
        base[0x6000]='a'; base[0x6010]='b'; base[0x6020]='c';
        digest.r3.u64=0x6000; digest.r5.u64=0x6010; digest.r7.u64=0x6020;
        digest.r4.u64=digest.r6.u64=digest.r8.u64=1;
        digest.r9.u64=0x6040;
        for (unsigned limit : {0u,7u,20u,24u}) {
            std::memset(base+0x6040,0xfa,25);
            digest.r10.u64=limit;
            __imp__XeCryptSha(digest,base);
            const auto count=limit<20u ? limit : 20u;
            if (std::memcmp(base+0x6040,abc,count) || base[0x6040+count]!=0xfa) return 141;
        }
    }
    // Run the title's translated floating-point register restore across aliases.
    PPCContext ctx{};
    constexpr uint64_t value = 0x400921fb54442d18ull;
    PPC_STORE_U64(0xc0001000u, value);
    ctx.r12.u64 = 0xe0000008;
    {
        const PPCFuncMapping rows[] = {
            {0x8289a220, __restfpr_31},
            {0x820c0108, [](PPCContext& child, uint8_t* memory) {
                child.r3.u64 = 93;
                __imp__ExTerminateThread(child, memory);
            }},
            {0x820c0100, [](PPCContext& child, uint8_t* memory) {
                if (CurrentGuestThreadId() < 2 || !CurrentGuestThreadObject() ||
                    !child.r13.u32 || !child.r1.u32 || child.r3.u32 != 123)
                    throw std::runtime_error("Invalid guest thread environment");
                child.r3.u64 = 77;
            }},
            {0x820c0104, [](PPCContext& apc, uint8_t* memory) {
                if (apc.r3.u32 != 5 || apc.r4.u32 != 6 || apc.r5.u32 != 7)
                    throw std::runtime_error("Invalid APC arguments");
                memory[0x5500] = 1;
                apc.r10.u64 = 99;
            }},
            {0, nullptr}};
        LinuxGuestDispatch dispatch(base, rows,
            [](PPCContext& c, uint8_t*, uint32_t address) { c.r11.u64 = address; });
        // Native translated reserve/commit and release use big-endian
        // in/out words. Failed operations must leave both words intact.
        {
            PPCContext memory{};
            const auto allocate = [&](uint32_t a, uint32_t b, uint32_t flags) {
                memory.r3.u64 = a;
                memory.r4.u64 = b;
                memory.r5.u64 = flags;
                memory.r6.u64 = 4;
                memory.r7.u64 = 1;
                __imp__NtAllocateVirtualMemory(memory, base);
                return memory.r3.u32;
            };
            const auto release = [&] {
                memory.r3.u64 = 0x5000;
                memory.r4.u64 = 0x5004;
                memory.r5.u64 = 0x8000;
                memory.r6.u64 = 1;
                __imp__NtFreeVirtualMemory(memory, base);
                return memory.r3.u32;
            };
            PPC_STORE_U32(0x5000, 0);
            PPC_STORE_U32(0x5004, 0x5000);
            if (!allocate(0, 0x5004, 0x903000) || !allocate(0x5001, 0x5004, 0x903000) ||
                !allocate(0xa0001000, 0xc0001000, 0x903000) ||
                !allocate(0x5000, 0x5004, 0x1000) || PPC_LOAD_U32(0x5000) ||
                PPC_LOAD_U32(0x5004) != 0x5000) return 151;
            if (allocate(0x5000, 0x5004, 0x903000)) return 152;
            const uint32_t block = PPC_LOAD_U32(0x5000);
            if (block != LinuxVirtualMemory::limit - 65536 || PPC_LOAD_U32(0x5004) != 65536) return 153;
            PPC_STORE_U32(block, 0x12345678);
            PPC_STORE_U32(block + 65532, 0xffffffff);
            PPC_STORE_U32(0x5004, 0);
            if (release() || PPC_LOAD_U32(0x5004) != 65536 ||
                PPC_LOAD_U32(0x5000) != block || !release()) return 154;
            PPC_STORE_U32(0x5000, 0);
            if (allocate(0x5000, 0x5004, 0x103000) || PPC_LOAD_U32(0x5000) != block ||
                PPC_LOAD_U32(block) || PPC_LOAD_U32(block + 65532) || release()) return 155;
        }
        RuntimeIndirectDispatch(ctx, base, 0x8289a220);
        for (auto address : {0u, 0x8289a221u, 0x8289a224u, 0xffffffffu}) {
            try {
                RuntimeIndirectDispatch(ctx, base, address);
                return 25;
            } catch (const std::out_of_range&) {}
        }
        PPC_RUNTIME_FUNCTION_ENTER(kRuntimeFrameStart, ctx, base);
        if (ctx.r11.u32 != kRuntimeFrameStart) return 26;
        ctx.r13.u64 = InitializeMainGuestThread(base);
        const uint32_t pcr = ctx.r13.u32;
        const uint8_t original = base[pcr+0x18];
        ctx.r3.u64 = 0x5700;
        __imp__KfAcquireSpinLock(ctx, base);
        if (ctx.r3.u32 != original || PPC_LOAD_U32(0x5700) != pcr || base[pcr+0x18] != 2) return 65;
        ctx.r3.u64 = 0x5700;
        try { __imp__KfAcquireSpinLock(ctx, base); return 66; }
        catch (const std::runtime_error&) {}
        ctx.r4.u64 = original;
        __imp__KfReleaseSpinLock(ctx, base);
        if (PPC_LOAD_U32(0x5700) || base[pcr+0x18] != original) return 67;
        __imp__KeRaiseIrqlToDpcLevel(ctx, base);
        if (ctx.r3.u32 != original || base[pcr+0x18] != 2) return 68;
        ctx.r3.u64 = 0x5700;
        __imp__KeAcquireSpinLockAtRaisedIrql(ctx, base);
        __imp__KeReleaseSpinLockFromRaisedIrql(ctx, base);
        if (PPC_LOAD_U32(0x5700) || base[pcr+0x18] != 2) return 69;
        ctx.r3.u64 = original;
        __imp__KfLowerIrql(ctx, base);
        if (base[pcr+0x18] != original) return 70;
        ctx.r3.u64 = 1;
        __imp__KeEnableFpuExceptions(ctx, base);
        ctx.r3.u64 = 0;
        __imp__KeEnableFpuExceptions(ctx, base);
        __imp__KiApcNormalRoutineNop(ctx, base);
        PPC_STORE_U32(0x5800, 104);
        ctx.r3.u64 = 0x5800;
        __imp__MmQueryStatistics(ctx, base);
        if (ctx.r3.u32 || PPC_LOAD_U32(0x5804) != 131072 ||
            PPC_LOAD_U32(0x580c) > PPC_LOAD_U32(0x5804)) return 71;
        std::puts("Guest spin locks, IRQL, FPU and physical statistics passed");
        ctx.r3.u64 = 0x5600;
        ctx.r4.u64 = 0x20000;
        ctx.r5.u64 = 0x5610;
        ctx.r6.u64 = 0;
        ctx.r7.u64 = 0x820c0100;
        ctx.r8.u64 = 123;
        ctx.r9.u64 = 1;  // create suspended
        __imp__ExCreateThread(ctx, base);
        const auto worker = PPC_LOAD_U32(0x5600);
        GuestObjectInfo object{};
        const bool suspended = !ctx.r3.u32 && GetGuestObjects().GetObjectInfo(worker, &object)
            && GetGuestObjects().WaitForSingleObject(worker, true, 0) == 0x102;
        auto failWorker = [&] {
            dispatch.RequestStop();
            JoinGuestThreads();
            return 57;
        };
        ctx.r3.u64 = PPC_LOAD_U32(0x5610);
        ctx.r4.u64 = 0x5640;
        __imp__ObLookupThreadByThreadId(ctx, base);
        if (ctx.r3.u32 || PPC_LOAD_U32(0x5640) != object.guestObject) return failWorker();
        ctx.r3.u64 = object.guestObject;
        __imp__ObDereferenceObject(ctx, base);
        ctx.r3.u64 = object.guestObject;
        ctx.r4.u64 = 4;
        ctx.r5.u64 = 0x5640;
        __imp__KeSetAffinityThread(ctx, base);
        if (ctx.r3.u32) return failWorker();
        ctx.r3.u64 = object.guestObject;
        ctx.r4.s64 = 2;
        __imp__KeSetBasePriorityThread(ctx, base);
        if (ctx.r3.u32 == 0xc000000d) return failWorker();
        ctx.r3.u64 = worker;
        ctx.r4.u64 = 0x5640;
        __imp__NtSuspendThread(ctx, base);
        if (ctx.r3.u32 || PPC_LOAD_U32(0x5640) != 1) return failWorker();
        ctx.r3.u64 = object.guestObject;
        __imp__KeResumeThread(ctx, base);
        if (ctx.r3.u32 != 2) return failWorker();
        ctx.r3.u64 = worker;
        ctx.r4.u64 = 0x5620;
        __imp__NtResumeThread(ctx, base);
        if (ctx.r3.u32) dispatch.RequestStop();
        JoinGuestThreads();
        GuestThreadInfo state{};
        if (!suspended || ctx.r3.u32 || PPC_LOAD_U32(0x5620) != 1 ||
            !GetGuestObjects().GetThreadInfo(object.guestObject, &state) ||
            state.state != GuestThreadState::Terminated || state.exitCode != 77 ||
            !GetGuestObjects().Close(worker)) return 35;
        // Force the caller to drop the last handle before the worker can exit.
        for (bool explicitExit : {false, true}) {
            const auto early = StartGuestThread(ctx, base, 0x20000, 0,
                explicitExit ? 0x820c0108u : 0x820c0100u, 123, 1);
            if (!GetGuestObjects().Close(early.handle) ||
                GetGuestObjects().GetObjectInfo(early.handle, &object) ||
                !GetGuestObjects().GetThreadInfo(early.guestObject, &state) ||
                !ResumeGuestThread(early.guestObject, nullptr)) return failWorker();
            JoinGuestThreads();
            if (GuestRuntimeStopRequested() ||
                PPC_LOAD_U32(early.guestObject + 0x140) != (explicitExit ? 93u : 77u) ||
                GetGuestObjects().GetThreadInfo(early.guestObject, &state)) return 95;
        }
        std::puts("Last handle closed before return and explicit guest exit passed");
        __imp__KeEnterCriticalRegion(ctx, base);
        QueueGuestApc(0x820c0104, 5, 6, 7);
        if (!CurrentGuestApcDisableCount() || !HasPendingGuestApcs()) return 58;
        __imp__KeLeaveCriticalRegion(ctx, base);
        if (CurrentGuestApcDisableCount()) return 59;
        ctx.r5.u64 = 1;
        ctx.r10.u64 = 42;
        __imp__NtWaitForSingleObjectEx(ctx, base);
        if (ctx.r3.u32 != 0xc0 || bytes[0x5500] != 1 || ctx.r10.u32 != 42 ||
            HasPendingGuestApcs()) return 36;
        QueueGuestApc(0x820c0104, 5, 6, 7);
        PPC_STORE_U64(0x5900, uint64_t(-10000ll));
        ctx.r4.u64 = 0;
        ctx.r5.u64 = 0x5900;
        __imp__KeDelayExecutionThread(ctx, base);
        if (ctx.r3.u32 || !HasPendingGuestApcs()) return 77;
        ctx.r4.u64 = 1;
        __imp__KeDelayExecutionThread(ctx, base);
        if (ctx.r3.u32 != 0xc0 || HasPendingGuestApcs()) return 78;
        std::puts("Guest timed and alertable delay passed");
        ctx.r3.u64 = 0x5b00;
        __imp__XamSessionCreateHandle(ctx, base);
        const auto session = PPC_LOAD_U32(0x5b00);
        if (ctx.r3.u32 || !session) return 90;
        auto reference = [&] {
            ctx.r3.u64 = session;
            ctx.r4.u64 = 0x5b04;
            __imp__XamSessionRefObjByHandle(ctx, base);
            return ctx.r3.u32;
        };
        if (reference() || !PPC_LOAD_U32(0x5b04) ||
            !GetGuestObjects().DereferenceGuestObject(PPC_LOAD_U32(0x5b04)) ||
            !GetGuestObjects().Close(session) || reference() != 6 || PPC_LOAD_U32(0x5b04))
            return 91;
        auto friends = [&](uint32_t user, uint32_t request) {
            ctx.r3.u64 = user;
            ctx.r6.u64 = 0x5b08;
            ctx.r7.u64 = request;
            __imp__XamUserAreUsersFriends(ctx, base);
            return ctx.r3.u32;
        };
        PPC_STORE_U32(0x5b08, 42);
        if (friends(4, 0) != 0x57 || friends(1, 0) != 0x525 ||
            friends(0, 0xfffffffc) != 0x57 || PPC_LOAD_U32(0x5b08) != 42 ||
            friends(0, 0) || PPC_LOAD_U32(0x5b08)) return 92;
        if (friends(1, 0x5b10) != 0x3e5 || PPC_LOAD_U32(0x5b10) != 0x525 ||
            PPC_LOAD_U32(0x5b14) != 0xffffffff || !PPC_LOAD_U32(0x5b18) ||
            PPC_LOAD_U32(0x5b28) != 0x525) return 93;
        ctx.r8.u64 = 0x5b10;
        __imp__XamWriteGamerTile(ctx, base);
        if (ctx.r3.u32 != 0x3e5 || PPC_LOAD_U32(0x5b10) || PPC_LOAD_U32(0x5b14) ||
            !PPC_LOAD_U32(0x5b18) || PPC_LOAD_U32(0x5b28)) return 117;
        ctx.r8.u64 = 0xffcffffc;
        __imp__XamWriteGamerTile(ctx, base);
        if (ctx.r3.u32 != 0x57) return 118;
        constexpr uint32_t eventAddr = 0x5a00, semAddr = 0x5a20;
        GetGuestDispatcherEvents().Initialize(base, eventAddr, 0, false);
        ctx.r3.u64 = semAddr;
        ctx.r4.u64 = 0;
        ctx.r5.u64 = 2;
        __imp__KeInitializeSemaphore(ctx, base);
        PPC_STORE_U32(0x5a40, eventAddr);
        PPC_STORE_U32(0x5a44, semAddr);
        PPC_STORE_U64(0x5a50, 0);
        auto waitAny = [&](uint32_t type = 1, bool alertable = false) {
            ctx.r3.u64 = 2;
            ctx.r4.u64 = 0x5a40;
            ctx.r5.u64 = type;
            ctx.r6.u64 = ctx.r7.u64 = 0;
            ctx.r8.u64 = alertable;
            ctx.r9.u64 = 0x5a50;
            __imp__KeWaitForMultipleObjects(ctx, base);
            return ctx.r3.u32;
        };
        if (waitAny() != 0x102) return 79;
        ctx.r3.u64 = semAddr;
        ctx.r5.u64 = 2;
        __imp__KeReleaseSemaphore(ctx, base);
        if (ctx.r3.u32 || PPC_LOAD_U32(semAddr+4) != 2) return 80;
        PPC_STORE_U32(0x5a40, 0xffcffffc);
        if (waitAny() != 0xc000000d) return 81;
        PPC_STORE_U32(0x5a40, eventAddr);
        ctx.r3.u64 = eventAddr;
        __imp__KeSetEvent(ctx, base);
        if (ctx.r3.u32 || waitAny(0) || PPC_LOAD_U32(semAddr+4) != 1 ||
            waitAny() || waitAny()) return 82; // Notification event stays set.
        ctx.r3.u64 = semAddr;
        ctx.r5.u64 = 1;
        __imp__KeReleaseSemaphore(ctx, base);
        ctx.r3.u64 = eventAddr;
        __imp__KeResetEvent(ctx, base);
        if (ctx.r3.u32 != 1) return 83;
        QueueGuestApc(0x820c0104, 5, 6, 7);
        if (waitAny(1, true) != 0xc0 || HasPendingGuestApcs() ||
            waitAny() != 1 || waitAny() != 1 || waitAny() != 0x102) return 84;
        PPC_STORE_U64(0x5a50, uint64_t(-10000ll));
        if (waitAny() != 0x102) return 85;
        PPC_STORE_U64(0x5a50, uint64_t(-10000000ll));
        std::thread sender([base] {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            PPCContext signal{};
            signal.r3.u64 = 0x5a20;
            signal.r5.u64 = 1;
            __imp__KeReleaseSemaphore(signal, base);
        });
        const auto signalled = waitAny();
        sender.join();
        if (signalled != 1 || PPC_LOAD_U32(semAddr+4)) return 86;
        // A failed wait must never consume a ready auto-reset event.
        GetGuestDispatcherEvents().Initialize(base, eventAddr, 1, true);
        PPC_STORE_U64(0x5a50, 0);
        PPC_STORE_U32(0x5a40, semAddr);
        PPC_STORE_U32(0x5a44, eventAddr);
        if (waitAny(0) != 0x102 || PPC_LOAD_U32(eventAddr+4) != 1) return 87;
        PPC_STORE_U32(0x5a40, eventAddr);
        if (waitAny(0) != 0xc000000d || PPC_LOAD_U32(eventAddr+4) != 1) return 88;
        PPC_STORE_U32(0x5a40, semAddr);
        PPC_STORE_U64(0x5a50, uint64_t(-10000000ll));
        std::thread releaseAll([base] {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            GetGuestDispatcherSemaphores().Release(base, 0x5a20, 1);
        });
        const auto allReady = waitAny(0);
        releaseAll.join();
        if (allReady || PPC_LOAD_U32(eventAddr+4) || PPC_LOAD_U32(semAddr+4)) return 89;
        std::puts("Linux guest dispatcher timeout, APC, WaitAny and mixed WaitAll passed");
        __imp__KeTlsAlloc(ctx, base);
        const auto slot = ctx.r3.u32;
        ctx.r4.u64 = 987;
        __imp__KeTlsSetValue(ctx, base);
        if (!ctx.r3.u32) return 37;
        ctx.r3.u64 = slot;
        __imp__KeTlsGetValue(ctx, base);
        if (ctx.r3.u32 != 987) return 38;
        ctx.r3.u64 = slot;
        __imp__KeTlsFree(ctx, base);
        if (!ctx.r3.u32) return 39;
        std::puts("Guest suspended worker, resume, exit code, APC context and TLS passed");
        auto& objects = GetGuestObjects();
        const auto eventHandle = objects.CreateEvent(false, false).handle;
        const auto timerHandle = objects.CreateTimer(false).handle;
        auto ntWait = [&](uint32_t handle, int64_t interval) {
            PPC_STORE_U64(0x5900, uint64_t(interval));
            ctx.r3.u64 = handle;
            ctx.r4.u64 = ctx.r5.u64 = 0;
            ctx.r6.u64 = 0x5900;
            __imp__NtWaitForSingleObjectEx(ctx, base);
            return ctx.r3.u32;
        };
        // A dispatcher wake alone must not complete a handle wait. The timer
        // is initially disarmed and its new expiry must shorten the deadline.
        std::thread producer([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
            GetGuestDispatcherWaitCoordinator().Notify();
            objects.SetEvent(eventHandle, nullptr);
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
            objects.SetTimer(timerHandle, -20000, 0, nullptr);
        });
        const auto signalledEvent = ntWait(eventHandle, -10000000);
        const auto firedTimer = ntWait(timerHandle, -10000000);
        producer.join();
        if (signalledEvent || firedTimer || ntWait(eventHandle, 0) != 0x102 ||
            ntWait(timerHandle, 0) != 0x102) return 91;
        const auto before = std::chrono::steady_clock::now();
        if (ntWait(eventHandle, -5000) != 0x102 ||
            std::chrono::steady_clock::now() - before < std::chrono::microseconds(500))
            return 92;
        unsigned pumps = 0;
        const auto callback = objects.WaitWithInterrupts(eventHandle, true, -1000000, [&] {
            if (!pumps++) return GuestObjects::WaitDelivery::Pending;
            objects.SetEvent(eventHandle, nullptr);
            return GuestObjects::WaitDelivery::UserApc;
        });
        if (callback != 0xc0 || pumps != 2 || ntWait(eventHandle, 0) ||
            !objects.Close(eventHandle) || !objects.Close(timerHandle)) return 93;
        std::puts("Linux handle event, timer rearm, sub-millisecond timeout and APC wake passed");
        const auto blocked = GetGuestObjects().CreateEvent(false, false);
        std::atomic<bool> started{false}, stopped{false};
        std::thread waiter([&] {
            started = true;
            try {
                GetGuestObjects().WaitForSingleObject(blocked.handle, false, 0);
            } catch (const GuestRuntimeStop&) { stopped = true; }
        });
        std::atomic<bool> interruptibleStarted{false}, interruptibleStopped{false};
        std::thread interruptible([&] {
            try {
                objects.WaitWithInterrupts(blocked.handle, false, 0, [&] {
                    interruptibleStarted = true;
                    return GuestObjects::WaitDelivery::Idle;
                });
            } catch (const GuestRuntimeStop&) { interruptibleStopped = true; }
        });
        while (!started.load() || !interruptibleStarted.load()) std::this_thread::yield();
        dispatch.RequestStop();
        waiter.join();
        interruptible.join();
        if (!stopped || !interruptibleStopped || !GetGuestObjects().Close(blocked.handle)) return 29;
        try { RuntimeDb16Cyc(); return 27; } catch (const GuestRuntimeStop&) {}
        try { RuntimeIndirectDispatch(ctx, base, 0x8289a220); return 28; }
        catch (const GuestRuntimeStop&) {}
    }
    std::puts("Indirect dispatch, entry callback, invalid targets and stop passed");
    if (ctx.f31.u64 != value || bytes[0xa0001000] != 0x40) return 3;
    ctx.r4.u64 = 4097;
    ctx.r5.u64 = 4;
    ctx.r6.u64 = 0x1000;
    ctx.r7.u64 = 0x3ffff;
    ctx.r8.u64 = 0x10000;
    __imp__MmAllocatePhysicalMemoryEx(ctx, base);
    const uint32_t address = ctx.r3.u32;
    if (address != 0xa0010000u) return 4;
    __imp__MmQueryAllocationSize(ctx, base);
    if (ctx.r3.u32 != 8192) return 5;
    ctx.r3.u64 = address + 4128;
    __imp__MmQueryAddressProtect(ctx, base);
    if (ctx.r3.u32 != 4) return 6;
    ctx.r3.u64 = address;
    __imp__MmGetPhysicalAddress(ctx, base);
    if (ctx.r3.u32 != 0x10000) return 7;
    ctx.r4.u64 = address;
    __imp__MmFreePhysicalMemory(ctx, base);
    ctx.r3.u64 = address;
    __imp__MmQueryAllocationSize(ctx, base);
    if (ctx.r3.u32 != 0) return 8;
    __imp__KeQueryPerformanceFrequency(ctx, base);
    if (ctx.r3.u64 != 50'000'000u) return 9;
    constexpr uint32_t timestamp = 0x4000, fields = 0x4100;
    constexpr uint64_t unixEpoch = 116444736000000000ull;
    ctx.r3.u64 = timestamp;
    __imp__KeQuerySystemTime(ctx, base);
    if (PPC_LOAD_U64(timestamp) <= unixEpoch) return 10;
    PPC_STORE_U64(timestamp, unixEpoch);
    ctx.r3.u64 = timestamp;
    ctx.r4.u64 = fields;
    __imp__RtlTimeToTimeFields(ctx, base);
    if (PPC_LOAD_U16(fields) != 1970 || PPC_LOAD_U16(fields + 14) != 4) return 11;
    ctx.r3.u64 = fields;
    ctx.r4.u64 = timestamp + 8;
    __imp__RtlTimeFieldsToTime(ctx, base);
    if (!ctx.r3.u32 || PPC_LOAD_U64(timestamp + 8) != unixEpoch) return 12;
    PPC_STORE_U16(fields + 2, 2);
    PPC_STORE_U16(fields + 4, 29);
    ctx.r3.u64 = fields;
    __imp__RtlTimeFieldsToTime(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U64(timestamp + 8) != unixEpoch) return 13;
    ctx.r3.u64 = 0xa0006000;
    ctx.r4.u64 = 8;
    ctx.r5.u64 = 0x41424300;
    __imp__RtlFillMemoryUlong(ctx, base);
    if (PPC_LOAD_U32(0xc0006004) != 0x41424300) return 14;
    ctx.r3.u64 = 0x5000;
    ctx.r4.u64 = 0xa0006000;
    __imp__RtlInitAnsiString(ctx, base);
    if (PPC_LOAD_U16(0x5000) != 3 || PPC_LOAD_U32(0x5004) != 0xa0006000) return 15;
    ctx.r3.u64 = 0x5100;
    ctx.r4.u64 = 5;
    ctx.r5.u64 = 0x5200;
    ctx.r6.u64 = 0xa0006000;
    ctx.r7.u64 = 3;
    __imp__RtlMultiByteToUnicodeN(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x5200) != 4 || PPC_LOAD_U16(0x5102) != 'B') return 16;
    ctx.r3.u64 = 0x5000;
    ctx.r4.u64 = 0x5100;
    __imp__RtlInitUnicodeString(ctx, base);
    if (PPC_LOAD_U16(0x5000) != 4 || PPC_LOAD_U16(0x5002) != 6) return 17;
    ctx.r3.u64 = 'Q';
    __imp__RtlLowerChar(ctx, base);
    if (ctx.r3.u32 != 'q') return 18;
    std::puts("Guest aliases, translated restore, physical memory, clocks and strings passed");
    auto pattern = (std::filesystem::temp_directory_path() / "estacado-guest-XXXXXX").string();
    if (!mkdtemp(pattern.data())) return 19;
    struct Cleanup {
        std::filesystem::path root;
        ~Cleanup() {
            GetGuestFileSystem().ResetForTests();
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
    } cleanup{pattern};
    GetGuestFileSystem().SetGameRoot(pattern);
    if (!GetGuestFileSystem().RegisterHostMount("save:", pattern)) return 20;
    constexpr char path[] = "save:\\test.bin";
    std::memcpy(base + 0x6100, path, sizeof(path));
    ctx.r3.u64 = 0x6200;
    ctx.r4.u64 = 0x6100;
    __imp__RtlInitAnsiString(ctx, base);
    PPC_STORE_U32(0x6304, 0x6200);
    ctx.r1.u64 = 0x70000000;
    PPC_STORE_U32(0x70000054, 0x20);
    auto open = [&](bool create, bool synchronous = true) {
        ctx.r3.u64 = 0x6400;
        ctx.r4.u64 = create ? 0x40000000 : 0x80000000;
        ctx.r5.u64 = 0x6300;
        ctx.r6.u64 = 0x6500;
        ctx.r8.u64 = synchronous ? 0x20 : 0;
        ctx.r10.u64 = 2;
        if (create) __imp__NtCreateFile(ctx, base);
        else __imp__NtOpenFile(ctx, base);
        return ctx.r3.u32 == 0 ? PPC_LOAD_U32(0x6400) : 0;
    };
    auto transfer = [&](uint32_t handle, bool write, uint32_t event) {
        ctx.r3.u64 = handle;
        ctx.r4.u64 = event;
        ctx.r5.u64 = ctx.r6.u64 = ctx.r10.u64 = 0;
        ctx.r7.u64 = 0x6500;
        ctx.r8.u64 = 0xa0007000;
        ctx.r9.u64 = 4;
        if (write) __imp__NtWriteFile(ctx, base);
        else __imp__NtReadFile(ctx, base);
        return ctx.r3.u32;
    };
    ctx.r3.u64 = 0x8000;
    __imp__XGetVideoMode(ctx, base);
    ctx.r3.u64 = 0x8100;
    __imp__VdQueryVideoMode(ctx, base);
    if (std::memcmp(base + 0x8000, base + 0x8100, 48) ||
        PPC_LOAD_U32(0x8000) != 1280 || PPC_LOAD_U32(0x8004) != 720 ||
        PPC_LOAD_U32(0x8014) != 0x42700000 || PPC_LOAD_U32(0x802c)) return 50;
    ctx.r3.u64 = 0x8200;
    __imp__VdGetCurrentDisplayInformation(ctx, base);
    if (PPC_LOAD_U16(0x8200) != 1280 || PPC_LOAD_U16(0x8202) != 720 ||
        PPC_LOAD_U16(0x8256) != 1280 || PPC_LOAD_U32(0x824c) != 0x42700000) return 51;
    ctx.r3.u64 = 0x8300;
    ctx.r4.u64 = 0x8304;
    __imp__VdGetCurrentDisplayGamma(ctx, base);
    if (PPC_LOAD_U32(0x8300) != 2 || PPC_LOAD_U32(0x8304) != 0x400e38e4) return 52;
    __imp__VdQueryVideoFlags(ctx, base);
    if (ctx.r3.u32 != 3) return 53;
    __imp__XGetAVPack(ctx, base);
    if (ctx.r3.u32 != 6) return 54;
    __imp__XGetGameRegion(ctx, base);
    if (ctx.r3.u32 != 0xffff) return 55;
    __imp__XamGetSystemVersion(ctx, base);
    if (ctx.r3.u32 != 0x20167f20) return 56;
    std::puts("Guest display mode, display information, gamma, region and version passed");
    const auto output = open(true);
    PPC_STORE_U32(0xa0007000, 0x12345678);
    if (!output || transfer(output, true, 0) || PPC_LOAD_U32(0x6504) != 4) return 21;
    ctx.r3.u64 = output;
    ctx.r4.u64 = 0x6500;
    __imp__NtFlushBuffersFile(ctx, base);
    if (ctx.r3.u32 || !GetGuestFileSystem().Close(output)) return 22;
    auto poll = [&](uint32_t handle) {
        ctx.r3.u64 = handle;
        ctx.r4.u64 = ctx.r5.u64 = 0;
        ctx.r6.u64 = 0x6800;
        PPC_STORE_U64(0x6800, 0);
        __imp__NtWaitForSingleObjectEx(ctx, base);
        return ctx.r3.u32;
    };
    auto closeHandle = [&](uint32_t handle) {
        ctx.r3.u64 = handle;
        __imp__NtClose(ctx, base);
        return ctx.r3.u32;
    };
    ctx.r3.u64 = 0x6600;
    ctx.r4.u64 = 0;
    ctx.r5.u64 = 1;
    ctx.r6.u64 = 0;
    __imp__NtCreateEvent(ctx, base);
    const auto event = PPC_LOAD_U32(0x6600);
    if (ctx.r3.u32 || poll(event) != 0x102) return 30;
    {
        std::string payload(4096, 'A');
        payload += "xyz";
        std::ofstream(pattern + "/scatter.dat", std::ios::binary) << payload;
        const auto scatter = GetGuestFileSystem().OpenGameFile("save:\\scatter.dat", true);
        const auto asyncScatter = GetGuestFileSystem().OpenGameFile("save:\\scatter.dat", false);
        if (!scatter || !asyncScatter) return 110;
        auto readPages = [&](uint32_t handle, uint32_t off, uint32_t ev) {
            ctx.r3.u64 = handle;
            ctx.r4.u64 = ev;
            ctx.r5.u64 = ctx.r6.u64 = 0;
            ctx.r7.u64 = 0x6500;
            ctx.r8.u64 = 0x6900;
            ctx.r9.u64 = 4100;
            ctx.r10.u64 = off;
            __imp__NtReadFileScatter(ctx, base);
            return ctx.r3.u32;
        };
        PPC_STORE_U32(0x6900, 0xa0030000);
        PPC_STORE_U32(0x6904, 0xffcffffe); // Crosses the unmapped upper bound.
        PPC_STORE_U32(0xa0030000, 0);
        if (readPages(scatter, 0, 0) != 0xc000000d || PPC_LOAD_U32(0xa0030000)) return 111;
        PPC_STORE_U32(0x6904, 0x20000);
        PPC_STORE_U32(0x20000, 0xffffffff);
        if (readPages(scatter, 0, 0) || PPC_LOAD_U32(0x6504) != 4099 ||
            std::memcmp(base + 0xc0030000, payload.data(), 4096) ||
            PPC_LOAD_U32(0x20000) != 0x78797aff) return 112;
        if (readPages(scatter, 0, 0) || PPC_LOAD_U32(0x6504)) return 113;
        PPC_STORE_U64(0x6910, 1);
        if (readPages(scatter, 0x6910, 0) || PPC_LOAD_U32(0x6504) != 4098 ||
            PPC_LOAD_U32(0x20000) != 0x797a7aff || bytes[0xc0030fff] != 'x') return 114;
        // Overlap the list with the first destination. The second pointer
        // must have been captured before the first page was published.
        PPC_STORE_U64(0x6910, 0);
        PPC_STORE_U32(0x6900, 0x6900);
        if (readPages(scatter, 0x6910, 0) || PPC_LOAD_U32(0x6900) != 0x41414141 ||
            PPC_LOAD_U32(0x20000) != 0x78797aff) return 116;
        PPC_STORE_U32(0x6900, 0xa0030000);
        PPC_STORE_U32(0x6904, 0x20000);
        if (readPages(asyncScatter, 0, 0) != 0xc0000002 ||
            readPages(asyncScatter, 0, event) != 0x103 || PPC_LOAD_U32(0x6500) ||
            PPC_LOAD_U32(0x6504) != 4099 || poll(event) || poll(event) != 0x102 ||
            closeHandle(asyncScatter) || closeHandle(scatter)) return 115;
        std::puts("Scatter file ranges, cursor, EOF, aliases and event completion passed");
    }
    ctx.r3.u64 = event;
    ctx.r4.u64 = 0;
    ctx.r5.u64 = 1;
    __imp__NtDuplicateObject(ctx, base);
    if (ctx.r3.u32 != 0xc000000d || poll(event) != 0x102) return 60;
    ctx.r3.u64 = event;
    ctx.r4.u64 = 0x6700;
    ctx.r5.u64 = 0;
    __imp__NtDuplicateObject(ctx, base);
    const auto copy = PPC_LOAD_U32(0x6700);
    if (ctx.r3.u32 || !copy || copy == event) return 61;
    ctx.r3.u64 = copy;
    ctx.r4.u64 = 0;
    ctx.r5.u64 = 0x6700;
    __imp__ObReferenceObjectByHandle(ctx, base);
    const auto pointer = PPC_LOAD_U32(0x6700);
    if (ctx.r3.u32 || !pointer || closeHandle(copy)) return 62;
    ctx.r3.u64 = pointer;
    ctx.r4.u64 = 0x6700;
    __imp__ObOpenObjectByPointer(ctx, base);
    const auto reopened = PPC_LOAD_U32(0x6700);
    if (ctx.r3.u32 || !reopened || poll(reopened) != 0x102) return 63;
    ctx.r3.u64 = pointer;
    __imp__ObDereferenceObject(ctx, base);
    if (!GetGuestObjects().SetEvent(reopened, nullptr) || poll(event) || closeHandle(reopened)) return 64;
    std::puts("Guest handle duplication, reference, reopen and shared event state passed");
    const auto input = open(false);
    PPC_STORE_U32(0xa0007000, 0);
    if (!input || transfer(input, false, 1) != 0xc0000008u ||
        PPC_LOAD_U32(0xa0007000) != 0) return 23;
    if (transfer(input, false, event) || poll(event) || poll(event) != 0x102 || PPC_LOAD_U32(0x6504) != 4 ||
        PPC_LOAD_U32(0xc0007000) != 0x12345678 || closeHandle(input) || closeHandle(event)) return 24;
    ctx.r3.u64 = 0x6600;
    ctx.r4.u64 = ctx.r5.u64 = 0;
    ctx.r6.u64 = 2;
    __imp__NtCreateSemaphore(ctx, base);
    const auto sem = PPC_LOAD_U32(0x6600);
    if (ctx.r3.u32 || poll(sem) != 0x102) return 31;
    ctx.r3.u64 = sem;
    ctx.r4.u64 = 2;
    ctx.r5.u64 = 0x6700;
    __imp__NtReleaseSemaphore(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x6700) || poll(sem) || poll(sem) ||
        poll(sem) != 0x102 || closeHandle(sem)) return 32;
    ctx.r3.u64 = 0x6600;
    ctx.r4.u64 = 0;
    ctx.r5.u64 = 1;
    __imp__NtCreateTimer(ctx, base);
    const auto timer = PPC_LOAD_U32(0x6600);
    if (ctx.r3.u32 || poll(timer) != 0x102) return 33;
    ctx.r3.u64 = timer;
    ctx.r4.u64 = 0x6800;
    ctx.r5.u64 = ctx.r9.u64 = ctx.r10.u64 = 0;
    __imp__NtSetTimerEx(ctx, base);
    if (ctx.r3.u32 || poll(timer) || poll(timer) != 0x102 || closeHandle(timer)) return 34;
    {
        const PPCFuncMapping rows[] = {
            {0x820c0104, [](PPCContext& apc, uint8_t* memory) {
                if (apc.r4.u32 == 0x6500 && apc.r5.u32 == 0) {
                    if (apc.r3.u32 == 0x55) memory[0x5501] = 1;
                    if (!apc.r3.u32) memory[0x5502] = 1;
                }
            }},
            {0, nullptr}};
        LinuxGuestDispatch dispatch(base, rows, [](PPCContext&, uint8_t*, uint32_t) {});
        const auto async = open(false, false);
        PPC_STORE_U32(0xa0007000, 0);
        if (!async || !transfer(async, false, 0) || PPC_LOAD_U32(0xa0007000)) return 41;
        ctx.r3.u64 = async;
        ctx.r4.u64 = ctx.r10.u64 = 0;
        ctx.r5.u64 = 0x820c0105; // Low bit tags a completion routine.
        ctx.r6.u64 = 0x55;
        ctx.r7.u64 = 0x6500;
        ctx.r8.u64 = 0xa0007000;
        ctx.r9.u64 = 4;
        __imp__NtReadFile(ctx, base);
        if (ctx.r3.u32 != 0x103 || PPC_LOAD_U32(0x6500) || PPC_LOAD_U32(0x6504) != 4 ||
            PPC_LOAD_U32(0xc0007000) != 0x12345678 || bytes[0x5501] || !HasPendingGuestApcs()) return 42;
        ctx.r5.u64 = 1;
        __imp__NtWaitForSingleObjectEx(ctx, base);
        if (ctx.r3.u32 != 0xc0 || bytes[0x5501] != 1 || HasPendingGuestApcs() || closeHandle(async)) return 43;
        const auto noContext = open(false, false);
        if (!noContext) return 44;
        ctx.r3.u64 = noContext;
        ctx.r4.u64 = ctx.r6.u64 = ctx.r10.u64 = 0;
        ctx.r5.u64 = 0x820c0104;
        ctx.r7.u64 = 0x6500;
        ctx.r8.u64 = 0xa0007000;
        ctx.r9.u64 = 4;
        __imp__NtReadFile(ctx, base);
        if (ctx.r3.u32 != 0x103 || !HasPendingGuestApcs()) return 45;
        ctx.r5.u64 = 1;
        __imp__NtWaitForSingleObjectEx(ctx, base);
        if (ctx.r3.u32 != 0xc0 || !bytes[0x5502] || HasPendingGuestApcs() || closeHandle(noContext)) return 46;
        std::puts("Guest file completion queued and delivered on alertable wait");
    }
    ctx.r3.u64 = 0x6300;
    ctx.r4.u64 = 0x8400;
    __imp__NtQueryFullAttributesFile(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U64(0x8428) != 4) return 72;
    const auto dir = GetGuestFileSystem().OpenGameDirectory("save:");
    if (!dir) return 73;
    constexpr char search[] = "*.bin";
    std::memcpy(base+0x8500, search, sizeof(search));
    ctx.r3.u64 = 0x8600;
    ctx.r4.u64 = 0x8500;
    __imp__RtlInitAnsiString(ctx, base);
    auto query = [&](bool restart, bool named, uint32_t capacity) {
        ctx.r3.u64 = dir;
        ctx.r4.u64 = ctx.r5.u64 = ctx.r6.u64 = 0;
        ctx.r7.u64 = 0x8700;
        ctx.r8.u64 = 0x8800;
        ctx.r9.u64 = capacity;
        ctx.r10.u64 = named ? 0x8600 : 0;
        PPC_STORE_U32(ctx.r1.u32+0x54, restart ? 1 : 0);
        __imp__NtQueryDirectoryFile(ctx, base);
        return ctx.r3.u32;
    };
    if (query(true, true, 16) != 0xc0000004 || query(true, true, 128) ||
        PPC_LOAD_U64(0x8828) != 4 || PPC_LOAD_U32(0x883c) != 8 ||
        std::memcmp(base+0x8840, "test.bin", 8) || PPC_LOAD_U32(0x8704) != 128)
        return 74;
    if (query(false, false, 128) != 0x80000006) return 75;
    __imp__RtlNtStatusToDosError(ctx, base);
    if (ctx.r3.u32 != 18 || query(true, false, 128) || closeHandle(dir)) return 76;
    std::puts("Guest file attributes, wildcard scan, continuation, restart and DOS errors passed");
    auto descriptor = [&](uint32_t addr, const char* value) {
        std::memcpy(base + addr + 8, value, std::strlen(value)+1);
        ctx.r3.u64 = addr;
        ctx.r4.u64 = addr + 8;
        __imp__RtlInitAnsiString(ctx, base);
    };
    descriptor(0x9c00, "\\??\\xbmovie:");
    descriptor(0x9c40, "D:");
    auto linkStatus = [&](bool create, uint32_t target = 0x9c40) {
        ctx.r3.u64 = 0x9c00;
        ctx.r4.u64 = target;
        if (create) __imp__ObCreateSymbolicLink(ctx, base);
        else __imp__ObDeleteSymbolicLink(ctx, base);
        return ctx.r3.u32;
    };
    GuestFileAttributes linked{};
    auto resolves = [&] { return GetGuestFileSystem().QueryGamePath("xbmovie:\\test.bin", &linked); };
    if (linkStatus(true, 0xffcffffd) != 0xc000000d || resolves() ||
        linkStatus(true) || !resolves()) return 127;
    descriptor(0x9c40, "missing:");
    if (linkStatus(true) || !resolves() || linkStatus(false) || resolves() ||
        linkStatus(false) != 0xc0000001) return 128;
    std::puts("Guest DOS alias validation, resolution, duplicate and removal passed");
    std::puts("Guest event completion, semaphore, timer, handle close and stop wakeup passed");
    ResetGuestRuntimeStop();
    std::memcpy(base + 0x9900, "%d%d%d%d%d%d %S", sizeof("%d%d%d%d%d%d %S"));
    PPC_STORE_U16(0x9a00, 0x0416);
    PPC_STORE_U16(0x9a02, 0);
    ctx.r1.u64 = 0x70000000;
    PPC_STORE_U64(0x70000050, 0x9a00);
    ctx.r3.u64 = 0x9800;
    ctx.r4.u64 = 0x9900;
    ctx.r5.u64 = 1; ctx.r6.u64 = 2; ctx.r7.u64 = 3;
    ctx.r8.u64 = 4; ctx.r9.u64 = 5; ctx.r10.u64 = 6;
    __imp__sprintf(ctx, base);
    if (ctx.r3.s64 != 9 || std::memcmp(base+0x9800, "123456 \xd0\x96", 10)) return 119;
    std::memcpy(base+0x9900, "%08x", 5);
    PPC_STORE_U64(0x9b00, 0x1234abcd);
    auto bounded = [&](uint32_t dest, uint32_t capacity, uint32_t list) {
        ctx.r3.u64 = dest; ctx.r4.u64 = capacity;
        ctx.r5.u64 = 0x9900; ctx.r6.u64 = list;
        __imp___vsnprintf(ctx, base);
        return ctx.r3.s64;
    };
    PPC_STORE_U8(0x9804, '!');
    if (bounded(0x9800, 4, 0x9b00) != -1 || std::memcmp(base+0x9800, "1234!", 5) ||
        bounded(0x9800, 9, 0x9b00) != 8 || std::memcmp(base+0x9800, "1234abcd", 9) ||
        bounded(0xffcffffc, 9, 0x9b00) != -1 || bounded(0x9800, 9, 0xfffffffc) != -1) return 120;
    ctx.r4.u64 = 0;
    ctx.r5.u64 = 0x9a00;
    try { __imp__XamShowMessageBoxUIEx(ctx, base); return 121; }
    catch (const std::runtime_error& e) { if (!std::strstr(e.what(), "\xd0\x96")) return 122; }
    try { __imp__XamShowDirtyDiscErrorUI(ctx, base); return 123; }
    catch (const std::runtime_error& e) { if (!std::strstr(e.what(), "read error")) return 124; }
    ctx.r3.u64 = 0x9b04;
    try { __imp__RtlRaiseException(ctx, base); return 125; }
    catch (const std::runtime_error& e) { if (!std::strstr(e.what(), "1234abcd")) return 126; }
    std::puts("Guest printf registers, varargs, wide text and fatal diagnostics passed");
    ctx.r3.u64 = 0xABC;
    try { __imp__KeBugCheck(ctx, base); return 77; }
    catch (const std::runtime_error& error) {
        if (!std::strstr(error.what(), "00000abc") || LinuxExitRequested()) return 78;
    }
    for (auto* terminate : {__imp__XamLoaderTerminateTitle, __imp__XamLoaderLaunchTitle,
                            __imp__HalReturnToFirmware}) {
        ResetGuestRuntimeStop();
        try { terminate(ctx, base); return 79; }
        catch (const GuestRuntimeStop&) {
            if (!GuestRuntimeStopRequested() || !LinuxExitRequested()) return 80;
        }
    }
    std::puts("Guest synchronous create, write, flush, reopen and physical-buffer read passed");
    return 0;
}
