#pragma once

#include <cstdint>

inline constexpr uint64_t kGuestAddressSpace = 0x100000000ull;
inline constexpr uint64_t kGuestBackingSize = 0x120000000ull;

// Each view aliases the same backing store on every host. The top 3 MiB
// stay inaccessible, and the E region begins one physical page later.
template<class MapView>
void RuntimeMapGuestViews(MapView&& map) {
    map(0x00000000, 0x40000000, 0x00000000);
    map(0x40000000, 0x3F000000, 0x40000000);
    map(0x7F000000, 0x01000000, 0x100000000ull);
    map(0x80000000, 0x10000000, 0x80000000);
    map(0x90000000, 0x10000000, 0x80000000);
    map(0xA0000000, 0x20000000, 0x100000000ull);
    map(0xC0000000, 0x20000000, 0x100000000ull);
    map(0xE0000000, 0x1FD00000, 0x100001000ull);
}
