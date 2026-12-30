// gpu/vulkan/src/ffi/swapchain/{chain,surface}.rs and gpu/vulkan/src/present.rs
#include "gpu-internal.h"
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "game/executor.h"
#endif
#include <stdlib.h>

static const uint64_t bound_ns = 1000000000;

static VkResult status(struct world_gpu *gpu, VkResult result) {
    if (result == VK_ERROR_DEVICE_LOST)
        gpu->lost = true;
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
        gpu->rebuild = true;
    return result;
}

static VkResult finish_slot(struct world_gpu *gpu, struct gpu_slot *slot) {
    VkFence pending[2];
    uint32_t count = 0;
    if (slot->acquiring)
        pending[count++] = slot->acquired;
    if (slot->submitting)
        pending[count++] = slot->completed;
    if (!count)
        return VK_SUCCESS;
    VkResult result = vkWaitForFences(gpu->device, count, pending, VK_TRUE, bound_ns);
    if (result == VK_SUCCESS)
        result = vkResetFences(gpu->device, count, pending);
    if (result == VK_SUCCESS)
        slot->acquiring = slot->submitting = false;
    return status(gpu, result);
}

VkResult gpu_idle(struct world_gpu *gpu) {
    if (gpu->lost)
        return VK_ERROR_DEVICE_LOST;
    for (uint32_t i = 0; i < WORLD_GPU_SLOTS; i++) {
        VkResult result = finish_slot(gpu, &gpu->slots[i]);
        if (result != VK_SUCCESS)
            return result;
    }
    // A completed draw does not mean that presentation has consumed its wait semaphore.
    return status(gpu, vkQueueWaitIdle(gpu->queue));
}

static void drop_chain(struct world_gpu *gpu) {
    struct gpu_chain *chain = &gpu->chain;
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
    if (gpu->game)
        world_game_resize(gpu->game);
#endif
    for (uint32_t i = 0; i < chain->count; i++) {
        vkDestroyImageView(gpu->device, chain->images[i].view, nullptr);
        vkDestroySemaphore(gpu->device, chain->images[i].ready, nullptr);
    }
    free(chain->images);
    if (chain->handle)
        vkDestroySwapchainKHR(gpu->device, chain->handle, nullptr);
    *chain = (struct gpu_chain){};
}

void gpu_release_surface(struct world_gpu *gpu) {
    drop_chain(gpu);
    if (gpu->surface)
        vkDestroySurfaceKHR(gpu->instance, gpu->surface, nullptr);
    if (gpu->window)
        ANativeWindow_release(gpu->window);
    gpu->surface = VK_NULL_HANDLE;
    gpu->window = nullptr;
    gpu->rebuild = false;
}

VkResult world_gpu_detach(struct world_gpu *gpu) {
    if (!gpu->window)
        return VK_SUCCESS;
    VkResult result = gpu_idle(gpu);
    if (result != VK_SUCCESS && result != VK_ERROR_DEVICE_LOST)
        return result;
    gpu_release_surface(gpu);
    if (gpu->acquired && result == VK_SUCCESS) {
        // The encoder abandoned its image. Its acquire semaphore was never consumed.
        struct gpu_slot *slot = &gpu->slots[gpu->slot];
        VkSemaphoreCreateInfo info = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore fresh;
        result = vkCreateSemaphore(gpu->device, &info, nullptr, &fresh);
        if (result != VK_SUCCESS)
            return status(gpu, result);
        vkDestroySemaphore(gpu->device, slot->available, nullptr);
        slot->available = fresh;
    }
    gpu->acquired = false;
    return result;
}

static VkResult surface_format(struct world_gpu *gpu, VkColorSpaceKHR *color) {
    VkBool32 present = VK_FALSE;
    VkResult result =
        vkGetPhysicalDeviceSurfaceSupportKHR(gpu->physical, gpu->family, gpu->surface, &present);
    if (result != VK_SUCCESS || !present)
        return result == VK_SUCCESS ? VK_ERROR_FEATURE_NOT_PRESENT : result;
    uint32_t count = 0;
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(gpu->physical, gpu->surface, &count, nullptr);
    if (result != VK_SUCCESS || !count)
        return result == VK_SUCCESS ? VK_ERROR_FORMAT_NOT_SUPPORTED : result;
    VkSurfaceFormatKHR *formats = calloc(count, sizeof *formats);
    if (!formats)
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    result = vkGetPhysicalDeviceSurfaceFormatsKHR(gpu->physical, gpu->surface, &count, formats);
    if (result == VK_SUCCESS) {
        result = VK_ERROR_FORMAT_NOT_SUPPORTED;
        for (uint32_t i = 0; i < count; i++)
            if (formats[i].format == VK_FORMAT_R8G8B8A8_UNORM || formats[i].format == VK_FORMAT_UNDEFINED) {
                *color = formats[i].colorSpace;
                result = VK_SUCCESS;
                break;
            }
    }
    free(formats);
    if (result != VK_SUCCESS)
        return result;

    count = 0;
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(gpu->physical, gpu->surface, &count, nullptr);
    if (result != VK_SUCCESS || !count)
        return result == VK_SUCCESS ? VK_ERROR_FEATURE_NOT_PRESENT : result;
    VkPresentModeKHR *modes = calloc(count, sizeof *modes);
    if (!modes)
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    result = vkGetPhysicalDeviceSurfacePresentModesKHR(gpu->physical, gpu->surface, &count, modes);
    if (result == VK_SUCCESS) {
        result = VK_ERROR_FEATURE_NOT_PRESENT;
        for (uint32_t i = 0; i < count; i++)
            if (modes[i] == VK_PRESENT_MODE_FIFO_KHR)
                result = VK_SUCCESS;
    }
    free(modes);
    return result;
}

static bool same_extent(VkExtent2D a, VkExtent2D b) {
    return a.width == b.width && a.height == b.height;
}

static VkResult configure(struct world_gpu *gpu, VkSwapchainCreateInfoKHR *info) {
    VkColorSpaceKHR color = {};
    VkResult result = surface_format(gpu, &color);
    if (result != VK_SUCCESS)
        return result;
    VkSurfaceCapabilitiesKHR caps;
    result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu->physical, gpu->surface, &caps);
    if (result != VK_SUCCESS)
        return result;
    VkExtent2D extent = gpu->wanted;
    VkSurfaceTransformFlagBitsKHR transform = caps.currentTransform;
    switch (transform) {
    case VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR:
    case VK_SURFACE_TRANSFORM_INHERIT_BIT_KHR:
        break;
    case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR:
    case VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR:
    case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR:
        if (!(caps.supportedTransforms & transform)
            || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))
            return VK_NOT_READY;
        if (transform != VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR)
            extent = (VkExtent2D){extent.height, extent.width};
        break;
    default:
        return VK_NOT_READY;
    }
    // A turned Android window can report the previous extent until replacement.
    if (caps.currentExtent.width != UINT32_MAX && !same_extent(caps.currentExtent, gpu->wanted)
        && (!gpu->chain.handle || !same_extent(caps.currentExtent, gpu->chain.logical)))
        return VK_NOT_READY;
    if (!extent.width || !extent.height || extent.width < caps.minImageExtent.width
        || extent.width > caps.maxImageExtent.width || extent.height < caps.minImageExtent.height
        || extent.height > caps.maxImageExtent.height)
        return VK_NOT_READY;
    if (!(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
        return VK_ERROR_FEATURE_NOT_PRESENT;

    static const VkCompositeAlphaFlagBitsKHR choices[] = {
        VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR,
        VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR};
    VkCompositeAlphaFlagBitsKHR alpha = {};
    for (size_t i = 0; i < sizeof choices / sizeof *choices; i++)
        if (caps.supportedCompositeAlpha & choices[i]) {
            alpha = choices[i];
            break;
        }
    if (!alpha)
        return VK_ERROR_FEATURE_NOT_PRESENT;
    uint32_t minimum = caps.minImageCount > 3 ? caps.minImageCount : 3;
    if (caps.maxImageCount && caps.maxImageCount < minimum)
        minimum = caps.maxImageCount;
    *info = (VkSwapchainCreateInfoKHR){
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = gpu->surface,
        .minImageCount = minimum,
        .imageFormat = VK_FORMAT_R8G8B8A8_UNORM,
        .imageColorSpace = color,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT
                      | (caps.supportedUsageFlags
                         & (VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)),
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = transform,
        .compositeAlpha = alpha,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR,
        .oldSwapchain = gpu->chain.handle};
    return VK_SUCCESS;
}

static VkResult init_images(struct world_gpu *gpu) {
    struct gpu_chain *chain = &gpu->chain;
    uint32_t count = 0;
    VkResult result = vkGetSwapchainImagesKHR(gpu->device, chain->handle, &count, nullptr);
    if (result != VK_SUCCESS || !count)
        return result == VK_SUCCESS ? VK_ERROR_INITIALIZATION_FAILED : result;
    VkImage *images = calloc(count, sizeof *images);
    chain->images = calloc(count, sizeof *chain->images);
    if (!images || !chain->images) {
        free(images);
        return VK_ERROR_OUT_OF_HOST_MEMORY;
    }
    result = vkGetSwapchainImagesKHR(gpu->device, chain->handle, &count, images);
    for (uint32_t i = 0; result == VK_SUCCESS && i < count; i++) {
        struct gpu_image *image = &chain->images[i];
        image->image = images[i];
        VkSemaphoreCreateInfo info = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkSemaphore ready;
        result = vkCreateSemaphore(gpu->device, &info, nullptr, &ready);
        if (result != VK_SUCCESS)
            break;
        image->ready = ready;
        chain->count++;
        if (!(chain->usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))
            continue;
        VkImageViewCreateInfo create = {
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = image->image,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,
            .format = VK_FORMAT_R8G8B8A8_UNORM,
            .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1}};
        VkImageView view;
        result = vkCreateImageView(gpu->device, &create, nullptr, &view);
        if (result == VK_SUCCESS)
            image->view = view;
    }
    free(images);
    return result;
}

static VkResult rebuild(struct world_gpu *gpu) {
    gpu->rebuild = true;
    VkSwapchainCreateInfoKHR info;
    VkResult result = configure(gpu, &info);
    if (result != VK_SUCCESS)
        return status(gpu, result);
    if (gpu->chain.handle && (result = gpu_idle(gpu)) != VK_SUCCESS)
        return result;
    VkSwapchainKHR next;
    result = vkCreateSwapchainKHR(gpu->device, &info, nullptr, &next);
    // The call retires oldSwapchain even if creation fails.
    drop_chain(gpu);
    if (result != VK_SUCCESS)
        return status(gpu, result);
    gpu->chain = (struct gpu_chain){.handle = next,
                                    .usage = info.imageUsage,
                                    .extent = info.imageExtent,
                                    .logical = gpu->wanted,
                                    .transform = info.preTransform};
    result = init_images(gpu);
    if (result != VK_SUCCESS) {
        drop_chain(gpu);
        return status(gpu, result);
    }
    gpu->generation++;
    gpu->rebuild = false;
    return VK_SUCCESS;
}

VkResult world_gpu_resize(struct world_gpu *gpu, const uint32_t pixels[2]) {
    if (gpu->lost)
        return VK_ERROR_DEVICE_LOST;
    if (!gpu->window || gpu->acquired)
        return VK_ERROR_INITIALIZATION_FAILED;
    gpu->wanted = (VkExtent2D){pixels[0], pixels[1]};
    return rebuild(gpu);
}

VkResult world_gpu_attach(struct world_gpu *gpu, ANativeWindow *window, const uint32_t pixels[2]) {
    if (gpu->lost)
        return VK_ERROR_DEVICE_LOST;
    if (!window || gpu->window)
        return VK_ERROR_INITIALIZATION_FAILED;
    ANativeWindow_acquire(window);
    VkAndroidSurfaceCreateInfoKHR create = {.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR,
                                            .window = window};
    VkSurfaceKHR surface;
    VkResult result = vkCreateAndroidSurfaceKHR(gpu->instance, &create, nullptr, &surface);
    if (result != VK_SUCCESS) {
        ANativeWindow_release(window);
        return status(gpu, result);
    }
    gpu->window = window;
    gpu->surface = surface;
    result = world_gpu_resize(gpu, pixels);
    if (result == VK_NOT_READY || result == VK_ERROR_OUT_OF_DATE_KHR)
        return VK_SUCCESS;
    if (result != VK_SUCCESS)
        gpu_release_surface(gpu);
    return result;
}

static VkImageLayout frame_layout(const struct gpu_chain *chain) {
    return (chain->usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL
                                                                : VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
}

static void transition(struct world_gpu *gpu, bool present) {
    VkImageLayout layout = frame_layout(&gpu->chain);
    VkAccessFlags access = layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL
                               ? VK_ACCESS_TRANSFER_WRITE_BIT
                               : VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkImageMemoryBarrier barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = present ? VK_ACCESS_MEMORY_WRITE_BIT : 0,
        .dstAccessMask = present ? 0 : access,
        .oldLayout = present ? layout : VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout = present ? VK_IMAGE_LAYOUT_PRESENT_SRC_KHR : layout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = gpu->chain.images[gpu->image].image,
        .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1}};
    vkCmdPipelineBarrier(gpu->slots[gpu->slot].command, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         present ? VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT : VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &barrier);
}

VkResult world_gpu_acquire(struct world_gpu *gpu, struct world_gpu_frame *frame) {
    if (gpu->lost)
        return VK_ERROR_DEVICE_LOST;
    if (!gpu->surface || gpu->acquired)
        return VK_ERROR_INITIALIZATION_FAILED;
    VkResult result;
    if (gpu->rebuild && (result = rebuild(gpu)) != VK_SUCCESS)
        return result;
    struct gpu_slot *slot = &gpu->slots[gpu->slot];
    result = finish_slot(gpu, slot);
    if (result != VK_SUCCESS)
        return result;
    result = vkResetCommandPool(gpu->device, slot->pool, 0);
    if (result != VK_SUCCESS)
        return status(gpu, result);
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    result = vkBeginCommandBuffer(slot->command, &begin);
    if (result != VK_SUCCESS)
        return status(gpu, result);
    result = vkAcquireNextImageKHR(gpu->device, gpu->chain.handle, bound_ns, slot->available, slot->acquired,
                                   &gpu->image);
    if (status(gpu, result) != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR)
        return result;
    gpu->acquired = true;
    slot->acquiring = true;
    if (gpu->image >= gpu->chain.count)
        return VK_ERROR_INITIALIZATION_FAILED;
    transition(gpu, false);
    const struct gpu_image *image = &gpu->chain.images[gpu->image];
    *frame = (struct world_gpu_frame){.device = gpu->device,
                                      .physical = gpu->physical,
                                      .capabilities = gpu->capabilities,
                                      .command = slot->command,
                                      .image = image->image,
                                      .view = image->view,
                                      .extent = gpu->chain.extent,
                                      .logical_extent = gpu->chain.logical,
                                      .format = VK_FORMAT_R8G8B8A8_UNORM,
                                      .transform = gpu->chain.transform,
                                      .usage = gpu->chain.usage,
                                      .layout = frame_layout(&gpu->chain),
                                      .shaders = gpu->shaders,
                                      .bundle = gpu->bundle,
                                      .game = &gpu->game,
                                      .slot = gpu->slot,
                                      .image_index = gpu->image,
                                      .generation = gpu->generation};
    return VK_SUCCESS;
}

VkResult world_gpu_submit(struct world_gpu *gpu) {
    if (gpu->lost)
        return VK_ERROR_DEVICE_LOST;
    if (!gpu->acquired || gpu->image >= gpu->chain.count)
        return VK_ERROR_INITIALIZATION_FAILED;
    struct gpu_slot *slot = &gpu->slots[gpu->slot];
    struct gpu_image *image = &gpu->chain.images[gpu->image];
    transition(gpu, true);
    VkResult result = vkEndCommandBuffer(slot->command);
    if (result != VK_SUCCESS)
        return status(gpu, result);
    VkPipelineStageFlags wait = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
                           .waitSemaphoreCount = 1,
                           .pWaitSemaphores = &slot->available,
                           .pWaitDstStageMask = &wait,
                           .commandBufferCount = 1,
                           .pCommandBuffers = &slot->command,
                           .signalSemaphoreCount = 1,
                           .pSignalSemaphores = &image->ready};
    result = vkQueueSubmit(gpu->queue, 1, &submit, slot->completed);
    if (result != VK_SUCCESS)
        return status(gpu, result);
    slot->submitting = true;
    gpu->acquired = false;
    gpu->slot = (gpu->slot + 1) % WORLD_GPU_SLOTS;
    VkPresentInfoKHR present = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                                .waitSemaphoreCount = 1,
                                .pWaitSemaphores = &image->ready,
                                .swapchainCount = 1,
                                .pSwapchains = &gpu->chain.handle,
                                .pImageIndices = &gpu->image};
    return status(gpu, vkQueuePresentKHR(gpu->queue, &present));
}
