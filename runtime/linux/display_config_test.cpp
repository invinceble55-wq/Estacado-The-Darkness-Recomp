#include "display_config.h"
#include <rex/graphics/vulkan/resolve_limits.h>
#include <rex/graphics/vulkan/transfer_samples.h>
#include <array>

namespace {
constexpr uint64_t MiB = 1ull << 20;
constexpr bool scale(rex::graphics::vulkan::ResolveLimits limits,
                     uint32_t x, uint32_t y, uint32_t expectedX, uint32_t expectedY) {
    limits.Clamp(512 * MiB, x, y);
    return x == expectedX && y == expectedY;
}
// llvmpipe cannot back the 4,608 MiB buffer, but can back 2,048 MiB exactly.
static_assert(scale({UINT32_MAX, 2048*MiB, 1536*MiB}, 3, 3, 2, 2));
static_assert(scale({UINT32_MAX, 2048*MiB-1, 1536*MiB}, 3, 3, 1, 1));
static_assert(scale({UINT32_MAX, 8192*MiB, 8192*MiB}, 3, 3, 2, 2));
static_assert(scale({8192*MiB, 2048*MiB, 4608*MiB}, 3, 3, 3, 3));
static_assert(scale({8192*MiB, 4608*MiB, 0}, 3, 3, 3, 3));
static_assert(scale({2048*MiB, 2048*MiB, 0}, 3, 2, 2, 2));
static_assert(scale({512*MiB, 512*MiB, 0}, 1, 1, 1, 1));
static_assert(scale({}, 4, 4, 4, 4));
} // namespace

int main() {
    using linux_display::MakeConfig;
    if (MakeConfig({}, {}, {}) != "pc_config_version = 1\nwindow_mode = \"windowed\"\n"
        "fullscreen = false\noutput_resolution = \"720p\"\nresolution_scale = 1\n") return 1;
    for (auto output : {"720p", "1280x800", "900p", "1080p", "1440p", "2160p", "2560x1080", "native"}) {
        for (auto scale : {"1", "2", "3"}) {
            const auto config = MakeConfig(output, scale, "borderless");
            const bool scaled = std::string_view(scale) != "1";
            if ((config.find(kTitleNativeGridRules) != std::string::npos) != scaled ||
                (config.find("draw_resolution_scale_threshold = 640\n") != std::string::npos) != scaled ||
                (config.find("native_resolve_region_tracking = true\n") != std::string::npos) != scaled)
                return 6;
            if (config.find("window_mode = \"borderless\"\nfullscreen = true\n") == std::string::npos ||
                config.find(std::string("output_resolution = \"") + output + "\"\nresolution_scale = "
                            + scale + "\n") == std::string::npos) return 2;
        }
    }
    for (auto bad : {"-1", "0", "4", "huge", "720p\"\nother = \"1", "1\n", "2.0", " 3"}) {
        try { MakeConfig(bad, {}, {}); return 3; } catch (const std::invalid_argument&) {}
        try { MakeConfig({}, bad, {}); return 4; } catch (const std::invalid_argument&) {}
        try { MakeConfig({}, {}, bad); return 5; } catch (const std::invalid_argument&) {}
    }
    for (const auto output : {std::string_view("1280x800"),std::string_view("2560x1080")}) {
        const bool wide = output == "2560x1080";
        const auto mode = linux_display::GuestMode(output, "1");
        if (mode.width!=(wide?1712:1280) || mode.height!=(wide?720:800)) return 7;
        for (auto scale : {"1","2","3"}) {
            const auto baseline = MakeConfig(output,scale,"windowed");
            if (baseline != MakeConfig(output,scale,"windowed","0")) return 8;
            const auto c = MakeConfig(output,scale,"windowed","1");
            if (c.find(wide?"video_mode_width = 1712\nvideo_mode_height = 720\n":
                            "video_mode_width = 1280\nvideo_mode_height = 800\n")==std::string::npos)
                return 9;
            const bool scaled = std::string_view(scale)!="1";
            for (auto expected : {wide?":1712:720:":":1280:800:",wide?":214:90:":":160:100:",
                                  ":324:18:",wide?"threshold = 880\n":"threshold = 640\n"}) {
                if ((c.find(expected)!=std::string::npos)!=scaled) return 10;
            }
            if (c.find(":1280:720:")!=std::string::npos || c.find(":160:90:")!=std::string::npos)
                return 11;
        }
    }
    for (auto bad : {"1 ","2","-1","1\n","true"}) {
        try { MakeConfig("1280x800","2","windowed",bad); return 12; }
        catch (const std::invalid_argument&) {}
    }
    for (auto bad : {"720p","native","3440x1440",""}) {
        try { MakeConfig(bad,"2","windowed","1"); return 13; }
        catch (const std::invalid_argument&) {}
    }
    if (linux_display::FpsCap("") || linux_display::FpsCap("original")) return 14;
    for (auto cap : {"20","30","40","45","60","90","120","240"}) {
        const auto cfg = MakeConfig({}, {}, {}, {}, cap);
        if (cfg.find(std::string("display_frame_rate = \"") + cap + "\"\n") == std::string::npos)
            return 15;
    }
    for (auto bad : {"19","0","040","-1","241","60\n","60\""," 90","40000000000","custom"}) {
        try { MakeConfig({}, {}, {}, {}, bad); return 16; }
        catch (const std::invalid_argument&) {}
    }
    using rex::graphics::vulkan::TransferSampleCounts;
    int calls=0;
    const auto query = [&](unsigned mask){ ++calls; return mask; };
    if (TransferSampleCounts(15,15,7,std::array{1u,0u},query)!=7 || calls) return 17;
    if (TransferSampleCounts(5,7,1,std::array{15u,5u},query)!=5 || calls!=2) return 18;
    if (TransferSampleCounts(7,7,1,std::array{7u,3u,7u},query)!=3) return 19;
    if (TransferSampleCounts(7,7,1,std::array{7u,0u},query)!=1) return 20;
    if (TransferSampleCounts(7,7,1,std::array<unsigned,0>{},query)!=1) return 21;
    if (TransferSampleCounts(7,1,7,std::array{7u},query)!=1) return 22;
    return 0;
}
