// gpu/metal/src/{surface,resources,render}.rs and gpu/cells/src/lib.rs
#if EXACT_WORLD_METER || EXACT_WORLD_TERMINAL
#include "metal.h"
#include "metal-manifest.h"
#include <CoreGraphics/CoreGraphics.h>
#include <TargetConditionals.h>
#include <dispatch/dispatch.h>
#include <objc/runtime.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#if EXACT_WORLD_TERMINAL
#include "glyphs.h"
#include "../../surface/terminal.h"
#else
#include "../../surface/meter.h"
#endif

// Metal.framework exports a C constructor. Each message uses its method's ABI.
extern void *MTLCreateSystemDefaultDevice(void);
struct metal_clear { double red, green, blue, alpha; };
struct metal_region { size_t x, y, z, width, height, depth; };
#define MESSAGE(result, name, ...) \
    extern result name(void *, SEL __VA_OPT__(,) __VA_ARGS__) __asm__("_objc_msgSend")
MESSAGE(void *, object);
MESSAGE(void *, object_arg, const void *);
MESSAGE(void *, object_at, size_t);
MESSAGE(void *, object_error, void *, void **);
MESSAGE(void *, create_buffer, size_t, size_t);
MESSAGE(void *, texture_descriptor, size_t, size_t, size_t, BOOL);
MESSAGE(size_t, integer);
MESSAGE(BOOL, flag);
MESSAGE(void, send);
MESSAGE(void, set_object, const void *);
MESSAGE(void, set_integer, size_t);
MESSAGE(void, set_flag, BOOL);
MESSAGE(void, set_size, CGSize);
MESSAGE(void, set_color, struct metal_clear);
MESSAGE(void, set_texture, void *, size_t);
MESSAGE(void, upload_texture, struct metal_region, size_t, const void *, size_t);
MESSAGE(void, set_bytes, const void *, size_t, size_t);
MESSAGE(void, draw, size_t, size_t, size_t, size_t);
#undef MESSAGE

#define SEL_FOR(name) sel_registerName(name)
#define GET(receiver, name) object((receiver), SEL_FOR(name))
#define RELEASE(receiver) send((receiver), SEL_FOR("release"))

enum {
    R8_UNORM = 10, RGBA8_UNORM = 70, BGRA8_UNORM = 80,
    TEXTURE_2D = 2, TRIANGLE_STRIP = 4, LOAD_CLEAR = 2, STORE = 1,
    BLEND_ONE = 1, BLEND_ONE_MINUS_SOURCE_ALPHA = 5, COMMAND_COMPLETED = 4,
    DRAWABLES = 3
};

struct metal_flight {
    void *command;
#if EXACT_WORLD_TERMINAL
    void *cells;
    size_t size;
#endif
};

struct metal_atlas {
    void *texture;
    uint64_t revision;
    uint32_t width, height;
};

struct world_metal {
    void *layer, *device, *queue, *pipelines[2];
    _Atomic uint64_t extent;
    uint32_t index, mismatches;
    struct metal_flight flights[DRAWABLES];
    bool presented;
#if EXACT_WORLD_TERMINAL
    struct metal_atlas alpha, color;
#endif
};

static const uint8_t claim;
static const uint8_t shaders[] = {
#embed EXACT_WORLD_SHADERS
};

static void *new_function(void *device, struct metal_function source) {
    dispatch_data_t data = dispatch_data_create(source.library.at, source.library.size,
                                                nullptr, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
    if (!data)
        return nullptr;
    void *error = nullptr;
    void *library = object_error(device, SEL_FOR("newLibraryWithData:error:"), data, &error);
    dispatch_release(data);
    if (!library)
        return nullptr;
    void *name = object_arg(objc_getClass("NSString"), SEL_FOR("stringWithUTF8String:"), source.name);
    void *function = object_arg(library, SEL_FOR("newFunctionWithName:"), name);
    RELEASE(library);
    return function;
}

static void *color_attachment(void *descriptor) {
    return object_at(GET(descriptor, "colorAttachments"), SEL_FOR("objectAtIndexedSubscript:"), 0);
}

static void *new_pipeline(void *device, const struct metal_function *stages) {
    void *vertex = new_function(device, stages[0]);
    void *fragment = new_function(device, stages[1]);
    void *descriptor = GET(objc_getClass("MTLRenderPipelineDescriptor"), "new");
    void *color = color_attachment(descriptor);
    void *pipeline = nullptr;
    if (vertex && fragment && color) {
        set_object(descriptor, SEL_FOR("setVertexFunction:"), vertex);
        set_object(descriptor, SEL_FOR("setFragmentFunction:"), fragment);
        set_integer(color, SEL_FOR("setPixelFormat:"), BGRA8_UNORM);
        set_flag(color, SEL_FOR("setBlendingEnabled:"), true);
        set_integer(color, SEL_FOR("setSourceRGBBlendFactor:"), BLEND_ONE);
        set_integer(color, SEL_FOR("setSourceAlphaBlendFactor:"), BLEND_ONE);
        set_integer(color, SEL_FOR("setDestinationRGBBlendFactor:"), BLEND_ONE_MINUS_SOURCE_ALPHA);
        set_integer(color, SEL_FOR("setDestinationAlphaBlendFactor:"), BLEND_ONE_MINUS_SOURCE_ALPHA);
        void *error = nullptr;
        pipeline = object_error(device, SEL_FOR("newRenderPipelineStateWithDescriptor:error:"), descriptor, &error);
    }
    RELEASE(descriptor);
    RELEASE(vertex);
    RELEASE(fragment);
    return pipeline;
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

static void release_layer(void *layer) {
    RELEASE(layer);
}

void world_metal_close(struct world_metal *gpu) {
    if (!gpu)
        return;
    for (size_t i = 0; i < DRAWABLES; ++i) {
        RELEASE(gpu->flights[i].command);
#if EXACT_WORLD_TERMINAL
        RELEASE(gpu->flights[i].cells);
#endif
    }
#if EXACT_WORLD_TERMINAL
    RELEASE(gpu->alpha.texture);
    RELEASE(gpu->color.texture);
#endif
    RELEASE(gpu->pipelines[0]);
    RELEASE(gpu->pipelines[1]);
    if (gpu->layer) {
        objc_setAssociatedObject(gpu->layer, &claim, nullptr, OBJC_ASSOCIATION_RETAIN);
        if (pthread_main_np())
            release_layer(gpu->layer);
        else
            dispatch_async_f(dispatch_get_main_queue(), gpu->layer, release_layer);
    }
    RELEASE(gpu->queue);
    RELEASE(gpu->device);
    free(gpu);
}

const char *world_metal_open(struct world_metal **out, void *layer, uint32_t width, uint32_t height) {
    *out = nullptr;
    if (!layer || !pthread_main_np() || !width || !height)
        return "A Metal surface needs a sized view on the main thread";
    if (objc_getAssociatedObject(layer, &claim))
        return "Metal layer already attached to a device";
    struct metal_program program = {};
    struct metal_bytes bundle = {shaders, sizeof shaders};
#if EXACT_WORLD_TERMINAL
    const bool grid = true;
#else
    const bool grid = false;
#endif
    if (!metal_program_read(bundle, grid, TARGET_OS_SIMULATOR, &program))
        return "Metal shader bundle does not match the surface or target. Rebuild the app.";
    struct world_metal *gpu = calloc(1, sizeof *gpu);
    if (!gpu)
        return "Could not allocate a Metal surface";
    gpu->device = MTLCreateSystemDefaultDevice();
    gpu->queue = GET(gpu->device, "newCommandQueue");
    if (!gpu->queue) {
        world_metal_close(gpu);
        return "Metal device or command queue unavailable";
    }
    for (uint32_t i = 0; i < program.pipelines; ++i) {
        gpu->pipelines[i] = new_pipeline(gpu->device, &program.functions[2 * i]);
        if (!gpu->pipelines[i]) {
            world_metal_close(gpu);
            return "Metal could not create the surface render pipeline";
        }
    }
    CGColorSpaceRef color = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (!color) {
        world_metal_close(gpu);
        return "sRGB color space unavailable";
    }
    gpu->layer = GET(layer, "retain");
    objc_setAssociatedObject(layer, &claim, gpu->queue, OBJC_ASSOCIATION_RETAIN);
    set_integer(layer, SEL_FOR("setMaximumDrawableCount:"), DRAWABLES);
    set_integer(layer, SEL_FOR("setPixelFormat:"), BGRA8_UNORM);
    set_object(layer, SEL_FOR("setColorspace:"), color);
    CGColorSpaceRelease(color);
    set_flag(layer, SEL_FOR("setFramebufferOnly:"), false);
    set_flag(layer, SEL_FOR("setAllowsNextDrawableTimeout:"), true);
    set_object(layer, SEL_FOR("setDevice:"), gpu->device);
    world_metal_resize(gpu, width, height);
    *out = gpu;
    return nullptr;
}

struct metal_frame {
    void *command, *drawable, *encoder;
    struct metal_flight *flight;
};

static const char *begin_frame(struct world_metal *gpu, struct metal_clear clear, struct metal_frame *frame) {
    gpu->presented = false;
    frame->flight = &gpu->flights[gpu->index];
    void *previous = frame->flight->command;
    if (previous) {
        send(previous, SEL_FOR("waitUntilCompleted"));
        bool complete = integer(previous, SEL_FOR("status")) == COMMAND_COMPLETED;
        RELEASE(previous);
        frame->flight->command = nullptr;
        if (!complete)
            return "Metal failed to complete a surface frame";
    }
    frame->drawable = GET(gpu->layer, "nextDrawable");
    if (!frame->drawable)
        return nullptr;
    void *texture = GET(frame->drawable, "texture");
    if (!texture)
        return "Metal drawable texture unavailable";
    if (GET(frame->drawable, "layer") != gpu->layer)
        return nullptr;
    uint32_t width = (uint32_t)integer(texture, SEL_FOR("width"));
    uint32_t height = (uint32_t)integer(texture, SEL_FOR("height"));
    if (extent(width, height) != atomic_load(&gpu->extent)) {
        // The layer can still hand out the three old drawables and one pending update.
        if (++gpu->mismatches > DRAWABLES + 1)
            return "Metal drawable size differs from the surface size";
        return nullptr;
    }
    gpu->mismatches = 0;
    if (integer(texture, SEL_FOR("pixelFormat")) != BGRA8_UNORM
        || integer(texture, SEL_FOR("textureType")) != TEXTURE_2D
        || integer(texture, SEL_FOR("sampleCount")) != 1 || flag(texture, SEL_FOR("isFramebufferOnly")))
        return nullptr;
    frame->command = GET(gpu->queue, "commandBuffer");
    void *pass = GET(objc_getClass("MTLRenderPassDescriptor"), "renderPassDescriptor");
    void *color = color_attachment(pass);
    if (!frame->command || !color)
        return "Metal command buffer or color attachment unavailable";
    set_object(color, SEL_FOR("setTexture:"), texture);
    set_integer(color, SEL_FOR("setLoadAction:"), LOAD_CLEAR);
    set_integer(color, SEL_FOR("setStoreAction:"), STORE);
    set_color(color, SEL_FOR("setClearColor:"), clear);
    frame->encoder = object_arg(frame->command, SEL_FOR("renderCommandEncoderWithDescriptor:"), pass);
    return frame->encoder ? nullptr : "Metal render encoder unavailable";
}

static void present(struct world_metal *gpu, struct metal_frame *frame) {
    send(frame->encoder, SEL_FOR("endEncoding"));
    set_object(frame->command, SEL_FOR("presentDrawable:"), frame->drawable);
    frame->flight->command = GET(frame->command, "retain");
    send(frame->command, SEL_FOR("commit"));
    gpu->index = (gpu->index + 1) % DRAWABLES;
    gpu->presented = true;
}

bool world_metal_presented(const struct world_metal *gpu) {
    return gpu && gpu->presented;
}

static void draw_instances(void *encoder, void *pipeline, uint32_t bytes, uint32_t count) {
    set_object(encoder, SEL_FOR("setRenderPipelineState:"), pipeline);
    set_bytes(encoder, SEL_FOR("setVertexBytes:length:atIndex:"), &bytes, sizeof bytes, METAL_SIZES);
    draw(encoder, SEL_FOR("drawPrimitives:vertexStart:vertexCount:instanceCount:"), TRIANGLE_STRIP, 0, 4, count);
}

#if EXACT_WORLD_METER
const char *world_metal_meter(struct world_metal *gpu, const struct surface_bar *bar) {
    void *pool = GET(objc_getClass("NSAutoreleasePool"), "new");
    struct metal_frame frame = {};
    const char *error = begin_frame(gpu, (struct metal_clear){0.8f, 0.8f, 0.8f, 1}, &frame);
    if (frame.encoder) {
        set_bytes(frame.encoder, SEL_FOR("setVertexBytes:length:atIndex:"), bar, sizeof *bar, METAL_INSTANCES);
        draw_instances(frame.encoder, gpu->pipelines[0], sizeof *bar, 1);
        present(gpu, &frame);
    }
    send(pool, SEL_FOR("drain"));
    return error;
}
#endif

#if EXACT_WORLD_TERMINAL
static bool upload_atlas(struct world_metal *gpu, struct metal_atlas *dest,
                         struct terminal_atlas source, size_t format) {
    const uint8_t empty[4] = {};
    if (!source.width || !source.height) {
        source.width = source.height = 1;
        source.pixels = empty;
    }
    if (!source.pixels || source.width > 16384 || source.height > 16384)
        return false;
    if (dest->texture && source.width == dest->width && source.height == dest->height
        && source.revision == dest->revision)
        return true;
    // A submitted command retains its old texture until its last read has completed.
    void *descriptor = texture_descriptor(objc_getClass("MTLTextureDescriptor"),
                                         SEL_FOR("texture2DDescriptorWithPixelFormat:width:height:mipmapped:"),
                                         format, source.width, source.height, false);
    if (!descriptor)
        return false;
    set_integer(descriptor, SEL_FOR("setStorageMode:"), 0);
    set_integer(descriptor, SEL_FOR("setUsage:"), 1);
    void *texture = object_arg(gpu->device, SEL_FOR("newTextureWithDescriptor:"), descriptor);
    if (!texture)
        return false;
    struct metal_region region = {0, 0, 0, source.width, source.height, 1};
    size_t pitch = source.width * (format == R8_UNORM ? 1 : 4);
    upload_texture(texture, SEL_FOR("replaceRegion:mipmapLevel:withBytes:bytesPerRow:"),
                   region, 0, source.pixels, pitch);
    RELEASE(dest->texture);
    *dest = (struct metal_atlas){texture, source.revision, source.width, source.height};
    return true;
}

static bool upload_cells(struct world_metal *gpu, struct metal_flight *flight,
                         const struct surface_terminal_frame *frame, const struct surface_cell *cells,
                         uint32_t bytes) {
    bool fresh = !flight->cells || flight->size != bytes;
    if (fresh) {
        void *buffer = create_buffer(gpu->device, SEL_FOR("newBufferWithLength:options:"), bytes, 0);
        if (!buffer)
            return false;
        RELEASE(flight->cells);
        flight->cells = buffer;
        flight->size = bytes;
    }
    struct surface_cell *dest = GET(flight->cells, "contents");
    if (!dest)
        return false;
    // Each flight can be several updates behind the CPU's dirty rows.
    size_t stride = frame->columns * sizeof *cells;
    for (uint32_t y = 0; y < frame->rows; ++y) {
        size_t row = (size_t)y * frame->columns;
        if (fresh || memcmp(dest + row, cells + row, stride))
            memcpy(dest + row, cells + row, stride);
    }
    return true;
}

static const char *draw_grid(struct world_metal *gpu, struct metal_frame *frame,
                             const struct surface_terminal_frame *terminal,
                             const struct terminal_grid *grid) {
    uint64_t count = (uint64_t)terminal->columns * terminal->rows;
    if (!count)
        return nullptr;
    if (!grid->cells || count > UINT32_MAX / sizeof *grid->cells)
        return "Invalid terminal cell buffer";
    uint32_t bytes = (uint32_t)(count * sizeof *grid->cells);
    if (!upload_cells(gpu, frame->flight, terminal, grid->cells, bytes))
        return "Could not upload terminal cells";
    if (!upload_atlas(gpu, &gpu->alpha, grid->alpha, R8_UNORM)
        || !upload_atlas(gpu, &gpu->color, grid->color, RGBA8_UNORM))
        return "Could not upload terminal glyphs";
    void *encoder = frame->encoder;
    set_bytes(encoder, SEL_FOR("setVertexBuffer:offset:atIndex:"), frame->flight->cells, 0, METAL_INSTANCES);
    set_bytes(encoder, SEL_FOR("setVertexBytes:length:atIndex:"), &terminal->uniform, sizeof terminal->uniform, 0);
    set_bytes(encoder, SEL_FOR("setFragmentBytes:length:atIndex:"), &terminal->uniform, sizeof terminal->uniform, 0);
    draw_instances(encoder, gpu->pipelines[0], bytes, (uint32_t)count);
    set_texture(encoder, SEL_FOR("setFragmentTexture:atIndex:"), gpu->alpha.texture, 0);
    set_texture(encoder, SEL_FOR("setFragmentTexture:atIndex:"), gpu->color.texture, 1);
    draw_instances(encoder, gpu->pipelines[1], bytes, (uint32_t)count);
    return nullptr;
}

const char *world_metal_terminal(struct world_metal *gpu, const struct surface_terminal_frame *terminal,
                                 const struct terminal_grid *grid) {
    void *pool = GET(objc_getClass("NSAutoreleasePool"), "new");
    struct metal_frame frame = {};
    const char *error = begin_frame(gpu, (struct metal_clear){0.05f, 0.05f, 0.07f, 1}, &frame);
    if (frame.encoder) {
        error = draw_grid(gpu, &frame, terminal, grid);
        if (error)
            send(frame.encoder, SEL_FOR("endEncoding"));
        else
            present(gpu, &frame);
    }
    send(pool, SEL_FOR("drain"));
    return error;
}
#endif
#endif
