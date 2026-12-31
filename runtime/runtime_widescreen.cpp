// Widescreen (V406, experimental): see runtime_widescreen.h.
#include "runtime_widescreen.h"
#include "runtime_pc_settings.h"

#include "runtime_memory_access.h"
#include "runtime_video_mode.h"
#include "ppc_recomp_shared.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <regex>
#include <stdexcept>

extern "C" PPC_FUNC(__imp__sub_8223E268);

namespace {

// The title's 16:9 constant (scaler height, movie pixel aspect).
constexpr uint32_t kSixteenByNineConstant = 0x8209F124;
constexpr uint32_t kSixteenByNineBits = 0x3FE38E39;  // 1.7777778f
}  // namespace

RuntimeGuestDisplaySize RuntimeGuestDisplaySizeFromEnvironment() {
    RuntimeGuestDisplaySize size;
    // REX_GUEST_DISPLAY: the same, through the isolated test launcher.
    const char* text = std::getenv("DARKNESS_GUEST_DISPLAY");
    if (!text) text = std::getenv("REX_GUEST_DISPLAY");
    if (!text) return size;
    unsigned width = 0, height = 0;
    if (std::sscanf(text, "%ux%u", &width, &height) == 2 && width >= 640 && height >= 480 &&
        width <= 4096 && height <= 2048 && width % 16 == 0 && height % 16 == 0) {
        size.width = width;
        size.height = height;
    }
    return size;
}

void ConfigureRuntimeWidescreen(RuntimeGuestDisplaySize size) {
    darkness::guest_video_mode::ConfigureDisplaySize(size.width, size.height);
    std::fprintf(stderr, "RUNTIME_WIDESCREEN guest_display=%ux%u active=%u\n", size.width,
                 size.height, size.Widescreen() ? 1u : 0u);
    std::fflush(stderr);
}

std::string RuntimePcConfigWithGuestDisplaySize(const std::string& contents,
                                                RuntimeGuestDisplaySize size) {
    if (!size.Widescreen()) return contents;
    std::string adjusted = contents;
    // The internal-scale class boundary follows the wider mode (the title's
    // half-resolution post buffers stay native): the top-level
    // draw_resolution_scale_threshold line, when it holds the title value.
    static const std::regex kThreshold(R"((^|\n)draw_resolution_scale_threshold = (\d+)[ \t]*(\r?\n))");
    std::smatch match;
    if (std::regex_search(adjusted, match, kThreshold)) {
        const uint32_t configured = uint32_t(std::stoul(match[2].str()));
        const uint32_t threshold = RuntimeWidescreenScaleThreshold(size.width, configured);
        if (threshold != configured) {
            adjusted.replace(size_t(match.position(0)), size_t(match.length(0)),
                             match[1].str() + "draw_resolution_scale_threshold = " +
                                 std::to_string(threshold) + match[3].str());
            std::fprintf(stderr, "RUNTIME_WIDESCREEN scale_threshold %u -> %u\n", configured,
                         threshold);
            std::fflush(stderr);
        }
    }
    // Adapt the built-in bloom rules to the supported guest modes. Custom
    // rules stay exactly as supplied by the player.
    static const std::regex kRules(
        R"((^|\n)draw_resolution_scale_native_grid_rules = (["'])([^"'\n]*)\2[ \t]*(\r?\n))");
    if (std::regex_search(adjusted, match, kRules) && match[3].str() == kTitleNativeGridRules &&
        RuntimeWidescreenNativeGridRules(match[3].str(), size.width, size.height) != match[3].str()) {
        const std::string rules =
            RuntimeWidescreenNativeGridRules(match[3].str(), size.width, size.height);
        adjusted.replace(size_t(match.position(0)), size_t(match.length(0)),
                         match[1].str() + "draw_resolution_scale_native_grid_rules = " +
                             match[2].str() + rules + match[2].str() + match[4].str());
        std::fprintf(stderr, "RUNTIME_WIDESCREEN native_grid_rules 1280x720 -> %ux%u, 160x90 -> %ux%u\n",
                     size.width, size.height, size.width / 8, size.height / 8);
        std::fflush(stderr);
    }
    // Top-level keys must precede the first table.
    const std::string keys = "video_mode_width = " + std::to_string(size.width) +
                             "\nvideo_mode_height = " + std::to_string(size.height) + "\n";
    return keys + adjusted;
}

void ApplyRuntimeWidescreenImagePatches(uint8_t* base) {
    const uint32_t width = darkness::guest_video_mode::DisplayWidth();
    const uint32_t height = darkness::guest_video_mode::DisplayHeight();
    if (width == darkness::guest_video_mode::kDisplayWidth &&
        height == darkness::guest_video_mode::kDisplayHeight) {
        return;
    }
    const uint32_t found = PPC_LOAD_U32(kSixteenByNineConstant);
    if (found != kSixteenByNineBits) {
        std::fprintf(stderr, "RUNTIME_WIDESCREEN constant_mismatch found=0x%08X\n", found);
        std::fflush(stderr);
#if defined(__linux__)
        // Abort the opt-in diagnostic before creating inconsistent surfaces.
        throw std::runtime_error("Unexpected mode constant in native image");
#else
        return;
#endif
    }
    const float aspect = float(width) / float(height);
    uint32_t bits;
    std::memcpy(&bits, &aspect, sizeof(bits));
    PPC_STORE_U32(kSixteenByNineConstant, bits);
    std::fprintf(stderr, "RUNTIME_WIDESCREEN aspect_constant=%.6f\n", aspect);
    std::fflush(stderr);
}

// The title applies its chosen mode here (display object in r3): backbuffer
// and front buffers take the mode entry's width and height (+64/+68). The
// entry is [[[display+24]+24] + index*4], index at display+304.
PPC_FUNC(sub_8223E268) {
    const uint32_t width = darkness::guest_video_mode::DisplayWidth();
    const uint32_t height = darkness::guest_video_mode::DisplayHeight();
    const uint32_t display = ctx.r3.u32;
    if ((width != 1280 || height != 720) && display) {
        const uint32_t owner = PPC_LOAD_U32(display + 24);
        const uint32_t list = owner ? PPC_LOAD_U32(owner + 24) : 0;
        const uint32_t index = PPC_LOAD_U32(display + 304);
        const uint32_t mode = list && index < 64 ? PPC_LOAD_U32(list + index * 4) : 0;
        if (mode) {
            const uint32_t modeWidth = PPC_LOAD_U32(mode + 64);
            const uint32_t modeHeight = PPC_LOAD_U32(mode + 68);
            if (modeWidth == 1280 && (modeHeight == 720 || modeHeight == 704)) {
                PPC_STORE_U32(mode + 64, width);
                PPC_STORE_U32(mode + 68, height);
                std::fprintf(stderr, "RUNTIME_WIDESCREEN mode index=%u %ux%u -> %ux%u\n", index,
                             modeWidth, modeHeight, width, height);
                std::fflush(stderr);
            }
        }
    }
    __imp__sub_8223E268(ctx, base);
}

#if !defined(__linux__)
// The game draws a shadow and a foreground for each dialogue line.
// Scope adjustments to the paired subtitle call sites, never general UI text.
#include "runtime_player_options.h"
extern "C" PPC_FUNC(__imp__sub_821FB000);
extern "C" PPC_FUNC(__imp__sub_8234C7E0);
extern "C" PPC_FUNC(__imp__sub_82347838);

PPC_FUNC(sub_821FB000) {
    if ((ctx.lr == 0x8230D714 || ctx.lr == 0x8235F138 || ctx.lr == 0x8230DF18 || ctx.lr == 0x823A12C4) &&
        (ctx.r5.u32 == 14 || ctx.r5.u32 == 24)) {
        ctx.r5.u64 = (ctx.r5.u32 * player_options::text_percent + 50) / 100;
    }
    __imp__sub_821FB000(ctx,base);
}
PPC_FUNC(sub_8234C7E0) {
    const bool dialogue=ctx.lr==0x8230D96C && ctx.r9.u32==24576 && PPC_LOAD_U32(ctx.r1.u32+100)==490;
    const bool first=ctx.lr==0x8235F24C || ctx.lr==0x8230E32C ||
                     ctx.lr==0x8235DEC0 || ctx.lr==0x823A134C;
    const bool second=ctx.lr==0x8235F28C || ctx.lr==0x8230E36C ||
                      ctx.lr==0x8235DF08 || ctx.lr==0x823A1394;
    if (dialogue || ((first || second) && ctx.r9.u32==10240 && PPC_LOAD_U32(ctx.r1.u32+100)==520)) {
        const unsigned pct=player_options::text_percent;
        if (ctx.lr==0x8235DEC0 || ctx.lr==0x8235DF08)
            ctx.f3.f64 *= (pct/100.0);
        // Gameplay already positions its text based on the number of lines.
        // Leave additional room for taller glyphs. Cinematics use a fixed Y.
        ctx.f2.f64 -= dialogue ? (pct>=140 ? 26.0 : pct>100 ? 13.0 : 0.0)
                               : (pct>=140 ? 43.0 : pct>100 ? 22.0 : 0.0);
        unsigned alpha=player_options::caption_alpha;
        if (dialogue) alpha=alpha*(ctx.r10.u32>>24)/255;
        if ((first || dialogue) && alpha) {
            // Use the title's solid rectangle primitive with the existing
            // UI context and clip. Draw before both shadow and foreground.
            PPCContext box=ctx;
            box.r1.u64-=768;
            const uint32_t rect=box.r1.u32+144;
            auto put=[&](uint32_t at,float value) {
                uint32_t bits; std::memcpy(&bits,&value,sizeof(bits));
                PPC_STORE_U32(at,bits);
            };
            // The gameplay HUD is 480 units tall and spans the full display.
            // Its text clip is only for wrapping. A solid primitive clips at
            // that boundary even when the glyphs extend across the widescreen HUD.
            float right=594.f;
            if (dialogue) {
                const uint32_t clip=rect+32;
                std::memcpy(base+clip,base+ctx.r4.u32,24);
                const float width=480.f*darkness::guest_video_mode::DisplayWidth()/
                                  darkness::guest_video_mode::DisplayHeight();
                PPC_STORE_U32(clip+8,0);
                PPC_STORE_U32(clip+16,uint32_t(width));
                box.r4.u64=clip;
                right=width-30.f;
            }
            put(rect,dialogue?63.f:46.f);
            put(rect+4,float(ctx.f2.f64)-6.f);
            put(rect+8,right);
            put(rect+12,dialogue?454.f:float(ctx.f2.f64)+(pct>=140?98.f:pct>100?76.f:53.f));
            PPC_STORE_U32(rect+16,alpha<<24);
            box.r5.u64=rect;
            box.r6.u64=rect+16;
            box.r7.u64=0;
            // Use an independent, untextured material. The guest caches its
            // material at +240, so invalidating only the flags is insufficient.
            const uint32_t gui=box.r1.u32+224;
            std::memcpy(base+gui,base+ctx.r3.u32,352);
            box.r3.u64=gui;
            PPC_STORE_U32(gui+28,0);
            PPC_STORE_U32(gui+32,0);
            PPC_STORE_U16(gui+88,0);
            // Gameplay composites with a different blend state from cinematics.
            const auto mode=PPC_LOAD_U32(gui+172);
            PPC_STORE_U32(gui+172,dialogue ? (mode & ~2u) : (mode | 2u));
            PPC_STORE_U32(gui+240,0);
            PPC_STORE_U32(gui+260,1);
            PPC_STORE_U32(gui+264,1);
            __imp__sub_82347838(box,base);
        }
    }
    __imp__sub_8234C7E0(ctx,base);
}

#endif  // !defined(__linux__)
