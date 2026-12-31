#include "gpu_bridge.h"
#include "guest_memory.h"
#include <stdexcept>

namespace {
constexpr uint32_t kCursor = 0x7fc80714;
struct Device {
    uint32_t cursor{};
    uint32_t notifications{};
    uint32_t writes{};
    bool bad{};
};
uint32_t read(void* device, uint32_t address) {
    return address == kCursor ? static_cast<Device*>(device)->cursor : 0;
}
void write(void* device, uint32_t address, uint32_t value) {
    auto& state = *static_cast<Device*>(device);
    if (address == kCursor) {
        state.bad |= state.notifications != 1;
        state.cursor = value;
    }
    ++state.writes;
}
void notify(void* device, uint32_t first, uint32_t length) {
    auto& state = *static_cast<Device*>(device);
    state.bad |= first != 0x1000 || length != 0x2000 || state.cursor != 0;
    ++state.notifications;
}
}

int main() {
    LinuxGuestMemory memory;
    auto* base = memory.data();
    Device device{};
    {
        LinuxGpuBridge bridge(&device, read, write, notify);
        if (!IsRuntimeMmioAddress(kCursor)) return 1;
        RuntimeMmioStoreU32(base, 0xa0001000, 0x12345678);
        RuntimeMmioStoreU32(base, 0xc0001004, 0x87654321);
        RuntimeMmioStoreU32(base, 0xe0001000, 1);
        RuntimeMmioStoreU32(base, kCursor + 4, 7);
        if (device.notifications || device.writes != 1) return 2;
        if (RuntimeMmioLoadU32(base, 0xe0000000) != 0x12345678) return 3;
        RuntimeMmioStoreU32(base, kCursor, 3);
        if (RuntimeMmioLoadU32(base, kCursor) != 3 || device.bad) return 4;
        try {
            LinuxGpuBridge duplicate(&device, read, write, notify);
            return 5;
        } catch (const std::runtime_error&) {}
        RuntimeMmioStoreU32(base, kCursor, 4);
        if (device.notifications != 1 || device.writes != 3 || device.bad) return 6;
    }
    if (IsRuntimeMmioAddress(kCursor)) return 7;
    LinuxGpuBridge again(&device, read, write, notify);
    return RuntimeMmioLoadU32(base, kCursor) == 4 ? 0 : 8;
}
