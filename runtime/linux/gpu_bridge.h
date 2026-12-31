#pragma once
#include "runtime_mmio.h"

// Install before starting guest threads. Stop the threads before destroying
// the bridge, and destroy the bridge before unloading the plugin.
class LinuxGpuBridge {
public:
    using Notify = void(*)(void*, uint32_t, uint32_t);
    LinuxGpuBridge(void* gpu, RuntimeMmioRead32 read, RuntimeMmioWrite32 write, Notify notify);
    ~LinuxGpuBridge();
    LinuxGpuBridge(const LinuxGpuBridge&) = delete;
    LinuxGpuBridge& operator=(const LinuxGpuBridge&) = delete;
    void Flush() noexcept;
private:
    void* gpu_;
    RuntimeMmioRead32 read_;
    RuntimeMmioWrite32 write_;
    Notify notify_;
};
