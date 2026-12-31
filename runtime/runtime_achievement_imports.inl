// Shared guest achievement enumeration. Each host supplies strict UTF-8 conversion.
namespace {
void StoreBigEndian32(uint8_t* destination, uint32_t value) {
    destination[0] = static_cast<uint8_t>(value >> 24);
    destination[1] = static_cast<uint8_t>(value >> 16);
    destination[2] = static_cast<uint8_t>(value >> 8);
    destination[3] = static_cast<uint8_t>(value);
}

bool AppendUtf16BigEndian(const std::u16string& value, uint8_t*& hostCursor,
                          uint32_t& guestCursor, size_t& remaining,
                          uint32_t* guestStringAddress) {
    const uint64_t bytes64 = uint64_t(value.size() + 1) * 2;
    if (bytes64 > remaining || bytes64 > UINT32_MAX - guestCursor) return false;
    if (guestStringAddress) *guestStringAddress = guestCursor;
    for (const char16_t character : value) {
        hostCursor[0] = static_cast<uint8_t>(character >> 8);
        hostCursor[1] = static_cast<uint8_t>(character);
        hostCursor += 2;
    }
    hostCursor[0] = 0;
    hostCursor[1] = 0;
    hostCursor += 2;
    const uint32_t bytes = static_cast<uint32_t>(bytes64);
    guestCursor += bytes;
    remaining -= bytes;
    return true;
}

}  // namespace

// Probe 60 reaches the title's real achievement catalog request after leaving
// first-run video setup. The XEX owns an authoritative XDBF table containing
// the locked achievement metadata; expose that table through the standard
// XAM enumerator layout. Strings are returned as UTF-16BE in the caller's
// buffer and no console identity or unlocked state is fabricated.
PPC_FUNC(__imp__XamUserCreateAchievementEnumerator) {
    RuntimeTraceImport("XamUserCreateAchievementEnumerator", ctx);
    constexpr uint32_t kDetailsBytes = 36;
    constexpr uint32_t kStringBytesPerItem = 464;
    const uint32_t titleId = ctx.r3.u32;
    const uint32_t userIndex = ctx.r4.u32;
    const uint32_t xuid = ctx.r5.u32;
    const uint32_t flags = ctx.r6.u32;
    const uint32_t offset = ctx.r7.u32;
    const uint32_t itemsPerEnumerate = ctx.r8.u32;
    const uint32_t bufferSizeAddress = ctx.r9.u32;
    const uint32_t handleAddress = ctx.r10.u32;
    const uint32_t itemSize = kDetailsBytes + ((flags & 7u) ? kStringBytesPerItem : 0u);
    const uint64_t bufferBytes64 = uint64_t(itemSize) * itemsPerEnumerate;
    uint32_t result = 0;
    uint32_t handle{};
    uint32_t catalogItems{};
    const auto& sourceAchievements = ExecutableAchievements();

    const uint32_t executionInfo = ExecutableExecutionInfoAddress();
    const uint32_t currentTitleId = executionInfo ? PPC_LOAD_U32(executionInfo + 0x0C) : 0;
    if (!itemsPerEnumerate || bufferBytes64 > UINT32_MAX ||
        !bufferSizeAddress || (bufferSizeAddress & 3u) ||
        bufferSizeAddress > UINT32_MAX - 4u || !handleAddress ||
        (handleAddress & 3u) || handleAddress > UINT32_MAX - 4u ||
        userIndex >= 4 || !executionInfo ||
        (titleId && titleId != currentTitleId) || offset > sourceAchievements.size()) {
        result = kXErrorInvalidParameter;
    } else {
        struct PreparedAchievement {
            RuntimeAchievement details;
            std::u16string label;
            std::u16string description;
            std::u16string unachieved;
            uint64_t unlockFileTime{};
        };
        std::vector<PreparedAchievement> prepared;
        prepared.reserve(sourceAchievements.size() - offset);
        for (size_t i = offset; i < sourceAchievements.size(); ++i) {
            const auto& achievement = sourceAchievements[i];
            PreparedAchievement item{
                achievement,
                Utf8ToUtf16(achievement.label),
                Utf8ToUtf16(achievement.description),
                Utf8ToUtf16(achievement.unachievedDescription),
            };
            GetGuestXamState().IsAchievementUnlocked(achievement.id,
                                                     &item.unlockFileTime);
            prepared.push_back(std::move(item));
        }
        catalogItems = static_cast<uint32_t>(prepared.size());
        auto writer = [prepared = std::move(prepared), flags, itemsPerEnumerate](
                          uint32_t firstItem, uint32_t itemCount,
                          uint32_t destinationGuestAddress, uint8_t* destination,
                          uint32_t destinationBytes, uint32_t* itemsWritten) -> uint32_t {
            if (itemsWritten) *itemsWritten = 0;
            if (firstItem > prepared.size() ||
                itemCount > prepared.size() - firstItem) {
                return kXErrorInvalidParameter;
            }
            const uint64_t headerBytes64 = uint64_t(itemsPerEnumerate) * kDetailsBytes;
            const uint64_t tailBytes64 = (flags & 7u)
                ? uint64_t(itemCount) * kStringBytesPerItem
                : 0u;
            if (headerBytes64 + tailBytes64 > destinationBytes ||
                headerBytes64 + tailBytes64 > UINT32_MAX - destinationGuestAddress) {
                return kXErrorInsufficientBuffer;
            }
            const size_t outputBytes = static_cast<size_t>(headerBytes64 + tailBytes64);
            const RuntimeGuestWriteCompletion outputCompletion(
                destinationGuestAddress, static_cast<uint32_t>(outputBytes));
            std::memset(destination, 0, outputBytes);
            uint8_t* stringCursor = destination + static_cast<size_t>(headerBytes64);
            uint32_t guestStringCursor = destinationGuestAddress +
                                         static_cast<uint32_t>(headerBytes64);
            size_t stringBytesRemaining = static_cast<size_t>(tailBytes64);
            for (uint32_t i = 0; i < itemCount; ++i) {
                const auto& item = prepared[firstItem + i];
                uint8_t* details = destination + size_t(i) * kDetailsBytes;
                StoreBigEndian32(details + 0, item.details.id);
                uint32_t labelAddress{};
                uint32_t descriptionAddress{};
                uint32_t unachievedAddress{};
                if ((flags & 1u) &&
                    !AppendUtf16BigEndian(item.label, stringCursor,
                                          guestStringCursor, stringBytesRemaining,
                                          &labelAddress))
                    return kXErrorInsufficientBuffer;
                if ((flags & 2u) &&
                    !AppendUtf16BigEndian(item.description, stringCursor,
                                          guestStringCursor, stringBytesRemaining,
                                          &descriptionAddress))
                    return kXErrorInsufficientBuffer;
                if ((flags & 4u) &&
                    !AppendUtf16BigEndian(item.unachieved, stringCursor,
                                          guestStringCursor, stringBytesRemaining,
                                          &unachievedAddress))
                    return kXErrorInsufficientBuffer;
                StoreBigEndian32(details + 4, labelAddress);
                StoreBigEndian32(details + 8, descriptionAddress);
                StoreBigEndian32(details + 12, unachievedAddress);
                StoreBigEndian32(details + 16, item.details.imageId);
                StoreBigEndian32(details + 20, item.details.gamerscore);
                StoreBigEndian32(details + 24,
                                 static_cast<uint32_t>(item.unlockFileTime));
                StoreBigEndian32(details + 28,
                                 static_cast<uint32_t>(item.unlockFileTime >> 32));
                constexpr uint32_t kAchievedFlags = 0x00030000u;
                StoreBigEndian32(details + 32, item.details.flags |
                    (item.unlockFileTime ? kAchievedFlags : 0u));
            }
            if (itemsWritten) *itemsWritten = itemCount;
            return 0;
        };
        const auto enumerator = GetGuestObjects().CreateEnumerator(
            itemsPerEnumerate, itemSize, catalogItems, std::move(writer));
        handle = enumerator.handle;
        PPC_STORE_U32(bufferSizeAddress, static_cast<uint32_t>(bufferBytes64));
        PPC_STORE_U32(handleAddress, handle);
    }
    if (result) {
        if (bufferSizeAddress && !(bufferSizeAddress & 3u) &&
            bufferSizeAddress <= UINT32_MAX - 4u)
            PPC_STORE_U32(bufferSizeAddress, 0);
        if (handleAddress && !(handleAddress & 3u) &&
            handleAddress <= UINT32_MAX - 4u)
            PPC_STORE_U32(handleAddress, 0);
    }
    ctx.r3.u64 = result;
    std::cout << "IMPORT_CALL name=__imp__XamUserCreateAchievementEnumerator title=0x"
              << std::hex << titleId << " current_title=0x" << currentTitleId
              << " user=" << std::dec << userIndex << " xuid=0x" << std::hex << xuid
              << " flags=0x" << flags << " offset=" << std::dec << offset
              << " items_per_call=" << itemsPerEnumerate << " catalog_items="
              << catalogItems << " buffer_bytes=" << bufferBytes64 << " handle=0x"
              << std::hex << handle << " status=0x" << result << std::dec << '\n';
}
