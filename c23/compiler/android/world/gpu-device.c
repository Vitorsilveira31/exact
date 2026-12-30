// game/android/src/vulkan.rs and gpu/vulkan/src/ffi/{adapter,commands}.rs
#include "gpu-internal.h"
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "game/executor.h"
#endif
#include <stdlib.h>

enum : uint32_t {
    INDIRECT_FIRST_INSTANCE = 1,
    TRANSIENT_ATTACHMENTS = 8,
    TEXTURE_COMPRESSION_ASTC = 32,
    TEXTURE_COMPRESSION_BC = 64,
    TEXTURE_COMPRESSION_ETC2 = 128,
    BASE_INSTANCE = 1024
};

struct gpu_adapter {
    VkPhysicalDevice handle;
    uint32_t family, rank, capabilities;
    VkPhysicalDeviceFeatures features;
};

static uint32_t adapter_rank(VkPhysicalDeviceType type) {
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        return 0;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        return 1;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        return 2;
    case VK_PHYSICAL_DEVICE_TYPE_CPU:
        return 3;
    default:
        return 4;
    }
}

static bool swapchain_support(VkPhysicalDevice physical) {
    uint32_t count = 0;
    if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr) != VK_SUCCESS || !count)
        return false;
    VkExtensionProperties *extensions = calloc(count, sizeof *extensions);
    if (!extensions)
        return false;
    bool found = false;
    if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, extensions) == VK_SUCCESS)
        for (uint32_t i = 0; i < count; i++)
            if (!strcmp(extensions[i].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
                found = true;
                break;
            }
    free(extensions);
    return found;
}

static bool inspect_adapter(VkPhysicalDevice physical, struct gpu_adapter *out) {
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(physical, &props);
    VkPhysicalDeviceFeatures features;
    vkGetPhysicalDeviceFeatures(physical, &features);
    if (props.apiVersion < VK_API_VERSION_1_1 || !features.robustBufferAccess || !swapchain_support(physical))
        return false;
    uint32_t count = 0, family = UINT32_MAX;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, nullptr);
    VkQueueFamilyProperties *queues = calloc(count, sizeof *queues);
    if (!queues)
        return false;
    vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, queues);
    const VkQueueFlags required = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
    for (uint32_t i = 0; i < count; i++)
        if (queues[i].queueCount && (queues[i].queueFlags & required) == required) {
            family = i;
            break;
        }
    free(queues);
    if (family == UINT32_MAX)
        return false;

    uint32_t caps = BASE_INSTANCE;
    if (features.drawIndirectFirstInstance)
        caps |= INDIRECT_FIRST_INSTANCE;
    if (features.textureCompressionASTC_LDR)
        caps |= TEXTURE_COMPRESSION_ASTC;
    if (features.textureCompressionBC)
        caps |= TEXTURE_COMPRESSION_BC;
    if (features.textureCompressionETC2)
        caps |= TEXTURE_COMPRESSION_ETC2;
    VkPhysicalDeviceMemoryProperties memory;
    vkGetPhysicalDeviceMemoryProperties(physical, &memory);
    for (uint32_t i = 0; i < memory.memoryTypeCount; i++)
        if (memory.memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT)
            caps |= TRANSIENT_ATTACHMENTS;
    *out = (struct gpu_adapter){physical, family, adapter_rank(props.deviceType), caps, features};
    return true;
}

static bool select_adapter(VkInstance instance, struct gpu_adapter *selected) {
    uint32_t count = 0;
    if (vkEnumeratePhysicalDevices(instance, &count, nullptr) != VK_SUCCESS || !count)
        return false;
    VkPhysicalDevice *devices = calloc(count, sizeof *devices);
    if (!devices)
        return false;
    if (vkEnumeratePhysicalDevices(instance, &count, devices) == VK_SUCCESS)
        for (uint32_t i = 0; i < count; i++) {
            struct gpu_adapter candidate;
            if (inspect_adapter(devices[i], &candidate)
                && (!selected->handle || candidate.rank < selected->rank))
                *selected = candidate;
        }
    free(devices);
    return selected->handle != VK_NULL_HANDLE;
}

static const char *open_instance(struct world_gpu *gpu) {
    const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    PFN_vkEnumerateInstanceVersion enumerate =
        (PFN_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion");
    uint32_t version = 0;
    if (!enumerate || enumerate(&version) != VK_SUCCESS || version < VK_API_VERSION_1_1)
        return "Vulkan 1.1 loader required.";
    const uint32_t maximum = VK_MAKE_API_VERSION(0, 1, 3, 4095);
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                             .apiVersion = version > maximum ? maximum : version};
    VkInstanceCreateInfo create = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                   .pApplicationInfo = &app,
                                   .enabledExtensionCount = 2,
                                   .ppEnabledExtensionNames = extensions};
    VkInstance instance;
    if (vkCreateInstance(&create, nullptr, &instance) != VK_SUCCESS)
        return "Cannot create a Vulkan instance with Android surface support.";
    gpu->instance = instance;
    return nullptr;
}

static bool open_device(struct world_gpu *gpu, const struct gpu_adapter *adapter, uint32_t caps) {
    VkPhysicalDeviceFeatures features = {.robustBufferAccess = VK_TRUE,
                                         .independentBlend = adapter->features.independentBlend,
                                         .drawIndirectFirstInstance =
                                             adapter->features.drawIndirectFirstInstance,
                                         .samplerAnisotropy = adapter->features.samplerAnisotropy,
                                         .fullDrawIndexUint32 = adapter->features.fullDrawIndexUint32,
                                         .textureCompressionASTC_LDR = (caps & TEXTURE_COMPRESSION_ASTC) != 0,
                                         .textureCompressionETC2 = (caps & TEXTURE_COMPRESSION_ETC2) != 0,
                                         .textureCompressionBC = (caps & TEXTURE_COMPRESSION_BC) != 0};
    float priority = 1;
    VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                     .queueFamilyIndex = adapter->family,
                                     .queueCount = 1,
                                     .pQueuePriorities = &priority};
    const char *swapchain = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceCreateInfo create = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                 .queueCreateInfoCount = 1,
                                 .pQueueCreateInfos = &queue,
                                 .enabledExtensionCount = 1,
                                 .ppEnabledExtensionNames = &swapchain,
                                 .pEnabledFeatures = &features};
    VkDevice device;
    if (vkCreateDevice(adapter->handle, &create, nullptr, &device) != VK_SUCCESS)
        return false;
    gpu->physical = adapter->handle;
    gpu->family = adapter->family;
    gpu->device = device;
    gpu->capabilities = caps;
    vkGetDeviceQueue(device, adapter->family, 0, &gpu->queue);
    return true;
}

static bool open_slot(struct world_gpu *gpu, struct gpu_slot *slot) {
    VkCommandPoolCreateInfo create = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                      .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                                      .queueFamilyIndex = gpu->family};
    VkCommandPool pool;
    if (vkCreateCommandPool(gpu->device, &create, nullptr, &pool) != VK_SUCCESS)
        return false;
    slot->pool = pool;
    VkCommandBufferAllocateInfo allocate = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                            .commandPool = pool,
                                            .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                                            .commandBufferCount = 1};
    if (vkAllocateCommandBuffers(gpu->device, &allocate, &slot->command) != VK_SUCCESS)
        return false;
    VkSemaphoreCreateInfo semaphore = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore available;
    if (vkCreateSemaphore(gpu->device, &semaphore, nullptr, &available) != VK_SUCCESS)
        return false;
    slot->available = available;
    VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence next;
    if (vkCreateFence(gpu->device, &fence, nullptr, &next) != VK_SUCCESS)
        return false;
    slot->acquired = next;
    if (vkCreateFence(gpu->device, &fence, nullptr, &next) != VK_SUCCESS)
        return false;
    slot->completed = next;
    return true;
}

const char *world_gpu_open(const struct vulkan_bundle *bundle, struct world_gpu **out) {
    *out = nullptr;
    struct world_gpu *gpu = calloc(1, sizeof *gpu);
    if (!gpu)
        return "Cannot allocate a Vulkan device.";
    gpu->bundle = bundle;
    const char *failure = open_instance(gpu);
    struct gpu_adapter adapter = {};
    if (!failure && !select_adapter(gpu->instance, &adapter))
        failure = "No Vulkan 1.1 adapter with robust access, graphics, compute and swapchain support.";
    if (!failure && !open_device(gpu, &adapter, adapter.capabilities)
        && (adapter.capabilities == BASE_INSTANCE || !open_device(gpu, &adapter, BASE_INSTANCE)))
        failure = "Cannot open the Vulkan graphics and compute queue.";
    if (!failure)
        failure = world_shaders_open(bundle, gpu->physical, gpu->device, false, &gpu->shaders);
    for (uint32_t i = 0; !failure && i < WORLD_GPU_SLOTS; i++)
        if (!open_slot(gpu, &gpu->slots[i]))
            failure = "Cannot allocate Vulkan submission slots.";
    if (failure)
        world_gpu_close(gpu);
    else
        *out = gpu;
    return failure;
}

uint32_t world_gpu_capabilities(const struct world_gpu *gpu) {
    return gpu->capabilities;
}

void world_gpu_close(struct world_gpu *gpu) {
    if (!gpu)
        return;
    if (gpu->device) {
        if (!gpu->lost) {
            VkResult idle = gpu_idle(gpu);
            if (idle != VK_SUCCESS && idle != VK_ERROR_DEVICE_LOST)
                vkDeviceWaitIdle(gpu->device);
        }
        gpu_release_surface(gpu);
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
        world_game_close(gpu->game);
#endif
        for (uint32_t i = 0; i < WORLD_GPU_SLOTS; i++) {
            struct gpu_slot *slot = &gpu->slots[i];
            vkDestroyCommandPool(gpu->device, slot->pool, nullptr);
            vkDestroySemaphore(gpu->device, slot->available, nullptr);
            vkDestroyFence(gpu->device, slot->acquired, nullptr);
            vkDestroyFence(gpu->device, slot->completed, nullptr);
        }
        world_shaders_close(gpu->shaders);
        vkDestroyDevice(gpu->device, nullptr);
    }
    if (gpu->instance)
        vkDestroyInstance(gpu->instance, nullptr);
    free(gpu);
}
