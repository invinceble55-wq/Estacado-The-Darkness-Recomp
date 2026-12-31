// Shared guest file ABI. Both hosts can signal events and queue APCs.
static bool HasFileCompletionRoutine(uint32_t apc, uint32_t context) {
#ifdef _WIN32
    // Preserve the Windows host's existing callback policy.
    if (!context) return false;
#else
    // A context is opaque callback data. Zero is a valid value.
    (void)context;
#endif
    return (apc & ~1u) != 0;
}

// The first live use at 0x828A9CAC configures FSC selector 0 with 32
// elements. Public Xenia source records the two arguments as an unknown
// cache selector/count pair and returns STATUS_SUCCESS. Preserve the reached
// configuration for a future query path; no host cache is claimed here.
PPC_FUNC(__imp__FscSetCacheElementCount) {
    const uint32_t cache = ctx.r3.u32;
    const uint32_t count = ctx.r4.u32;
    GetGuestFileCacheConfiguration().SetElementCount(cache, count);
    ctx.r3.u64 = kStatusSuccess;
    std::cout << "IMPORT_CALL name=__imp__FscSetCacheElementCount cache=" << cache
              << " count=" << count << " status=0x0\n";
}

// Existing title files remain read-only. Explicit XAM portable-content mounts
// additionally implement the six NT create dispositions and may create or
// replace files beneath their isolated runtime_data package directory.
PPC_FUNC(__imp__NtCreateFile) {
    const uint32_t handleOut = ctx.r3.u32;
    const uint32_t desiredAccess = ctx.r4.u32;
    const uint32_t objectAttributes = ctx.r5.u32;
    const uint32_t ioStatus = ctx.r6.u32;
    const uint32_t root = objectAttributes ? PPC_LOAD_U32(objectAttributes) : 0;
    const uint32_t ansiString = objectAttributes ? PPC_LOAD_U32(objectAttributes + 4) : 0;
    const uint32_t attributes = objectAttributes ? PPC_LOAD_U32(objectAttributes + 8) : 0;
    // NtCreateFile's ninth integer argument is in the caller parameter area.
    // Keep it observable so the synchronous/asynchronous contract of the live
    // XDF handles can be classified from guest evidence before it is modeled.
    const uint32_t createOptions = PPC_LOAD_U32(ctx.r1.u32 + 0x54u);
    const uint32_t wrapperCaller = PPC_LOAD_U32(ctx.r1.u32 + 0xB8u);
    const uint16_t nameLength = ansiString ? PPC_LOAD_U16(ansiString) : 0;
    const uint32_t nameAddress = ansiString ? PPC_LOAD_U32(ansiString + 4) : 0;
    std::string path;
    if (nameAddress && nameLength <= 0x1000) {
        path.assign(reinterpret_cast<const char*>(base + nameAddress), nameLength);
    }
    const bool synchronous =
        (createOptions & (kFileSynchronousIoAlert | kFileSynchronousIoNonAlert)) != 0;
    constexpr uint32_t kGenericWrite = 0x40000000u;
    constexpr uint32_t kFileWriteData = 0x00000002u;
    constexpr uint32_t kFileAppendData = 0x00000004u;
    constexpr uint32_t kDelete = 0x00010000u;
    const bool writeRequested =
        (desiredAccess & (kGenericWrite | kFileWriteData | kFileAppendData)) != 0;
    const bool deleteRequested = (desiredAccess & kDelete) != 0;
    GuestFileOpenResult open{};
    if (GetGuestFileSystem().OpenRawCachePartition(path.data(), nameLength)) {
        open.status = GuestFileOpenStatus::Success;
    } else {
        open = GetGuestFileSystem().CreateOrOpenGameFile(
            path, synchronous, ctx.r10.u32, writeRequested, deleteRequested);
    }
    uint32_t status{};
    switch (open.status) {
    case GuestFileOpenStatus::Success: status = kStatusSuccess; break;
    case GuestFileOpenStatus::InvalidParameter: status = kStatusInvalidParameter; break;
    case GuestFileOpenStatus::NoSuchFile: status = kStatusObjectNameNotFound; break;
    case GuestFileOpenStatus::NameCollision: status = kStatusObjectNameCollision; break;
    case GuestFileOpenStatus::AccessDenied: status = kStatusAccessDenied; break;
    }
    const uint32_t handle = open.handle;
    if (handleOut) PPC_STORE_U32(handleOut, handle);
    if (ioStatus) {
        PPC_STORE_U32(ioStatus, status);
        PPC_STORE_U32(ioStatus + 4, status == kStatusSuccess ? open.information : 0);
    }
    ctx.r3.u64 = status;
    std::cout << "IMPORT_CALL name=__imp__NtCreateFile lr=0x" << std::hex << ctx.lr
              << " caller=0x" << wrapperCaller
              << " handle=0x" << handle << " access=0x" << desiredAccess
              << " root=0x" << root << " attrs=0x" << attributes
              << " share=0x" << ctx.r9.u32 << " disposition=0x" << ctx.r10.u32
              << " options=0x" << createOptions << " synchronous=" << std::dec << synchronous
              << std::hex
              << " path=" << path << " status=0x" << status << std::dec << '\n';
#ifdef _WIN32
    if (handle) RuntimeGraphicsObserveWorldFile(path);
    static std::atomic<bool> capturedGuiPrecacheOpen{};
    static std::atomic<bool> capturedTextFontMiss{};
    if (handle && path == "d:\\content\\xdf\\guiprecache.xdf" &&
        RuntimeMilestoneSnapshotsEnabled() &&
        !capturedGuiPrecacheOpen.exchange(true, std::memory_order_relaxed)) {
        RuntimeWriteCurrentThreadSnapshot("guiprecache-xdf-open");
    }
    if (!handle && path == "d:\\content\\fonts\\text.xfc" &&
        RuntimeMilestoneSnapshotsEnabled() &&
        !capturedTextFontMiss.exchange(true, std::memory_order_relaxed)) {
        RuntimeWriteCurrentThreadSnapshot("text-xfc-loose-open-miss");
    }
#endif
}

// Xbox NtOpenFile is the FileDisposition::kOpen form of NtCreateFile. The
// reached request opens the real extracted D:\\ExtraContent directory before
// querying its volume geometry, so accept only paths that exist beneath the
// configured game root and preserve missing-path failures.
PPC_FUNC(__imp__NtOpenFile) {
    const uint32_t handleOut = ctx.r3.u32;
    const uint32_t desiredAccess = ctx.r4.u32;
    const uint32_t objectAttributes = ctx.r5.u32;
    const uint32_t ioStatus = ctx.r6.u32;
    const uint32_t shareAccess = ctx.r7.u32;
    const uint32_t openOptions = ctx.r8.u32;
    const uint32_t root = objectAttributes ? PPC_LOAD_U32(objectAttributes) : 0;
    const uint32_t ansiString = objectAttributes ? PPC_LOAD_U32(objectAttributes + 4) : 0;
    const uint32_t attributes = objectAttributes ? PPC_LOAD_U32(objectAttributes + 8) : 0;
    const uint16_t nameLength = ansiString ? PPC_LOAD_U16(ansiString) : 0;
    const uint32_t nameAddress = ansiString ? PPC_LOAD_U32(ansiString + 4) : 0;
    std::string path;
    if (nameAddress && nameLength <= 0x1000)
        path.assign(reinterpret_cast<const char*>(base + nameAddress), nameLength);

    const bool synchronous =
        (openOptions & (kFileSynchronousIoAlert | kFileSynchronousIoNonAlert)) != 0;
    constexpr uint32_t kDelete = 0x00010000u;
    const bool deleteRequested = (desiredAccess & kDelete) != 0;
    uint32_t handle =
        GetGuestFileSystem().OpenGameFile(path, synchronous, deleteRequested);
    if (!handle) handle = GetGuestFileSystem().OpenGameDirectory(path);
    const uint32_t status = handle ? kStatusSuccess : 0xC0000034; // STATUS_OBJECT_NAME_NOT_FOUND.
    if (handleOut) PPC_STORE_U32(handleOut, handle);
    if (ioStatus) {
        PPC_STORE_U32(ioStatus, status);
        PPC_STORE_U32(ioStatus + 4, handle ? 1 : 0); // FILE_OPEN.
    }
    ctx.r3.u64 = status;
    if (!handle || kCompletedHotPathDiagnosticsEnabled) {
        std::cout << "IMPORT_CALL name=__imp__NtOpenFile lr=0x" << std::hex << ctx.lr
                  << " handle=0x" << handle << " access=0x" << desiredAccess
                  << " root=0x" << root << " attrs=0x" << attributes
                  << " share=0x" << shareAccess << " options=0x" << openOptions
                  << " synchronous=" << std::dec << synchronous << std::hex
                  << " path=" << path << " status=0x" << status << std::dec << '\n';
    }
}

// Read only handles previously opened for real, extracted game files. This
// intentionally does not make the raw cache partition or missing files appear
// readable.
PPC_FUNC(__imp__NtReadFile) {
    const uint32_t handle = ctx.r3.u32;
    const uint32_t event = ctx.r4.u32;
    const uint32_t apc = ctx.r5.u32;
    const uint32_t apcContext = ctx.r6.u32;
    const uint32_t ioStatus = ctx.r7.u32;
    const uint32_t buffer = ctx.r8.u32;
    const uint32_t byteCount = ctx.r9.u32;
    const uint32_t offsetPointer = ctx.r10.u32;
    uint32_t bytesRead{};
    const uint64_t offset = offsetPointer ? PPC_LOAD_U64(offsetPointer) : 0;
    bool synchronous{};
    const bool knownFile = GetGuestFileSystem().QueryOpenFileSynchronous(handle, &synchronous);
#ifndef _WIN32
    // Reject an invalid completion event before touching the file or cursor.
    GuestObjectInfo eventInfo{};
    const bool badEvent = event && (!GetGuestObjects().GetObjectInfo(event, &eventInfo) ||
                                    eventInfo.type != GuestObjectType::Event);
    if (knownFile && (badEvent || (!synchronous && !event && !HasFileCompletionRoutine(apc, apcContext)))) {
        ctx.r3.u64 = badEvent ? kStatusInvalidHandle : kStatusNotImplemented;
        if (ioStatus) {
            PPC_STORE_U32(ioStatus, ctx.r3.u32);
            PPC_STORE_U32(ioStatus + 4, 0);
        }
        return;
    }
#endif
#ifdef _WIN32
    const bool recordHitch = RuntimeHitchDiagnosticsEnabled();
    const auto readStart = recordHitch
        ? std::chrono::steady_clock::now()
        : std::chrono::steady_clock::time_point{};
#endif
    bool supported = false;
    if (knownFile && buffer) {
        const RuntimeGuestSourceWriteScope source_write(buffer, byteCount);
        supported = GetGuestFileSystem().Read(handle, offset, base + buffer,
                                              byteCount, &bytesRead, !offsetPointer);
        // Publish cache invalidation while the guarded payload is still held.
        if (supported && bytesRead) RuntimeNotifyGuestPhysicalWrite(buffer, bytesRead, nullptr, 0);
    }
#ifdef _WIN32
    const uint64_t readDurationUs = recordHitch
        ? static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
              std::chrono::steady_clock::now() - readStart).count())
        : 0;
#endif
    // File I/O writes through the host pointer rather than translated PPC
    // stores. Notify the shared GPU memory model before exposing completion so
    // resources previously cached from this physical range are invalidated.
    const uint32_t completionStatus = supported ? kStatusSuccess : kStatusInvalidHandle;
    const uint32_t returnStatus = supported && !synchronous ? kStatusPending : completionStatus;
    if (ioStatus) {
        PPC_STORE_U32(ioStatus, completionStatus);
        PPC_STORE_U32(ioStatus + 4, bytesRead);
    }
    if (supported && event && !GetGuestObjects().SetEvent(event, nullptr)) {
        ctx.r3.u64 = kStatusInvalidHandle;
        return;
    }
    if (supported && HasFileCompletionRoutine(apc, apcContext)) {
        // The low bit is retained by the title's I/O helper; the queued normal
        // APC routine is the aligned address, exactly as the local Xbox kernel
        // reference performs for immediate file completions.
        QueueGuestApc(apc & ~1u, apcContext, ioStatus, 0);
    }
    ctx.r3.u64 = returnStatus;
#ifdef _WIN32
    const uint64_t ordinal = ntReadTraceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    // Keep enough per-thread handle transition evidence to identify newly
    // opened streaming packages after the global startup trace becomes sparse.
    // This is observational only; the read and APC contracts above are
    // unchanged.
    static thread_local uint32_t tracedReadHandle = UINT32_MAX;
    const bool newReadHandle = handle != tracedReadHandle;
    if (newReadHandle) tracedReadHandle = handle;
    const bool traceRead = !supported || newReadHandle || ordinal <= 8 ||
                           (ordinal & 0xFFFu) == 0;
    const bool slowRead = recordHitch && supported && readDurationUs >= 75000;
    if (traceRead || slowRead) {
        std::string openPath;
        GetGuestFileSystem().QueryOpenFilePath(handle, &openPath);
        if (slowRead) {
            std::cout << "RUNTIME_IO_HITCH duration_us=" << readDurationUs
                      << " thread=" << CurrentGuestThreadId()
                      << " handle=0x" << std::hex << handle
                      << " buffer=0x" << buffer << " requested=0x" << byteCount
                      << " read=0x" << bytesRead << " offset=0x" << offset
                      << std::dec << " ordinal=" << ordinal
                      << " path=" << openPath << '\n';
        }
        if (traceRead) {
            std::cout << "IMPORT_CALL name=__imp__NtReadFile handle=0x" << std::hex << handle
                      << " event=0x" << event << " apc=0x" << apc
                      << " apc_context=0x" << apcContext << " iosb=0x" << ioStatus
                      << " buffer=0x" << buffer << " bytes=0x" << byteCount << " offset=0x"
                      << offset << " bytes_read=0x" << bytesRead
                      << " completion_status=0x" << completionStatus
                      << " return_status=0x" << returnStatus
                      << std::dec << " thread=" << CurrentGuestThreadId()
                      << " synchronous=" << synchronous << " new_handle=" << newReadHandle
                      << " ordinal=" << ordinal << " path=" << openPath << '\n';
        }
    }
#endif
}

// Writes are permitted only on handles opened for write beneath an explicit
// XAM portable-content mount. Completion follows the same immediate-backed,
// STATUS_PENDING-for-asynchronous contract as the pinned ReXGlue implementation.
PPC_FUNC(__imp__NtWriteFile) {
    const uint32_t handle = ctx.r3.u32;
    const uint32_t event = ctx.r4.u32;
    const uint32_t apc = ctx.r5.u32;
    const uint32_t apcContext = ctx.r6.u32;
    const uint32_t ioStatus = ctx.r7.u32;
    const uint32_t buffer = ctx.r8.u32;
    const uint32_t byteCount = ctx.r9.u32;
    const uint32_t offsetPointer = ctx.r10.u32;
    const uint64_t offset = offsetPointer ? PPC_LOAD_U64(offsetPointer) : 0;
    uint32_t bytesWritten{};
    bool synchronous{};
    const bool knownFile = GetGuestFileSystem().QueryOpenFileSynchronous(handle, &synchronous);
#ifndef _WIN32
    // Reject an invalid completion event before touching the file or cursor.
    GuestObjectInfo eventInfo{};
    const bool badEvent = event && (!GetGuestObjects().GetObjectInfo(event, &eventInfo) ||
                                    eventInfo.type != GuestObjectType::Event);
    if (knownFile && (badEvent || (!synchronous && !event && !HasFileCompletionRoutine(apc, apcContext)))) {
        ctx.r3.u64 = badEvent ? kStatusInvalidHandle : kStatusNotImplemented;
        if (ioStatus) {
            PPC_STORE_U32(ioStatus, ctx.r3.u32);
            PPC_STORE_U32(ioStatus + 4, 0);
        }
        return;
    }
#endif
    GuestFileWriteResult writeResult = GuestFileWriteResult::InvalidHandle;
    if (knownFile && (buffer || !byteCount)) {
        writeResult = GetGuestFileSystem().Write(
            handle, offset, buffer ? base + buffer : nullptr, byteCount, &bytesWritten,
            !offsetPointer);
    }
    uint32_t completionStatus = kStatusInvalidHandle;
    if (writeResult == GuestFileWriteResult::Success) completionStatus = kStatusSuccess;
    else if (writeResult == GuestFileWriteResult::AccessDenied)
        completionStatus = kStatusAccessDenied;
    const bool supported = completionStatus == kStatusSuccess;
    const uint32_t returnStatus = supported && !synchronous
        ? kStatusPending : completionStatus;
    if (ioStatus) {
        PPC_STORE_U32(ioStatus, completionStatus);
        PPC_STORE_U32(ioStatus + 4, supported ? bytesWritten : 0);
    }
    if (supported && event && !GetGuestObjects().SetEvent(event, nullptr)) {
        ctx.r3.u64 = kStatusInvalidHandle;
        return;
    }
    if (supported && HasFileCompletionRoutine(apc, apcContext))
        QueueGuestApc(apc & ~1u, apcContext, ioStatus, 0);
    ctx.r3.u64 = returnStatus;

#ifdef _WIN32
    const uint64_t ordinal = ntWriteTraceCount.fetch_add(1, std::memory_order_relaxed) + 1;
    if (!supported || ordinal <= 8 || (ordinal & 0xFFu) == 0) {
        std::string openPath;
        GetGuestFileSystem().QueryOpenFilePath(handle, &openPath);
        std::cout << "IMPORT_CALL name=__imp__NtWriteFile handle=0x" << std::hex << handle
                  << " event=0x" << event << " apc=0x" << apc
                  << " apc_context=0x" << apcContext << " iosb=0x" << ioStatus
                  << " buffer=0x" << buffer << " bytes=0x" << byteCount
                  << " offset=0x" << offset << " bytes_written=0x" << bytesWritten
                  << " completion_status=0x" << completionStatus
                  << " return_status=0x" << returnStatus << std::dec
                  << " thread=" << CurrentGuestThreadId()
                  << " synchronous=" << synchronous << " ordinal=" << ordinal
                  << " path=" << openPath << '\n';
    }
#endif
}

// The title has two static flush call sites, including the retained portable
// save path. NtFlushBuffersFile is synchronous: it validates the file handle,
// commits the authoritative host-backed file, and returns completion directly
// in both r3 and the required X_IO_STATUS_BLOCK. Information is always zero.
PPC_FUNC(__imp__NtFlushBuffersFile) {
    const uint32_t handle = ctx.r3.u32;
    const uint32_t ioStatus = ctx.r4.u32;
    uint32_t status = kStatusInvalidParameter;
    if (ioStatus && !(ioStatus & 3u) && ioStatus <= UINT32_MAX - 8u) {
        const GuestFileWriteResult flushResult = GetGuestFileSystem().Flush(handle);
        if (flushResult == GuestFileWriteResult::Success) status = kStatusSuccess;
        else if (flushResult == GuestFileWriteResult::InvalidHandle)
            status = kStatusInvalidHandle;
        else
            status = kStatusAccessDenied;
        PPC_STORE_U32(ioStatus, status);
        PPC_STORE_U32(ioStatus + 4, 0);
    }
    ctx.r3.u64 = status;
#ifdef _WIN32
    std::string openPath;
    GetGuestFileSystem().QueryOpenFilePath(handle, &openPath);
    std::cout << "IMPORT_CALL name=__imp__NtFlushBuffersFile handle=0x" << std::hex
              << handle << " iosb=0x" << ioStatus << " status=0x" << status
              << " lr=0x" << ctx.lr << std::dec << " thread=" << CurrentGuestThreadId()
              << " path=" << openPath << '\n';
#endif
}

// Probe 58b reaches the standard eight-byte FilePositionInformation contract
// after reopening the newly persisted profile synchronously. The immediately
// following title routine also applies FileEndOfFileInformation and
// FileAllocationInformation to that position. Probe 65 additionally reaches
// the one-byte FileDispositionInformation contract while loading Chapter1.
// Keep these operations on the same host-backed file object; length and
// delete-on-close operations are real portable-storage mutations.
PPC_FUNC(__imp__NtSetInformationFile) {
    const uint32_t handle = ctx.r3.u32;
    const uint32_t ioStatus = ctx.r4.u32;
    const uint32_t information = ctx.r5.u32;
    const uint32_t informationLength = ctx.r6.u32;
    const uint32_t informationClass = ctx.r7.u32;
    uint32_t status = kStatusSuccess;
    uint32_t completedLength{};
    uint64_t informationValue{};
    if (informationClass != 13 && informationClass != 14 &&
        informationClass != 19 && informationClass != 20) {
        status = kStatusInvalidInfoClass;
    } else if (informationLength < (informationClass == 13 ? 1u : 8u)) {
        status = kStatusInfoLengthMismatch;
    } else if (!information) {
        status = kStatusInvalidParameter;
    } else if (informationClass == 13) {
        informationValue = PPC_LOAD_U8(information) ? 1 : 0;
        const GuestFileWriteResult result = GetGuestFileSystem().SetOpenFileDisposition(
            handle, informationValue != 0);
        if (result == GuestFileWriteResult::InvalidHandle)
            status = kStatusInvalidHandle;
        else if (result == GuestFileWriteResult::AccessDenied)
            status = kStatusAccessDenied;
        // X_FILE_DISPOSITION_INFORMATION updates no caller output bytes.
    } else {
        informationValue = PPC_LOAD_U64(information);
        if (informationClass == 14) {
            if (!GetGuestFileSystem().SetOpenFilePosition(handle, informationValue))
                status = kStatusInvalidHandle;
            else
                completedLength = 8;
        } else {
            const GuestFileWriteResult result =
                GetGuestFileSystem().SetOpenFileLength(handle, informationValue);
            if (result == GuestFileWriteResult::InvalidHandle)
                status = kStatusInvalidHandle;
            else if (result == GuestFileWriteResult::AccessDenied)
                status = kStatusAccessDenied;
            else
                completedLength = 8;
        }
    }
    if (ioStatus) {
        PPC_STORE_U32(ioStatus, status);
        PPC_STORE_U32(ioStatus + 4, completedLength);
    }
    ctx.r3.u64 = status;
#ifdef _WIN32
    std::string openPath;
    GetGuestFileSystem().QueryOpenFilePath(handle, &openPath);
    std::cout << "IMPORT_CALL name=__imp__NtSetInformationFile handle=0x"
              << std::hex << handle << " iosb=0x" << ioStatus
              << " info=0x" << information << " length=0x" << informationLength
              << " class=0x" << informationClass << " value=0x" << informationValue
              << " completed=0x" << completedLength << " status=0x" << status
              << " lr=0x" << ctx.lr << std::dec
              << " thread=" << CurrentGuestThreadId() << " path=" << openPath << '\n';
#endif
}

// The first opened XDF asset asks for FileNetworkOpenInformation (class 0x22).
// Probe 59 then reaches FilePositionInformation (class 14) while finalizing the
// newly created portable profile. Return the live per-handle position; the
// guest immediately uses it as the file's EOF and allocation length.
PPC_FUNC(__imp__NtQueryInformationFile) {
    const uint32_t handle = ctx.r3.u32;
    const uint32_t ioStatus = ctx.r4.u32;
    const uint32_t output = ctx.r5.u32;
    const uint32_t outputSize = ctx.r6.u32;
    const uint32_t informationClass = ctx.r7.u32;
    uint32_t status = kStatusSuccess;
    uint32_t completedLength{};
    uint64_t reportedValue{};
    if (informationClass == 14) {
        if (!output || outputSize < 8) {
            status = kStatusInfoLengthMismatch;
        } else if (!GetGuestFileSystem().QueryOpenFilePosition(handle, &reportedValue)) {
            status = kStatusInvalidHandle;
        } else {
            PPC_STORE_U64(output, reportedValue);
            completedLength = 8;
        }
    } else if (informationClass == 0x22) {
        if (!output || outputSize < 56) {
            status = kStatusInfoLengthMismatch;
        } else {
            GuestFileAttributes attributes{};
            if (!GetGuestFileSystem().QueryOpenFile(handle, &attributes)) {
                status = kStatusInvalidHandle;
            } else {
                PPC_STORE_U64(output + 0, attributes.creationTime);
                PPC_STORE_U64(output + 8, attributes.lastAccessTime);
                PPC_STORE_U64(output + 16, attributes.lastWriteTime);
                PPC_STORE_U64(output + 24, attributes.changeTime);
                PPC_STORE_U64(output + 32, attributes.allocationSize);
                PPC_STORE_U64(output + 40, attributes.endOfFile);
                PPC_STORE_U32(output + 48, attributes.attributes);
                reportedValue = attributes.endOfFile;
                completedLength = 56;
            }
        }
    } else {
        status = kStatusInvalidInfoClass;
    }
    if (ioStatus) {
        PPC_STORE_U32(ioStatus, status);
        PPC_STORE_U32(ioStatus + 4, completedLength);
    }
    ctx.r3.u64 = status;
#ifdef _WIN32
    std::string openPath;
    GetGuestFileSystem().QueryOpenFilePath(handle, &openPath);
    std::cout << "IMPORT_CALL name=__imp__NtQueryInformationFile handle=0x" << std::hex << handle
              << " iosb=0x" << ioStatus << " output=0x" << output
              << " size=0x" << outputSize << " class=0x" << informationClass
              << " value=0x" << reportedValue << " completed=0x" << completedLength
              << " status=0x" << status << " lr=0x" << ctx.lr << std::dec
              << " thread=" << CurrentGuestThreadId() << " path=" << openPath << '\n';
#endif
}

// The live ExtraContent probe requests FileFsSizeInformation (class 3), whose
// 24-byte Xbox ABI is two allocation-unit counts followed by sectors per
// allocation unit and bytes per sector. Values are obtained from the host
// volume actually holding the extracted game root.
PPC_FUNC(__imp__NtQueryVolumeInformationFile) {
    const uint32_t handle = ctx.r3.u32;
    const uint32_t ioStatus = ctx.r4.u32;
    const uint32_t output = ctx.r5.u32;
    const uint32_t outputSize = ctx.r6.u32;
    const uint32_t informationClass = ctx.r7.u32;
    if (informationClass != 3) {
        ctx.r3.u64 = kStatusNotImplemented;
        return;
    }
    if (!output || outputSize < 24) {
        ctx.r3.u64 = kStatusBufferTooSmall;
        return;
    }
    GuestVolumeSizeInformation information{};
    if (!GetGuestFileSystem().QueryVolumeSize(handle, &information)) {
        ctx.r3.u64 = kStatusInvalidHandle;
        return;
    }
    PPC_STORE_U64(output + 0, information.totalAllocationUnits);
    PPC_STORE_U64(output + 8, information.availableAllocationUnits);
    PPC_STORE_U32(output + 16, information.sectorsPerAllocationUnit);
    PPC_STORE_U32(output + 20, information.bytesPerSector);
    if (ioStatus) {
        PPC_STORE_U32(ioStatus, kStatusSuccess);
        PPC_STORE_U32(ioStatus + 4, 24);
    }
    ctx.r3.u64 = kStatusSuccess;
    std::cout << "IMPORT_CALL name=__imp__NtQueryVolumeInformationFile handle=0x" << std::hex << handle
              << " class=0x3 clusters=0x" << information.totalAllocationUnits
              << " free=0x" << information.availableAllocationUnits
              << " sectors_per_unit=0x" << information.sectorsPerAllocationUnit
              << " bytes_per_sector=0x" << information.bytesPerSector << std::dec << '\n';
}
