#include "runtime_memory_access.h"
#include "runtime_function_trace.h"
#include "runtime_filesystem.h"
#include "runtime_modules.h"
#include "runtime_objects.h"
#include "runtime_xam.h"
#include "runtime_guest_bulk_write.h"
#include "runtime_threads.h"
#include "title.h"
#include "ppc_recomp_shared.h"
#include <iostream>
#include <iconv.h>
#include "runtime_guest_write_completion.h"
#include <atomic>
#include <cstring>

namespace {
std::u16string Utf8ToUtf16(const std::string& value) {
    if (value.empty()) return {};
    // One char16_t per source byte is a sufficient upper bound for UTF-8.
    std::u16string result(value.size(), u'\0');
    auto descriptor = iconv_open("UTF-16LE", "UTF-8");
    if (descriptor == (iconv_t)-1) throw std::runtime_error("UTF-16 converter unavailable");
    char* in = const_cast<char*>(value.data());
    char* out = reinterpret_cast<char*>(result.data());
    size_t input = value.size(), remaining = result.size() * sizeof(char16_t);
    const auto errors = iconv(descriptor, &in, &input, &out, &remaining);
    iconv_close(descriptor);
    if (errors || input || remaining % sizeof(char16_t))
        throw std::runtime_error("Invalid UTF-8 title metadata");
    result.resize(result.size() - remaining / sizeof(char16_t));
    return result;
}

constexpr uint32_t kXErrorNotFound = 0x00000490;
constexpr uint32_t kXErrorIoPending = 0x000003E5;
constexpr uint32_t kXErrorInvalidParameter = 0x00000057;
constexpr uint32_t kXErrorInsufficientBuffer = 0x0000007A;
constexpr uint32_t kXErrorNoSuchUser = 0x00000525;
constexpr uint32_t kXErrorFileNotFound = 0x00000002;
constexpr uint32_t kXErrorPathNotFound = 0x00000003;
constexpr uint32_t kXErrorAccessDenied = 0x00000005;
constexpr uint32_t kXErrorAlreadyExists = 0x000000B7;
constexpr uint32_t kXErrorDiskFull = 0x00000070;
constexpr uint32_t kXErrorDeviceNotConnected = 0x0000048F;
constexpr uint32_t kXErrorFunctionFailed = 0x0000065B;
void CompleteXamOverlappedImmediateEx(uint8_t* base, uint32_t overlapped,
                                      uint32_t result, uint32_t extendedError,
                                      uint32_t length) {
    constexpr uint32_t kOverlappedBytes = 28;
    if (!overlapped || (overlapped & 3u) ||
        overlapped > 0xffd00000u - kOverlappedBytes) {
        throw std::runtime_error("XAM overlapped has an invalid guest address");
    }
    const uint32_t threadHandle = CurrentGuestThreadHandle();
    if (!threadHandle) {
        throw std::runtime_error("XAM overlapped completion has no requesting guest thread");
    }
    const uint32_t eventHandle = PPC_LOAD_U32(overlapped + 0x0C);
    const uint32_t completionRoutine = PPC_LOAD_U32(overlapped + 0x10);
    PPC_STORE_U32(overlapped + 0x00, result);
    PPC_STORE_U32(overlapped + 0x04, length);
    PPC_STORE_U32(overlapped + 0x08, threadHandle);
    PPC_STORE_U32(overlapped + 0x18, extendedError);
    if (eventHandle && !GetGuestObjects().SetEvent(eventHandle, nullptr)) {
        throw std::runtime_error("XAM overlapped references an invalid event handle");
    }
    if (completionRoutine) {
        QueueGuestApc(completionRoutine, result, length, overlapped);
    }
    std::cout << "XAM_OVERLAPPED_COMPLETE address=0x" << std::hex << overlapped
              << " result=0x" << result << " length=0x"
              << length << " extended=0x" << extendedError
              << " thread_handle=0x" << threadHandle
              << " event=0x" << eventHandle << " routine=0x" << completionRoutine
              << std::dec << '\n';
}

void CompleteXamOverlappedImmediate(uint8_t* base, uint32_t overlapped,
                                    uint32_t result) {
    CompleteXamOverlappedImmediateEx(base, overlapped, result, result,
                                     result ? UINT32_MAX : 0);
}

uint32_t XamHresultFromWin32(uint32_t result) {
    if (static_cast<int32_t>(result) <= 0) return result;
    return 0x80070000u | (result & 0xFFFFu);
}

std::string ReadGuestCString(uint8_t* base, uint32_t address, uint32_t maximumBytes) {
    if (!address || !maximumBytes || address > 0xffd00000u - maximumBytes)
        throw std::runtime_error("invalid guest C string");
    std::string value;
    value.reserve(maximumBytes);
    for (uint32_t index = 0; index < maximumBytes; ++index) {
        const char character = static_cast<char>(PPC_LOAD_U8(address + index));
        if (!character) return value;
        value.push_back(character);
    }
    throw std::runtime_error("unterminated guest C string");
}
}

#include "runtime_content_imports.inl"
#include "runtime_achievement_imports.inl"
