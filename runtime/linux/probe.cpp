// Native loader and queue check. Requires no title image or display server.
#include "guest_memory.h"
#include "gpu_bridge.h"
#include "video.h"
#include "xma_bridge.h"
#include <array>
#include <rex/system/gpu_plugin.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>
#include "library.h"
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <chrono>
#include <mutex>
#include <thread>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace {
void check(VkResult result, const char* operation) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + " returned " + std::to_string(result));
}

bool checkGraphicsQueue(const Library& vk, VkPhysicalDevice gpu) {
    VkPhysicalDeviceProperties properties{};
    vk.get<PFN_vkGetPhysicalDeviceProperties>("vkGetPhysicalDeviceProperties")(gpu, &properties);
    auto families = vk.get<PFN_vkGetPhysicalDeviceQueueFamilyProperties>("vkGetPhysicalDeviceQueueFamilyProperties");
    uint32_t count = 0;
    families(gpu, &count, nullptr);
    std::vector<VkQueueFamilyProperties> info(count);
    families(gpu, &count, info.data());
    for (uint32_t i = 0; i < count; ++i) {
        if (!(info[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) || !info[i].queueCount) continue;
        float priority = 1.0f;
        VkDeviceQueueCreateInfo queue{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        queue.queueFamilyIndex = i;
        queue.queueCount = 1;
        queue.pQueuePriorities = &priority;
        VkDeviceCreateInfo device{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        device.queueCreateInfoCount = 1;
        device.pQueueCreateInfos = &queue;
        VkDevice handle{};
        auto destroy = vk.get<PFN_vkDestroyDevice>("vkDestroyDevice");
        auto get = vk.get<PFN_vkGetDeviceQueue>("vkGetDeviceQueue");
        auto submit = vk.get<PFN_vkQueueSubmit>("vkQueueSubmit");
        auto idle = vk.get<PFN_vkQueueWaitIdle>("vkQueueWaitIdle");
        if (vk.get<PFN_vkCreateDevice>("vkCreateDevice")(gpu, &device, nullptr, &handle) != VK_SUCCESS) continue;
        VkQueue graphics{};
        get(handle, i, 0, &graphics);
        VkSubmitInfo empty{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        bool ok = submit(graphics, 1, &empty, VK_NULL_HANDLE) == VK_SUCCESS && idle(graphics) == VK_SUCCESS;
        destroy(handle, nullptr);
        std::printf("VULKAN_DEVICE=%s software=%d queue_ok=%d\n", properties.deviceName,
                    properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU, ok);
        if (ok) return true;
    }
    return false;
}
}

int main(int argc, char** argv) try {
    // Keep the last completed stage in CTest output even on a process timeout.
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    const bool presentation = argc == 3 && std::string_view(argv[2]) == "--presentation";
    if (argc != 2 && !presentation) throw std::runtime_error("Usage: estacado-probe BIN [--presentation]");
    std::filesystem::path bin = std::filesystem::absolute(argv[1]);
    Library runtime(bin / "librexruntime.so");
    Library plugin(bin / "librexgpu-xenos.so");
    auto version = plugin.get<uint32_t(*)()>("rex_gpu_abi_version")();
    if (version != rex::system::kGpuPluginAbiVersion) throw std::runtime_error("Incompatible GPU plugin");
    for (auto symbol : {"rex_gpu_embedded_create", "rex_gpu_embedded_initialize_ring",
                        "rex_gpu_embedded_guest_swap", "rex_gpu_embedded_destroy"}) plugin.get(symbol);
    std::printf("GPU_ABI=%u\n", version);
    Library vk("libvulkan.so.1");
    auto enumerate = vk.get<PFN_vkEnumeratePhysicalDevices>("vkEnumeratePhysicalDevices");
    auto destroy = vk.get<PFN_vkDestroyInstance>("vkDestroyInstance");
    VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    VkInstance instance{};
    check(vk.get<PFN_vkCreateInstance>("vkCreateInstance")(&info, nullptr, &instance), "vkCreateInstance");
    bool passed = false;
    try {
        uint32_t count = 0;
        check(enumerate(instance, &count, nullptr), "vkEnumeratePhysicalDevices");
        std::vector<VkPhysicalDevice> devices(count);
        check(enumerate(instance, &count, devices.data()), "vkEnumeratePhysicalDevices");
        for (uint32_t i = 0; i < count; ++i) passed |= checkGraphicsQueue(vk, devices[i]);
    } catch (...) {
        destroy(instance, nullptr);
        throw;
    }
    destroy(instance, nullptr);
    if (!passed) throw std::runtime_error("No working Vulkan graphics queue");
    if (presentation) {
        using namespace rex::system;
        using Create = void* (*)(uint32_t, const EmbeddedGpuCreateInfo*);
        auto create = plugin.get<Create>(kEmbeddedGpuCreateSymbol);
        auto destroyGpu = plugin.get<void(*)(void*)>(kEmbeddedGpuDestroySymbol);
        using Write = void(*)(void*, uint32_t, uint32_t);
        auto init = plugin.get<Write>(kEmbeddedGpuInitializeRingSymbol);
        auto writeback = plugin.get<Write>(kEmbeddedGpuEnableReadPointerWritebackSymbol);
        auto write = plugin.get<Write>(kEmbeddedGpuWriteMmioSymbol);
        auto read = plugin.get<RuntimeMmioRead32>(kEmbeddedGpuReadMmioSymbol);
        auto notify = plugin.get<LinuxGpuBridge::Notify>(kEmbeddedGpuNotifyPhysicalWriteSymbol);
        LinuxGuestMemory guest;
        std::recursive_mutex memoryLock;
        const auto path = bin / "pc.toml";
        constexpr char config[] = "pc_config_version = 1\nwindow_mode = \"windowed\"\n"
                                  "fullscreen = false\noutput_resolution = \"720p\"\nresolution_scale = 1\n";
        EmbeddedGpuCreateInfo info{};
        info.struct_size = sizeof(info);
        info.virtual_membase = guest.data();
        info.physical_membase = guest.data() + 0xa0000000ull;
        info.host_writes.context = &memoryLock;
        info.host_writes.begin = [](void* lock, uint32_t, uint32_t) noexcept -> void* {
            static_cast<std::recursive_mutex*>(lock)->lock();
            return lock;
        };
        info.host_writes.end = [](void*, void* lock) noexcept {
            static_cast<std::recursive_mutex*>(lock)->unlock();
        };
#ifdef ESTACADO_TEST_GUEST_XMA
        LinuxVideo video;
        info.interrupt_context = &video;
        info.interrupt_callback = LinuxVideo::Enqueue;
#endif
        info.backend = "vulkan";
        info.asset_root_utf8 = bin.c_str();
        info.config_path_utf8 = path.c_str();
        info.config_present = 1;
        info.config_contents_utf8 = config;
        info.config_contents_size = sizeof(config) - 1;
        std::fflush(stdout);
        void* gpu = create(kEmbeddedGpuAbiVersion, &info);
        if (!gpu) throw std::runtime_error("Embedded Vulkan startup failed");
        std::unique_ptr<void, decltype(destroyGpu)> owner(gpu, destroyGpu);
        // Submit a guest swap when the guest ABI is available, otherwise one type-2 NOP.
        // Reading the big-endian cursor through another alias also checks the mapping.
        constexpr uint32_t ring = 0x100000, cursor = 0x110000;
        LinuxGpuBridge bridge(gpu, read, write, notify);
#ifdef ESTACADO_TEST_GUEST_XMA
        video.Attach(gpu, init, writeback, plugin.get<Write>(kEmbeddedGpuSetInterruptSymbol),
                     plugin.get<LinuxVideo::Complete>("rex_gpu_embedded_interrupt_completed"));
        extern void TestGuestVideo(uint8_t*, uint32_t, uint32_t);
        TestGuestVideo(guest.data(), ring, cursor);
        constexpr uint32_t words = 64;
#else
        init(gpu, ring, 9);
        writeback(gpu, cursor, 0);
        RuntimeMmioStoreU32(guest.data(), 0xa0000000u + ring, 0x80000000u);
        constexpr uint32_t words = 1;
#endif
        auto submit = [&](uint32_t count) {
            RuntimeMmioStoreU32(guest.data(), 0x7fc80714u, count);
            // The first submission can compile cold transfer pipelines, particularly
            // on a software renderer. Keep the warm swap on a shorter deadline.
            const auto start = std::chrono::steady_clock::now();
            const auto deadline = start + std::chrono::seconds(count == words ? 10 : 3);
            do {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                std::lock_guard lock(memoryLock);
                auto* position = reinterpret_cast<uint32_t*>(guest.data() + 0xc0000000ull + cursor);
                if (__builtin_bswap32(*position) == count) {
                    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start).count();
                    std::printf("Vulkan ring cursor verified at word %u (%lld ms)\n",
                                count, static_cast<long long>(ms));
                    return;
                }
            } while (std::chrono::steady_clock::now() < deadline);
            throw std::runtime_error("Command ring writeback timed out");
        };
        std::puts("Submitting first guest command buffer");
        submit(words);
#ifdef ESTACADO_TEST_X11_PIXELS
        extern void VerifyX11Scanout(bool);
        extern void ReverseGuestFrame(uint8_t*);
        VerifyX11Scanout(false);
        ReverseGuestFrame(guest.data());
        std::puts("Submitting reversed guest frame");
        submit(words * 2);
        VerifyX11Scanout(true);
#endif
        LinuxXmaApi api{
            plugin.get<decltype(LinuxXmaApi::setup)>(kEmbeddedXmaSetupSymbol),
            plugin.get<decltype(LinuxXmaApi::shutdown)>(kEmbeddedXmaShutdownSymbol),
            plugin.get<decltype(LinuxXmaApi::allocate)>(kEmbeddedXmaAllocateSymbol),
            plugin.get<decltype(LinuxXmaApi::release)>(kEmbeddedXmaReleaseSymbol),
            plugin.get<RuntimeMmioRead32>(kEmbeddedXmaReadMmioSymbol),
            plugin.get<RuntimeMmioWrite32>(kEmbeddedXmaWriteMmioSymbol)};
        constexpr uint32_t array = 0xa0200000;
        {
            LinuxXmaBridge xma(gpu, api, array);
            if (RuntimeMmioLoadU32(guest.data(), 0x7fea1800u) != __builtin_bswap32(0x200000u))
                throw std::runtime_error("XMA context array register mismatch");
#ifdef ESTACADO_TEST_GUEST_XMA
            extern void TestGuestXma(LinuxXmaBridge&, uint8_t*);
            TestGuestXma(xma, guest.data());
            std::puts("Translated XMA create and release imports passed");
#endif
            std::array<bool, LinuxXmaBridge::kCount> busy{};
            for (size_t i = 0; i < busy.size(); ++i) {
                const uint32_t offset = xma.Allocate() - array;
                if (offset >= LinuxXmaBridge::kBytes || offset % 64 || busy[offset / 64])
                    throw std::runtime_error("Invalid XMA allocation");
                busy[offset / 64] = true;
            }
            if (xma.Allocate()) throw std::runtime_error("XMA allocation exceeded capacity");
            xma.Release(array);
            if (xma.Allocate() != array) throw std::runtime_error("XMA context reuse failed");
            for (uint32_t i = 0; i < busy.size(); ++i) xma.Release(array + i * 64);
        }
        if (IsRuntimeMmioAddress(0x7fea1800u)) throw std::runtime_error("XMA registers still active");
        std::puts("XMA register, allocation, exhaustion, reuse and shutdown passed");
        // Private shutdown regression. Put a deliberately unsatisfied memory
        // wait after the verified swaps. Only the isolated probe owns this ring.
        if (const auto* test = std::getenv("ESTACADO_TEST_SHUTDOWN_WAIT")) {
            const std::string_view policy(test);
            if (policy != "yield" && policy != "sleep")
                throw std::invalid_argument("Expected yield or sleep shutdown test");
#ifdef ESTACADO_TEST_X11_PIXELS
            constexpr uint32_t begin = words * 2;
#else
            constexpr uint32_t begin = words;
#endif
            const uint32_t delay = policy == "yield" ? 0u : 256u;
            const uint32_t packet[] = {0xc0043c00u, 0x10u, cursor, 0, ~0u, delay};
            for (uint32_t i = 0; i < 6; ++i)
                RuntimeMmioStoreU32(guest.data(), 0xa0000000u + ring + 4*(begin+i), packet[i]);
            RuntimeMmioStoreU32(guest.data(), 0x7fc80714u, begin+6);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::lock_guard lock(memoryLock);
            const auto* pos = reinterpret_cast<const uint32_t*>(guest.data() + 0xc0000000ull + cursor);
            if (__builtin_bswap32(*pos) != begin)
                throw std::runtime_error("Unmatched wait advanced the command ring");
            std::printf("Shutdown probe held at word %u delay %u\n", begin, delay);
        }
    }
    return 0;
} catch (const std::exception& error) {
    std::fprintf(stderr, "Linux probe failed: %s\n", error.what());
    return 1;
}
