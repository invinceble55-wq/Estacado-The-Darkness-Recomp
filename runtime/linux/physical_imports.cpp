#include "runtime_memory.h"
#include "runtime_guest_bulk_write.h"
#include "ppc_recomp_shared.h"
#include <algorithm>
#include <iostream>

namespace {
constexpr bool kCompletedHotPathDiagnosticsEnabled = false;
}
#include "runtime_physical_imports.inl"

PPC_FUNC(__imp__MmQueryStatistics) {
    const uint32_t out = ctx.r3.u32;
    if (!out || out > 0xffd00000 - 104 || (out & 3) || IsRuntimeMmioAddress(out)) {
        ctx.r3.u64 = 0xc000000d;
        return;
    }
    if (PPC_LOAD_U32(out) != 104) { ctx.r3.u64 = 0xc0000023; return; }
    const auto& memory = GetGuestMemoryAccounting();
    RuntimeGeneratedMemset(base, base + out, 0, 104, __FILE__, __LINE__);
    PPC_STORE_U32(out, 104);
    PPC_STORE_U32(out+4, memory.total_physical_pages());
    PPC_STORE_U32(out+12, memory.available_physical_pages());
    PPC_STORE_U32(out+100, memory.highest_physical_page());
    ctx.r3.u64 = 0;
}
