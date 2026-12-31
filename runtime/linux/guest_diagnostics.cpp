#include "guest_dispatch.h"
#include "runtime_guest_format.h"
#include "runtime_memory_access.h"
#include <sstream>
#include <stdexcept>

namespace {
bool Accessible(uint64_t addr, size_t bytes) {
    return addr && addr < 0xffd00000 && bytes <= 0xffd00000 - addr &&
           !(addr < 0x80000000 && addr + bytes > 0x7fc80000);
}

template<typename Char>
std::basic_string<Char> Text(uint8_t* base, uint32_t address, size_t limit) {
    std::basic_string<Char> out;
    for (size_t i = 0; i < limit && Accessible(address, sizeof(Char)); ++i) {
        const Char ch = sizeof(Char) == 1 ? Char(PPC_LOAD_U8(address)) : Char(PPC_LOAD_U16(address));
        if (!ch) break;
        out.push_back(ch);
        address += sizeof(Char);
    }
    return out;
}

void Format(PPCContext& ctx, uint8_t* base, bool useList) {
    const uint32_t dest = ctx.r3.u32;
    const uint32_t capacity = useList ? ctx.r4.u32 : UINT32_MAX;
    const uint32_t fmt = useList ? ctx.r5.u32 : ctx.r4.u32;
    if (!Accessible(fmt, 1) || !capacity || !Accessible(dest, useList ? capacity : 1)) {
        ctx.r3.s64 = -1;
        return;
    }
    const uint64_t regs[] = {ctx.r5.u64, ctx.r6.u64, ctx.r7.u64,
                             ctx.r8.u64, ctx.r9.u64, ctx.r10.u64};
    uint64_t next = useList ? uint64_t(ctx.r6.u32) : uint64_t(ctx.r1.u32) + 0x50;
    unsigned index = 0;
    bool valid = true;
    RuntimeGuestFormatArgs args;
    args.next = [&]() -> uint64_t {
        if (!useList && index < 6) return regs[index++];
        if (!Accessible(next, 8)) { valid = false; return 0; }
        const uint32_t slot = uint32_t(next);
        next += 8;
        return PPC_LOAD_U64(slot);
    };
    args.read_string = [base](uint32_t p) { return Text<char>(base, p, 4096); };
    args.read_wide = [base](uint32_t p) { return Text<char16_t>(base, p, 4096); };
    const auto text = RuntimeFormatGuestString(args.read_string(fmt).c_str(), args);
    const size_t bytes = std::min<size_t>(capacity, text.size()+1);
    if (!valid || !Accessible(dest, bytes)) { ctx.r3.s64 = -1; return; }
    for (size_t i = 0; i < bytes; ++i)
        PPC_STORE_U8(dest + uint32_t(i), uint8_t(text.c_str()[i]));
    // The guest CRT leaves no terminator on an exact fit or truncation.
    ctx.r3.s64 = text.size() < capacity ? int64_t(text.size()) : -1;
}
}

PPC_FUNC(__imp__sprintf) { Format(ctx, base, false); }
PPC_FUNC(__imp___vsnprintf) { Format(ctx, base, true); }

// These are fatal paths in the translated title. Propagate the cause to the
// existing guest thread blocker instead of returning into a stopped title.
PPC_FUNC(__imp__XamShowMessageBoxUIEx) {
    const auto title = RuntimeUtf16ToUtf8(Text<char16_t>(base, ctx.r4.u32, 512));
    const auto text = RuntimeUtf16ToUtf8(Text<char16_t>(base, ctx.r5.u32, 2048));
    throw std::runtime_error("Title message: " + title + " " + text);
}
PPC_FUNC(__imp__XamShowDirtyDiscErrorUI) {
    std::ostringstream reason;
    reason << "Title reported a disc or file read error at 0x" << std::hex << ctx.lr;
    throw std::runtime_error(reason.str());
}
PPC_FUNC(__imp__RtlRaiseException) {
    std::ostringstream reason;
    reason << "Unhandled guest exception at 0x" << std::hex << ctx.lr;
    if (Accessible(ctx.r3.u32, 4)) reason << " code=0x" << PPC_LOAD_U32(ctx.r3.u32);
    throw std::runtime_error(reason.str());
}
