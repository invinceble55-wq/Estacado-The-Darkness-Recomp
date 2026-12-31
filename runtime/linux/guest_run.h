#pragma once
#include "runtime_memory_access.h"
#include "guest_dispatch.h"
#include "runtime_filesystem.h"
#include "runtime_xam.h"
#include "runtime_modules.h"
#include "save_root.h"
#include "title_image.h"
#include <cstdio>
#include <stdexcept>
#include <vector>

// The interactive player and the isolated tests use the same title entry,
// achievement catalog, filesystem and shutdown order. The caller keeps
// the title, input, storage lock and graphics devices alive until we return.
inline int RunLinuxGuest(uint8_t* base, const LinuxTitleImage& image,
                         const LinuxSaveRoot& saves, bool& blocked) {
    auto& files = GetGuestFileSystem();
    struct Scope {
        bool& blocked;
        ~Scope() {
            RequestGuestRuntimeStop();
            JoinGuestThreads();
            // The dispatch destructor clears this status after all workers stop.
            const auto blocker = GuestRuntimeBlockerMessage();
            blocked = !blocker.empty();
            if (blocked) std::fprintf(stderr, "LINUX_BLOCKER %s\n", blocker.c_str());
            GetGuestFileSystem().ResetForTests();
        }
    } cleanup{blocked};
    ConfigureGuestPortableContentDeviceRoot(saves.path() / "content");
    std::vector<uint32_t> ids;
    for (const auto& item : ExecutableAchievements()) ids.push_back(item.id);
    if (!GetGuestXamState().ConfigureAchievementCatalog(ExecutableTitleId(), ids))
        throw std::runtime_error("Cannot load achievement profile");
    std::fprintf(stderr, "LINUX_ACHIEVEMENT_CATALOG count=%zu\n", ids.size());
    if (!files.RegisterHostMount("save:", saves.path())) throw std::runtime_error("Cannot mount saves");
    PPCContext ctx{};
    InitializeGuestFloatingPointHostState(ctx);
    ctx.r1.u64 = 0x70000000;
    ctx.r13.u64 = InitializeMainGuestThread(base);
    std::fprintf(stderr, "LINUX_ENTRY address=%08x pcr=%08x\n", image.Entry(), ctx.r13.u32);
    RuntimeIndirectDispatch(ctx, base, image.Entry());
    std::fprintf(stderr, "LINUX_ENTRY returned=%08x\n", ctx.r3.u32);
    return GuestRuntimeStopRequested() && !LinuxExitRequested() ? 1 : 0;
}
