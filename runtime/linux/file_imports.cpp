#include "runtime_memory_access.h"
#include "runtime_filesystem.h"
#include "runtime_objects.h"
#include "runtime_guest_write_completion.h"
#include <sstream>
#include "runtime_threads.h"
#include "ppc_recomp_shared.h"
#include <iostream>
#include <chrono>
#include <algorithm>
#include <cstring>
#include <vector>

namespace {
constexpr uint32_t kStatusSuccess = 0x00000000;
constexpr uint32_t kStatusInvalidParameter = 0xC000000D;
constexpr uint32_t kStatusBufferTooSmall = 0xC0000023;
constexpr uint32_t kStatusInvalidHandle = 0xC0000008;
constexpr uint32_t kStatusNotImplemented = 0xC0000002;
constexpr uint32_t kStatusAccessDenied = 0xC0000022;
constexpr uint32_t kStatusObjectNameNotFound = 0xC0000034;
constexpr uint32_t kStatusObjectNameCollision = 0xC0000035;
constexpr uint32_t kStatusInfoLengthMismatch = 0xC0000004;
constexpr uint32_t kStatusInvalidInfoClass = 0xC0000003;
constexpr uint32_t kStatusPending = 0x00000103;
constexpr uint32_t kFileSynchronousIoAlert = 0x00000010;
constexpr uint32_t kFileSynchronousIoNonAlert = 0x00000020;
constexpr bool kCompletedHotPathDiagnosticsEnabled = false;
}
#include "runtime_file_imports.inl"

namespace {
constexpr uint32_t kStatusNoSuchFile = 0xc000000f;
constexpr uint32_t kStatusNoMoreFiles = 0x80000006;
constexpr uint32_t kXErrorAccessDenied = 5;
bool HasXboxPathDevice(const std::string& path) {
    if (path.empty()) return false;
    // Xbox object-manager lookups do not implicitly bind a bare name such as
    // "Content" to the title volume. A DOS-device/symbolic-link prefix (D:,
    // cache:, xbmovie:, and so on), or an explicit NT object path, is required.
    if (path[0] == '\\' || path[0] == '/') return true;
    const size_t separator = path.find_first_of("\\/");
    const size_t colon = path.find(':');
    return colon != std::string::npos && colon != 0 &&
           (separator == std::string::npos || colon < separator);
}
bool FileRange(uint32_t addr, uint32_t bytes) {
    return addr && bytes && bytes <= 0xffd00000u && addr <= 0xffd00000u - bytes &&
           !IsRuntimeMmioAddress(addr) && !IsRuntimeMmioAddress(addr + bytes - 1);
}
bool ReadDescriptor(uint8_t* base, uint32_t addr, std::string& path) {
    if (!FileRange(addr, 8)) return false;
    uint32_t bytes = PPC_LOAD_U16(addr), buf = PPC_LOAD_U32(addr+4);
    if (!bytes) return true;
    if (bytes > 4096 || !FileRange(buf, bytes)) return false;
    path.assign(reinterpret_cast<const char*>(base+buf), bytes);
    return path.find('\0') == std::string::npos;
}
}

// Only the guest namespace changes. The VFS still resolves targets through
// the configured title and save mounts and never creates a host symlink.
PPC_FUNC(__imp__ObCreateSymbolicLink) {
    std::string path, target;
    if (!ReadDescriptor(base, ctx.r3.u32, path) || !ReadDescriptor(base, ctx.r4.u32, target)) {
        ctx.r3.u64 = kStatusInvalidParameter;
        return;
    }
    ctx.r3.u64 = GetGuestFileSystem().RegisterSymbolicLink(path, target) ? kStatusSuccess : 0xc0000001u;
}
PPC_FUNC(__imp__ObDeleteSymbolicLink) {
    std::string path;
    if (!ReadDescriptor(base, ctx.r3.u32, path)) {
        ctx.r3.u64 = kStatusInvalidParameter;
        return;
    }
    ctx.r3.u64 = GetGuestFileSystem().UnregisterSymbolicLink(path) ? kStatusSuccess : 0xc0000001u;
}

// A guest segment is a big-endian 32-bit pointer to a 4 KiB page. Snapshot
// and validate all pointers before advancing the cursor or writing any page.
// One filesystem read reserves a contiguous range even with concurrent readers.
PPC_FUNC(__imp__NtReadFileScatter) {
    constexpr uint32_t page = 4096;
    constexpr uint32_t noMemory = 0xc000009a; // STATUS_INSUFFICIENT_RESOURCES
    const uint32_t file = ctx.r3.u32, event = ctx.r4.u32, apc = ctx.r5.u32;
    const uint32_t context = ctx.r6.u32, io = ctx.r7.u32, list = ctx.r8.u32;
    const uint32_t length = ctx.r9.u32, pos = ctx.r10.u32;
    if (io && !FileRange(io, 8)) { ctx.r3.u64 = kStatusInvalidParameter; return; }
    auto finish = [&](uint32_t status, uint32_t count = 0) {
        if (io) {
            PPC_STORE_U32(io, status);
            PPC_STORE_U32(io + 4, count);
        }
        ctx.r3.u64 = status;
    };
    bool sync{};
    GuestObjectInfo info{};
    if (!GetGuestFileSystem().QueryOpenFileSynchronous(file, &sync) ||
        (event && (!GetGuestObjects().GetObjectInfo(event, &info) ||
                   info.type != GuestObjectType::Event))) return finish(kStatusInvalidHandle);
    const bool callback = HasFileCompletionRoutine(apc, context);
    if (!sync && !event && !callback) return finish(kStatusNotImplemented);
    const uint32_t pages = length / page + (length % page != 0);
    if ((pages && !FileRange(list, pages * 4)) || (pos && !FileRange(pos, 8)))
        return finish(kStatusInvalidParameter);
    const uint64_t offset = pos ? PPC_LOAD_U64(pos) : UINT64_MAX;
    const bool current = offset >= UINT64_MAX - 1;
    // Bound per-request host staging memory independently of guest input.
    if (length > 64u * 1024 * 1024) return finish(noMemory);
    std::vector<uint32_t> destination;
    std::vector<uint8_t> staging;
    try {
        destination.resize(pages);
        staging.resize(std::max(1u, length));
    } catch (const std::bad_alloc&) { return finish(noMemory); }
    for (uint32_t i = 0; i < pages; ++i) {
        destination[i] = PPC_LOAD_U32(list + i * 4);
        if (!FileRange(destination[i], std::min(page, length - i * page)))
            return finish(kStatusInvalidParameter);
    }
    uint32_t bytes{};
    if (!GetGuestFileSystem().Read(file, offset, staging.data(), length, &bytes, current))
        return finish(kStatusInvalidHandle);
    for (uint32_t i = 0; i < bytes; i += page) {
        const uint32_t addr = destination[i / page], count = std::min(page, bytes - i);
        const RuntimeGuestSourceWriteScope guard(addr, count);
        std::memcpy(base + addr, staging.data() + i, count);
        RuntimeNotifyGuestPhysicalWrite(addr, count, nullptr, 0);
    }
    finish(kStatusSuccess, bytes);
    if (event && !GetGuestObjects().SetEvent(event, nullptr)) {
        ctx.r3.u64 = kStatusInvalidHandle;
        return;
    }
    if (callback) QueueGuestApc(apc & ~1u, context, io, 0);
    if (!sync) ctx.r3.u64 = kStatusPending;
}

PPC_FUNC(__imp__NtQueryFullAttributesFile) {
    const uint32_t output = ctx.r4.u32;
    std::string path;
    if (!FileRange(ctx.r3.u32, 8) || !ReadDescriptor(base, PPC_LOAD_U32(ctx.r3.u32+4), path) ||
        !FileRange(output, 52)) { ctx.r3.u64 = kStatusInvalidParameter; return; }
    // Bare paths trigger the title's retry with its actual device prefix.
    if (!HasXboxPathDevice(path)) { ctx.r3.u64 = kStatusNoSuchFile; return; }
    GuestFileAttributes attributes{};
    if (!GetGuestFileSystem().QueryGamePath(path, &attributes)) {
        ctx.r3.u64 = kStatusObjectNameNotFound;
        return;
    }
    PPC_STORE_U64(output + 0, attributes.creationTime);
    PPC_STORE_U64(output + 8, attributes.lastAccessTime);
    PPC_STORE_U64(output + 16, attributes.lastWriteTime);
    PPC_STORE_U64(output + 24, attributes.changeTime);
    PPC_STORE_U64(output + 32, attributes.allocationSize);
    PPC_STORE_U64(output + 40, attributes.endOfFile);
    PPC_STORE_U32(output + 48, attributes.attributes);
    ctx.r3.u64 = kStatusSuccess;
}

PPC_FUNC(__imp__NtQueryDirectoryFile) {
    const auto handle = ctx.r3.u32, ioStatus = ctx.r7.u32;
    const auto output = ctx.r8.u32, outputSize = ctx.r9.u32;
    std::string pattern;
    if (!FileRange(output, outputSize) || outputSize < 72) {
        ctx.r3.u64 = kStatusInfoLengthMismatch;
        return;
    }
    if (!FileRange(ctx.r1.u32, 0x58) || (ioStatus && !FileRange(ioStatus, 8)) ||
        (ctx.r10.u32 && !ReadDescriptor(base, ctx.r10.u32, pattern))) {
        ctx.r3.u64 = kStatusInvalidParameter;
        return;
    }
    if (ctx.r4.u32 || ctx.r5.u32) { ctx.r3.u64 = kStatusNotImplemented; return; }
    GuestDirectoryEntry entry{};
    // NtQueryDirectoryFile has nine integer arguments. PowerPC passes the
    // ninth (RestartScan) in the caller's parameter area at r1 + 0x54; r11
    // contains the indirect import target at the dynamically reached calls.
    const bool restartScan = PPC_LOAD_U32(ctx.r1.u32 + 0x54u) != 0;
    const auto result = GetGuestFileSystem().QueryDirectory(handle, pattern, restartScan, &entry);
    uint32_t status = kStatusSuccess;
    if (result == GuestDirectoryQueryResult::InvalidHandle) status = kStatusInvalidHandle;
    if (result == GuestDirectoryQueryResult::NoSuchFile) status = kStatusNoSuchFile;
    if (result == GuestDirectoryQueryResult::NoMoreFiles) status = kStatusNoMoreFiles;
    if (result == GuestDirectoryQueryResult::Success && uint64_t(64) + entry.name.size() > outputSize)
        status = kStatusInfoLengthMismatch;

    if (result == GuestDirectoryQueryResult::Success && status == kStatusSuccess) {
        PPC_STORE_U32(output + 0, 0);
        PPC_STORE_U32(output + 4, entry.index);
        PPC_STORE_U64(output + 8, entry.attributes.creationTime);
        PPC_STORE_U64(output + 16, entry.attributes.lastAccessTime);
        PPC_STORE_U64(output + 24, entry.attributes.lastWriteTime);
        PPC_STORE_U64(output + 32, entry.attributes.changeTime);
        PPC_STORE_U64(output + 40, entry.attributes.endOfFile);
        PPC_STORE_U64(output + 48, entry.attributes.allocationSize);
        PPC_STORE_U32(output + 56, entry.attributes.attributes);
        PPC_STORE_U32(output + 60, static_cast<uint32_t>(entry.name.size()));
        if (!entry.name.empty()) {
            const RuntimeGuestWriteCompletion outputCompletion(uint64_t(output) + 64,
                static_cast<uint32_t>(entry.name.size()));
            std::memcpy(base + output + 64, entry.name.data(), entry.name.size());
        }
    }
    if (ioStatus) {
        PPC_STORE_U32(ioStatus, status);
        PPC_STORE_U32(ioStatus + 4, status == kStatusSuccess ? outputSize : 0);
    }
    ctx.r3.u64 = status;
}

PPC_FUNC(__imp__RtlNtStatusToDosError) {
    const uint32_t status = ctx.r3.u32;
    uint32_t result{};
    if (!status || (status & 0x20000000u)) {
        result = status;
    } else if ((status >> 16) == 0x8007u || (status >> 16) == 0xC001u) {
        result = status & 0xFFFFu;
    } else if (status == kStatusInvalidHandle) {
        result = 6; // ERROR_INVALID_HANDLE.
    } else if (status == kStatusAccessDenied) {
        // Pinned Xbox kernel error table entry for STATUS_ACCESS_DENIED.
        result = kXErrorAccessDenied;
    } else if (status == kStatusNoSuchFile ||
               status == 0xC0000034u || status == 0xD0000034u) {
        result = 2; // ERROR_FILE_NOT_FOUND.
    } else if (status == kStatusNoMoreFiles) {
        result = 18; // ERROR_NO_MORE_FILES.
    } else {
        std::ostringstream message;
        message << "RtlNtStatusToDosError reached unverified status=0x" << std::hex << status;
        throw std::runtime_error(message.str());
    }
    ctx.r3.u64 = result;
}
