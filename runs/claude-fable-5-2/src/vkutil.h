// Minimal headless Vulkan helper: device w/ ray query, buffers, images, acceleration structures.
#pragma once
#include <vulkan/vulkan.h>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define VKC(x) do { VkResult _r = (x); if (_r != VK_SUCCESS) { fprintf(stderr, "Vulkan error %d at %s:%d\n", (int)_r, __FILE__, __LINE__); exit(1);} } while(0)

struct Buffer {
    VkBuffer buf = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; VkDeviceSize size = 0; void* map = nullptr; VkDeviceAddress addr = 0;
};
struct Image {
    VkImage img = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; uint32_t w = 0, h = 0; VkFormat fmt;
};
struct Accel {
    VkAccelerationStructureKHR as = VK_NULL_HANDLE; Buffer buf; VkDeviceAddress addr = 0;
};

static PFN_vkGetAccelerationStructureBuildSizesKHR pGetASBuildSizes; static PFN_vkCreateAccelerationStructureKHR pCreateAS; static PFN_vkCmdBuildAccelerationStructuresKHR pCmdBuildAS;
static PFN_vkGetAccelerationStructureDeviceAddressKHR pGetASAddr; static PFN_vkDestroyAccelerationStructureKHR pDestroyAS;
#define vkGetAccelerationStructureBuildSizesKHR pGetASBuildSizes
#define vkCreateAccelerationStructureKHR pCreateAS
#define vkCmdBuildAccelerationStructuresKHR pCmdBuildAS
#define vkGetAccelerationStructureDeviceAddressKHR pGetASAddr
#define vkDestroyAccelerationStructureKHR pDestroyAS

struct VkCtx {
    VkInstance inst; VkPhysicalDevice pd; VkDevice dev; uint32_t qfam; VkQueue queue; VkCommandPool pool;
    VkPhysicalDeviceMemoryProperties memProps;
    VkDeviceSize totalAlloc = 0;

    void init() {
        VkApplicationInfo ai{VK_STRUCTURE_TYPE_APPLICATION_INFO}; ai.apiVersion = VK_API_VERSION_1_3; ai.pApplicationName = "forestdrive";
        VkInstanceCreateInfo ici{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ici.pApplicationInfo = &ai;
        VKC(vkCreateInstance(&ici, nullptr, &inst));
        uint32_t n = 0; vkEnumeratePhysicalDevices(inst, &n, nullptr); std::vector<VkPhysicalDevice> pds(n); vkEnumeratePhysicalDevices(inst, &n, pds.data());
        pd = VK_NULL_HANDLE;
        for (auto p : pds) { VkPhysicalDeviceProperties pr; vkGetPhysicalDeviceProperties(p, &pr); if (pr.vendorID == 0x10DE) { pd = p; fprintf(stderr, "GPU: %s\n", pr.deviceName); break; } }
        if (!pd) { fprintf(stderr, "no NVIDIA GPU\n"); exit(1); }
        vkGetPhysicalDeviceMemoryProperties(pd, &memProps);
        uint32_t qn = 0; vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, nullptr); std::vector<VkQueueFamilyProperties> qf(qn); vkGetPhysicalDeviceQueueFamilyProperties(pd, &qn, qf.data());
        qfam = 0; for (uint32_t i = 0; i < qn; i++) if (qf[i].queueFlags & VK_QUEUE_COMPUTE_BIT) { qfam = i; break; }
        float prio = 1.0f; VkDeviceQueueCreateInfo qci{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; qci.queueFamilyIndex = qfam; qci.queueCount = 1; qci.pQueuePriorities = &prio;
        const char* exts[] = {"VK_KHR_acceleration_structure", "VK_KHR_ray_query", "VK_KHR_deferred_host_operations"};
        VkPhysicalDeviceRayQueryFeaturesKHR rq{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR}; rq.rayQuery = VK_TRUE;
        VkPhysicalDeviceAccelerationStructureFeaturesKHR asf{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR}; asf.accelerationStructure = VK_TRUE; asf.pNext = &rq;
        VkPhysicalDeviceVulkan12Features f12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES}; f12.bufferDeviceAddress = VK_TRUE; f12.scalarBlockLayout = VK_TRUE; f12.pNext = &asf;
        VkPhysicalDeviceVulkan13Features f13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES}; f13.synchronization2 = VK_TRUE; f13.maintenance4 = VK_TRUE; f13.pNext = &f12;
        VkPhysicalDeviceFeatures2 f2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2}; f2.pNext = &f13;
        VkDeviceCreateInfo dci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; dci.queueCreateInfoCount = 1; dci.pQueueCreateInfos = &qci; dci.enabledExtensionCount = 3; dci.ppEnabledExtensionNames = exts; dci.pNext = &f2;
        VKC(vkCreateDevice(pd, &dci, nullptr, &dev));
        vkGetDeviceQueue(dev, qfam, 0, &queue);
        pGetASBuildSizes = (PFN_vkGetAccelerationStructureBuildSizesKHR)vkGetDeviceProcAddr(dev, "vkGetAccelerationStructureBuildSizesKHR");
        pCreateAS = (PFN_vkCreateAccelerationStructureKHR)vkGetDeviceProcAddr(dev, "vkCreateAccelerationStructureKHR");
        pCmdBuildAS = (PFN_vkCmdBuildAccelerationStructuresKHR)vkGetDeviceProcAddr(dev, "vkCmdBuildAccelerationStructuresKHR");
        pGetASAddr = (PFN_vkGetAccelerationStructureDeviceAddressKHR)vkGetDeviceProcAddr(dev, "vkGetAccelerationStructureDeviceAddressKHR");
        pDestroyAS = (PFN_vkDestroyAccelerationStructureKHR)vkGetDeviceProcAddr(dev, "vkDestroyAccelerationStructureKHR");
        VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; cpi.queueFamilyIndex = qfam; cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        VKC(vkCreateCommandPool(dev, &cpi, nullptr, &pool));
    }
    uint32_t memType(uint32_t bits, VkMemoryPropertyFlags flags) {
        for (uint32_t i = 0; i < memProps.memoryTypeCount; i++) if ((bits & (1u << i)) && (memProps.memoryTypes[i].propertyFlags & flags) == flags) return i;
        fprintf(stderr, "no mem type\n"); exit(1);
    }
    Buffer createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, bool host) {
        Buffer b; b.size = size;
        VkBufferCreateInfo bi{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; bi.size = size; bi.usage = usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        VKC(vkCreateBuffer(dev, &bi, nullptr, &b.buf));
        VkMemoryRequirements mr; vkGetBufferMemoryRequirements(dev, b.buf, &mr);
        VkMemoryAllocateFlagsInfo fi{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO}; fi.flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT;
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; mai.allocationSize = mr.size; mai.pNext = &fi;
        mai.memoryTypeIndex = memType(mr.memoryTypeBits, host ? (VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        VKC(vkAllocateMemory(dev, &mai, nullptr, &b.mem)); VKC(vkBindBufferMemory(dev, b.buf, b.mem, 0));
        if (!host) totalAlloc += mr.size;
        if (host) VKC(vkMapMemory(dev, b.mem, 0, VK_WHOLE_SIZE, 0, &b.map));
        VkBufferDeviceAddressInfo ai{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO}; ai.buffer = b.buf; b.addr = vkGetBufferDeviceAddress(dev, &ai);
        return b;
    }
    void destroyBuffer(Buffer& b) { if (b.buf) { vkDestroyBuffer(dev, b.buf, nullptr); vkFreeMemory(dev, b.mem, nullptr); b = Buffer(); } }
    VkCommandBuffer begin() {
        VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; ai.commandPool = pool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1;
        VkCommandBuffer cb; VKC(vkAllocateCommandBuffers(dev, &ai, &cb));
        VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT; VKC(vkBeginCommandBuffer(cb, &bi));
        return cb;
    }
    void submit(VkCommandBuffer cb) {
        VKC(vkEndCommandBuffer(cb));
        VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO}; si.commandBufferCount = 1; si.pCommandBuffers = &cb;
        VkFenceCreateInfo fci{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkFence f; VKC(vkCreateFence(dev, &fci, nullptr, &f));
        VKC(vkQueueSubmit(queue, 1, &si, f)); VKC(vkWaitForFences(dev, 1, &f, VK_TRUE, UINT64_MAX));
        vkDestroyFence(dev, f, nullptr); vkFreeCommandBuffers(dev, pool, 1, &cb);
    }
    // device-local buffer filled with data (uploaded in chunks through a staging buffer)
    Buffer uploadBuffer(const void* data, VkDeviceSize size, VkBufferUsageFlags usage) {
        Buffer b = createBuffer(size ? size : 16, usage, false);
        const VkDeviceSize chunk = 64ull << 20;
        Buffer st = createBuffer(size < chunk ? (size ? size : 16) : chunk, 0, true);
        for (VkDeviceSize off = 0; off < size; off += chunk) {
            VkDeviceSize n = size - off < chunk ? size - off : chunk;
            memcpy(st.map, (const char*)data + off, n);
            VkCommandBuffer cb = begin(); VkBufferCopy c{0, off, n}; vkCmdCopyBuffer(cb, st.buf, b.buf, 1, &c); submit(cb);
        }
        destroyBuffer(st);
        return b;
    }
    Image createImage(uint32_t w, uint32_t h, VkFormat fmt, VkImageUsageFlags usage) {
        Image im; im.w = w; im.h = h; im.fmt = fmt;
        VkImageCreateInfo ii{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; ii.imageType = VK_IMAGE_TYPE_2D; ii.format = fmt; ii.extent = {w, h, 1}; ii.mipLevels = 1; ii.arrayLayers = 1;
        ii.samples = VK_SAMPLE_COUNT_1_BIT; ii.tiling = VK_IMAGE_TILING_OPTIMAL; ii.usage = usage | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        VKC(vkCreateImage(dev, &ii, nullptr, &im.img));
        VkMemoryRequirements mr; vkGetImageMemoryRequirements(dev, im.img, &mr);
        VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; mai.allocationSize = mr.size; mai.memoryTypeIndex = memType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        VKC(vkAllocateMemory(dev, &mai, nullptr, &im.mem)); VKC(vkBindImageMemory(dev, im.img, im.mem, 0)); totalAlloc += mr.size;
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; vi.image = im.img; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = fmt; vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VKC(vkCreateImageView(dev, &vi, nullptr, &im.view));
        return im;
    }
    void transition(VkCommandBuffer cb, VkImage img, VkImageLayout from, VkImageLayout to) {
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER}; b.oldLayout = from; b.newLayout = to; b.image = img; b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; b.srcAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT; b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    }
    // upload float RGBA data into a sampled texture
    Image uploadTexture(const void* data, uint32_t w, uint32_t h, VkFormat fmt, size_t bytes) {
        Image im = createImage(w, h, fmt, VK_IMAGE_USAGE_SAMPLED_BIT);
        Buffer st = createBuffer(bytes, 0, true); memcpy(st.map, data, bytes);
        VkCommandBuffer cb = begin();
        transition(cb, im.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkBufferImageCopy r{}; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {w, h, 1};
        vkCmdCopyBufferToImage(cb, st.buf, im.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &r);
        transition(cb, im.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        submit(cb); destroyBuffer(st);
        return im;
    }

    // ---- acceleration structures ----
    Buffer scratch;
    void ensureScratch(VkDeviceSize sz) {
        if (scratch.size >= sz + 256) return;
        destroyBuffer(scratch);
        scratch = createBuffer(sz + 256, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false);
    }
    Accel buildAccel(VkAccelerationStructureTypeKHR type, std::vector<VkAccelerationStructureGeometryKHR>& geoms, std::vector<VkAccelerationStructureBuildRangeInfoKHR>& ranges, VkBuildAccelerationStructureFlagsKHR flags) {
        VkAccelerationStructureBuildGeometryInfoKHR bi{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
        bi.type = type; bi.flags = flags; bi.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR; bi.geometryCount = (uint32_t)geoms.size(); bi.pGeometries = geoms.data();
        std::vector<uint32_t> counts; for (auto& r : ranges) counts.push_back(r.primitiveCount);
        VkAccelerationStructureBuildSizesInfoKHR si{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
        vkGetAccelerationStructureBuildSizesKHR(dev, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &bi, counts.data(), &si);
        Accel a; a.buf = createBuffer(si.accelerationStructureSize, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR, false);
        VkAccelerationStructureCreateInfoKHR ci{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR}; ci.buffer = a.buf.buf; ci.size = si.accelerationStructureSize; ci.type = type;
        VKC(vkCreateAccelerationStructureKHR(dev, &ci, nullptr, &a.as));
        ensureScratch(si.buildScratchSize);
        bi.dstAccelerationStructure = a.as; bi.scratchData.deviceAddress = (scratch.addr + 255) & ~VkDeviceAddress(255);
        const VkAccelerationStructureBuildRangeInfoKHR* pr = ranges.data();
        VkCommandBuffer cb = begin(); vkCmdBuildAccelerationStructuresKHR(cb, 1, &bi, &pr); submit(cb);
        VkAccelerationStructureDeviceAddressInfoKHR di{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR}; di.accelerationStructure = a.as;
        a.addr = vkGetAccelerationStructureDeviceAddressKHR(dev, &di);
        return a;
    }
    void destroyAccel(Accel& a) { if (a.as) { vkDestroyAccelerationStructureKHR(dev, a.as, nullptr); destroyBuffer(a.buf); a.as = VK_NULL_HANDLE; } }
    Accel buildTLAS(const std::vector<VkAccelerationStructureInstanceKHR>& insts, Buffer* keepInstBuf = nullptr) {
        Buffer ib = uploadBuffer(insts.data(), insts.size() * sizeof(VkAccelerationStructureInstanceKHR), VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR);
        VkAccelerationStructureGeometryKHR g{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR}; g.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR; g.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
        g.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR; g.geometry.instances.data.deviceAddress = ib.addr;
        std::vector<VkAccelerationStructureGeometryKHR> gs{g}; std::vector<VkAccelerationStructureBuildRangeInfoKHR> rs{{(uint32_t)insts.size(), 0, 0, 0}};
        Accel a = buildAccel(VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, gs, rs, VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR);
        if (keepInstBuf) *keepInstBuf = ib; else destroyBuffer(ib);
        return a;
    }
};
