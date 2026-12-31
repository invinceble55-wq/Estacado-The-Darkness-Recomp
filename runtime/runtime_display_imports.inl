// Both hosts present the same console mode independently of rendering scale.
namespace {
// The local XEX imports both xboxkrnl.exe and xam.xex at exactly 0.0.5759.32.
// XamGetSystemVersion uses the packed dashboard version layout
// major[31:28], minor[27:24], build[23:8], qfe[7:0]. Xbox 360 software
// identifies this kernel generation as major 2, giving 2.0.5759.32.
constexpr uint32_t kXamSystemVersion = 0x20167F20;
constexpr uint32_t kVideoModeSize = 0x30;
constexpr uint32_t kDisplayInfoSize = 0x58;

void WriteVerifiedVideoMode(uint8_t* base, uint32_t output, const char* importName) {
    if (!output || output > UINT32_MAX - kVideoModeSize) {
        throw std::runtime_error(std::string(importName) +
                                 " reached an invalid guest video-mode buffer");
    }
    RuntimeGeneratedMemset(base, base + output, 0, kVideoModeSize, __FILE__, __LINE__);
    PPC_STORE_U32(output + 0x00, darkness::guest_video_mode::DisplayWidth());
    PPC_STORE_U32(output + 0x04, darkness::guest_video_mode::DisplayHeight());
    PPC_STORE_U32(output + 0x08, 0);    // IsInterlaced
    PPC_STORE_U32(output + 0x0C, 1);    // IsWidescreen
    PPC_STORE_U32(output + 0x10, 1);    // IsHighDefinition
    PPC_STORE_U32(output + 0x14,
                  darkness::guest_video_mode::kRefreshRateFloatBits);
    PPC_STORE_U32(output + 0x18, 1);    // NTSC
    PPC_STORE_U32(output + 0x1C, 0x4A);
    PPC_STORE_U32(output + 0x20, 1);
    // +0x24, +0x28, and +0x2C are reserved and remain zero.
}

void WriteVerifiedDisplayInfo(uint8_t* base, uint32_t output, const char* importName) {
    if (!output || output > UINT32_MAX - kDisplayInfoSize) {
        throw std::runtime_error(std::string(importName) +
                                 " reached an invalid guest display-info buffer");
    }
    RuntimeGeneratedMemset(base, base + output, 0, kDisplayInfoSize, __FILE__, __LINE__);
    PPC_STORE_U16(output + 0x00, darkness::guest_video_mode::DisplayWidth());
    PPC_STORE_U16(output + 0x02, darkness::guest_video_mode::DisplayHeight());
    // The source rectangle starts at (0, 0) and ends at the active mode.
    PPC_STORE_U32(output + 0x10, darkness::guest_video_mode::DisplayWidth());
    PPC_STORE_U32(output + 0x14, darkness::guest_video_mode::DisplayHeight());
    PPC_STORE_U32(output + 0x18, darkness::guest_video_mode::DisplayWidth());
    PPC_STORE_U32(output + 0x1C, darkness::guest_video_mode::DisplayHeight());
    PPC_STORE_U32(output + 0x20, 1);    // VerticalFilterType
    PPC_STORE_U32(output + 0x30, 1);    // HorizontalFilterType
    PPC_STORE_U16(output + 0x40, darkness::guest_video_mode::DisplayWidth() / 4);  // OverscanLeft
    PPC_STORE_U16(output + 0x42, darkness::guest_video_mode::DisplayHeight() / 4);  // OverscanTop
    PPC_STORE_U16(output + 0x44, darkness::guest_video_mode::DisplayWidth() / 4);  // OverscanRight
    PPC_STORE_U16(output + 0x46, darkness::guest_video_mode::DisplayHeight() / 4);  // OverscanBottom
    PPC_STORE_U16(output + 0x48, darkness::guest_video_mode::DisplayWidth());
    PPC_STORE_U16(output + 0x4A, darkness::guest_video_mode::DisplayHeight());
    PPC_STORE_U32(output + 0x4C,
                  darkness::guest_video_mode::kRefreshRateFloatBits);
    PPC_STORE_U32(output + 0x50, 0);    // DisplayInterlaced
    PPC_STORE_U16(output + 0x56, darkness::guest_video_mode::DisplayWidth());
}
}

// Return the minimum XAM/kernel version encoded by this title's own import
// descriptors. This is title-specific binary evidence, not the zero-valued
// placeholder used by the pinned reference runtimes.
PPC_FUNC(__imp__XamGetSystemVersion) {
#ifdef _WIN32
    RuntimeTraceImport("XamGetSystemVersion", ctx);
#endif
    ctx.r3.u64 = kXamSystemVersion;
#ifdef _WIN32
    std::cout << "IMPORT_CALL name=__imp__XamGetSystemVersion version=2.0.5759.32"
              << " packed=0x" << std::hex << kXamSystemVersion << std::dec << '\n';
#endif
}

// Xbox X_VIDEO_MODE is a 48-byte, big-endian structure. The title's three
// call sites consume width, height, widescreen state, and the IEEE-754 refresh
// rate at +0x14. Use the conservative Xbox 360 720p60 NTSC mode also returned
// by the verified VdQueryVideoMode reference contract.
PPC_FUNC(__imp__XGetVideoMode) {
    const uint32_t output = ctx.r3.u32;
#ifdef _WIN32
    RuntimeBeginGraphicsTrace(ctx);
    RuntimeTraceImport("XGetVideoMode", ctx);
#endif
    WriteVerifiedVideoMode(base, output, "XGetVideoMode");
#ifdef _WIN32
    uint64_t ordinal = 0;
    if (ShouldTraceHotPath(videoModeTraceCount, ordinal)) {
        std::cout << "IMPORT_CALL name=__imp__XGetVideoMode thread="
                  << CurrentGuestThreadId() << " lr=0x" << std::hex << ctx.lr
                  << " output=0x" << output << std::dec
                  << " width=1280 height=720 refresh=60 interlaced=0 widescreen=1 hd=1"
                     " standard=1 bytes=48 ordinal="
                  << ordinal << '\n';
    }
#endif
}

// VdQueryVideoMode exposes the same X_VIDEO_MODE contract through xboxkrnl.
// Keep one writer for XAM and Vd so their guest-visible mode cannot diverge.
PPC_FUNC(__imp__VdQueryVideoMode) {
#ifdef _WIN32
    RuntimeTraceImport("VdQueryVideoMode", ctx);
#endif
    const uint32_t output = ctx.r3.u32;
    WriteVerifiedVideoMode(base, output, "VdQueryVideoMode");
#ifdef _WIN32
    std::cout << "IMPORT_CALL name=__imp__VdQueryVideoMode thread="
              << CurrentGuestThreadId() << " lr=0x" << std::hex << ctx.lr
              << " output=0x" << output << std::dec
              << " width=1280 height=720 refresh=60 bytes=48\n";
#endif
}

// The kernel flags are derived from the active mode: bit 0 is widescreen,
// bit 1 is at least 1024 pixels wide, and bit 2 is at least 1920 pixels wide.
// The shared verified 1280x720 mode therefore reports bits 0 and 1.
PPC_FUNC(__imp__VdQueryVideoFlags) {
#ifdef _WIN32
    RuntimeTraceImport("VdQueryVideoFlags", ctx);
#endif
    constexpr uint32_t kVideoFlags = 0x3;
    ctx.r3.u64 = kVideoFlags;
#ifdef _WIN32
    std::cout << "IMPORT_CALL name=__imp__VdQueryVideoFlags thread="
              << CurrentGuestThreadId() << " lr=0x" << std::hex << ctx.lr
              << " flags=0x" << kVideoFlags << std::dec
              << " widescreen=1 width_ge_1024=1 width_ge_1920=0\n";
#endif
}

// The Xbox display-gamma contract returns a type through r3 and a floating-
// point exponent through r4. The pinned ReXGlue implementation identifies the
// configured HDTV mode as BT.709 (type 2) and writes float(2.22222233). Both
// title call sites consume these outputs while constructing real gamma ramps.
PPC_FUNC(__imp__VdGetCurrentDisplayGamma) {
#ifdef _WIN32
    RuntimeTraceImport("VdGetCurrentDisplayGamma", ctx);
#endif
    const uint32_t typeOutput = ctx.r3.u32;
    const uint32_t powerOutput = ctx.r4.u32;
    if (!typeOutput || typeOutput > UINT32_MAX - 4 ||
        !powerOutput || powerOutput > UINT32_MAX - 4)
        throw std::runtime_error("VdGetCurrentDisplayGamma reached an invalid output buffer");
    constexpr uint32_t kBt709GammaType = 2;
    constexpr uint32_t kBt709GammaPower = 0x400E38E4; // float(2.22222233)
    PPC_STORE_U32(typeOutput, kBt709GammaType);
    PPC_STORE_U32(powerOutput, kBt709GammaPower);
#ifdef _WIN32
    std::cout << "IMPORT_CALL name=__imp__VdGetCurrentDisplayGamma thread="
              << CurrentGuestThreadId() << " lr=0x" << std::hex << ctx.lr
              << " type_output=0x" << typeOutput << " power_output=0x" << powerOutput
              << " type=0x" << kBt709GammaType << " power_bits=0x" << kBt709GammaPower
              << std::dec << " power=2.22222233\n";
#endif
}

// X_DISPLAY_INFO is an 88-byte big-endian kernel structure. Keep it derived
// from the same verified video-mode writer used by XGetVideoMode and
// VdQueryVideoMode so the title cannot observe contradictory display state.
PPC_FUNC(__imp__VdGetCurrentDisplayInformation) {
#ifdef _WIN32
    RuntimeTraceImport("VdGetCurrentDisplayInformation", ctx);
#endif
    const uint32_t output = ctx.r3.u32;
    WriteVerifiedDisplayInfo(base, output, "VdGetCurrentDisplayInformation");
#ifdef _WIN32
    std::cout << "IMPORT_CALL name=__imp__VdGetCurrentDisplayInformation output=0x"
              << std::hex << output << std::dec
              << " width=1280 height=720 actual_width=1280 refresh=60 bytes=88\n";
#endif
}

// Xenia returns 6 (VGA). The title reads it only on its CRT fatal path
// (sub_828AA200) to choose how to show its error message.
PPC_FUNC(__imp__XGetAVPack) {
#ifdef _WIN32
    RuntimeTraceImport("XGetAVPack", ctx);
#endif
    ctx.r3.u64 = 6;
}

// The disc's game region: every region.
PPC_FUNC(__imp__XGetGameRegion) {
#ifdef _WIN32
    RuntimeTraceImport("XGetGameRegion", ctx);
#endif
    ctx.r3.u64 = 0xFFFF;
}
