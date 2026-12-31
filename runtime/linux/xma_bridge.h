#pragma once

#include "runtime_mmio.h"
#include <stdexcept>

struct LinuxXmaApi {
    uint32_t (*setup)(void*, uint32_t);
    void (*shutdown)(void*);
    uint32_t (*allocate)(void*);
    void (*release)(void*, uint32_t);
    RuntimeMmioRead32 read;
    RuntimeMmioWrite32 write;
};

// The guest owns the contiguous, 64-byte aligned array of decoder contexts.
// Stop guest threads before unregistering the hardware interface.
class LinuxXmaBridge {
public:
    static constexpr uint32_t kCount = 320;
    static constexpr uint32_t kBytes = kCount * 64;
    LinuxXmaBridge(void* gpu, LinuxXmaApi api, uint32_t array)
        : gpu_(gpu), api_(api), array_(array) {
        if (!gpu || !api.setup || !api.shutdown || !api.allocate || !api.release ||
            !api.read || !api.write || (array & 63) ||
            array < 0xa0000000u || array > 0xc0000000u - kBytes)
            throw std::invalid_argument("Invalid XMA configuration");
        if (!api_.setup(gpu_, array_)) throw std::runtime_error("XMA setup failed");
        try {
            if (!RegisterRuntimeMmioRange(0x7fea0000u, 0x7feaffffu, this,
                [](void* context, uint32_t address) {
                    auto& self = *static_cast<LinuxXmaBridge*>(context);
                    return self.api_.read(self.gpu_, address);
                },
                [](void* context, uint32_t address, uint32_t value) {
                    auto& self = *static_cast<LinuxXmaBridge*>(context);
                    self.api_.write(self.gpu_, address, value);
                })) throw std::runtime_error("XMA register range in use");
        } catch (...) {
            api_.shutdown(gpu_);
            throw;
        }
    }
    ~LinuxXmaBridge() {
        UnregisterRuntimeMmioContext(this);
        api_.shutdown(gpu_);
    }
    LinuxXmaBridge(const LinuxXmaBridge&) = delete;
    LinuxXmaBridge& operator=(const LinuxXmaBridge&) = delete;
    uint32_t Allocate() { return api_.allocate(gpu_); }
    void Release(uint32_t context) {
        if (context < array_ || context - array_ >= kBytes || (context & 63))
            throw std::invalid_argument("Invalid XMA context");
        api_.release(gpu_, context);
    }
private:
    void* gpu_;
    LinuxXmaApi api_;
    uint32_t array_;
};
