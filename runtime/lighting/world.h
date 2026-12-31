#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace darkness::lighting {

// This data is derived exclusively from the current installation. It is
// consumed in memory by the renderer and does not belong in a download.
struct World {
    std::vector<uint32_t> words;
    uint32_t surfaces = 0;
    uint32_t tiles = 0;
    uint32_t mapped = 0;
    uint32_t masked = 0;
};

bool ValidKey(const std::string& key) noexcept;

// Build on a worker. A different generation cancels an obsolete build.
// Throws on incomplete, unsupported or contradictory archive records.
World BuildWorld(const std::filesystem::path& root, const std::string& key,
                 const std::atomic<uint64_t>& generation, uint64_t requested);

}  // namespace darkness::lighting
