#pragma once
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <string_view>
namespace player_options {
// Set once before creating the renderer or computing its cache identity.
inline const char* renderer="d3d12";
inline const char* SelectRenderer(std::string_view requested, bool available,
                                  std::string_view wineAdapter = {}) {
    if (!available) return "d3d12";
    // VKD3D-Proton can present black frames on Mesa's CPU renderer even
    // when D3D12 initialization succeeds. Never override an explicit API.
    constexpr std::string_view prefix = "llvmpipe (";
    const bool software = wineAdapter == "llvmpipe" ||
                          wineAdapter.substr(0, prefix.size()) == prefix;
    return requested == "vulkan" || (requested == "auto" && software) ? "vulkan" : "d3d12";
}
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
