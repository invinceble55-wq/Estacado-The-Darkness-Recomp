#include "runtime_memory_access.h"
#include "runtime_filesystem.h"
#include "runtime_objects.h"
#include "runtime_threads.h"
#include "runtime_sync.h"
#include "runtime_tls.h"
#include <iostream>
#include <chrono>
#include <algorithm>
#include <array>
#include <span>
#include "runtime_function_trace.h"
#include <thread>
#include "video.h"
#include "ppc_recomp_shared.h"

namespace {
constexpr uint32_t unsupported = 0xc0000002u;
constexpr uint32_t invalidHandle = 0xc0000008u;
constexpr uint32_t invalidArgument = 0xc000000du;
bool ValidOutput(uint32_t address, uint32_t size) {
    return address && !(address & (size - 1)) && address <= 0xffd00000u - size &&
           !IsRuntimeMmioAddress(address);
}
}

PPC_FUNC(__imp__NtCreateEvent) {
    const auto out = ctx.r3.u32;
    if (ctx.r4.u32) { ctx.r3.u64 = unsupported; return; }
    if (!ValidOutput(out, 4) || ctx.r5.u32 > 1) { ctx.r3.u64 = invalidArgument; return; }
    const auto event = GetGuestObjects().CreateEvent(!ctx.r5.u32, ctx.r6.u32 != 0);
    PPC_STORE_U32(out, event.handle);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__NtSetEvent) {
    uint32_t previous{};
    if (ctx.r4.u32 && !ValidOutput(ctx.r4.u32, 4)) { ctx.r3.u64 = invalidArgument; return; }
    if (!GetGuestObjects().SetEvent(ctx.r3.u32, &previous)) { ctx.r3.u64 = invalidHandle; return; }
    if (ctx.r4.u32) PPC_STORE_U32(ctx.r4.u32, previous);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__NtClearEvent) {
    ctx.r3.u64 = GetGuestObjects().ClearEvent(ctx.r3.u32) ? 0 : invalidHandle;
}

PPC_FUNC(__imp__NtCreateSemaphore) {
    const auto out = ctx.r3.u32;
    if (ctx.r4.u32) { ctx.r3.u64 = unsupported; return; }
    if (!ValidOutput(out, 4) || !ctx.r6.u32 || ctx.r5.u32 > ctx.r6.u32) {
        ctx.r3.u64 = invalidArgument;
        return;
    }
    const auto sem = GetGuestObjects().CreateSemaphore(ctx.r5.u32, ctx.r6.u32);
    PPC_STORE_U32(out, sem.handle);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__NtReleaseSemaphore) {
    uint32_t previous{};
    if (ctx.r5.u32 && !ValidOutput(ctx.r5.u32, 4)) { ctx.r3.u64 = invalidArgument; return; }
    ctx.r3.u64 = GetGuestObjects().ReleaseSemaphore(ctx.r3.u32, ctx.r4.u32, &previous);
    if (ctx.r5.u32) PPC_STORE_U32(ctx.r5.u32, previous);
}

PPC_FUNC(__imp__NtCreateTimer) {
    const auto out = ctx.r3.u32;
    if (ctx.r4.u32) { ctx.r3.u64 = unsupported; return; }
    if (!ValidOutput(out, 4) || ctx.r5.u32 > 1) { ctx.r3.u64 = invalidArgument; return; }
    const auto timer = GetGuestObjects().CreateTimer(!ctx.r5.u32);
    PPC_STORE_U32(out, timer.handle);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__NtSetTimerEx) {
    if (ctx.r5.u32) { ctx.r3.u64 = unsupported; return; }
    if (!ValidOutput(ctx.r4.u32, 8) || ctx.r9.u32 > INT32_MAX ||
        (ctx.r10.u32 && !ValidOutput(ctx.r10.u32, 1))) {
        ctx.r3.u64 = invalidArgument;
        return;
    }
    bool previous{};
    const auto due = static_cast<int64_t>(PPC_LOAD_U64(ctx.r4.u32));
    ctx.r3.u64 = GetGuestObjects().SetTimer(ctx.r3.u32, due, ctx.r9.u32, &previous);
    if (!ctx.r3.u32 && ctx.r10.u32) PPC_STORE_U8(ctx.r10.u32, previous ? 1 : 0);
}

PPC_FUNC(__imp__NtCancelTimer) {
    bool previous{};
    if (ctx.r4.u32 && !ValidOutput(ctx.r4.u32, 1)) { ctx.r3.u64 = invalidArgument; return; }
    ctx.r3.u64 = GetGuestObjects().CancelTimer(ctx.r3.u32, &previous);
    if (!ctx.r3.u32 && ctx.r4.u32) PPC_STORE_U8(ctx.r4.u32, previous ? 1 : 0);
}

PPC_FUNC(__imp__NtWaitForSingleObjectEx) {
    const auto timeout = ctx.r6.u32;
    if (ctx.r5.u32 && !CurrentGuestApcDisableCount() && DeliverGuestApcs(ctx, base)) {
        ctx.r3.u64 = 0xc0u;  // STATUS_USER_APC
        return;
    }
    if (timeout && !ValidOutput(timeout, 8)) { ctx.r3.u64 = invalidArgument; return; }
    const bool alertable = ctx.r5.u32 != 0;
    const auto interval = timeout ? static_cast<int64_t>(PPC_LOAD_U64(timeout)) : 0;
    ctx.r3.u64 = GetGuestObjects().WaitWithInterrupts(ctx.r3.u32, timeout != 0, interval, [&] {
        LinuxVideo::Deliver(ctx, base);
        if (alertable && !CurrentGuestApcDisableCount() && DeliverGuestApcs(ctx, base))
            return GuestObjects::WaitDelivery::UserApc;
        return g_runtime_pending_interrupt_count.load(std::memory_order_acquire)
            ? GuestObjects::WaitDelivery::Pending : GuestObjects::WaitDelivery::Idle;
    });
}

PPC_FUNC(__imp__NtClose) {
    const auto handle = ctx.r3.u32;
    ctx.r3.u64 = GetGuestFileSystem().Close(handle) || GetGuestObjects().Close(handle)
        ? 0 : invalidHandle;
}

PPC_FUNC(__imp__ExCreateThread) {
    const uint32_t handleAddress = ctx.r3.u32;
    const uint32_t stackSize = ctx.r4.u32;
    const uint32_t threadIdAddress = ctx.r5.u32;
    const uint32_t xapiStartup = ctx.r6.u32;
    const uint32_t startAddress = ctx.r7.u32;
    const uint32_t startContext = ctx.r8.u32;
    const uint32_t creationFlags = ctx.r9.u32;
    if (!startAddress) {
        ctx.r3.u64 = invalidArgument;
        std::cout << "IMPORT_CALL name=__imp__ExCreateThread rejected=missing_start"
                  << " startup=0x" << std::hex << xapiStartup << " flags=0x"
                  << creationFlags << std::dec << '\n';
        return;
    }
    const auto thread = StartGuestThread(ctx, base, stackSize, xapiStartup, startAddress,
                                         startContext, creationFlags);
    const uint32_t returnedHandle = (creationFlags & 0x80u) ? thread.guestObject : thread.handle;
    if (handleAddress) PPC_STORE_U32(handleAddress, returnedHandle);
    if (threadIdAddress) PPC_STORE_U32(threadIdAddress, thread.threadId);
    ctx.r3.u64 = 0;
    std::cout << "IMPORT_CALL name=__imp__ExCreateThread parent=" << CurrentGuestThreadId()
              << " handle=0x" << std::hex << returnedHandle
              << " id=" << std::dec << thread.threadId << " startup=0x" << std::hex << xapiStartup
              << " entry=0x" << startAddress << " context=0x" << startContext
              << " flags=0x" << creationFlags << std::dec << '\n';
}

PPC_FUNC(__imp__NtResumeThread) {
    const uint32_t handle = ctx.r3.u32;
    const uint32_t suspendCountAddress = ctx.r4.u32;
    uint32_t previousSuspendCount{};
    GuestObjectInfo object{};
    uint32_t status = invalidHandle;
    if (GetGuestObjects().GetObjectInfo(handle, &object) &&
        object.type == GuestObjectType::Thread &&
        ResumeGuestThread(object.guestObject, &previousSuspendCount)) {
        status = 0;
    }
    // NtResumeThread always publishes the observed prior count when the
    // optional output pointer is supplied. This includes zero on lookup
    // failure, matching the pinned Xenia/ReXGlue kernel contract.
    if (suspendCountAddress) PPC_STORE_U32(suspendCountAddress, previousSuspendCount);
    ctx.r3.u64 = status;
    std::cout << "IMPORT_CALL name=__imp__NtResumeThread handle=0x" << std::hex << handle
              << " thread_object=0x" << object.guestObject << " status=0x" << status
              << std::dec << " previous_suspend_count=" << previousSuspendCount << '\n';
}

PPC_FUNC(__imp__ExTerminateThread) {
    const uint32_t exitCode = ctx.r3.u32;
    std::cout << "IMPORT_CALL name=__imp__ExTerminateThread thread=" << CurrentGuestThreadId()
              << " exit_code=0x" << std::hex << exitCode << " lr=0x" << ctx.lr << std::dec << '\n';
    MarkCurrentGuestThreadTerminated(base, exitCode);
    throw GuestThreadExit();
}

PPC_FUNC(__imp__KeTlsAlloc) {
    const uint32_t slot = GetGuestTls().Allocate();
    ctx.r3.u64 = slot;
    std::cout << "IMPORT_CALL name=__imp__KeTlsAlloc slot=" << slot << '\n';
}

PPC_FUNC(__imp__KeTlsFree) {
    const uint32_t slot = ctx.r3.u32;
    const bool freed = GetGuestTls().Free(slot);
    ctx.r3.u64 = freed ? 1 : 0;
    std::cout << "IMPORT_CALL name=__imp__KeTlsFree slot=" << slot
              << " result=" << freed << '\n';
}

PPC_FUNC(__imp__KeTlsGetValue) {
    ctx.r3.u64 = GetGuestTls().Get(ctx.r3.u32);
}

PPC_FUNC(__imp__KeTlsSetValue) {
    ctx.r3.u64 = GetGuestTls().Set(ctx.r3.u32, ctx.r4.u32) ? 1 : 0;
}

PPC_FUNC(__imp__RtlInitializeCriticalSection) {
    GetGuestCriticalSections().Initialize(base, ctx.r3.u32);
}

PPC_FUNC(__imp__RtlEnterCriticalSection) {
    GetGuestCriticalSections().Enter(base, ctx.r3.u32, CurrentGuestThreadObject());
}

PPC_FUNC(__imp__RtlTryEnterCriticalSection) {
    ctx.r3.u64 = GetGuestCriticalSections().TryEnter(
        base, ctx.r3.u32, CurrentGuestThreadObject()) ? 1u : 0u;
}

PPC_FUNC(__imp__RtlLeaveCriticalSection) {
    GetGuestCriticalSections().Leave(base, ctx.r3.u32, CurrentGuestThreadObject());
}


// Guest object references and handles have distinct lifetimes. Validate the
// result pointer before a duplicate-and-close or a reference count change.
PPC_FUNC(__imp__NtDuplicateObject) {
    uint32_t output = ctx.r4.u32, duplicate{};
    if (!ValidOutput(output, 4)) { ctx.r3.u64 = invalidArgument; return; }
    ctx.r3.u64 = GetGuestObjects().DuplicateHandle(ctx.r3.u32, CurrentGuestThreadObject(),
                                                   (ctx.r5.u32 & 1) != 0, &duplicate);
    if (!ctx.r3.u32) PPC_STORE_U32(output, duplicate);
}
PPC_FUNC(__imp__ObReferenceObjectByHandle) {
    uint32_t output = ctx.r5.u32, object{};
    if (!ValidOutput(output, 4)) { ctx.r3.u64 = invalidArgument; return; }
    ctx.r3.u64 = GetGuestObjects().ReferenceByHandle(ctx.r3.u32, ctx.r4.u32,
                                                     CurrentGuestThreadObject(), &object);
    if (!ctx.r3.u32) PPC_STORE_U32(output, object);
}
PPC_FUNC(__imp__ObOpenObjectByPointer) {
    uint32_t output = ctx.r4.u32, handle{};
    if (!ValidOutput(output, 4)) { ctx.r3.u64 = invalidArgument; return; }
    ctx.r3.u64 = GetGuestObjects().OpenObjectByGuestPointer(ctx.r3.u32, &handle);
    if (!ctx.r3.u32) PPC_STORE_U32(output, handle);
}
PPC_FUNC(__imp__ObLookupThreadByThreadId) {
    uint32_t output = ctx.r4.u32, object{};
    if (!ValidOutput(output, 4)) { ctx.r3.u64 = invalidArgument; return; }
    ctx.r3.u64 = GetGuestObjects().ReferenceThreadById(ctx.r3.u32, &object);
    if (!ctx.r3.u32) PPC_STORE_U32(output, object);
}
PPC_FUNC(__imp__ObDereferenceObject) {
    GetGuestObjects().DereferenceGuestObject(ctx.r3.u32);
}
PPC_FUNC(__imp__KeEnterCriticalRegion) { EnterGuestCriticalRegion(); }
PPC_FUNC(__imp__KeLeaveCriticalRegion) { LeaveGuestCriticalRegion(); }
PPC_FUNC(__imp__KeResumeThread) {
    uint32_t previous{};
    ctx.r3.u64 = ResumeGuestThread(ctx.r3.u32, &previous) ? previous : invalidHandle;
}
PPC_FUNC(__imp__NtSuspendThread) {
    GuestObjectInfo info{};
    uint32_t out = ctx.r4.u32, previous{};
    if (out && !ValidOutput(out, 4)) { ctx.r3.u64 = invalidArgument; return; }
    uint32_t status = invalidHandle;
    if (GetGuestObjects().GetObjectInfo(ctx.r3.u32, &info) && info.type == GuestObjectType::Thread)
        status = SuspendGuestThread(info.guestObject, &previous) ? 0 : 0xc0000001;
    if (out) PPC_STORE_U32(out, previous);
    ctx.r3.u64 = status;
}
PPC_FUNC(__imp__KeSetAffinityThread) {
    uint32_t out = ctx.r5.u32, previous{};
    if ((out && !ValidOutput(out, 4)) ||
        !SetGuestThreadAffinity(base, ctx.r3.u32, ctx.r4.u32, &previous)) {
        ctx.r3.u64 = invalidArgument;
        return;
    }
    if (out) PPC_STORE_U32(out, previous);
    ctx.r3.u64 = 0;
}
PPC_FUNC(__imp__KeSetBasePriorityThread) {
    int32_t previous{};
    if (GetGuestObjects().SetThreadPriority(ctx.r3.u32, ctx.r4.s32, &previous))
        ctx.r3.s64 = previous;
    else ctx.r3.u64 = invalidArgument;
}

namespace {
using Clock = std::chrono::steady_clock;

Clock::time_point GuestDeadline(int64_t interval) {
    using namespace std::chrono;
    int64_t ticks;
    if (interval < 0) {
        ticks = interval == INT64_MIN ? INT64_MAX : -interval;
    } else {
        const int64_t now = 116444736000000000ll +
            duration_cast<nanoseconds>(system_clock::now().time_since_epoch()).count()/100;
        ticks = interval > now ? interval-now : 0;
    }
    const auto begin = steady_clock::now();
    const auto maxTicks = duration_cast<nanoseconds>(steady_clock::time_point::max()-begin).count()/100;
    return  begin + nanoseconds(std::min<int64_t>(ticks,maxTicks)*100);
}

bool DispatcherRange(uint32_t address, uint32_t bytes) {
    return ValidOutput(address, 4) && address <= 0xffd00000u - bytes &&
           !IsRuntimeMmioAddress(address + bytes - 1);
}

// Capture the generation before checking the queue and objects. An interrupt
// or signal racing the scan will make WaitForChange return immediately.
uint32_t WaitDispatchers(PPCContext& ctx, uint8_t* base, std::span<const uint32_t> objects,
                         bool alertable, uint32_t timeout, bool all = false) {
    if (timeout && !ValidOutput(timeout, 8)) return invalidArgument;
    const auto deadline = timeout ? GuestDeadline(int64_t(PPC_LOAD_U64(timeout)))
                                  : Clock::time_point::max();
    for (auto address : objects) {
        if (!DispatcherRange(address, 16)) return invalidArgument;
        const auto type = PPC_LOAD_U8(address);
        if (type > 1 && (type != 5 || !DispatcherRange(address, 20))) return invalidArgument;
    }
    auto thread = CurrentGuestThreadObject();
    if (!thread || !GetGuestObjects().SetThreadState(thread, GuestThreadState::Waiting))
        return invalidHandle;
    struct Wake {
        uint32_t thread;
        ~Wake() { GetGuestObjects().SetThreadState(thread, GuestThreadState::Running); }
    } wake{thread};
    auto& coordinator = GetGuestDispatcherWaitCoordinator();
    for (;;) {
        if (GuestRuntimeStopRequested()) throw GuestRuntimeStop{};
        const auto generation = coordinator.Generation();
        LinuxVideo::Deliver(ctx, base);
        if (alertable && !CurrentGuestApcDisableCount() && DeliverGuestApcs(ctx, base))
            return 0xc0;
        if (all) {
            if (TryWaitAllDispatchers(base, objects.data(), objects.size())) return 0;
        } else {
            for (uint32_t i = 0; i < objects.size(); ++i) {
                const auto address = objects[i];
                if (PPC_LOAD_U8(address) == 5
                    ? GetGuestDispatcherSemaphores().TryWait(base, address)
                    : GetGuestDispatcherEvents().TryWait(base, address)) return i;
            }
        }
        const auto now = Clock::now();
        if (now >= deadline) return 0x102;
        // Retry if another thread owns delivery or the queue contains a burst.
        // An empty queue can sleep indefinitely until a producer signals.
        const bool pending = g_runtime_pending_interrupt_count.load(std::memory_order_acquire);
        const auto until = pending ? std::min(deadline, now + std::chrono::milliseconds(1))
                                   : deadline;
        coordinator.WaitForChange(generation, timeout || pending, until);
    }
}
}

PPC_FUNC(__imp__KeInitializeSemaphore) {
    if (!DispatcherRange(ctx.r3.u32, 20)) throw std::invalid_argument("Bad semaphore address");
    GetGuestDispatcherSemaphores().Initialize(base, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32);
}
PPC_FUNC(__imp__KeReleaseSemaphore) {
    if (!DispatcherRange(ctx.r3.u32, 20)) throw std::invalid_argument("Bad semaphore address");
    ctx.r3.s64 = GetGuestDispatcherSemaphores().Release(base, ctx.r3.u32, ctx.r5.u32);
}
PPC_FUNC(__imp__KeSetEvent) {
    if (!DispatcherRange(ctx.r3.u32, 16)) throw std::invalid_argument("Bad event address");
    ctx.r3.s64 = GetGuestDispatcherEvents().Set(base, ctx.r3.u32);
}
PPC_FUNC(__imp__KeResetEvent) {
    if (!DispatcherRange(ctx.r3.u32, 16)) throw std::invalid_argument("Bad event address");
    ctx.r3.s64 = GetGuestDispatcherEvents().Reset(base, ctx.r3.u32);
}
PPC_FUNC(__imp__KeWaitForSingleObject) {
    const uint32_t address = ctx.r3.u32;
    ctx.r3.u64 = WaitDispatchers(ctx, base, {&address, 1}, ctx.r6.u32, ctx.r7.u32);
}
PPC_FUNC(__imp__KeWaitForMultipleObjects) {
    std::array<uint32_t, 64> objects;
    const auto count = ctx.r3.u32, list = ctx.r4.u32;
    if (!count || count > objects.size() || !DispatcherRange(list, count * 4) || ctx.r5.u32 > 1) {
        ctx.r3.u64 = invalidArgument;
        return;
    }
    for (uint32_t i = 0; i < count; ++i) objects[i] = PPC_LOAD_U32(list + i * 4);
    const bool all = !ctx.r5.u32 && count > 1;
    if (all) {
        const auto end = objects.begin() + count;
        std::sort(objects.begin(), end);
        if (std::adjacent_find(objects.begin(), end) != end) {
            ctx.r3.u64 = invalidArgument;
            return;
        }
    }
    ctx.r3.u64 = WaitDispatchers(ctx, base, {objects.data(), count}, ctx.r8.u32, ctx.r9.u32, all);
}

PPC_FUNC(__imp__KeDelayExecutionThread) {
    using namespace std::chrono;
    if (!ValidOutput(ctx.r5.u32, 8)) { ctx.r3.u64 = invalidArgument; return; }
    const int64_t interval = static_cast<int64_t>(PPC_LOAD_U64(ctx.r5.u32));
    const auto deadline = GuestDeadline(interval);
    auto thread = CurrentGuestThreadObject();
    if (!thread || !GetGuestObjects().SetThreadState(thread, GuestThreadState::Waiting)) {
        ctx.r3.u64 = invalidHandle;
        return;
    }
    struct Wake {
        uint32_t thread;
        ~Wake() { GetGuestObjects().SetThreadState(thread, GuestThreadState::Running); }
    } wake{thread};
    auto& coordinator = GetGuestDispatcherWaitCoordinator();
    for (;;) {
        if (GuestRuntimeStopRequested()) throw GuestRuntimeStop{};
        const auto generation = coordinator.Generation();
        LinuxVideo::Deliver(ctx, base);
        if (ctx.r4.u32 && !CurrentGuestApcDisableCount() && DeliverGuestApcs(ctx, base)) {
            ctx.r3.u64 = 0xc0;
            return;
        }
        const auto now = steady_clock::now();
        if (now >= deadline) break;
        const bool pending = g_runtime_pending_interrupt_count.load(std::memory_order_acquire);
        coordinator.WaitForChange(generation, true,
            pending ? std::min(deadline, now + milliseconds(1)) : deadline);
    }
    if (!interval) std::this_thread::yield();
    ctx.r3.u64 = 0;
}
