#pragma once
#include <array>
#include <cstdint>
#include <mutex>

struct PPCContext;

// The producer is owned by the embedded GPU. Keep this object alive until
// the plugin has stopped and the guest threads have joined.
class LinuxVideo {
public:
    using Set = void (*)(void*, uint32_t, uint32_t);
    using Complete = void (*)(void*);
    void Attach(void* gpu, Set ring, Set writeback, Set interrupt, Complete complete);
    ~LinuxVideo();
    static void Enqueue(void*, uint32_t, uint32_t, uint32_t, uint32_t) noexcept;
    static void Deliver(PPCContext& ctx, uint8_t* base);
    static void Ring(uint32_t address, uint32_t exponent);
    static void Writeback(uint32_t address, uint32_t exponent);
    static void Register(uint32_t address, uint32_t data);
private:
    struct Event { uint32_t callback, source, cpu, data; };
    static LinuxVideo& Instance();
    std::array<Event, 1024> queue_{};
    std::mutex mutex_, execution_;
    unsigned head_{}, count_{};
    bool overflow_{};
    void* gpu_{};
    Set ring_{}, writeback_{}, interrupt_{};
    Complete complete_{};
};
