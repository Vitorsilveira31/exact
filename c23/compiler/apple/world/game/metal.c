// gpu/metal/src/{host,surface,ffi/present}.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "runtime.h"
#include <CoreGraphics/CoreGraphics.h>
#include <TargetConditionals.h>
#include <dispatch/dispatch.h>
#include <objc/objc-sync.h>
#include <pthread.h>

extern void *MTLCreateSystemDefaultDevice(void);
extern BOOL MPSSupportsMTLDevice(void *);
MESSAGE(void, set_size, CGSize);
MESSAGE(void, scale_image, void *, void *, void *);

static const uint8_t claim;
static const uint8_t shaders[] = {
#embed EXACT_WORLD_SHADERS
};

bool world_metal_indirect(struct world_metal *gpu) {
    return gpu && (supports(gpu->device, SEL_FOR("supportsFamily:"), 1003)
                   || supports(gpu->device, SEL_FOR("supportsFamily:"), 2002));
}

bool world_metal_astc(struct world_metal *gpu) {
    return gpu && supports(gpu->device, SEL_FOR("supportsFamily:"), 1002);
}

static uint64_t extent(uint32_t width, uint32_t height) {
    return ((uint64_t)width << 32) | height;
}

void world_metal_resize(struct world_metal *gpu, uint32_t width, uint32_t height) {
    if (!gpu || !width || !height)
        return;
    set_size(gpu->layer, SEL_FOR("setDrawableSize:"), CGSizeMake(width, height));
    atomic_store(&gpu->extent, extent(width, height));
}

static bool swap_claim(void *layer, void *old, void *next) {
    objc_sync_enter(layer);
    bool change = objc_getAssociatedObject(layer, &claim) == old;
    if (change)
        objc_setAssociatedObject(layer, &claim, next, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_sync_exit(layer);
    return change;
}

static void release_layer(void *layer) {
    RELEASE(layer);
}

void world_metal_close(struct world_metal *gpu) {
    if (!gpu)
        return;
    metal_resources_drop(gpu);
    game_metal_bundle_close(&gpu->shaders);
    for (uint32_t i = 0; i < FLIGHT_COUNT; ++i) {
        RELEASE(gpu->flights[i]);
        metal_recycle(&gpu->uploads[i], true);
    }
#if GAME_METAL_COMPUTE
    for (uint32_t i = 0; i < FLIGHT_COUNT; ++i)
        RELEASE(gpu->scratch[i]);
    RELEASE(gpu->clamp);
#endif
    if (gpu->layer) {
        swap_claim(gpu->layer, gpu->queue, nullptr);
        if (pthread_main_np())
            release_layer(gpu->layer);
        else
            dispatch_async_f(dispatch_get_main_queue(), gpu->layer, release_layer);
    }
    RELEASE(gpu->scaler);
    RELEASE(gpu->no_depth);
    RELEASE(gpu->queue);
    RELEASE(gpu->device);
    free(gpu);
}

const char *world_metal_open(struct world_metal **out, void *layer, uint32_t width, uint32_t height) {
    *out = nullptr;
    if (!layer || !pthread_main_np() || !width || !height)
        return "A Metal game needs a sized view on the main thread";
    struct world_metal *gpu = calloc(1, sizeof *gpu);
    if (!gpu)
        return "Could not allocate the Metal device";
    const char *error = game_metal_bundle_open(&gpu->shaders, shaders, sizeof shaders, TARGET_OS_SIMULATOR);
    if (error) {
        free(gpu);
        return error;
    }
    gpu->device = MTLCreateSystemDefaultDevice();
    gpu->queue = GET(gpu->device, "newCommandQueue");
    if (!gpu->queue) {
        world_metal_close(gpu);
        return "Metal device or command queue unavailable";
    }
    // Metal Simulator requires a concrete state even for passes without a depth attachment.
    void *descriptor = GET(objc_getClass("MTLDepthStencilDescriptor"), "new");
    if (descriptor) {
        gpu->no_depth = object_arg(gpu->device, SEL_FOR("newDepthStencilStateWithDescriptor:"), descriptor);
        RELEASE(descriptor);
    }
    if (!gpu->no_depth) {
        world_metal_close(gpu);
        return "Metal depth state allocation failed";
    }
    if (!supports(gpu->device, SEL_FOR("supportsTextureSampleCount:"), 4)) {
        world_metal_close(gpu);
        return "Metal device lacks baseline four-sample textures";
    }
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (!space || !swap_claim(layer, nullptr, gpu->queue)) {
        world_metal_close(gpu);
        if (!space)
            return "sRGB color space unavailable";
        CGColorSpaceRelease(space);
        return "Metal layer already attached to a device";
    }
    gpu->layer = GET(layer, "retain");
    set_integer(layer, SEL_FOR("setMaximumDrawableCount:"), FLIGHT_COUNT);
    set_integer(layer, SEL_FOR("setPixelFormat:"), metal_pixel_format(GAME_BGRA8_UNORM));
    set_object(layer, SEL_FOR("setColorspace:"), space);
    CGColorSpaceRelease(space);
    set_flag(layer, SEL_FOR("setFramebufferOnly:"), false);
    set_flag(layer, SEL_FOR("setAllowsNextDrawableTimeout:"), true);
    set_object(layer, SEL_FOR("setDevice:"), gpu->device);
    world_metal_resize(gpu, width, height);
    *out = gpu;
    return nullptr;
}

static const char *present(struct world_metal *gpu, void *command, const struct game_command *cmd) {
    const struct resource *image = metal_resource(gpu, GAME_TEXTURE, cmd->present.texture);
    if (!image || image->texture.format != GAME_BGRA8_UNORM || image->texture.samples != 1
        || !(image->texture.usage & GAME_COPY_SRC))
        return "Invalid Metal presentation texture";
    void *drawable = GET(gpu->layer, "nextDrawable");
    if (!drawable || GET(drawable, "layer") != gpu->layer)
        return nullptr;
    void *target = GET(drawable, "texture");
    if (!target)
        return "Metal drawable texture unavailable";
    uint32_t width = (uint32_t)integer(target, SEL_FOR("width"));
    uint32_t height = (uint32_t)integer(target, SEL_FOR("height"));
    if (extent(width, height) != atomic_load(&gpu->extent)) {
        if (++gpu->mismatches > FLIGHT_COUNT + 1)
            return "Metal drawable size differs from the game view size";
        return nullptr;
    }
    gpu->mismatches = 0;
    if (integer(target, SEL_FOR("pixelFormat")) != metal_pixel_format(GAME_BGRA8_UNORM)
        || integer(target, SEL_FOR("sampleCount")) != 1 || flag(target, SEL_FOR("isFramebufferOnly")))
        return nullptr;
    if (width == image->texture.width && height == image->texture.height) {
        const char *error = metal_copy(command, image->native, (struct game_rect){0, 0, width, height}, target, 0, 0);
        if (error)
            return error;
    } else {
        if (width < image->texture.width || height < image->texture.height)
            return nullptr;
        if (!gpu->scaler) {
            if (!MPSSupportsMTLDevice(gpu->device))
                return "Metal image scaling unavailable on this device";
            void *scale = GET(objc_getClass("MPSImageBilinearScale"), "alloc");
            gpu->scaler = object_arg(scale, SEL_FOR("initWithDevice:"), gpu->device);
            if (!gpu->scaler)
                return "Could not create the Metal image scaler";
            set_integer(gpu->scaler, SEL_FOR("setEdgeMode:"), 1);
        }
        scale_image(gpu->scaler, SEL_FOR("encodeToCommandBuffer:sourceTexture:destinationTexture:"),
                    command, image->native, target);
    }
    set_object(command, SEL_FOR("presentDrawable:"), drawable);
    gpu->presented = true;
    return nullptr;
}

bool world_metal_presented(const struct world_metal *gpu) {
    return gpu && gpu->presented;
}

static const char *submit(struct world_metal *gpu, const struct game_frame *frame) {
    gpu->presented = false;
    if (frame->generation < gpu->generation)
        return "Stale Metal game frame";
    if (frame->generation != gpu->generation) {
        metal_resources_drop(gpu);
        gpu->generation = frame->generation;
    }
    void *previous = gpu->flights[gpu->flight];
    if (previous) {
        send(previous, SEL_FOR("waitUntilCompleted"));
        bool completed = integer(previous, SEL_FOR("status")) == 4;
        RELEASE(previous);
        gpu->flights[gpu->flight] = nullptr;
        if (!completed)
            return "Metal failed to complete a game frame";
    }
    metal_recycle(&gpu->uploads[gpu->flight], false);
    void *command = GET(gpu->queue, "commandBuffer");
    if (!command)
        return "Metal command buffer unavailable";
#if GAME_METAL_COMPUTE
    gpu->cursor = 0;
#endif
    for (uint32_t i = 0; i < frame->count; ++i) {
        const struct game_command *cmd = &frame->commands[i];
        const char *error;
        switch (cmd->op) {
        case GAME_BEGIN_RENDER_PASS:
            error = metal_render(gpu, command, frame, &i);
            break;
#if GAME_METAL_COMPUTE
        case GAME_BEGIN_COMPUTE_PASS:
            error = metal_compute(gpu, command, frame, &i);
            break;
#endif
        case GAME_WRITE_BUFFER:
        case GAME_WRITE_TEXTURE:
        case GAME_COPY_TEXTURE:
            error = metal_transfer(gpu, command, frame, &i);
            break;
        case GAME_PRESENT:
            if (i + 1 != frame->count || cmd->present.surface != 1)
                return "Unexpected Metal presentation command";
            error = present(gpu, command, cmd);
            break;
        default:
            error = metal_update(gpu, cmd);
            break;
        }
        if (error)
            return error;
    }
    // A hidden layer can decline its drawable. Uploads still belong to the next frame.
    gpu->flights[gpu->flight] = GET(command, "retain");
    send(command, SEL_FOR("commit"));
    gpu->flight = (gpu->flight + 1) % FLIGHT_COUNT;
    return nullptr;
}

const char *world_metal_frame(struct world_metal *gpu, const struct game_frame *frame) {
    void *pool = GET(objc_getClass("NSAutoreleasePool"), "new");
    const char *error = submit(gpu, frame);
    send(pool, SEL_FOR("drain"));
    return error;
}
#endif
