#pragma once
#include <atomic>
#include <cstdint>
namespace player_options {
inline bool skip_logos=false;
inline unsigned text_percent=100, caption_alpha=0;
inline std::atomic<bool> logo_screen{false};
inline void LogoScreen(uint32_t screen) {
    if (!skip_logos) return;
    static bool finished=false;
    if (screen==0x82077FB8 || screen==0x82079088) finished=true;
    logo_screen.store(!finished && screen==0x82078228,std::memory_order_relaxed);
}
}  // namespace player_options
