#include "runtime_memory_access.h"
#include "runtime_objects.h"
#include "runtime_threads.h"
#include "runtime_xam.h"
#include "runtime_modules.h"
#include <algorithm>
#include <vector>
#include "ppc_recomp_shared.h"
#include <stdexcept>

namespace {
bool ValidBuffer(uint32_t a, uint32_t bytes) {
    return a && !(a & 3) && bytes <= 0xffd00000 && a <= 0xffd00000 - bytes &&
           !(a < 0x80000000 && a + bytes > 0x7fc80000);
}

void Buffer(uint32_t a, uint32_t bytes) {
    if (!ValidBuffer(a, bytes))
        throw std::invalid_argument("Invalid guest message buffer");
}

uint32_t WriteAchievements(uint8_t* base, uint32_t p, uint32_t bytes) {
    constexpr uint32_t failed = 0x80004005;
    if (bytes != 8) return failed;
    const uint32_t count = PPC_LOAD_U32(p), records = PPC_LOAD_U32(p + 4);
    const auto& catalog = ExecutableAchievements();
    if (!count || count > catalog.size() || count > UINT32_MAX / 8) return failed;
    Buffer(records, count * 8);
    // Validate the entire batch before persisting any unlocks. Retain a copy
    // so another guest thread cannot substitute a record after validation.
    std::vector<uint32_t> ids;
    ids.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        const auto user = PPC_LOAD_U32(records + i*8);
        const auto id = PPC_LOAD_U32(records + i*8 + 4);
        if (user || std::none_of(catalog.begin(), catalog.end(),
                                 [id](const auto& entry) { return entry.id == id; })) return failed;
        ids.push_back(id);
    }
    for (auto id : ids) {
        const auto status = GetGuestXamState().UnlockAchievement(0, id);
        if (status != GuestAchievementUnlockResult::Unlocked &&
            status != GuestAchievementUnlockResult::AlreadyUnlocked) return failed;
    }
    return 0;
}

void Complete(PPCContext& ctx, uint8_t* base, uint32_t request, uint32_t status) {
    if (!request) { ctx.r3.u64 = status; return; }
    const auto handle = CurrentGuestThreadHandle();
    const auto event = PPC_LOAD_U32(request+12), callback = PPC_LOAD_U32(request+16);
    if (!handle) throw std::logic_error("Missing XAM requester");
    const auto length = status ? 0xffffffffu : 0u;
    PPC_STORE_U32(request, status);
    PPC_STORE_U32(request+4, length);
    PPC_STORE_U32(request+8, handle);
    PPC_STORE_U32(request+24, status);
    if (event && !GetGuestObjects().SetEvent(event, nullptr))
        throw std::invalid_argument("Invalid XAM completion event");
    if (callback) QueueGuestApc(callback, status, length, request);
    ctx.r3.u64 = 0x3e5;
}
}

// Offline gamer pictures have no remote destination. Complete the request
// using the same event/APC mechanism as other local profile operations.
PPC_FUNC(__imp__XamWriteGamerTile) {
    const uint32_t request = ctx.r8.u32;
    if (request && !ValidBuffer(request, 28)) { ctx.r3.u64 = 0x57; return; }
    Complete(ctx, base, request, 0);
}

// As on Windows, a local session has a real, closable kernel handle. It
// cannot signal a connection or grant access to an online service.
PPC_FUNC(__imp__XamSessionCreateHandle) {
    const auto output = ctx.r3.u32;
    if (!ValidBuffer(output, 4)) { ctx.r3.u64 = 0x57; return; }
    const auto session = GetGuestObjects().CreateEvent(true, false);
    PPC_STORE_U32(output, session.handle);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XamSessionRefObjByHandle) {
    const auto handle = ctx.r3.u32, output = ctx.r4.u32;
    if (!ValidBuffer(output, 4)) { ctx.r3.u64 = 0x57; return; }
    uint32_t object{};
    const auto status = GetGuestObjects().ReferenceByHandle(
        handle, 0, CurrentGuestThreadObject(), &object);
    PPC_STORE_U32(output, (status ? 0u : object));
    ctx.r3.u64 = status ? 6 : 0;
}

PPC_FUNC(__imp__XamUserAreUsersFriends) {
    const auto slot = ctx.r3.u32, result = ctx.r6.u32, request = ctx.r7.u32;
    if (request && !ValidBuffer(request, 28)) { ctx.r3.u64 = 0x57; return; }
    const uint32_t status = slot >= 4 ? 0x57 : slot ? 0x525 : 0;
    if (!status && ValidBuffer(result, 4)) PPC_STORE_U32(result, 0);
    Complete(ctx, base, request, status);
}

PPC_FUNC(__imp__XMsgStartIORequest) {
    const auto app = ctx.r3.u32, msg = ctx.r4.u32, request = ctx.r5.u32;
    const auto p = ctx.r6.u32, bytes = ctx.r7.u32;
    if (request) Buffer(request, 28);
    if (bytes) Buffer(p, bytes);
    uint32_t result = 0;
    if (app == 0xfb && msg == 0xb0008) {
        result = WriteAchievements(base, p, bytes);
    } else if (app == 0xfb && msg == 0xb0006 && bytes == 24 && !request) {
        GetGuestXamState().SetUserContext(PPC_LOAD_U32(p), PPC_LOAD_U32(p+16), PPC_LOAD_U32(p+20));
    } else if (app == 0xfa && msg == 0x7003d && bytes == 16 && PPC_LOAD_U32(p) == 2) {
        result = 0x80004005; // No system music capture service.
    } else if (app == 0xfa && msg == 0x7000c && bytes == 8 && PPC_LOAD_U32(p) == 2) {
        GetGuestXamState().SetXmpVolumeBits(PPC_LOAD_U32(p+4));
    } else if (app == 0xfa && msg == 0x7001a && bytes == 12) {
        const auto client = PPC_LOAD_U32(p), controller = PPC_LOAD_U32(p+4), active = PPC_LOAD_U32(p+8);
        if (active > 1 || !((client == 2 && controller == 0) || (client == 0 && controller == 1) ||
                            (client == 2 && controller == 4 && !active)))
            throw std::invalid_argument("Invalid playback controller");
        GetGuestXamState().SetXmpPlaybackClient(active);
        GetGuestObjects().BroadcastNotification(0x0a000003, active ? 0 : 1);
    } else {
        throw std::runtime_error("Unsupported XAM message " + std::to_string(msg));
    }
    Complete(ctx, base, request, result);
}
PPC_FUNC(__imp__XMsgInProcessCall) {
    const auto app = ctx.r3.u32, msg = ctx.r4.u32, p = ctx.r5.u32;
    if (app == 0xfc) { ctx.r3.u64 = 0x80004005; return; } // Offline service.
    if (app == 0xfa && msg == 0x7001b) {
        Buffer(p, 12);
        if (PPC_LOAD_U32(p) == 2) {
            const auto controller = PPC_LOAD_U32(p+4), locked = PPC_LOAD_U32(p+8);
            if (controller) Buffer(controller, 4);
            if (locked) Buffer(locked, 4);
            if (controller) PPC_STORE_U32(controller, 0);
            if (locked) PPC_STORE_U32(locked, 0);
            ctx.r3.u64 = 0;
            return;
        }
    }
    throw std::runtime_error("Unsupported in-process XAM message " + std::to_string(msg));
}

PPC_FUNC(__imp__XMsgStartIORequestEx) { __imp__XMsgStartIORequest(ctx, base); }
// All supported operations complete inline before returning IO_PENDING.
PPC_FUNC(__imp__XMsgCancelIORequest) { ctx.r3.u64 = 0; }
