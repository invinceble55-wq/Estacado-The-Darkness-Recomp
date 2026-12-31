// The Darkness requests the six standard controller/gameplay preferences
// immediately after selecting its local user. Preserve the dashboard ABI:
// the first call reports the exact required byte count and the second returns
// a header plus fixed-size X_USER_PROFILE_SETTING records. These values match
// the pinned ReXGlue profile defaults; no online identity or title data is
// fabricated.
PPC_FUNC(__imp__XamUserReadProfileSettings) {
    RuntimeTraceImport("XamUserReadProfileSettings", ctx);
    constexpr uint32_t kHeaderBytes = 8;
    constexpr uint32_t kSettingBytes = 40;
    constexpr uint8_t kProfileTypeInt32 = 1;

    const uint32_t titleId = ctx.r3.u32;
    const uint32_t userIndex = ctx.r4.u32;
    const uint32_t xuidCount = ctx.r5.u32;
    const uint32_t xuids = ctx.r6.u32;
    const uint32_t settingCount = ctx.r7.u32;
    const uint32_t settingIds = ctx.r8.u32;
    const uint32_t bufferSizeAddress = ctx.r9.u32;
    const uint32_t buffer = ctx.r10.u32;
    const uint32_t overlapped =
        (ctx.r1.u32 <= UINT32_MAX - 88u) ? PPC_LOAD_U32(ctx.r1.u32 + 84u) : 0;

    uint32_t result = 0;
    uint32_t requiredBytes = 0;
    std::vector<std::pair<uint32_t, int32_t>> settings;
    if (xuidCount || xuids || settingCount < 1 || settingCount > 32 ||
        !settingIds || (settingIds & 3u) ||
        settingIds > UINT32_MAX - settingCount * 4u ||
        !bufferSizeAddress || (bufferSizeAddress & 3u) ||
        bufferSizeAddress > UINT32_MAX - 4u) {
        result = kXErrorInvalidParameter;
    } else {
        requiredBytes = kHeaderBytes + settingCount * kSettingBytes;
        const uint32_t suppliedBytes = PPC_LOAD_U32(bufferSizeAddress);
        if (suppliedBytes && (!buffer || (buffer & 3u) ||
                              buffer > UINT32_MAX - requiredBytes)) {
            result = kXErrorInvalidParameter;
        } else if (!buffer || suppliedBytes < requiredBytes) {
            if (!suppliedBytes) PPC_STORE_U32(bufferSizeAddress, requiredBytes);
            result = kXErrorInsufficientBuffer;
        } else if (userIndex != 0) {
            result = kXErrorNoSuchUser;
        } else {
            settings.reserve(settingCount);
            for (uint32_t index = 0; index < settingCount; ++index) {
                const uint32_t settingId = PPC_LOAD_U32(settingIds + index * 4u);
                int32_t value = 0;
                if (!GetGuestXamState().GetProfileInt32Setting(settingId, &value)) {
                    result = kXErrorInvalidParameter;
                    break;
                }
                settings.emplace_back(settingId, value);
            }
        }
    }

    if (!result) {
        RuntimeGeneratedMemset(base, base + buffer, 0, requiredBytes, __FILE__, __LINE__);
        PPC_STORE_U32(buffer + 0, settingCount);
        PPC_STORE_U32(buffer + 4, buffer + kHeaderBytes);
        for (uint32_t index = 0; index < settingCount; ++index) {
            const uint32_t output = buffer + kHeaderBytes + index * kSettingBytes;
            PPC_STORE_U32(output + 0, 1); // set global profile value
            PPC_STORE_U32(output + 8, userIndex);
            PPC_STORE_U32(output + 16, settings[index].first);
            PPC_STORE_U8(output + 24, kProfileTypeInt32);
            PPC_STORE_U32(output + 32, static_cast<uint32_t>(settings[index].second));
        }
    }

    if (overlapped) {
        CompleteXamOverlappedImmediate(base, overlapped, result);
        ctx.r3.u64 = kXErrorIoPending;
    } else {
        ctx.r3.u64 = result;
    }
    std::cout << "IMPORT_CALL name=__imp__XamUserReadProfileSettings title=0x"
              << std::hex << titleId << " user=" << std::dec << userIndex
              << " settings=" << settingCount << " required=0x" << std::hex
              << requiredBytes << " buffer=0x" << buffer << " completion=0x"
              << result << " status=0x" << ctx.r3.u32 << std::dec << '\n';
}

// The reached title call requests 0x838000 bytes for user 0, content type 1,
// with no flags, and supplies both a device-id output and XAM_OVERLAPPED. The
// native runtime has exactly one real writable device rooted under its ignored
// runtime_data directory. Select it only after creating that backing directory
// and verifying host free space; this is not a dummy Xbox device or a
// success-only stub. Completion follows the pinned XAM overlapped contract.
PPC_FUNC(__imp__XamShowDeviceSelectorUI) {
    RuntimeTraceImport("XamShowDeviceSelectorUI", ctx);
    const uint32_t userIndex = ctx.r3.u32;
    const uint32_t contentType = ctx.r4.u32;
    const uint32_t contentFlags = ctx.r5.u32;
    const uint64_t totalRequested = ctx.r6.u64;
    const uint32_t deviceId = ctx.r7.u32;
    const uint32_t overlapped = ctx.r8.u32;

    uint32_t result = 0;
    if (userIndex != 0 || contentType != 1 || contentFlags != 0 ||
        !deviceId || (deviceId & 3u) || deviceId > UINT32_MAX - 4u) {
        result = kXErrorInvalidParameter;
    } else if (!EnsureGuestPortableContentDevice(totalRequested)) {
        result = kXErrorDiskFull;
    } else {
        PPC_STORE_U32(deviceId, kGuestPortableContentDeviceId);
    }

    if (overlapped) {
        CompleteXamOverlappedImmediate(base, overlapped, result);
        ctx.r3.u64 = kXErrorIoPending;
    } else {
        ctx.r3.u64 = result;
    }
    std::cout << "IMPORT_CALL name=__imp__XamShowDeviceSelectorUI user=" << userIndex
              << " content_type=0x" << std::hex << contentType
              << " content_flags=0x" << contentFlags
              << " requested=0x" << totalRequested << " device_output=0x" << deviceId
              << " selected=0x" << (result ? 0u : kGuestPortableContentDeviceId)
              << " overlapped=0x" << overlapped << " completion=0x" << result
              << " status=0x" << ctx.r3.u32 << std::dec << '\n';
}

// The post-Start save scan uses the standard seven-argument XAM content
// enumerator ABI. The portable content device currently contains no
// runtime-created saves, so this creates a real empty enumerator rather than
// fabricating an entry or returning success without a usable handle.
namespace {
// Test harness only (level-start runs, scripts/run-level-coverage.ps1): the
// game's developer -MAP start path runs before any controller is assigned, so
// its save-device calls carry user index 0xFFFFFFFF. With
// REX_TEST_UNSET_USER_AS_LOCAL=1 those calls use the local profile (slot 0).
// Unset in every ordinary launch, where this returns the index unchanged.
uint32_t ContentUserIndex(uint32_t userIndex) {
    static const bool enabled = [] {
        const char* value = std::getenv("REX_TEST_UNSET_USER_AS_LOCAL");
        return value && value[0] == '1';
    }();
    if (!enabled || userIndex != 0xFFFFFFFFu) return userIndex;
    static std::atomic<bool> logged{false};
    if (!logged.exchange(true)) std::cout << "TEST_HOOK unset_user_as_local=1\n";
    return 0;
}
}  // namespace

PPC_FUNC(__imp__XamContentCreateEnumerator) {
    RuntimeTraceImport("XamContentCreateEnumerator", ctx);
    constexpr uint32_t kXContentDataBytes = 0x134;
    const uint32_t userIndex = ContentUserIndex(ctx.r3.u32);
    const uint32_t deviceId = ctx.r4.u32;
    const uint32_t contentType = ctx.r5.u32;
    const uint32_t contentFlags = ctx.r6.u32;
    const uint32_t itemsPerEnumerate = ctx.r7.u32;
    const uint32_t bufferSizeAddress = ctx.r8.u32;
    const uint32_t handleAddress = ctx.r9.u32;
    uint32_t result = 0;
    uint32_t handle = 0;
    uint32_t catalogItems = 0;
    const uint64_t bufferBytes64 = uint64_t(kXContentDataBytes) * itemsPerEnumerate;
    if (userIndex != 0 || (deviceId != 0 && deviceId != kGuestPortableContentDeviceId) ||
        !itemsPerEnumerate || bufferBytes64 > UINT32_MAX || !handleAddress ||
        (handleAddress & 3u) || handleAddress > UINT32_MAX - 4u ||
        (bufferSizeAddress && ((bufferSizeAddress & 3u) ||
                               bufferSizeAddress > UINT32_MAX - 4u))) {
        result = kXErrorInvalidParameter;
    } else if (deviceId && !EnsureGuestPortableContentDevice(0)) {
        result = kXErrorNotFound;
    } else {
        std::vector<uint8_t> items;
        const uint32_t executionInfo = ExecutableExecutionInfoAddress();
        if (executionInfo && (deviceId == 0 || deviceId == kGuestPortableContentDeviceId)) {
            items = EnumerateGuestPortableContent(PPC_LOAD_U32(executionInfo + 0x0C),
                                                  contentType);
            catalogItems = static_cast<uint32_t>(items.size() / kGuestXContentDataBytes);
        }
        const auto enumerator = GetGuestObjects().CreateEnumerator(
            itemsPerEnumerate, kXContentDataBytes, std::move(items));
        handle = enumerator.handle;
        PPC_STORE_U32(handleAddress, handle);
    }
    if (bufferSizeAddress) {
        PPC_STORE_U32(bufferSizeAddress,
                      result ? 0u : static_cast<uint32_t>(bufferBytes64));
    }
    ctx.r3.u64 = result;
    std::cout << "IMPORT_CALL name=__imp__XamContentCreateEnumerator user=" << userIndex
              << " device=0x" << std::hex << deviceId << " content_type=0x" << contentType
              << " content_flags=0x" << contentFlags << " items=" << std::dec
              << itemsPerEnumerate << " catalog_items=" << catalogItems
              << " buffer_bytes=" << bufferBytes64 << " handle=0x"
              << std::hex << handle << " status=0x" << result << std::dec << '\n';
}

// The post-Start path creates the title's first real saved-game container and
// mounts it as "savedrive:". Persist the exact XCONTENT_DATA record for later
// enumeration, keep all writable data below runtime_data/content, and expose
// only that package through the explicit host mount. The extracted title tree
// remains read-only and no console XUID or signing identity is invented.
PPC_FUNC(__imp__XamContentCreateEx) {
    RuntimeTraceImport("XamContentCreateEx", ctx);
    const uint32_t userIndex = ContentUserIndex(ctx.r3.u32);
    const uint32_t rootNameAddress = ctx.r4.u32;
    const uint32_t contentDataAddress = ctx.r5.u32;
    const uint32_t flags = ctx.r6.u32;
    const uint32_t dispositionAddress = ctx.r7.u32;
    const uint32_t licenseMaskAddress = ctx.r8.u32;
    const uint32_t cacheSize = ctx.r9.u32;
    const uint64_t contentSize = ctx.r10.u64;
    const uint32_t overlapped =
        (ctx.r1.u32 <= UINT32_MAX - 88u) ? PPC_LOAD_U32(ctx.r1.u32 + 84u) : 0;

    uint32_t result = 0;
    uint32_t disposition = 0;
    std::string rootName;
    std::string fileName;
    std::filesystem::path packagePath;
    if (userIndex != 0 || !contentDataAddress ||
        contentDataAddress > UINT32_MAX - kGuestXContentDataBytes ||
        (dispositionAddress && ((dispositionAddress & 3u) ||
                                dispositionAddress > UINT32_MAX - 4u)) ||
        (licenseMaskAddress && ((licenseMaskAddress & 3u) ||
                                licenseMaskAddress > UINT32_MAX - 4u))) {
        result = kXErrorInvalidParameter;
    } else {
        rootName = ReadGuestCString(base, rootNameAddress, 64);
        const char* rawFileName = reinterpret_cast<const char*>(
            base + contentDataAddress + 0x108);
        const size_t fileNameBytes = strnlen(rawFileName, 42);
        fileName.assign(rawFileName, fileNameBytes);
        std::array<uint8_t, kGuestXContentDataBytes> contentData{};
        std::memcpy(contentData.data(), base + contentDataAddress, contentData.size());
        const uint32_t executionInfo = ExecutableExecutionInfoAddress();
        if (!executionInfo) {
            result = kXErrorInvalidParameter;
        } else {
            const auto operation = OpenGuestPortableContent(
                rootName, PPC_LOAD_U32(executionInfo + 0x0C),
                PPC_LOAD_U32(contentDataAddress + 4), fileName, contentData,
                flags & 0xFu, contentSize);
            disposition = operation.disposition;
            packagePath = operation.packagePath;
            switch (operation.result) {
            case GuestPortableContentResult::Success:
                result = 0;
                break;
            case GuestPortableContentResult::AlreadyExists:
                result = kXErrorAlreadyExists;
                break;
            case GuestPortableContentResult::FileNotFound:
                result = kXErrorFileNotFound;
                break;
            case GuestPortableContentResult::PathNotFound:
                result = kXErrorPathNotFound;
                break;
            case GuestPortableContentResult::AccessDenied:
                result = kXErrorAccessDenied;
                break;
            default:
                result = kXErrorInvalidParameter;
                break;
            }
        }
    }
    if (dispositionAddress) PPC_STORE_U32(dispositionAddress, disposition);
    if (licenseMaskAddress && !result) PPC_STORE_U32(licenseMaskAddress, 0);
    if (overlapped) {
        CompleteXamOverlappedImmediateEx(base, overlapped, result,
                                         XamHresultFromWin32(result), disposition);
        ctx.r3.u64 = kXErrorIoPending;
    } else {
        ctx.r3.u64 = result;
    }
    std::cout << "IMPORT_CALL name=__imp__XamContentCreateEx user=" << userIndex
              << " root=" << rootName << " device=0x" << std::hex
              << (contentDataAddress ? PPC_LOAD_U32(contentDataAddress) : 0u)
              << " content_type=0x"
              << (contentDataAddress ? PPC_LOAD_U32(contentDataAddress + 4) : 0u)
              << " file=" << fileName << " flags=0x" << flags << " cache=0x"
              << cacheSize << " content_size=0x" << contentSize << " disposition="
              << std::dec << disposition << " overlapped=0x" << std::hex << overlapped
              << " completion=0x" << result << " status=0x" << ctx.r3.u32
              << " package=" << packagePath.string() << std::dec << '\n';
}

// The title's 16-state content worker has a direct synchronous delete branch
// with the standard (user, XCONTENT_DATA*, XAM_OVERLAPPED*) ABI. Delete only
// the matching package and catalog header beneath the runtime-owned portable
// device. A mounted package remains open and is rejected, matching the pinned
// ReXGlue content-manager contract; the extracted title tree is never in scope.
PPC_FUNC(__imp__XamContentDelete) {
    RuntimeTraceImport("XamContentDelete", ctx);
    const uint32_t userIndex = ContentUserIndex(ctx.r3.u32);
    const uint32_t contentDataAddress = ctx.r4.u32;
    const uint32_t overlapped = ctx.r5.u32;
    uint32_t result = kXErrorInvalidParameter;
    std::string fileName;
    std::filesystem::path packagePath;
    if (userIndex == 0 && contentDataAddress &&
        contentDataAddress <= UINT32_MAX - kGuestXContentDataBytes) {
        std::array<uint8_t, kGuestXContentDataBytes> contentData{};
        std::memcpy(contentData.data(), base + contentDataAddress,
                    contentData.size());
        const char* rawFileName = reinterpret_cast<const char*>(
            base + contentDataAddress + 0x108);
        fileName.assign(rawFileName, strnlen(rawFileName, 42));
        const uint32_t executionInfo = ExecutableExecutionInfoAddress();
        if (executionInfo) {
            const auto operation = DeleteGuestPortableContent(
                PPC_LOAD_U32(executionInfo + 0x0C),
                PPC_LOAD_U32(contentDataAddress + 4), fileName, contentData);
            packagePath = operation.packagePath;
            switch (operation.result) {
            case GuestPortableContentResult::Success:
                result = 0;
                break;
            case GuestPortableContentResult::FileNotFound:
            case GuestPortableContentResult::PathNotFound:
                result = kXErrorFileNotFound;
                break;
            case GuestPortableContentResult::AccessDenied:
                result = kXErrorAccessDenied;
                break;
            default:
                result = kXErrorInvalidParameter;
                break;
            }
        }
    }
    if (overlapped) {
        CompleteXamOverlappedImmediate(base, overlapped, result);
        ctx.r3.u64 = kXErrorIoPending;
    } else {
        ctx.r3.u64 = result;
    }
    std::cout << "IMPORT_CALL name=__imp__XamContentDelete user=" << userIndex
              << " device=0x" << std::hex
              << (contentDataAddress ? PPC_LOAD_U32(contentDataAddress) : 0u)
              << " content_type=0x"
              << (contentDataAddress ? PPC_LOAD_U32(contentDataAddress + 4) : 0u)
              << " file=" << fileName << " overlapped=0x" << overlapped
              << " completion=0x" << result << " status=0x" << ctx.r3.u32
              << " package=" << packagePath.string() << std::dec << '\n';
}

// Closing a content root unmounts its package without deleting the portable
// directory or its catalog header. This is the exact paired operation reached
// after The Darkness creates DEFAULT; later boots must still enumerate and
// reopen that saved-game container.
PPC_FUNC(__imp__XamContentClose) {
    RuntimeTraceImport("XamContentClose", ctx);
    const uint32_t rootNameAddress = ctx.r3.u32;
    const uint32_t overlapped = ctx.r4.u32;
    const std::string rootName = ReadGuestCString(base, rootNameAddress, 64);
    const uint32_t result = CloseGuestPortableContent(rootName)
                                ? 0u
                                : kXErrorFileNotFound;
    if (overlapped) {
        CompleteXamOverlappedImmediate(base, overlapped, result);
        ctx.r3.u64 = kXErrorIoPending;
    } else {
        ctx.r3.u64 = result;
    }
    std::cout << "IMPORT_CALL name=__imp__XamContentClose root=" << rootName
              << " overlapped=0x" << std::hex << overlapped << " completion=0x"
              << result << " status=0x" << ctx.r3.u32 << std::dec << '\n';
}

// The title queries the selected storage device immediately after creating
// and closing its initial DEFAULT container. Device 1 is connected exactly
// when the runtime-owned portable content root is available. Match the pinned
// XAM synchronous and event-backed overlapped contracts; do not report a
// disconnected or unwritable host directory as a usable Xbox device.
PPC_FUNC(__imp__XamContentGetDeviceState) {
    RuntimeTraceImport("XamContentGetDeviceState", ctx);
    const uint32_t deviceId = ctx.r3.u32;
    const uint32_t overlapped = ctx.r4.u32;
    const bool connected = deviceId == kGuestPortableContentDeviceId &&
                           EnsureGuestPortableContentDevice(0);
    const uint32_t result = connected ? 0u : kXErrorDeviceNotConnected;
    if (overlapped) {
        if (connected) {
            CompleteXamOverlappedImmediate(base, overlapped, 0);
        } else {
            CompleteXamOverlappedImmediateEx(base, overlapped,
                                              kXErrorFunctionFailed,
                                              kXErrorDeviceNotConnected, 0);
        }
        ctx.r3.u64 = kXErrorIoPending;
    } else {
        ctx.r3.u64 = result;
    }
    std::cout << "IMPORT_CALL name=__imp__XamContentGetDeviceState device=0x"
              << std::hex << deviceId << " connected=" << (connected ? 1 : 0)
              << " overlapped=0x" << overlapped << " completion=0x" << result
              << " status=0x" << ctx.r3.u32 << std::dec << '\n';
}

PPC_FUNC(__imp__XamEnumerate) {
    RuntimeTraceImport("XamEnumerate", ctx);
    const uint32_t handle = ctx.r3.u32;
    const uint32_t flags = ctx.r4.u32;
    const uint32_t bufferAddress = ctx.r5.u32;
    const uint32_t bufferLength = ctx.r6.u32;
    const uint32_t itemsReturnedAddress = ctx.r7.u32;
    const uint32_t overlapped = ctx.r8.u32;
    uint32_t itemCount = 0;
    uint32_t result = kXErrorInvalidParameter;
    if (!flags && bufferAddress && bufferLength <= UINT32_MAX - bufferAddress &&
        (!itemsReturnedAddress || (!(itemsReturnedAddress & 3u) &&
         itemsReturnedAddress <= UINT32_MAX - 4u))) {
        result = GetGuestObjects().Enumerate(handle, bufferAddress,
                                             base + bufferAddress, bufferLength,
                                             &itemCount);
    }
    if (!overlapped) {
        if (itemsReturnedAddress) PPC_STORE_U32(itemsReturnedAddress, itemCount);
        ctx.r3.u64 = result;
    } else {
        CompleteXamOverlappedImmediateEx(base, overlapped, result,
                                         XamHresultFromWin32(result), itemCount);
        ctx.r3.u64 = kXErrorIoPending;
    }
    std::cout << "IMPORT_CALL name=__imp__XamEnumerate handle=0x" << std::hex << handle
              << " flags=0x" << flags << " buffer=0x" << bufferAddress << " length=0x"
              << bufferLength << " items=" << std::dec << itemCount << " overlapped=0x"
              << std::hex << overlapped << " completion=0x" << result << " status=0x"
              << ctx.r3.u32 << std::dec << '\n';
}
