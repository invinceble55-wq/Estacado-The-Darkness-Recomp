#include "title_image.h"
#include "runtime_modules.h"
#include "runtime_game_setup.h"
#include <rex/crypto/sha256.h>
#include <image.h>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace {
constexpr uint32_t imageBase = 0x82000000, virtualSize = 0xb10000;
constexpr uint32_t end = 0x82b579e4; // .reloc extends past SizeOfImage.
constexpr size_t supportedBytes = 11120640;
}

LinuxTitleImage::LinuxTitleImage(uint8_t* memory, uint32_t header, uint32_t language,
                                 const std::filesystem::path& executable) : memory_(memory) {
    // Authenticate the exact buffer passed to the pinned loader. A modified
    // or localized image requires a separate compatibility check first.
    std::ifstream file(executable, std::ios::ate | std::ios::binary);
    if (!file || file.tellg() != supportedBytes)
        throw std::invalid_argument("Missing or incomplete title executable");
    std::vector<uint8_t> bytes(supportedBytes);
    auto* raw = reinterpret_cast<char*>(bytes.data());
    if (!file.seekg(0).read(raw, supportedBytes) ||
        rex::crypto::sha256({raw, bytes.size()}) != darkness::game_setup::kSupportedXexSha256)
        throw std::invalid_argument("Unsupported title executable");
    const auto image = Image::ParseImage(bytes.data(), bytes.size());
    if (!image.data || image.base != imageBase || image.size != virtualSize ||
        image.backing_size != 0xb08000 || image.sections.size() != 17 ||
        image.entry_point != 0x828aa3e8)
        throw std::invalid_argument("Inconsistent title image");
    size_t previous = imageBase;
    bool entryMapped = false;
    for (const auto& section : image.sections) {
        if (section.base < previous || section.base >= end || section.size > end - section.base)
            throw std::invalid_argument("Unexpected section extent");
        previous = section.base + section.size;
        if (image.entry_point >= section.base && image.entry_point < previous &&
            (section.flags & SectionFlags_Code) && previous - imageBase <= image.backing_size)
            entryMapped = true;
    }
    if (!entryMapped || previous != end)
        throw std::invalid_argument("Title entry or final extent mismatch");
    const size_t headerBytes = (unsigned(bytes[8]) << 24) | (unsigned(bytes[9]) << 16) |
                               (unsigned(bytes[10]) << 8) | unsigned(bytes[11]);
    if (headerBytes > bytes.size()) throw std::invalid_argument("Invalid header length");
    title_ = std::make_unique<LinuxTitle>(memory, header,
        std::span<const uint8_t>(bytes.data(), headerBytes), language);
    if (!ConfigureExecutableTitleMetadata(bytes.data(), bytes.size(), image) ||
        ExecutableAchievements().empty() || ExecutableTitleId() != 0x545407ee)
        throw std::invalid_argument("Missing supported title metadata");
    // No guest pointers share the native function table on Linux.
    std::memset(memory + imageBase, 0, end - imageBase);
    for (const auto& section : image.sections) {
        const size_t offset = section.base - imageBase;
        if (offset >= image.backing_size) continue;
        const auto count = std::min<size_t>(section.size, image.backing_size - offset);
        std::memcpy(memory + section.base, image.data.get() + offset, count);
    }
}

LinuxTitleImage::~LinuxTitleImage() {
    std::memset(memory_ + imageBase, 0, end - imageBase);
}
