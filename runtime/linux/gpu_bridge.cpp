#include "gpu_bridge.h"
#include "guest_physical_write_tracker.h"
#include "runtime_guest_physical_range.h"
#include <stdexcept>

namespace {
GuestPhysicalWriteTracker dirty;
}

void RuntimeNotifyGuestPhysicalWrite(uint32_t address, uint32_t length,
                                     const char*, uint32_t) noexcept {
    uint32_t physical;
    if (RuntimeCanonicalGuestPhysicalRange(address, length, physical))
        dirty.Mark(physical, length);
}

LinuxGpuBridge::LinuxGpuBridge(void* gpu, RuntimeMmioRead32 read,
                               RuntimeMmioWrite32 write, Notify notify)
    : gpu_(gpu), read_(read), write_(write), notify_(notify) {
    if (!gpu || !read || !write || !notify) throw std::invalid_argument("Incomplete GPU interface");
    const auto load = [](void* context, uint32_t address) {
        auto& bridge = *static_cast<LinuxGpuBridge*>(context);
        return bridge.read_(bridge.gpu_, address);
    };
    const auto store = [](void* context, uint32_t address, uint32_t value) {
        auto& bridge = *static_cast<LinuxGpuBridge*>(context);
        // Publish RAM changes before the command processor sees the new cursor.
        if (address == 0x7fc80714u) bridge.Flush();
        bridge.write_(bridge.gpu_, address, value);
    };
    if (!RegisterRuntimeMmioRange(0x7fc80000u, 0x7fcfffffu, this, load, store))
        throw std::runtime_error("GPU MMIO range unavailable");
}

void LinuxGpuBridge::Flush() noexcept {
    dirty.Drain([this](uint32_t start, uint32_t length) { notify_(gpu_, start, length); });
}

LinuxGpuBridge::~LinuxGpuBridge() {
    UnregisterRuntimeMmioContext(this);
    Flush();
}
