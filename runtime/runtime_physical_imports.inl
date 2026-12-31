// Shared by the Windows import unit and native Linux host.
// This file uses only the PPC calling convention and the shared guest page ledger.
namespace {
constexpr uint32_t kPageReadOnly = 0x00000002;
constexpr uint32_t kPageReadWrite = 0x00000004;
constexpr uint32_t kPageProtectionMask = 0x000007FF;
constexpr uint32_t kMemLargePages = 0x20000000;
constexpr uint32_t kMem16MbPages = 0x80000000;
constexpr uint32_t kPhysicalGuestBase = 0xA0000000;

uint32_t RoundUp(uint32_t value, uint32_t multiple) {
    if (!value) return 0;
    const uint64_t rounded = (uint64_t(value) + multiple - 1) / multiple * multiple;
    return rounded > UINT32_MAX ? 0 : static_cast<uint32_t>(rounded);
}
}  // namespace

// The allocation ABI (flags, byte size, protection, physical bounds and
// alignment) is verified by the game's wrapper at 0x828AA018. The returned
// address is an alias of the runtime's mapped 512 MiB physical backing.
PPC_FUNC(__imp__MmAllocatePhysicalMemoryEx) {
    const uint32_t size = ctx.r4.u32;
    const uint32_t protect = ctx.r5.u32;
    const uint32_t minimumAddress = ctx.r6.u32;
    const uint32_t maximumAddress = ctx.r7.u32;
    const uint32_t requestedAlignment = ctx.r8.u32;
    if (!(protect & (kPageReadOnly | kPageReadWrite)) || !size) {
        ctx.r3.u64 = 0;
        return;
    }

    uint32_t pageBytes = GuestMemoryAccounting::kPageSize;
    if (protect & kMemLargePages) pageBytes = 64 * 1024;
    if (protect & kMem16MbPages) pageBytes = 16 * 1024 * 1024;
    const uint32_t roundedSize = RoundUp(size, pageBytes);
    const uint32_t roundedAlignment = RoundUp(requestedAlignment, pageBytes);
    if (!roundedSize) {
        ctx.r3.u64 = 0;
        return;
    }

    const uint32_t pageCount = roundedSize / GuestMemoryAccounting::kPageSize;
    const uint32_t alignmentPages = std::max<uint32_t>(
        1, (roundedAlignment ? roundedAlignment : pageBytes) / GuestMemoryAccounting::kPageSize);
    const uint32_t minPage = minimumAddress / GuestMemoryAccounting::kPageSize;
    const uint32_t maxPage = maximumAddress >= GuestMemoryAccounting::kPhysicalBytes
        ? GuestMemoryAccounting::kPhysicalPages - 1
        : maximumAddress / GuestMemoryAccounting::kPageSize;

    uint32_t firstPage{};
    auto& memory = GetGuestMemoryAccounting();
    const uint32_t allocationProtection = protect & kPageProtectionMask;
    if (!memory.ReservePhysicalPages(pageCount, alignmentPages, minPage, maxPage,
                                     allocationProtection, &firstPage)) {
        ctx.r3.u64 = 0;
        return;
    }
    const uint32_t guestAddress = kPhysicalGuestBase + firstPage * GuestMemoryAccounting::kPageSize;
    ctx.r3.u64 = guestAddress;
    std::cout << "IMPORT_CALL name=__imp__MmAllocatePhysicalMemoryEx result=0x" << std::hex
              << guestAddress << " bytes=0x" << roundedSize << " protect=0x"
              << allocationProtection << " available_pages=0x"
              << memory.available_physical_pages() << std::dec << '\n';
}

PPC_FUNC(__imp__MmFreePhysicalMemory) {
    const uint32_t guestAddress = ctx.r4.u32;
    if (guestAddress < kPhysicalGuestBase ||
        (guestAddress - kPhysicalGuestBase) % GuestMemoryAccounting::kPageSize) {
        return;
    }
    const uint32_t firstPage = (guestAddress - kPhysicalGuestBase) / GuestMemoryAccounting::kPageSize;
    const bool released = GetGuestMemoryAccounting().ReleasePhysicalPages(firstPage);
    std::cout << "IMPORT_CALL name=__imp__MmFreePhysicalMemory address=0x" << std::hex
              << guestAddress << " released=" << released << std::dec << '\n';
}

// The live caller at 0x821FC928 passes the base address returned by
// MmAllocatePhysicalMemoryEx. Xenia's implementation returns the allocation
// size from its owning heap and returns zero when no allocation is found. The
// runtime only owns tracked physical allocations, so it applies that contract
// only to the documented 0xA0000000-0xBFFFFFFF physical alias.
PPC_FUNC(__imp__MmQueryAllocationSize) {
    const uint32_t guestAddress = ctx.r3.u32;
    uint32_t size{};
    if (guestAddress >= kPhysicalGuestBase && guestAddress < 0xC0000000 &&
        (guestAddress - kPhysicalGuestBase) % GuestMemoryAccounting::kPageSize == 0) {
        const uint32_t firstPage = (guestAddress - kPhysicalGuestBase) / GuestMemoryAccounting::kPageSize;
        size = GetGuestMemoryAccounting().AllocationSizeAtBasePage(firstPage);
    }
    ctx.r3.u64 = size;
    std::cout << "IMPORT_CALL name=__imp__MmQueryAllocationSize address=0x" << std::hex
              << guestAddress << " size=0x" << size << std::dec << '\n';
}

// The live 0x82250A84 caller queries an interior address of the physical
// allocation at 0xBF300000. ReXGlue resolves the owning heap allocation and
// returns its XDK protection flags, or zero when the address is untracked.
// Runtime physical aliases all share the same backing store, so use the
// allocation ledger rather than inferring permissions from the host mapping.
PPC_FUNC(__imp__MmQueryAddressProtect) {
    const uint32_t guestAddress = ctx.r3.u32;
    uint32_t protection{};
    if (guestAddress >= kPhysicalGuestBase && guestAddress < 0xC0000000) {
        const uint32_t page =
            (guestAddress - kPhysicalGuestBase) / GuestMemoryAccounting::kPageSize;
        protection = GetGuestMemoryAccounting().AllocationProtectionAtPage(page);
    }
    ctx.r3.u64 = protection;
    if (kCompletedHotPathDiagnosticsEnabled) {
        std::cout << "IMPORT_CALL name=__imp__MmQueryAddressProtect address=0x" << std::hex
                  << guestAddress << " protect=0x" << protection << std::dec << '\n';
    }
}

// Xbox physical aliases map the low 512 MiB into A/C segments (and the
// E-segment 4 KiB-offset view). The Darkness calls this for its real command
// ring allocation before VdInitializeRingBuffer.
PPC_FUNC(__imp__MmGetPhysicalAddress) {
    const uint32_t address = ctx.r3.u32;
    uint32_t physical = UINT32_MAX;
    if (address >= 0x7F000000u && address < 0x80000000u) {
        physical = address - 0x7F000000u;
    } else if (address >= 0xA0000000u && address < 0xE0000000u) {
        physical = address & 0x1FFFFFFFu;
    } else if (address >= 0xE0000000u && address < 0xFFD00000u) {
        physical = address - 0xE0000000u + 0x1000u;
    }
    ctx.r3.u64 = physical;
    if (physical == UINT32_MAX || kCompletedHotPathDiagnosticsEnabled) {
        std::cout << "IMPORT_CALL name=__imp__MmGetPhysicalAddress virtual=0x" << std::hex
                  << address << " physical=0x" << physical << std::dec << '\n';
    }
}
