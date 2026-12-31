bool RuntimeInterruptDeliveryAllowedAtFunction(uint32_t address) noexcept {
    const auto isHelperEntry = [address](uint32_t first, uint32_t last, uint32_t stride) {
        return address >= first && address <= last && ((address - first) % stride) == 0;
    };
    // These are the eight verified compiler-helper families from the title's
    // own XEX.  A restore helper enters after its caller has moved r1 back to
    // the caller frame but before it reloads the saved registers. Delivering
    // a guest interrupt there reuses the same guest stack and overwrites the
    // pending spills. Save helpers are also internal prologue machinery, not
    // architectural scheduling boundaries, so defer across the full set.
    // Almost all title functions are below the first helper family. Avoid
    // testing every sparse family on that ordinary path while preserving the
    // exact exclusions (including the gaps between them).
    if (address < 0x828999F0u || address > 0x829B9194u) return true;
    if (address <= 0x82899A84u) {
        return !(isHelperEntry(0x828999F0u, 0x82899A34u, 4u) ||
                 isHelperEntry(0x82899A40u, 0x82899A84u, 4u));
    }
    if (address < 0x8289A190u) return true;
    if (address <= 0x8289A220u) {
        return !(isHelperEntry(0x8289A190u, 0x8289A1D4u, 4u) ||
                 isHelperEntry(0x8289A1DCu, 0x8289A220u, 4u));
    }
    if (address < 0x829B8C70u) return true;
    return !(isHelperEntry(0x829B8C70u, 0x829B8CF8u, 8u) ||
             isHelperEntry(0x829B8D04u, 0x829B8EFCu, 8u) ||
             isHelperEntry(0x829B8F08u, 0x829B8F90u, 8u) ||
             isHelperEntry(0x829B8F9Cu, 0x829B9194u, 8u));
}
