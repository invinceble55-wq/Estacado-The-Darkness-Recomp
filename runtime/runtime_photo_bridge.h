#pragma once
#include <atomic>

void RuntimeRequestMenuPhoto() noexcept;
bool RuntimePhotoActive() noexcept;
bool RuntimePhotoSticks() noexcept;
bool RuntimePhotoView(float (&offset)[6], float& zoom) noexcept;
inline std::atomic<bool> g_runtimePhotoPaused{false};
inline bool RuntimePhotoPaused() noexcept {
    return g_runtimePhotoPaused.load(std::memory_order_acquire);
}
