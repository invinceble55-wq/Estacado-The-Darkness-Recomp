// Headless direct-load regression. Run on either Vulkan hardware or Lavapipe.
// No title or game files are used. Compare the production kernels to an
// independent CPU model of the rectangular guest resolve layout.
#define VOLK_IMPLEMENTATION
#include <volk.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include <graphics/shaders/vulkan_spirv/texture_load_direct24_cs.h>
#include <graphics/shaders/vulkan_spirv/texture_load_direct32_cs.h>
#include <graphics/shaders/vulkan_spirv/texture_load_direct64_cs.h>

#define VK_OK(x)                                         \
  do {                                                   \
    auto code = (x);                                     \
    if (code != VK_SUCCESS)                              \
      throw std::runtime_error(std::string(#x) + " = " + \
                               std::to_string(code));    \
  } while (0)

static uint32_t address(uint32_t x, uint32_t y, uint32_t b, uint32_t sx,
                        uint32_t sy) {
  const uint32_t width = b == 3 ? 4 : 16;
  const uint32_t gx = x / width / sx * width, gy = y / 2 / sy * 2;
  const uint32_t macro = ((gy / 32) * 4 + gx / 32) * 64;
  const uint32_t inner = (gy / 2 % 8) * 8 + gx % 8;
  const uint32_t raw = (macro + inner) << b;
  const uint32_t pipe = (gx / 8 % 4) ^ (gy / 8 % 2 * 2);
  const uint32_t tile = (raw & 15) | ((raw & 16) << 1) | (pipe << 6) |
                        ((raw & 224) << 3) | ((gy & 16) << 7) |
                        ((raw >> 8) << 12);
  const uint32_t slot = (x / width % sx) * sy + y / 2 % sy;
  return tile * sx * sy + (((slot * 2 + y % 2) * width + x % width) << b);
}

struct Unsupported {};
struct Test {
  VkInstance instance{};
  VkPhysicalDevice gpu{};
  VkDevice device{};
  VkQueue queue{};
  VkDescriptorSetLayout setLayouts[2]{};
  VkPipelineLayout layout{};
  VkCommandPool pool{};
  VkPhysicalDeviceMemoryProperties memory{};
  void init() {
    if (volkInitialize() != VK_SUCCESS ||
        volkGetInstanceVersion() < VK_API_VERSION_1_1)
      throw Unsupported{};
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName = "Estacado GPU test";
    app.apiVersion = VK_API_VERSION_1_1;
    ci.pApplicationInfo = &app;
    VkInstance created = VK_NULL_HANDLE;
    const auto status = vkCreateInstance(&ci, nullptr, &created);
    if (status == VK_ERROR_INCOMPATIBLE_DRIVER) throw Unsupported{};
    VK_OK(status);
    instance = created;
    volkLoadInstance(instance);
    uint32_t n = 0;
    VK_OK(vkEnumeratePhysicalDevices(instance, &n, nullptr));
    if (!n) throw Unsupported{};
    std::vector<VkPhysicalDevice> devices(n);
    VK_OK(vkEnumeratePhysicalDevices(instance, &n, devices.data()));
    gpu = devices.front();
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(gpu, &props);
    std::printf("%s\n", props.deviceName);
    vkGetPhysicalDeviceMemoryProperties(gpu, &memory);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &n, nullptr);
    std::vector<VkQueueFamilyProperties> families(n);
    vkGetPhysicalDeviceQueueFamilyProperties(gpu, &n, families.data());
    uint32_t family = 0;
    while (family < n && !(families[family].queueFlags & VK_QUEUE_COMPUTE_BIT))
      ++family;
    if (family == n) throw std::runtime_error("no compute queue");
    float priority = 1;
    VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    qi.queueFamilyIndex = family;
    qi.queueCount = 1;
    qi.pQueuePriorities = &priority;
    VkDeviceCreateInfo di{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    di.queueCreateInfoCount = 1;
    di.pQueueCreateInfos = &qi;
    VK_OK(vkCreateDevice(gpu, &di, nullptr, &device));
    volkLoadDevice(device);
    vkGetDeviceQueue(device, family, 0, &queue);
    VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cp.queueFamilyIndex = family;
    VK_OK(vkCreateCommandPool(device, &cp, nullptr, &pool));
    for (unsigned i = 0; i < 2; ++i) {
      VkDescriptorSetLayoutBinding bind{};
      bind.descriptorType = i ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
                              : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
      bind.descriptorCount = 1;
      bind.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
      VkDescriptorSetLayoutCreateInfo ds{
          VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
      ds.bindingCount = 1;
      ds.pBindings = &bind;
      VK_OK(vkCreateDescriptorSetLayout(device, &ds, nullptr, &setLayouts[i]));
    }
    VkPushConstantRange range{VK_SHADER_STAGE_COMPUTE_BIT, 0, 24};
    VkPipelineLayoutCreateInfo li{
        VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    li.setLayoutCount = 2;
    li.pSetLayouts = setLayouts;
    li.pushConstantRangeCount = 1;
    li.pPushConstantRanges = &range;
    VK_OK(vkCreatePipelineLayout(device, &li, nullptr, &layout));
  }
  VkDeviceMemory alloc(VkMemoryRequirements req, VkMemoryPropertyFlags flags) {
    for (uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
      if ((req.memoryTypeBits & (1u << i)) &&
          (memory.memoryTypes[i].propertyFlags & flags) == flags) {
        VkMemoryAllocateInfo info{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        info.memoryTypeIndex = i;
        info.allocationSize = req.size;
        VkDeviceMemory mem;
        VK_OK(vkAllocateMemory(device, &info, nullptr, &mem));
        return mem;
      }
    }
    throw std::runtime_error("no compatible memory");
  }
  ~Test() {
    if (device) {
      vkDestroyPipelineLayout(device, layout, nullptr);
      for (auto set : setLayouts)
        vkDestroyDescriptorSetLayout(device, set, nullptr);
      vkDestroyCommandPool(device, pool, nullptr);
      vkDestroyDevice(device, nullptr);
    }
    if (instance) vkDestroyInstance(instance, nullptr);
  }

  unsigned run(uint32_t bits, VkFormat base, VkFormat view, uint32_t sx,
               uint32_t sy) {
    const uint32_t b = bits == 64 ? 3 : 2, w = 128 * sx, h = 114 * sy;
    const uint32_t bytes = 128 * 128 * sx * sy << b;
    for (auto fmt : {base, view}) {
      VkFormatProperties features;
      vkGetPhysicalDeviceFormatProperties(gpu, fmt, &features);
      if (!(features.optimalTilingFeatures &
            VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT))
        return 0;
    }
    VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bi.size = 2 * bytes;
    bi.usage =
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkBuffer buffer;
    VK_OK(vkCreateBuffer(device, &bi, nullptr, &buffer));
    VkMemoryRequirements requirements;
    vkGetBufferMemoryRequirements(device, buffer, &requirements);
    auto staging =
        alloc(requirements, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VK_OK(vkBindBufferMemory(device, buffer, staging, 0));
    void* ptr = nullptr;
    VK_OK(vkMapMemory(device, staging, 0, VK_WHOLE_SIZE, 0, &ptr));
    auto source = static_cast<uint8_t*>(ptr);
    for (uint32_t i = 0; i < bytes; ++i)
      source[i] = uint8_t((i * 73u) ^ (i >> 3) ^ (i >> 11) ^ 0xA7u);
    std::memset(source, 0, 16);
    VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ii.format = base;
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.extent = {w, h, 1};
    ii.mipLevels = ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
               VK_IMAGE_USAGE_SAMPLED_BIT;
    if (base != view) ii.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    VkImage image;
    VK_OK(vkCreateImage(device, &ii, nullptr, &image));
    vkGetImageMemoryRequirements(device, image, &requirements);
    auto backing = alloc(requirements, 0);
    VK_OK(vkBindImageMemory(device, image, backing, 0));
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.image = image;
    vi.format = view;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    VkImageView output;
    VK_OK(vkCreateImageView(device, &vi, nullptr, &output));
    VkShaderModuleCreateInfo sm{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    sm.pCode = bits == 64   ? texture_load_direct64_cs
               : bits == 24 ? texture_load_direct24_cs
                            : texture_load_direct32_cs;
    sm.codeSize = bits == 64   ? sizeof(texture_load_direct64_cs)
                  : bits == 24 ? sizeof(texture_load_direct24_cs)
                               : sizeof(texture_load_direct32_cs);
    VkShaderModule module;
    VK_OK(vkCreateShaderModule(device, &sm, nullptr, &module));
    VkComputePipelineCreateInfo pi{
        VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
    pi.layout = layout;
    pi.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pi.stage.module = module;
    pi.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pi.stage.pName = "main";
    VkPipeline pipeline;
    VK_OK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pi, nullptr,
                                   &pipeline));
    VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1},
                                    {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1}};
    VkDescriptorPoolCreateInfo dpi{
        VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = 2;
    dpi.poolSizeCount = 2;
    dpi.pPoolSizes = sizes;
    VkDescriptorPool descriptors;
    VK_OK(vkCreateDescriptorPool(device, &dpi, nullptr, &descriptors));
    VkDescriptorSetAllocateInfo da{
        VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    da.descriptorPool = descriptors;
    da.descriptorSetCount = 2;
    da.pSetLayouts = setLayouts;
    VkDescriptorSet sets[2];
    VK_OK(vkAllocateDescriptorSets(device, &da, sets));
    VkWriteDescriptorSet writes[2]{};
    for (unsigned i = 0; i < 2; ++i) {
      writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
      writes[i].dstSet = sets[i];
      writes[i].descriptorCount = 1;
      writes[i].descriptorType = sizes[i].type;
    }
    VkDescriptorImageInfo out{VK_NULL_HANDLE, output, VK_IMAGE_LAYOUT_GENERAL};
    VkDescriptorBufferInfo in{buffer, 0, bytes};
    writes[0].pImageInfo = &out;
    writes[1].pBufferInfo = &in;
    vkUpdateDescriptorSets(device, 2, writes, 0, nullptr);
    for (uint32_t endian = 0; endian < 4; ++endian) {
      VkCommandBufferAllocateInfo ai{
          VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
      ai.commandPool = pool;
      ai.commandBufferCount = 1;
      VkCommandBuffer cmd;
      VK_OK(vkAllocateCommandBuffers(device, &ai, &cmd));
      VkCommandBufferBeginInfo start{
          VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
      VK_OK(vkBeginCommandBuffer(cmd, &start));
      VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
      barrier.image = image;
      barrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
      barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex =
          VK_QUEUE_FAMILY_IGNORED;
      barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
      barrier.subresourceRange = vi.subresourceRange;
      vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                           VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr,
                           0, nullptr, 1, &barrier);
      vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
      vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 2,
                              sets, 0, nullptr);
      const uint32_t params[] = {w, h, sx, sy, 4, endian};
      vkCmdPushConstants(cmd, layout, VK_SHADER_STAGE_COMPUTE_BIT, 0,
                         sizeof(params), params);
      vkCmdDispatch(cmd, w / (bits == 64 ? 16 : 32), (h + 15) / 16, 1);
      barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
      barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
      barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
      barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
      vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                           VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0,
                           nullptr, 1, &barrier);
      VkBufferImageCopy copy{};
      copy.bufferOffset = bytes;
      copy.imageExtent = ii.extent;
      copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
      vkCmdCopyImageToBuffer(cmd, image, barrier.newLayout, buffer, 1, &copy);
      VkMemoryBarrier read{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
      read.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
      read.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
      vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                           VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &read, 0, nullptr,
                           0, nullptr);
      VK_OK(vkEndCommandBuffer(cmd));
      VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
      submit.commandBufferCount = 1;
      submit.pCommandBuffers = &cmd;
      VK_OK(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE));
      VK_OK(vkQueueWaitIdle(queue));
      vkFreeCommandBuffers(device, pool, 1, &cmd);
      constexpr uint32_t swizzle[] = {0, 1, 3, 2};
      for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
          const uint32_t at = address(x, y, b, sx, sy);
          uint8_t expected[8]{};
          for (uint32_t i = 0; i < (1u << b); ++i)
            expected[i] = source[at + (i ^ swizzle[endian])];
          if (bits == 24) {
            uint32_t value;
            std::memcpy(&value, expected, 4);
            const int exponent = int(value >> 28);
            const float f = std::ldexp(
                float(((value >> 8) & 0xfffff) | (exponent ? 0x100000 : 0)),
                (exponent ? exponent : 1) - 35);
            std::memcpy(expected, &f, 4);
          }
          if (std::memcmp(expected, source + bytes + ((y * w + x) << b),
                          1u << b)) {
            std::fprintf(stderr, "format=%u at %u,%u scale=%ux%u swap=%u\n",
                         unsigned(base), x, y, sx, sy, endian);
            throw std::runtime_error("direct load mismatch");
          }
        }
    }
    vkDestroyDescriptorPool(device, descriptors, nullptr);
    vkDestroyPipeline(device, pipeline, nullptr);
    vkDestroyShaderModule(device, module, nullptr);
    vkDestroyImageView(device, output, nullptr);
    vkDestroyImage(device, image, nullptr);
    vkFreeMemory(device, backing, nullptr);
    vkUnmapMemory(device, staging);
    vkDestroyBuffer(device, buffer, nullptr);
    vkFreeMemory(device, staging, nullptr);
    return 4;
  }
};
int main() try {
  Test t;
  t.init();
  unsigned cases = 0;
  for (unsigned pass = 0; pass < 4; ++pass) {
    const unsigned sx = pass == 3 ? 2 : pass + 2, sy = pass == 3 ? 3 : sx;
    cases += t.run(32, VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R32_UINT, sx, sy);
    cases += t.run(32, VK_FORMAT_A2B10G10R10_UNORM_PACK32, VK_FORMAT_R32_UINT,
                   sx, sy);
    cases += t.run(64, VK_FORMAT_R16G16B16A16_UNORM,
                   VK_FORMAT_R16G16B16A16_UINT, sx, sy);
    cases += t.run(24, VK_FORMAT_R32_SFLOAT, VK_FORMAT_R32_SFLOAT, sx, sy);
  }
  std::printf("Vulkan direct loads verified: %u\n", cases);
  return cases ? 0 : 77;
} catch (const Unsupported&) {
  return 77;
} catch (const std::exception& e) {
  std::fprintf(stderr, "%s\n", e.what());
  return 1;
}
