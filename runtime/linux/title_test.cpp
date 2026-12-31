#include "title.h"
#include "runtime_objects.h"
#include "guest_memory.h"
#include "runtime_modules.h"
#include "runtime_memory_access.h"
#include "ppc_recomp_shared.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>
#include <stdexcept>

int main(int argc, char** argv) {
    LinuxGuestMemory memory;
    uint8_t* base = memory.data();
    PPCContext ctx{};
    std::vector<uint8_t> data(128);
    auto put = [&](int pos, uint32_t x) {
        x = __builtin_bswap32(x);
        std::memcpy(&data[pos], &x, 4);
    };
    put(0, 0x58455832);
    put(8, 128);
    put(20, 4);
    put(24, 0x10100); put(28, 0x828aa3e8);
    put(32, 0x10201); put(36, 0x82000000);
    put(40, 0x40006); put(44, 64);
    put(48, 0x30000); put(52, 0x200);
    put(76, 0x545407ee);
    constexpr auto addr = 0x20000;
    for (auto index : {8, 20, 28, 36, 44, 76}) {
        auto bad = data;
        std::memset(&bad[index], 0xff, 4);
        try { LinuxTitle title(base, addr, bad, 1); return 1; }
        catch (const std::invalid_argument&) {}
        if (LinuxTitle::Active(base) || PPC_LOAD_U32(addr)) return 2;
    }
    if (argc == 2) {
        std::ifstream file(argv[1], std::ios::binary);
        if (!file.read(reinterpret_cast<char*>(data.data()), 24)) return 3;
        size_t bytes = (unsigned(data[8])<<24) | (unsigned(data[9])<<16) |
                       (unsigned(data[10])<<8) | data[11];
        if (bytes < 24 || bytes > 1048576) return 4;
        data.resize(bytes);
        if (!file.read(reinterpret_cast<char*>(data.data()+24), bytes-24)) return 5;
    }
    {
        LinuxTitle title(base, addr, data, 3);
        auto field = [&](uint32_t key) {
            ctx.r3.u64 = addr; ctx.r4.u64 = key;
            __imp__RtlImageXexHeaderField(ctx, base);
            return ctx.r3.u32;
        };
        if (field(0x10100) != 0x828aa3e8 || PPC_LOAD_U32(field(0x10201)) != 0x82000000 ||
            field(0xfffe0000) || PPC_LOAD_U32(field(0x40006)+12) != 0x545407ee) return 6;
        ctx.r3.u64 = 0x5100;
        __imp__XamGetExecutionId(ctx, base);
        if (ctx.r3.u32 || PPC_LOAD_U32(0x5100) != kExecutableExecutionInfoGuestAddress ||
            std::memcmp(base + kExecutableExecutionInfoGuestAddress, base + field(0x40006), 24))
            return 7;
        ctx.r3.u64 = 9;
        __imp__XexCheckExecutablePrivilege(ctx, base);
        if (!ctx.r3.u32) return 8;
        ctx.r3.u64 = 32;
        __imp__XexCheckExecutablePrivilege(ctx, base);
        if (ctx.r3.u32) return 9;
        __imp__XGetLanguage(ctx, base);
        if (ctx.r3.u32 != 3) return 10;
        ctx.r4.u64 = 9; ctx.r5.u64 = 0x5200; ctx.r6.u64 = 2; ctx.r7.u64 = 0x5300;
        __imp__ExGetXConfigSetting(ctx, base);
        if (ctx.r3.u32 != 0xc0000023 || PPC_LOAD_U16(0x5300) != 4 || PPC_LOAD_U32(0x5200)) return 11;
        ctx.r3.u64 = 3; ctx.r6.u64 = 4;
        __imp__ExGetXConfigSetting(ctx, base);
        if (ctx.r3.u32 || PPC_LOAD_U32(0x5200) != 3) return 12;
        __imp__KeGetCurrentProcessType(ctx, base);
        if (ctx.r3.u32 != 1) return 13;
        ctx.r4.u64 = 0x5200;
        __imp__XexGetModuleHandle(ctx, base);
        if (ctx.r3.u32 != 0xc0000135 || PPC_LOAD_U32(0x5200)) return 14;
        __imp__XexGetProcedureAddress(ctx, base);
        if (ctx.r3.u32 != 0xc0000008) return 15;
    }
    if (PPC_LOAD_U32(addr) || PPC_LOAD_U32(kExecutableExecutionInfoGuestAddress+12)) return 16;
    ctx.r3.u64 = 0;
    __imp__XamUserGetSigninState(ctx, base);
    if (ctx.r3.u32 != 1) return 17;
    ctx.r3.u64 = 0;
    ctx.r4.u64 = 1;
    ctx.r5.u64 = 0x5400;
    __imp__XamUserGetSigninInfo(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x540c) != 1 ||
        std::strcmp(reinterpret_cast<char*>(base+0x5418), "Player")) return 18;
    ctx.r3.u64 = 0;
    ctx.r5.u64 = 0x5500;
    __imp__XamUserGetXUID(ctx, base);
    if (ctx.r3.u32 || !PPC_LOAD_U64(0x5400) || PPC_LOAD_U64(0x5400) != PPC_LOAD_U64(0x5500)) return 19;
    ctx.r3.u64 = 2;
    __imp__XamUserGetXUID(ctx, base);
    if (ctx.r3.u32 != 0x80070525 || PPC_LOAD_U64(0x5500)) return 20;
    ctx.r3.u64 = 0;
    ctx.r4.u64 = 0x5510;
    ctx.r5.u64 = 3;
    base[0x5513] = 33;
    __imp__XamUserGetName(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x5510) != 0x506c0021) return 21;
    ctx.r3.u64 = 255;
    ctx.r5.u64 = 0x5510;
    __imp__XamUserCheckPrivilege(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U32(0x5510)) return 22;
    ctx.r4.u64 = 8193;
    __imp__XamAlloc(ctx, base);
    const auto block = PPC_LOAD_U32(0x5510);
    if (ctx.r3.u32 || !block || PPC_LOAD_U32(block+8192)) return 23;
    ctx.r3.u64 = block+4;
    __imp__XamFree(ctx, base);
    if (!ctx.r3.u32) return 24;
    ctx.r3.u64 = block;
    __imp__XamFree(ctx, base);
    if (ctx.r3.u32) return 25;
    ctx.r3.u64 = block;
    __imp__XamFree(ctx, base);
    if (!ctx.r3.u32) return 26;
    PPC_STORE_U16(0x5600, 6);
    PPC_STORE_U16(0x5602, 6);
    PPC_STORE_U32(0x5604, 0x5700);
    PPC_STORE_U16(0x5700, 'A');
    PPC_STORE_U16(0x5702, 0xe9);
    PPC_STORE_U16(0x5704, 0x4e00);
    auto convert = [&](bool allocate) {
        ctx.r3.u64 = 0x5800;
        ctx.r4.u64 = 0x5600;
        ctx.r5.u64 = allocate;
        __imp__RtlUnicodeStringToAnsiString(ctx, base);
        return ctx.r3.u32;
    };
    if (convert(true) || PPC_LOAD_U16(0x5800) != 3 ||
        PPC_LOAD_U32(PPC_LOAD_U32(0x5804)) != 0x41e93f00) return 27;
    ctx.r3.u64 = 0x5800;
    __imp__RtlFreeAnsiString(ctx, base);
    if (PPC_LOAD_U64(0x5800)) return 28;
    PPC_STORE_U16(0x5802, 2);
    PPC_STORE_U32(0x5804, 0x5900);
    if (convert(false) != 0x80000005 || PPC_LOAD_U16(0x5800) != 1 ||
        PPC_LOAD_U16(0x5900) != 0x4100) return 29;
    ctx.r3.u64 = 1; // System notifications.
    ctx.r4.u64 = 0;
    __imp__XamNotifyCreateListener(ctx, base);
    const auto listener = ctx.r3.u32;
    if (!listener) return 30;
    auto next = [&] {
        ctx.r3.u64 = listener;
        ctx.r4.u64 = 0;
        ctx.r5.u64 = 0x5a00;
        ctx.r6.u64 = 0x5a04;
        __imp__XNotifyGetNext(ctx, base);
        return ctx.r3.u32;
    };
    for (auto* guide : {__imp__XamShowSigninUI, __imp__XamShowAchievementsUI,
                        __imp__XamShowFriendsUI, __imp__XamShowFriendRequestUI,
                        __imp__XamShowGamerCardUIForXUID, __imp__XamShowPlayerReviewUI}) {
        ctx.r3.u64 = 1;
        guide(ctx, base);
        if (ctx.r3.u32) return 31;
        if (!next() || PPC_LOAD_U32(0x5a00) != 9 || PPC_LOAD_U32(0x5a04) != 1) return 32;
        if (!next() || PPC_LOAD_U32(0x5a00) != 9 || PPC_LOAD_U32(0x5a04) != 0) return 33;
        if (next()) return 34;
    }
    if (!GetGuestObjects().Close(listener)) return 34;
    PPC_STORE_U32(0x5b00, 0x12345678);
    ctx.r3.u64 = 0x5b00;
    ctx.r4.u64 = 4;
    __imp__XamLoaderSetLaunchData(ctx, base);
    if (ctx.r3.u32) return 36;
    ctx.r3.u64 = 0x5b00;
    PPC_STORE_U32(0x5b00, 0);
    __imp__XamLoaderGetLaunchData(ctx, base);
    if (ctx.r3.u32 != 0x490 || PPC_LOAD_U32(0x5b00)) return 37;
    ctx.r3.u64 = 0;
    __imp__XamUserGetSigninState(ctx, base);
    if (ctx.r3.u32 != 1) return 35;
    std::puts("Offline guide open and close preserved the local profile");
    std::puts("Allocated and truncated guest ANSI strings passed");
    std::puts("Offline profile identity, privileges, bounded name and heap ownership passed");
    std::printf("Linux title header (%zu bytes), execution ID, flags, module probes and language passed\n", data.size());
}
