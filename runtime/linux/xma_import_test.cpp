#include "xma_imports.h"
#include "ppc_recomp_shared.h"

void TestGuestXma(LinuxXmaBridge& decoder, uint8_t* base) {
    PPCContext ctx{};
    constexpr uint32_t out = 0x30000;
    auto create = [&](uint32_t destination) {
        ctx.r3.u64 = destination;
        __imp__XMACreateContext(ctx, base);
        return ctx.r3.u32;
    };
    auto release = [&](uint32_t address) {
        ctx.r3.u64 = address;
        __imp__XMAReleaseContext(ctx, base);
        return ctx.r3.u32;
    };
    {
        LinuxXmaImports binding(decoder);
        if (create(0) != 0xc000000du || create(out + 1) != 0xc000000du ||
            create(0xffd00000u) != 0xc000000du || create(out))
            throw std::runtime_error("Guest XMA argument check failed");
        const uint32_t first = PPC_LOAD_U32(out);
        if (!first || release(first) || release(first) != 0xc000000du)
            throw std::runtime_error("Guest XMA handle check failed");
        for (unsigned i = 0; i < LinuxXmaBridge::kCount; ++i)
            if (create(out)) throw std::runtime_error("Guest XMA pool too small");
        if (create(out) != 0xc0000017u) throw std::runtime_error("Guest XMA exhaustion failed");
        // Leave live contexts for the host's title shutdown path.
    }
    if (create(out) != 0xc0000001u) throw std::runtime_error("Guest decoder still bound");
}
