#pragma once
#include "runtime_pc_settings.h"
#include "runtime_widescreen_policy.h"
#include <cstdlib>
#include <charconv>
#include <stdexcept>
#include <string>
#include <string_view>

namespace linux_display {
// Fill is opt-in. Only the reviewed output sizes have matching guest
// display, native-grid and bloom policies. Never guess a desktop aspect.
inline RuntimeGuestDisplaySize GuestMode(std::string_view output, std::string_view fill) {
    if (fill.empty() || fill == "0") return {};
    if (fill == "1") {
        if (output == "1280x800") return RuntimeGuestDisplaySizeForOutput(1280,800);
        if (output == "2560x1080") return RuntimeGuestDisplaySizeForOutput(2560,1080);
    }
    throw std::invalid_argument("ESTACADO_FILL_SCREEN=1 requires 1280x800 or 2560x1080");
}
// Preserve title timing unless the player selects a hardware-friendly cap.
// Only validated digits are passed through to the configuration parser.
inline uint32_t FpsCap(std::string_view fps) {
    if (fps.empty() || fps == "original") return 0;
    uint32_t value = 0;
    const auto end = fps.data() + fps.size();
    auto parsed = std::from_chars(fps.data(), end, value);
    if (fps.front() == '0' || parsed.ec != std::errc{} || parsed.ptr != end ||
        value < 20 || value > 240)
        throw std::invalid_argument("ESTACADO_FPS must be original or a number from 20 to 240");
    return value;
}
// Build the plugin's startup snapshot only from known TOML tokens.
inline std::string MakeConfig(std::string_view output, std::string_view scale, std::string_view mode,
                              std::string_view fill = {}, std::string_view fps = {}) {
    const auto guest = GuestMode(output, fill);
    if (output.empty()) output = "720p";
    if (scale.empty()) scale = "1";
    if (mode.empty()) mode = "windowed";
    if (output != "720p" && output != "1280x800" && output != "900p" &&
        output != "1080p" && output != "1440p" && output != "2160p" &&
        output != "2560x1080" && output != "native")
        throw std::invalid_argument("ESTACADO_OUTPUT must be 720p, 1280x800, 900p, 1080p, "
                                    "1440p, 2160p, 2560x1080 or native");
    if (scale != "1" && scale != "2" && scale != "3")
        throw std::invalid_argument("ESTACADO_RENDER_SCALE must be 1, 2 or 3");
    if (mode != "windowed" && mode != "borderless")
        throw std::invalid_argument("ESTACADO_WINDOW_MODE must be windowed or borderless");

    std::string config = "pc_config_version = 1\nwindow_mode = \"";
    config += mode;
    config += mode == "borderless" ? "\"\nfullscreen = true\n" : "\"\nfullscreen = false\n";
    config += "output_resolution = \"";
    config += output;
    config += "\"\nresolution_scale = ";
    config += scale;
    config += "\n";
    if (auto cap = FpsCap(fps)) {
        config += "display_frame_rate = \"" + std::to_string(cap) + "\"\n";
    }
    if (guest.Widescreen()) {
        config += "video_mode_width = " + std::to_string(guest.width) + "\n";
        config += "video_mode_height = " + std::to_string(guest.height) + "\n";
    }
    // Match RuntimePcConfigWithTitleScaleRequirements. Keep the grading
    // tables and bloom taps on the guest grid at higher internal scales.
    if (scale != "1") {
        config += "draw_resolution_scale_threshold = " + std::to_string(
            RuntimeWidescreenScaleThreshold(guest.width, kTitleScaleThreshold)) + "\n";
        config += "draw_resolution_scale_native_grid_rules = \"";
        config += RuntimeWidescreenNativeGridRules(std::string(kTitleNativeGridRules), guest.width, guest.height);
        config += "\"\nnative_resolve_region_tracking = true\n";
    }
    return config;
}

struct DisplayConfig {
    RuntimeGuestDisplaySize guest;
    std::string config;
    uint32_t fps = 0;
};
inline const DisplayConfig& StartupDisplay() {
    auto value = [](const char* name) {
        const char* setting = std::getenv(name);
        return std::string_view(setting ? setting : "");
    };
    static const DisplayConfig startup = [&] {
        const auto output = value("ESTACADO_OUTPUT"), fill = value("ESTACADO_FILL_SCREEN");
        return DisplayConfig{GuestMode(output, fill),
            MakeConfig(output, value("ESTACADO_RENDER_SCALE"), value("ESTACADO_WINDOW_MODE"), fill,
                       value("ESTACADO_FPS")), FpsCap(value("ESTACADO_FPS"))};
    }();
    return startup;
}
inline const std::string& StartupConfig() {
    return StartupDisplay().config;
}
} // namespace linux_display
