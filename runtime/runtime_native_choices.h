#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

// Each page uses the retail CubeMenu text and buttons. A command indexes this
// allow-list, never a CVar, arbitrary config key or data from a menu script.
namespace pc_options {
struct Choice {
    std::string_view value, caption;
};
struct Option {
    std::string_view section, label, key;
    std::array<Choice, 7> choices;
};
constexpr std::array<Choice, 7> kBool{{{"false","OFF"},{"true","ON"}}};
constexpr std::array<Choice, 7> kToggle{{{"off","OFF"},{"on","ON"}}};
#ifdef __linux__
// These are the native Vulkan player's startup controls. Unsupported
// Windows-only options and the launcher overlay are deliberately absent.
constexpr std::string_view kSections[] = {"DISPLAY","CONTROLS"};
constexpr Option kOptions[] = {
    {"DISPLAY","RESOLUTION","ESTACADO_OUTPUT",{{{"720p","1280 X 720"},{"1280x800","1280 X 800"},{"1080p","1920 X 1080"},{"1440p","2560 X 1440"},{"2160p","3840 X 2160"},{"2560x1080","2560 X 1080"},{"native","DESKTOP"}}}},
    {"DISPLAY","WINDOW MODE","ESTACADO_WINDOW_MODE",{{{"windowed","WINDOWED"},{"borderless","BORDERLESS"}}}},
    {"DISPLAY","INTERNAL SCALE","ESTACADO_RENDER_SCALE",{{{"1","1X"},{"2","2X"},{"3","3X"}}}},
    {"DISPLAY","ASPECT RATIO","ESTACADO_FILL_SCREEN",{{{"0","ORIGINAL"},{"1","FILL SCREEN"}}}},
    {"DISPLAY","FRAME LIMIT","ESTACADO_FPS",{{{"original","ORIGINAL"},{"30","30"},{"40","40"},{"60","60"},{"90","90"},{"120","120"},{"144","144"}}}},
    {"CONTROLS","MOUSE LOOK","ESTACADO_MOUSE_LOOK",{{{"0","OFF"},{"1","ON"}}}},
    {"CONTROLS","PHOTO WITH L3 R3","ESTACADO_PHOTO_STICKS",{{{"1","ON"},{"0","OFF"}}}},
};
#else
constexpr std::string_view kSections[] = {
    "DISPLAY", "FRAME RATE", "GRAPHICS", "LIGHTING", "ACCESSIBILITY", "CONTROLS", "AUDIO"
};
constexpr Option kOptions[] = {
    {"DISPLAY","RESOLUTION","output_resolution",{{{"native","DESKTOP"},{"720p","1280 X 720"},{"1080p","1920 X 1080"},{"1440p","2560 X 1440"},{"4k","3840 X 2160"}}}},
    {"DISPLAY","WINDOW MODE","window_mode",{{{"auto","AUTO"},{"windowed","WINDOWED"},{"borderless","BORDERLESS"}}}},
    {"DISPLAY","ASPECT RATIO","display.widescreen",{{{"false","ORIGINAL"},{"true","FILL SCREEN"}}}},
    {"DISPLAY","RENDERER","graphics.renderer",{{{"auto","AUTO"},{"d3d12","DIRECTX 12"},{"vulkan","VULKAN"}}}},
    {"DISPLAY","VSYNC","display.present_mode",{{{"vsync","ON"},{"immediate","OFF"},{"vrr","VARIABLE"}}}},
    {"DISPLAY","FIELD OF VIEW","camera.field_of_view",{{{"65","65"},{"75","75"},{"86","86 ORIGINAL"},{"90","90"},{"100","100"},{"110","110"},{"120","120"}}}},
    {"FRAME RATE","FRAME LIMIT","display.frame_rate",{{{"original","30 ORIGINAL"},{"60","60"},{"120","120"},{"144","144"},{"refresh","REFRESH RATE"},{"half_refresh","HALF REFRESH"},{"uncapped","UNCAPPED"}}}},
    {"FRAME RATE","FRAME GENERATION","streamline.frame_generation",{{{"0","OFF"},{"1","DLSS 2X"},{"2","DLSS 3X"},{"3","DLSS 4X"}}}},
    {"FRAME RATE","LOW LATENCY","display.low_latency",kToggle},
    {"FRAME RATE","FRAME QUEUE","display.max_frame_latency",{{{"1","1"},{"2","2"},{"3","3"}}}},
    {"FRAME RATE","MENU FRAME RATE","display.menu_frame_rate",{{{"battery","30"},{"reduced","60"},{"full","MATCH GAME"}}}},
    {"GRAPHICS","INTERNAL SCALE","resolution_scale",{{{"0","AUTO"},{"1","1X  720P"},{"2","2X  1440P"},{"3","3X  4K"}}}},
    {"GRAPHICS","HD TEXTURES","graphics.auto_hd",{{{"off","ORIGINAL"},{"2x","AUTO HD 2X"},{"4x","AUTO HD 4X"},{"detail","4X DETAIL"}}}},
    {"GRAPHICS","UPSCALER","graphics.upscaler",{{{"off","OFF"},{"dlss","NVIDIA DLSS"},{"fsr","AMD FSR"},{"xess","INTEL XESS"}}}},
    {"GRAPHICS","UPSCALE QUALITY","graphics.upscale_mode",{{{"native","NATIVE AA"},{"quality","QUALITY"},{"balanced","BALANCED"},{"performance","PERFORMANCE"},{"ultra_performance","ULTRA PERF"}}}},
    {"GRAPHICS","ANTI ALIASING","swap_post_effect",{{{"none","OFF"},{"fxaa","FXAA"},{"fxaa_extreme","FXAA EXTREME"},{"smaa","SMAA"}}}},
    {"GRAPHICS","MULTISAMPLING","graphics.msaa_mode",{{{"auto","GAME"},{"2x","2X"},{"4x","4X"}}}},
    {"GRAPHICS","TEXTURE FILTER","anisotropic_override",{{{"-1","GAME"},{"0","OFF"},{"1","1X"},{"2","2X"},{"3","4X"},{"4","8X"},{"5","16X"}}}},
    {"GRAPHICS","MOTION BLUR","graphics.motion_blur",kBool},
    {"LIGHTING","RAY TRACED AO","graphics.ray_tracing",{{{"off","OFF"},{"low","LOW"},{"high","HIGH"}}}},
    {"LIGHTING","REFLECTIONS","graphics.reflections",kToggle},
    {"LIGHTING","PATH TRACING","graphics.path_tracing",{{{"off","OFF"},{"low","LOW"},{"high","HIGH"},{"full","FULL"}}}},
    {"LIGHTING","GLOW","graphics.glow_reconstruction",kToggle},
    {"ACCESSIBILITY","SUBTITLE SIZE","graphics.subtitle_size",{{{"original","ORIGINAL"},{"large","LARGE"},{"larger","EXTRA LARGE"}}}},
    {"ACCESSIBILITY","SUBTITLE SHADE","graphics.subtitle_background",{{{"off","OFF"},{"soft","SOFT"},{"dark","DARK"}}}},
    {"ACCESSIBILITY","BUTTON PROMPTS","input.button_prompts",{{{"auto","AUTO"},{"xbox","XBOX"},{"playstation","PLAYSTATION"},{"keyboard","KEYBOARD"}}}},
    {"ACCESSIBILITY","ACHIEVEMENT ALERTS","general.achievement_notifications",kBool},
    {"ACCESSIBILITY","SKIP LOGOS","display.skip_logos",kBool},
    {"CONTROLS","PAD SENSITIVITY","input.controller_sensitivity",{{{"low","LOW"},{"medium","MEDIUM"},{"high","HIGH"}}}},
    {"CONTROLS","INVERT PAD Y","input.controller_invert_y",kBool},
    {"CONTROLS","VIBRATION","input.vibration_scale",{{{"0","OFF"},{"0.2","20"},{"0.4","40"},{"0.6","60"},{"0.8","80"},{"1","100"}}}},
    {"CONTROLS","MOUSE SPEED","input.mouse_sensitivity",{{{"0.25","0.25X"},{"0.5","0.5X"},{"0.75","0.75X"},{"1","1X"},{"1.5","1.5X"},{"2","2X"},{"3","3X"}}}},
    {"CONTROLS","INVERT MOUSE Y","input.mouse_invert_y",kBool},
    {"CONTROLS","PHOTO MODE KEY","input.photo_key",{{{"F6","F6"},{"F2","F2"},{"F4","F4"},{"F5","F5"},{"F7","F7"},{"F8","F8"},{"off","OFF"}}}},
    {"CONTROLS","PHOTO WITH L3 R3","input.photo_sticks",kBool},
    {"AUDIO","MASTER VOLUME","audio.master_volume",{{{"0","MUTED"},{"0.2","20"},{"0.4","40"},{"0.6","60"},{"0.8","80"},{"0.9","90"},{"1","100"}}}},
    {"AUDIO","SURROUND","audio.surround",kBool},
};
#endif
constexpr char kCommand[] = "estacado_pc_settings";  // Full overlay, still accessible with F1.
constexpr char kPhoto[] = "estacado_photo";
constexpr char kSet[] = "est_set_";
constexpr char kValue[] = "ESTVALUE";
constexpr char kWhen[] = "ESTWHEN";
inline std::string OptionID(size_t i) { return std::to_string(i); }
inline std::string SelectCommand(size_t i, size_t j) {
    return kSet + OptionID(i) + "_" + std::to_string(j);
}
inline bool DecodeSelection(std::string_view s, size_t& i, size_t& j) {
    if (s.substr(0, sizeof(kSet) - 1) != kSet) return false;
    s.remove_prefix(sizeof(kSet) - 1);
    if (s.size() < 3 || s.size() > 4 || s[s.size()-2] != '_' || s.back() < '0' || s.back() > '6')
        return false;
    i = 0;
    for (size_t p = 0; p < s.size()-2; ++p) {
        if (s[p] < '0' || s[p] > '9') return false;
        i = 10*i + size_t(s[p] - '0');
    }
    j = size_t(s.back() - '0');
    return i < std::size(kOptions) && !kOptions[i].choices[j].value.empty();
}
}  // namespace pc_options
