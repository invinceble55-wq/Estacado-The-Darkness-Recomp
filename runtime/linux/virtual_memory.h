#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <mutex>

// Private, non-aliased part of the guest 4 KiB virtual heap. The title
// header, object tokens, stacks, PCRs and physical windows are elsewhere.
// No host mappings are created by guest requests. One arena per dispatch.
class LinuxVirtualMemory {
public:
    static constexpr uint32_t first = 0x30000000, limit = 0x34000000;
    static constexpr uint32_t quantum = 65536;
    static constexpr uint32_t invalid = 0xc000000d;
    static constexpr uint32_t unavailable = 0xc0000017;
    static constexpr uint32_t notAllocated = 0xc00000a0;

    // The translated caller requests a new reserve+commit, RW, top down,
    // no zero, debug pool. Accept ordinary RW allocations as well. Never
    // claim support for fixed placement, executable memory or decommit.
    uint32_t Allocate(uint32_t& address, uint32_t& bytes, uint32_t flags,
                      uint32_t protection, uint32_t debug) {
        constexpr uint32_t both = 0x3000, topDown = 0x100000, noZero = 0x800000;
        if (address || !bytes || protection != 4 || debug > 1 ||
            (flags & ~(topDown | noZero)) != both) return invalid;
        if (bytes > limit - first) return unavailable;
        const uint32_t need = (bytes + quantum - 1) / quantum;
        std::lock_guard lock(mutex_);
        uint32_t free = 0;
        for (uint32_t i = 0; i < slots; ++i) {
            const uint32_t pos = flags & topDown ? slots - 1 - i : i;
            free = sizes_[pos] ? 0 : free + 1;
            if (free != need) continue;
            const uint32_t start = flags & topDown ? pos : pos + 1 - need;
            std::fill_n(sizes_.begin() + start, need, interior);
            sizes_[start] = uint16_t(need);
            address = first + start * quantum;
            bytes = need * quantum;
            return 0;
        }
        return unavailable;
    }

    uint32_t Release(uint32_t address, uint32_t& bytes, uint32_t flags, uint32_t debug) {
        if (flags != 0x8000 || debug > 1) return invalid;
        if (address < first || address >= limit || address % quantum) return notAllocated;
        std::lock_guard lock(mutex_);
        const uint32_t start = (address - first) / quantum;
        const auto count = sizes_[start];
        if (!count || count == interior) return notAllocated;
        std::fill_n(sizes_.begin() + start, count, 0);
        bytes = count * quantum;
        return 0;
    }

private:
    static constexpr uint32_t slots = (limit - first) / quantum;
    static constexpr uint16_t interior = UINT16_MAX;
    static_assert(slots < interior);
    std::mutex mutex_;
    std::array<uint16_t, slots> sizes_{};
};
