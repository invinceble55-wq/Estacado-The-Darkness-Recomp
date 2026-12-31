#include "runtime_memory.h"
#include "runtime_memory_access.h"
#include "runtime_guest_bulk_write.h"
#include "ppc_recomp_shared.h"
#include <algorithm>
#include <mutex>
#include <unordered_set>

namespace {
// Match the offline slot and XUID used by the Windows profile. No online identity.
constexpr uint64_t xuid = 0xe000000000000001ull;
constexpr char player[] = "Player";
constexpr uint32_t invalid = 0x80070057u, missing = 0x80070525u;
constexpr uint32_t physical = 0xa0000000u;
constexpr uint32_t page = GuestMemoryAccounting::kPageSize;
std::mutex heapMutex;
std::unordered_set<uint32_t> blocks;

bool Range(uint32_t address, uint32_t size) {
    return address && size && address <= 0xffd00000u - size &&
           !IsRuntimeMmioAddress(address) && !IsRuntimeMmioAddress(address + size - 1);
}
void Name(uint8_t* base, uint32_t address, uint32_t bytes) {
    auto count = std::min<uint32_t>(bytes - 1, sizeof(player)-1);
    for (uint32_t i = 0; i < bytes; ++i)
        PPC_STORE_U8(address+i, (i<count ? player[i] : 0));
}
}

PPC_FUNC(__imp__XamUserGetSigninState) { ctx.r3.u64 = ctx.r3.u32 == 0; }

PPC_FUNC(__imp__XamUserGetSigninInfo) {
    const uint32_t slot=ctx.r3.u32, flags=ctx.r4.u32, out=ctx.r5.u32;
    if (!Range(out, 40)) { ctx.r3.u64 = invalid; return; }
    RuntimeGeneratedMemset(base, base + out, 0, 40, __FILE__, __LINE__);
    if (slot) { ctx.r3.u64 = slot < 4 ? missing : invalid; return; }
    PPC_STORE_U64(out, ((flags & 2) ? 0 : xuid));
    PPC_STORE_U32(out+12, 1);
    Name(base, out+24, 16);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XamUserGetXUID) {
    const uint32_t slot=ctx.r3.u32, flags=ctx.r4.u32, out=ctx.r5.u32;
    if (!Range(out, 8)) { ctx.r3.u64 = invalid; return; }
    const bool local = !slot && (flags & 1u);
    PPC_STORE_U64(out, (local ? xuid : 0));
    ctx.r3.u64 = slot >= 4 ? invalid : local ? 0 : missing;
}

PPC_FUNC(__imp__XamUserGetName) {
    const auto bytes = std::min<uint32_t>(16, ctx.r5.u32);
    if (ctx.r3.u32 >= 4 || !Range(ctx.r4.u32, bytes)) { ctx.r3.u64 = invalid; return; }
    if (ctx.r3.u32) { ctx.r3.u64 = missing; return; }
    Name(base, ctx.r4.u32, bytes);
    ctx.r3.u64 = 0;
}

PPC_FUNC(__imp__XamUserCheckPrivilege) {
    const uint32_t slot = ctx.r3.u32, out=ctx.r5.u32;
    if ((slot != 255 && slot >= 4) || (out && !Range(out, 4))) { ctx.r3.u64=87; return; }
    if (slot && slot != 255) { ctx.r3.u64 = 0x525; return; }
    if (out) PPC_STORE_U32(out, 0);
    ctx.r3.u64 = 0;
}

namespace {
uint32_t AllocateXamPages(uint8_t* base, uint32_t size) {
    if (!size || size > 64u * 1024 * 1024) return 0;
    const uint32_t pages = (size+page-1)/page;
    uint32_t start{};
    if (!GetGuestMemoryAccounting().ReservePhysicalPages(
            pages, 1, 0, GuestMemoryAccounting::kPhysicalPages-1, 4, &start)) return 0;
    const uint32_t addr = physical+start*page;
    RuntimeGeneratedMemset(base, base+addr, 0, size_t(pages)*page, __FILE__, __LINE__);
    std::lock_guard lock(heapMutex);
    blocks.insert(addr);
    return addr;
}
bool FreeXamPages(uint32_t addr) {
    if (!addr) return true;
    std::lock_guard lock(heapMutex);
    return blocks.erase(addr) && GetGuestMemoryAccounting().ReleasePhysicalPages((addr-physical)/page);
}
}

PPC_FUNC(__imp__XamAlloc) {
    const uint32_t out = ctx.r5.u32;
    if (!Range(out, 4)) { ctx.r3.u64 = invalid; return; }
    const uint32_t addr = AllocateXamPages(base, ctx.r4.u32);
    PPC_STORE_U32(out, addr);
    ctx.r3.u64 = addr ? 0 : 0x8007000e;
}
PPC_FUNC(__imp__XamFree) {
    ctx.r3.u64 = FreeXamPages(ctx.r3.u32) ? 0 : invalid;
}

PPC_FUNC(__imp__RtlUnicodeStringToAnsiString) {
    const uint32_t destination = ctx.r3.u32;
    const uint32_t source = ctx.r4.u32;
    const bool allocate = (ctx.r5.u32 & 0xFFu) != 0;
    if (!Range(destination, 8) || !Range(source, 8)) {
        ctx.r3.u64 = 0xc000000du;
        return;
    }
    const uint32_t sourceBytes = PPC_LOAD_U16(source + 0);
    const uint32_t sourceBuffer = PPC_LOAD_U32(source + 4);
    if (sourceBytes & 1) { ctx.r3.u64 = 0xc000000d; return; }
    const uint32_t characters = sourceBytes / 2;
    if (characters && !Range(sourceBuffer, characters * 2)) {
        ctx.r3.u64 = 0xc000000du;
        return;
    }
    uint32_t buffer = 0;
    uint32_t capacity = 0;
    if (allocate) {
        capacity = characters + 1;
        if (capacity > 0xFFFF) {
            ctx.r3.u64 = 0xc000000du;
            return;
        }
        buffer = AllocateXamPages(base, capacity);
        if (!buffer) {
            ctx.r3.u64 = 0xC0000017u;  // STATUS_NO_MEMORY
            return;
        }
    } else {
        capacity = PPC_LOAD_U16(destination + 2);
        buffer = PPC_LOAD_U32(destination + 4);
        if (capacity && !Range(buffer, capacity)) {
            ctx.r3.u64 = 0xc000000du;
            return;
        }
    }
    const uint32_t copied = capacity ? std::min(characters, capacity - 1) : 0;
    for (uint32_t index = 0; index < copied; ++index) {
        const uint16_t wide = PPC_LOAD_U16(sourceBuffer + index * 2);
        PPC_STORE_U8(buffer + index, wide < 0x100 ? uint8_t(wide) : uint8_t('?'));
    }
    if (capacity) PPC_STORE_U8(buffer + copied, 0);
    PPC_STORE_U16(destination + 0, uint16_t(copied));
    if (allocate) {
        PPC_STORE_U16(destination + 2, uint16_t(capacity));
        PPC_STORE_U32(destination + 4, buffer);
    }
    ctx.r3.u64 = copied < characters ? 0x80000005u : 0u;  // STATUS_BUFFER_OVERFLOW
}

PPC_FUNC(__imp__RtlFreeAnsiString) {
    const uint32_t string = ctx.r3.u32;
    if (!Range(string, 8)) return;
    const uint32_t buffer = PPC_LOAD_U32(string + 4);
    if (buffer) FreeXamPages(buffer);
    PPC_STORE_U16(string + 0, 0);
    PPC_STORE_U16(string + 2, 0);
    PPC_STORE_U32(string + 4, 0);
}
