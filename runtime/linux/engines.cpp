#include "engines.h"
#include "runtime_photo_bridge.h"
#include "display_config.h"
#include "library.h"
#include "runtime_guest_bulk_write.h"
#include "runtime_host_write_callbacks.h"
#include "runtime_memory.h"
#include "gpu_bridge.h"
#include "guest_dispatch.h"
#include "runtime_present_interval_experiment.h"
#include "video.h"
#include "xma_imports.h"
#include <rex/system/gpu_plugin.h>
#include <cstdio>
#include <optional>

namespace {
using namespace rex::system;
using Write = LinuxVideo::Set;
using Action = LinuxVideo::Complete;
using Create = void* (*)(uint32_t, const EmbeddedGpuCreateInfo*);
struct Pages {
    uint32_t first{};
    Pages() {
        if (!GetGuestMemoryAccounting().ReservePhysicalPages(
             LinuxXmaBridge::kBytes / GuestMemoryAccounting::kPageSize, 1, 0,
             GuestMemoryAccounting::kPhysicalPages - 1, 4, &first))
            throw std::runtime_error("No physical memory for XMA");
    }
    ~Pages() { GetGuestMemoryAccounting().ReleasePhysicalPages(first); }
};

std::filesystem::path engineDirectory, photoDirectory;
struct Hardware {
    const std::filesystem::path bin{engineDirectory};
    Library plugin{bin / "librexgpu-xenos.so"};
    LinuxVideo video;
    Pages pages;
    std::unique_ptr<void, Action> gpu{nullptr, plugin.get<Action>(kEmbeddedGpuDestroySymbol)};
    std::optional<LinuxGpuBridge> bridge;
    std::optional<LinuxXmaBridge> decoder;
    std::optional<LinuxXmaImports> xma;
    Action boundary = plugin.get<Action>("rex_gpu_embedded_frame_boundary");
    Action swap = plugin.get<Action>("rex_gpu_embedded_guest_swap");
    uint32_t (*closed)(void*) = plugin.get<uint32_t(*)(void*)>("rex_gpu_embedded_close_requested");
    using Menu = void(*)(void*,uint32_t);
    using View = uint32_t(*)(void*, float*, float*);
    using Query = uint32_t(*)(void*);
    using Input = uint32_t(*)(void*,uint32_t,uint64_t);
    Menu menu = plugin.get<Menu>("rex_gpu_embedded_set_menu_state");
    Action photo = plugin.get<Action>("rex_gpu_embedded_request_menu_photo");
    View view = plugin.get<View>("rex_gpu_embedded_photo_lens");
    Query photoActive = plugin.get<Query>("rex_gpu_embedded_photo_active");
    Input input = plugin.get<Input>("rex_gpu_embedded_photo_input");
    std::atomic<unsigned> frames{};
    explicit Hardware(uint8_t* base) {
        if (plugin.get<uint32_t(*)()>("rex_gpu_abi_version")() != kGpuPluginAbiVersion)
            throw std::runtime_error("Incompatible plugin");
        const auto configPath = bin / "pc.toml";
        auto config = linux_display::StartupConfig();
        if (auto sticks=std::getenv("ESTACADO_PHOTO_STICKS"); sticks && std::string_view(sticks)=="0")
            config += "input_photo_sticks = false\n";
        EmbeddedGpuCreateInfo info{};
        info.struct_size = sizeof(info);
        info.virtual_membase = base;
        info.physical_membase = base + 0xa0000000u;
        info.host_writes.begin = runtime_host_writes::Begin;
        info.host_writes.end = runtime_host_writes::End;
        info.interrupt_context = &video;
        info.interrupt_callback = LinuxVideo::Enqueue;
        info.backend = "vulkan";
        info.asset_root_utf8 = bin.c_str();
        info.title_id = 0x545407ee;
        info.config_path_utf8 = configPath.c_str();
        info.screenshot_root_utf8 = photoDirectory.empty()?nullptr:photoDirectory.c_str();
        info.config_present = 1;
        info.config_contents_utf8 = config.c_str();
        info.config_contents_size = config.size();
        gpu.reset(plugin.get<Create>(kEmbeddedGpuCreateSymbol)(kEmbeddedGpuAbiVersion, &info));
        if (!gpu) throw std::runtime_error("Vulkan initialization failed");
        bridge.emplace(gpu.get(), plugin.get<RuntimeMmioRead32>(kEmbeddedGpuReadMmioSymbol),
            plugin.get<Write>(kEmbeddedGpuWriteMmioSymbol),
            plugin.get<LinuxGpuBridge::Notify>(kEmbeddedGpuNotifyPhysicalWriteSymbol));
        video.Attach(gpu.get(), plugin.get<Write>(kEmbeddedGpuInitializeRingSymbol),
            plugin.get<Write>(kEmbeddedGpuEnableReadPointerWritebackSymbol),
            plugin.get<Write>(kEmbeddedGpuSetInterruptSymbol),
            plugin.get<Action>("rex_gpu_embedded_interrupt_completed"));
        LinuxXmaApi api{
            plugin.get<decltype(LinuxXmaApi::setup)>(kEmbeddedXmaSetupSymbol),
            plugin.get<decltype(LinuxXmaApi::shutdown)>(kEmbeddedXmaShutdownSymbol),
            plugin.get<decltype(LinuxXmaApi::allocate)>(kEmbeddedXmaAllocateSymbol),
            plugin.get<decltype(LinuxXmaApi::release)>(kEmbeddedXmaReleaseSymbol),
            plugin.get<RuntimeMmioRead32>(kEmbeddedXmaReadMmioSymbol),
            plugin.get<RuntimeMmioWrite32>(kEmbeddedXmaWriteMmioSymbol)};
        const auto array = 0xa0000000u + pages.first * GuestMemoryAccounting::kPageSize;
        RuntimeGeneratedMemset(base, base+array, 0, LinuxXmaBridge::kBytes, __FILE__, __LINE__);
        decoder.emplace(gpu.get(), api, array);
        xma.emplace(*decoder);
        std::fprintf(stderr, "LINUX_ENGINES Vulkan XMA=%08x\n", array);
    }
};
std::optional<Hardware> active;
LinuxSwapHook onSwap{};
std::atomic<uint32_t> identifier{}, clockGating{}, front{}, back{};
}

void LinuxSetPhotoDirectory(const std::filesystem::path& path) {
    if (active || !path.is_absolute()) throw std::invalid_argument("Invalid screenshot directory");
    photoDirectory=path;
}
void LinuxSetMenuState(uint32_t menu) {
    if (active) active->menu(active->gpu.get(),menu);
}
void RuntimeRequestMenuPhoto() noexcept {
    if (active) active->photo(active->gpu.get());
}
bool RuntimePhotoActive() noexcept {
    return active && active->photoActive(active->gpu.get());
}
bool RuntimePhotoView(float (&offset)[6], float& zoom) noexcept {
    return active && active->view(active->gpu.get(), offset, &zoom);
}
uint32_t LinuxPhotoInput(uint16_t buttons,uint64_t sticks) {
    return active ? active->input(active->gpu.get(),buttons,sticks) : 0u;
}

void LinuxSetEngineDirectory(const std::filesystem::path& bin) {
    if (active || !bin.is_absolute())
        throw std::invalid_argument("Expected an absolute graphics plugin directory before startup");
    engineDirectory = bin;
}

PPC_FUNC(__imp__VdInitializeEngines) {
    if (engineDirectory.empty()) throw std::runtime_error("Graphics plugin directory not configured");
    if (ctx.r4.u32 != 0x8286fd20 || ctx.r5.u32 || ctx.r6.u32 != 0x820556f0 ||
        ctx.r7.u32 != 0x82055b70 || ctx.r8.u32 != 32 || ctx.r9.u32 != 1)
        throw std::invalid_argument("Unsupported video initialization request");
    if (!active) active.emplace(base);
    ctx.r3.u64 = 1;
}
// Only the title's verified presentation creation and producer boundary
// need host pacing. Keep 30 FPS title timing unchanged in original mode.
void LinuxFrameEntry(PPCContext& ctx, uint8_t* base, uint32_t address) {
    if (address != kRuntimeFrameLimiterBoundary && address != 0x8286FD68u) return;
    if (!linux_display::StartupDisplay().fps) return;
    if (address == kRuntimeFrameLimiterBoundary) {
        if (active) active->boundary(active->gpu.get());
    } else if (darkness::experiments::IsTitlePresentationCreation(
            address, static_cast<uint32_t>(ctx.lr), ctx.r4.u32, ctx.r1.u32)) {
        const uint32_t slot = ctx.r4.u32 + 0x34u;
        const auto original = PPC_LOAD_U32(slot);
        const auto selected = darkness::experiments::ExperimentalImmediateInterval(true, original);
        if (selected != original) PPC_STORE_U32(slot, selected);
    }
}
void LinuxSetSwapHook(LinuxSwapHook hook) { onSwap = hook; }
void LinuxGuestSwap() {
    if (!active) return; // The isolated PM4 probe owns its own GPU.
    if (active->closed(active->gpu.get())) LinuxRequestExit();
    active->swap(active->gpu.get());
    const auto count = ++active->frames;
    if (onSwap) onSwap(count);
    if (count == 1 || count % 120 == 0) std::fprintf(stderr, "LINUX_SWAP %u\n", count);
}
PPC_FUNC(__imp__VdShutdownEngines) {
    // Stop workers first. Entry scope releases the decoder and GPU after joining.
    RequestGuestRuntimeStop();
}
void LinuxStopEngines() {
    active.reset();
    identifier = clockGating = front = back = 0;
}
PPC_FUNC(__imp__VdEnableDisableClockGating) {
    if (ctx.r3.u32 > 1) throw std::invalid_argument("Invalid clock gating setting");
    clockGating = ctx.r3.u32;
    ctx.r3.u64 = 0;
}
PPC_FUNC(__imp__VdSetSystemCommandBufferGpuIdentifierAddress) {
    identifier = ctx.r3.u32;
}
PPC_FUNC(__imp__VdCallGraphicsNotificationRoutines) {
    const auto ptr = ctx.r4.u32;
    if (ctx.r3.u32 != 1 || !ptr || (ptr & 3) || ptr > 0xffcffff8 ||
        IsRuntimeMmioAddress(ptr) || IsRuntimeMmioAddress(ptr+4))
        throw std::invalid_argument("Invalid display notification");
    front = PPC_LOAD_U32(ptr);
    back = PPC_LOAD_U32(ptr+4);
    ctx.r3.u64 = 0;
}
