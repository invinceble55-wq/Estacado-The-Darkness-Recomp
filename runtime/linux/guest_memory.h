#pragma once
#include "runtime_guest_layout.h"
#include <cerrno>
#include <system_error>
#include <sys/mman.h>
#include <unistd.h>

class LinuxGuestMemory {
    uint8_t* base_{};
    [[noreturn]] static void fail(const char* operation) {
        throw std::system_error(errno, std::generic_category(), operation);
    }
public:
    LinuxGuestMemory() {
        const int backing = memfd_create("estacado-guest", MFD_CLOEXEC);
        if (backing < 0) fail("memfd_create");
        try {
            if (ftruncate(backing, kGuestBackingSize)) fail("ftruncate");
            void* region = mmap(nullptr, kGuestAddressSpace, PROT_NONE,
                                MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            if (region == MAP_FAILED) fail("reserve guest address space");
            base_ = static_cast<uint8_t*>(region);
            RuntimeMapGuestViews([&](uint32_t address, uint64_t size, uint64_t offset) {
                // MAP_FIXED may only replace pages inside our own reservation.
                if (!size || size > kGuestAddressSpace - address ||
                    offset > kGuestBackingSize - size)
                    throw std::out_of_range("guest memory view");
                if (mmap(base_ + address, size, PROT_READ | PROT_WRITE,
                         MAP_SHARED | MAP_FIXED, backing, offset) == MAP_FAILED)
                    fail("map guest memory view");
            });
        } catch (...) {
            if (base_) munmap(base_, kGuestAddressSpace);
            close(backing);
            throw;
        }
        close(backing);
    }
    ~LinuxGuestMemory() { munmap(base_, kGuestAddressSpace); }
    LinuxGuestMemory(const LinuxGuestMemory&) = delete;
    LinuxGuestMemory& operator=(const LinuxGuestMemory&) = delete;
    uint8_t* data() const { return base_; }
};
