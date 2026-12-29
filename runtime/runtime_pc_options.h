#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

// Extend the in-memory big-endian menu registry from the player's own copy.
// No replacement menu assets are stored. See scripts/darkness_text_formats.py
// for the XCR layout and the reference decoder used for the round-trip test.
namespace pc_options {
using Bytes = std::vector<uint8_t>;
constexpr size_t kSize = 399536;
constexpr char kCommand[] = "estacado_pc_settings";

inline uint32_t Read(const Bytes& bytes, size_t at) {
    uint32_t v;
    std::memcpy(&v, bytes.data() + at, sizeof(v));
    return v;  // The directory and tree are little endian even in XCR_BE.
}
inline void Put(Bytes& bytes, size_t at, uint32_t v) {
    std::memcpy(bytes.data() + at, &v, sizeof(v));
}

inline bool Extend(Bytes& bytes) {
    if (bytes.size() != kSize || std::memcmp(bytes.data(), "MOS DATAFILE2.0", 15) ||
        std::memcmp(bytes.data() + 96, "XCR_BE", 7) || Read(bytes, 136) != 0x203) return false;
    const size_t start = Read(bytes, 128);
    if (start != 199838 || Read(bytes, 132) != bytes.size() - start) return false;
    // Only edit the verified retail layout. Leave mods and other layouts alone.
    uint32_t fingerprint = 2166136261u;
    for (size_t i = start; i < bytes.size(); ++i) fingerprint = (fingerprint ^ bytes[i]) * 16777619u;
    if (fingerprint != 0xbd78522du) return false;

    const size_t options = start + 17140, first = start + 17392, pool = start + 116120;
    if (Read(bytes, options + 8) != ((6298u << 16) | 43u) ||
        Read(bytes, first + 8) != ((6407u << 16) | 8u) ||
        Read(bytes, pool - 4) != bytes.size() - pool) return false;
    // The 21st child has a padding hash. The extra button needs four words in
    // the parent block, plus two hash words and four 3-word child nodes.
    // Fix every subsequent block offset, including shared references.
    size_t pos = start + 20 + 464;
    uint32_t used = 1044;
    std::vector<size_t> blocks;
    while (pos < pool - 4) {
        if (pos + 8 > pool - 4 || Read(bytes, pos) != 0) return false;
        const bool extra = (Read(bytes, pos + 4) & 1) != 0;
        pos += 8;
        if (!extra) continue;
        if (pos + 4 > pool - 4) return false;
        const uint32_t word = Read(bytes, pos);
        const uint32_t slot = word >> 16, count = (word >> 1) & 0x7fff;
        if (count) blocks.push_back(pos);
        pos += 4;
        if (!count || slot < used) continue;
        if (slot != used) return false;
        const uint32_t hashes = (count + 1) / 2;
        used += hashes + count * ((word & 1) ? 4 : 3);
        pos += hashes * 4;
    }
    if (pos != pool - 4 || used != 38999) return false;
    for (auto at : blocks) {
        const uint32_t word = Read(bytes, at);
        const uint32_t slot = word >> 16;
        const uint32_t shift = slot < 6393 ? 0 : slot < 6407 ? 4 : 18;
        Put(bytes, at, word + (shift << 16));
    }
    Put(bytes, start + 4, Read(bytes, start + 4) + 1);
    Put(bytes, start + 8, Read(bytes, start + 8) + 4);
    Put(bytes, start + 12, Read(bytes, start + 12) + 2);
    Put(bytes, options + 8, Read(bytes, options + 8) + 2);
    const size_t hashes = options + 12;
    std::memmove(bytes.data() + hashes + 28, bytes.data() + hashes + 26, 16);

    // New CStr storages and their value records belong only to the new row
    // and the seven updated positions. The original pool is shared by menus.
    auto append16 = [&](size_t value) {
        bytes.push_back(uint8_t(value >> 8));
        bytes.push_back(uint8_t(value));
    };
    auto value = [&](const std::string& text) {
        while ((bytes.size() - pool) % 4) bytes.push_back(0);
        const size_t stringOffset = bytes.size() - pool;
        append16(2);
        bytes.insert(bytes.end(), text.begin(), text.end());
        bytes.push_back(0);
        if ((bytes.size() - pool) & 1) bytes.push_back(0);
        const size_t reference = bytes.size() - pool;
        append16(stringOffset / 4);
        const uint32_t record = uint32_t((bytes.size() - pool) / 2);
        append16(2);
        append16(reference / 2);
        return record << 16;
    };
    auto set = [&](Bytes& target, size_t at, const std::string& text) {
        const uint32_t flags = Read(target, at + 4) & 0xffff;
        Put(target, at + 4, flags | value(text));
    };
    constexpr size_t stride = 52;
    Bytes row(bytes.begin() + first, bytes.begin() + first + stride);
    Put(row, 8, (6411u << 16) | 8u);
    set(row, 28, "nc, PC SETTINGS");
    set(row, 36, std::string("cg_submenu('") + kCommand + "')");
    set(row, 44, "0, 4, 20, 1");
    for (size_t i = 0; i < 7; ++i) {
        set(bytes, first + stride * i + 44, "0, " + std::to_string(6 + 2 * i) + ", 20, 1");
    }
    Put(bytes, pool - 4, uint32_t(bytes.size() - pool));
    bytes.insert(bytes.begin() + first, row.begin(), row.end());
    Put(bytes, 132, uint32_t(bytes.size() - start));
    return true;
}
}  // namespace pc_options
