#include "guest_memory.h"
#include "runtime_filesystem.h"
#include "runtime_memory_access.h"
#include "runtime_modules.h"
#include "runtime_objects.h"
#include "runtime_xam.h"
#include "ppc_recomp_shared.h"
#include <cstdio>
#include <cwchar>
#include <cstdlib>
#include <cstring>
#include <fstream>

int main() {
    LinuxGuestMemory space;
    auto* base = space.data();
    PPCContext ctx{};
    std::string name = (std::filesystem::temp_directory_path() / "estacado-profile-XXXXXX").string();
    if (!mkdtemp(name.data())) return 1;
    struct Scratch {
        const char* name;
        ~Scratch() {
            GetGuestFileSystem().ResetForTests();
            std::error_code ec;
            std::filesystem::remove_all(name, ec);
        }
    } scratch{name.c_str()};
    ConfigureGuestPortableContentDeviceRoot(std::filesystem::path(name) / "profile-\xc3\xa9");
    auto& state = GetGuestXamState();
    constexpr uint32_t title = 0x545407ee;
    if (!state.ConfigureAchievementCatalog(title, {0, 1})) return 2;
    uint64_t stamp{}, reloaded{};
    if (state.UnlockAchievement(0, 1, &stamp) != GuestAchievementUnlockResult::Unlocked) return 3;
    state.ResetForTests();
    if (!state.ConfigureAchievementCatalog(title, {0, 1}) ||
        !state.IsAchievementUnlocked(1, &reloaded) || !stamp || stamp != reloaded ||
        state.IsAchievementUnlocked(0)) return 4;
    ctx.r1.u64 = 0x10000;
    PPC_STORE_U32(0x5000, 0x10040003);
    auto read = [&](uint32_t out) {
        ctx.r3.u64 = title;
        ctx.r4.u64 = ctx.r5.u64 = ctx.r6.u64 = 0;
        ctx.r7.u64 = 1;
        ctx.r8.u64 = 0x5000;
        ctx.r9.u64 = 0x5100;
        ctx.r10.u64 = out;
        __imp__XamUserReadProfileSettings(ctx, base);
        return ctx.r3.u32;
    };
    if (read(0) != 0x7a || PPC_LOAD_U32(0x5100) != 48 ||
        read(0x5200) || PPC_LOAD_U32(0x5204) != 0x5208 || PPC_LOAD_U32(0x5228) != 3) return 5;
    // One execution-info header, followed by the 24-byte record.
    PPC_STORE_U32(0x4014, 1);
    PPC_STORE_U32(0x4018, 0x40006);
    PPC_STORE_U32(0x401c, 32);
    PPC_STORE_U32(0x402c, title);
    ConfigureExecutableSystemFlags(base + 0x4000, 56);
    if (!PublishExecutableExecutionInfo(base, kExecutableExecutionInfoGuestAddress) ||
        ExecutableTitleId() != title) return 12;
    std::memcpy(base+0x6100, "savedrive", 10);
    PPC_STORE_U32(0x6200, kGuestPortableContentDeviceId);
    PPC_STORE_U32(0x6204, 1);
    std::memcpy(base+0x6200 + 0x108, "DEFAULT", 8);
    auto open = [&](uint32_t flags) {
        ctx.r3.u64 = 0;
        ctx.r4.u64 = 0x6100;
        ctx.r5.u64 = 0x6200;
        ctx.r6.u64 = flags;
        ctx.r7.u64 = 0x6500;
        ctx.r8.u64 = ctx.r9.u64 = ctx.r10.u64 = 0;
        __imp__XamContentCreateEx(ctx, base);
        return ctx.r3.u32;
    };
    auto close = [&] {
        ctx.r3.u64 = 0x6100;
        ctx.r4.u64 = 0;
        __imp__XamContentClose(ctx, base);
        return ctx.r3.u32;
    };
    if (open(0x14)) return 6;
    auto& files = GetGuestFileSystem();
    auto slot = files.CreateOrOpenGameFile("savedrive:\\profile.dat", true, 2, true);
    uint8_t sample[] = {1, 2, 0, 255};
    uint32_t bytes{};
    if (!slot.handle || files.Write(slot.handle, 0, sample, 4, &bytes) != GuestFileWriteResult::Success ||
        bytes != 4 || files.Flush(slot.handle) != GuestFileWriteResult::Success ||
        !files.Close(slot.handle) || close()) return 9;
    if (files.OpenGameFile("savedrive:\\profile.dat", true) || open(0x13)) return 10;
    const auto file = files.OpenGameFile("savedrive:\\PROFILE.DAT", true);
    uint8_t readback[4]{};
    if (!file || !files.Read(file, 0, readback, 4, &bytes) || bytes != 4 ||
        std::memcmp(sample, readback, 4) || !files.Close(file) || close()) return 11;
    ctx.r3.u64 = 0;
    ctx.r4.u64 = kGuestPortableContentDeviceId;
    ctx.r5.u64 = 1;
    ctx.r6.u64 = 0;
    ctx.r7.u64 = 1;
    ctx.r8.u64 = 0x6600;
    ctx.r9.u64 = 0x6604;
    __imp__XamContentCreateEnumerator(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x6600) != kGuestXContentDataBytes) return 7;
    const auto handle = PPC_LOAD_U32(0x6604);
    ctx.r3.u64 = handle;
    ctx.r4.u64 = ctx.r8.u64 = 0;
    ctx.r5.u64 = 0x7000;
    ctx.r6.u64 = kGuestXContentDataBytes;
    ctx.r7.u64 = 0x6608;
    __imp__XamEnumerate(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x6608) != 1 ||
        std::memcmp(base+0x7000, base+0x6200, kGuestXContentDataBytes) ||
        !GetGuestObjects().Close(handle)) return 8;
    ConfigureExecutableAchievementsForTests({
        {0, "A\xc3\xa9\xf0\x9f\x8e\xae", "Complete", "Locked", 9, 25, 0},
        {1, "Next", "Complete", "Locked", 10, 10, 0}});
    auto award = [&](uint32_t count) {
        PPC_STORE_U32(0x8000, count);
        PPC_STORE_U32(0x8004, 0x8100);
        ctx.r3.u64 = 0xfb;
        ctx.r4.u64 = 0xb0008;
        ctx.r5.u64 = 0;
        ctx.r6.u64 = 0x8000;
        ctx.r7.u64 = 8;
        __imp__XMsgStartIORequest(ctx, base);
        return ctx.r3.u32;
    };
    PPC_STORE_U32(0x8100, 0);
    PPC_STORE_U32(0x8104, 0);
    PPC_STORE_U32(0x8108, 0);
    PPC_STORE_U32(0x810c, 90);
    if (award(2) != 0x80004005 || state.IsAchievementUnlocked(0)) return 13;
    PPC_STORE_U32(0x8100, 1);
    if (award(1) != 0x80004005 || state.IsAchievementUnlocked(0)) return 14;
    PPC_STORE_U32(0x8100, 0);
    if (award(1) || !state.IsAchievementUnlocked(0, &stamp) || !stamp || award(1)) return 15;
    state.ResetForTests();
    if (!state.ConfigureAchievementCatalog(title, {0,1}) ||
        !state.IsAchievementUnlocked(0, &reloaded) || stamp != reloaded) return 16;
    ctx.r3.u64 = title;
    ctx.r4.u64 = ctx.r5.u64 = ctx.r7.u64 = 0;
    ctx.r6.u64 = 7;
    ctx.r8.u64 = 2;
    ctx.r9.u64 = 0x8200;
    ctx.r10.u64 = 0x8204;
    __imp__XamUserCreateAchievementEnumerator(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x8200) != 1000) return 17;
    const auto records = PPC_LOAD_U32(0x8204);
    ctx.r3.u64 = records;
    ctx.r4.u64 = ctx.r8.u64 = 0;
    ctx.r5.u64 = 0x9000;
    ctx.r6.u64 = 1000;
    ctx.r7.u64 = 0x8208;
    __imp__XamEnumerate(ctx, base);
    const auto first = PPC_LOAD_U32(0x9004);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x8208) != 2 || first != 0x9048 ||
        PPC_LOAD_U32(0x9014) != 25 || PPC_LOAD_U32(0x9018) != uint32_t(stamp) ||
        PPC_LOAD_U32(0x901c) != uint32_t(stamp >> 32) || PPC_LOAD_U32(0x9020) != 0x30000 ||
        PPC_LOAD_U32(0x9024) != 1 || !GetGuestObjects().Close(records) ||
        std::memcmp(base+first, "\0A\0\xe9\xd8\x3c\xdf\xae\0\0", 10)) return 18;
    ctx.r3.u64 = 0xfa;
    ctx.r4.u64 = 0x7001b;
    ctx.r5.u64 = 0x8300;
    PPC_STORE_U32(0x8300, 2);
    PPC_STORE_U32(0x8304, 0x8310);
    PPC_STORE_U32(0x8308, 0x8314);
    PPC_STORE_U32(0x8310, 1);
    PPC_STORE_U32(0x8314, 1);
    __imp__XMsgInProcessCall(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x8310) || PPC_LOAD_U32(0x8314)) return 19;
    if (std::fwide(stdout, 0) > 0) return 20;
    std::puts("Profile query, achievement reload and guest container reopen and enumeration passed");
}
