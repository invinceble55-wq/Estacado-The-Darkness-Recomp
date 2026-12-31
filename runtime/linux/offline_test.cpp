#include "guest_memory.h"
#include "guest_dispatch.h"
#include "runtime_memory_access.h"
#include <cstdio>
#include <thread>

int main() {
    LinuxGuestMemory space;
    auto* base = space.data();
    PPCContext ctx{};
    ctx.r4.u64 = 0x202;
    ctx.r5.u64 = 0x4000;
    __imp__NetDll_WSAStartup(ctx, base);
    if (ctx.r3.u32 || PPC_LOAD_U16(0x4000) != 0x202) return 1;
    ctx.r4.u64 = 0x4200;
    __imp__NetDll_XNetGetTitleXnAddr(ctx, base);
    if (ctx.r3.u32 != 2 || PPC_LOAD_U32(0x4200) || PPC_LOAD_U8(0x420a) != 2) return 2;
    ctx.r4.u64 = 0xffcffffe;
    __imp__NetDll_XNetGetTitleXnAddr(ctx, base);
    if (ctx.r3.u32 != 1) return 3;
    ctx.r6.u64 = 0x4250;
    PPC_STORE_U32(0x4250, 123);
    __imp__NetDll_XNetDnsLookup(ctx, base);
    if (ctx.r3.u32 != 10050 || PPC_LOAD_U32(0x4250)) return 4;
    ctx.r4.u64 = 2;
    ctx.r5.u64 = 2;
    ctx.r6.u64 = 17;
    __imp__NetDll_socket(ctx, base);
    const auto socket = ctx.r3.u32;
    if (!socket || socket == 0xffffffffu) return 5;
    ctx.r4.u64 = socket;
    ctx.r5.u64 = 0x4300;
    ctx.r6.u64 = 16;
    PPC_STORE_U16(0x4300, 2);
    __imp__NetDll_bind(ctx, base);
    if (ctx.r3.u32) return 6;
    ctx.r5.u64 = 0x8004667e;
    ctx.r6.u64 = 0x4400;
    PPC_STORE_U32(0x4400, 1);
    __imp__NetDll_ioctlsocket(ctx, base);
    if (ctx.r3.u32) return 7;
    ctx.r5.u64 = 0x4500;
    ctx.r6.u64 = 8;
    __imp__NetDll_recvfrom(ctx, base);
    if (ctx.r3.u32 != 0xffffffffu) return 8;
    std::thread worker([&] {
        PPCContext other{};
        other.r4.u64 = 123;
        __imp__NetDll_closesocket(other, base);
    });
    worker.join();
    __imp__NetDll_WSAGetLastError(ctx, base);
    if (ctx.r3.u32 != 10035) return 9; // Errors are per thread.
    for (auto p : {0x4600, 0x4800}) {
        PPC_STORE_U32(p, 1);
        PPC_STORE_U32(p+4, socket);
    }
    ctx.r5.u64 = 0x4600;
    ctx.r6.u64 = 0x4800;
    ctx.r8.u64 = 0x4a00;
    __imp__NetDll_select(ctx, base);
    if (ctx.r3.u32 != 1 || PPC_LOAD_U32(0x4600) || PPC_LOAD_U32(0x4800) != 1) return 10;
    ctx.r4.u64 = socket;
    __imp__NetDll_closesocket(ctx, base);
    if (ctx.r3.u32) return 11;
    __imp__NetDll_closesocket(ctx, base);
    if (ctx.r3.u32 != 0xffffffffu) return 12;
    __imp__NetDll_WSAGetLastError(ctx, base);
    if (ctx.r3.u32 != 10038) return 13;
    ctx.r5.u64 = 0x4800;
    __imp__XamVoiceCreate(ctx, base);
    if (ctx.r3.u32 != 5 || PPC_LOAD_U32(0x4800)) return 14;
    __imp__XamVoiceHeadsetPresent(ctx, base);
    if (ctx.r3.u32) return 15;
    __imp__XamUserCreateStatsEnumerator(ctx, base);
    if (ctx.r3.u32 != 0x65b) return 16;
    ctx.r4.u64 = 0x5000;
    ctx.r5.u64 = 0x5100;
    __imp__NetDll_XNetCreateKey(ctx, base);
    if (ctx.r3.u32 || (PPC_LOAD_U8(0x5000) & 0xf0)) return 17;
    ctx.r5.u64 = ctx.r6.u64 = ctx.r7.u64 = ctx.r8.u64 = 0;
    RequestGuestRuntimeStop();
    try { __imp__NetDll_select(ctx, base); return 18; }
    catch (const GuestRuntimeStop&) { ResetGuestRuntimeStop(); }
    std::puts("Offline network, select, thread errors, voice and shutdown passed");
}
