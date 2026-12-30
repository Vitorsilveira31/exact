// gpu/metal/src/resources.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "runtime.h"
#include <CommonCrypto/CommonDigest.h>
#include <dispatch/dispatch.h>

size_t metal_pixel_format(enum game_format format) {
    static const uint16_t formats[] = {70, 71, 80, 81, 252, 10, 115, 65, 53, 55, 204, 186, 212, 194, 152, 153};
    return format < sizeof formats / sizeof *formats ? formats[format] : 0;
}

static uint64_t identity(enum game_kind kind, uint32_t handle) {
    return ((uint64_t)kind << 32) | handle;
}

// A game reserves disjoint ranges for its producers. Store only the live handles.
static size_t lower_bound(struct world_metal *gpu, uint64_t key) {
    size_t lo = 0, hi = gpu->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (gpu->resources[mid].key < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

struct resource *metal_resource(struct world_metal *gpu, enum game_kind kind, uint32_t handle) {
    uint64_t key = identity(kind, handle);
    size_t i = lower_bound(gpu, key);
    return i < gpu->count && gpu->resources[i].key == key ? &gpu->resources[i] : nullptr;
}

static void release_resource(struct resource *r) {
    RELEASE(r->native);
    switch ((enum game_kind)(r->key >> 32)) {
    case GAME_BIND_GROUP:
        for (uint32_t i = 0; i < r->group.count; ++i)
            RELEASE(r->group.entries[i].native);
        free(r->group.entries);
        break;
    case GAME_BIND_GROUP_LAYOUT:
        free(r->layout.entries);
        break;
    case GAME_PIPELINE_LAYOUT:
        free(r->pipeline_layout.groups);
        break;
    case GAME_RENDER_PIPELINE:
        RELEASE(r->pipeline.depth_state);
        break;
    default:
        break;
    }
}

void metal_resources_drop(struct world_metal *gpu) {
    for (size_t i = 0; i < gpu->count; ++i)
        release_resource(&gpu->resources[i]);
    free(gpu->resources);
    gpu->resources = nullptr;
    gpu->capacity = gpu->count = 0;
}

static bool texture(struct world_metal *gpu, const struct game_command *cmd, struct resource *out) {
    uint32_t samples = cmd->texture.samples, layers = cmd->texture.layers;
    uint32_t width = cmd->texture.width, height = cmd->texture.height;
    uint32_t levels = 1;
#if EXACT_WORLD_PLANT_LIFE
    if (cmd->texture.levels)
        levels = cmd->texture.levels;
#endif
    size_t format = metal_pixel_format(cmd->texture.format);
    if (!width || !height || width > 16384 || height > 16384 || !format || layers > 2048
        || levels > 15 || ((width | height) >> (levels - 1)) == 0
        || (samples != 1 && (layers || levels != 1 || (samples != 2 && samples != 4 && samples != 8))))
        return false;
    if (cmd->texture.format >= GAME_ASTC4X4_UNORM && cmd->texture.format <= GAME_ASTC8X8_SRGB
        && !world_metal_astc(gpu))
        return false;
    if (cmd->texture.format >= GAME_BC7_UNORM) {
        SEL bc = SEL_FOR("supportsBCTextureCompression");
        if (!responds(gpu->device, SEL_FOR("respondsToSelector:"), bc) || !flag(gpu->device, bc))
            return false;
    }
    if (samples > 1 && !supports(gpu->device, SEL_FOR("supportsTextureSampleCount:"), samples))
        return false;
    void *desc = new_texture(objc_getClass("MTLTextureDescriptor"),
                             SEL_FOR("texture2DDescriptorWithPixelFormat:width:height:mipmapped:"),
                             format, width, height, false);
    if (!desc)
        return false;
    uint32_t usage = cmd->texture.usage;
    size_t flags = (usage & GAME_TEXTURE_BINDING ? 1 : 0) | (usage & GAME_RENDER_ATTACHMENT ? 4 : 0);
    set_integer(desc, SEL_FOR("setUsage:"), flags);
    set_integer(desc, SEL_FOR("setStorageMode:"), 2); // private, populated by the blit encoder
    set_integer(desc, SEL_FOR("setMipmapLevelCount:"), levels);
    if (layers) {
        set_integer(desc, SEL_FOR("setTextureType:"), 3);
        set_integer(desc, SEL_FOR("setArrayLength:"), layers);
    } else if (samples > 1) {
        set_integer(desc, SEL_FOR("setTextureType:"), 4);
        set_integer(desc, SEL_FOR("setSampleCount:"), samples);
    }
    out->native = object_arg(gpu->device, SEL_FOR("newTextureWithDescriptor:"), desc);
    out->texture = (typeof(out->texture)){width, height, layers, usage, samples, levels, cmd->texture.format};
    return out->native != nullptr;
}

static bool sampler(struct world_metal *gpu, const struct game_command *cmd, struct resource *out) {
    const size_t modes[] = {0, 2, 3};
    if (cmd->sampler.address > 2 || cmd->sampler.min > 1 || cmd->sampler.mag > 1 || cmd->sampler.mipmap > 1)
        return false;
#if EXACT_WORLD_PLANT_LIFE
    if (cmd->sampler.anisotropy > 16 || (cmd->sampler.comparison && cmd->sampler.compare > GAME_ALWAYS))
        return false;
#endif
    size_t address = modes[cmd->sampler.address];
    void *desc = GET(objc_getClass("MTLSamplerDescriptor"), "new");
    if (!desc)
        return false;
    set_integer(desc, SEL_FOR("setSAddressMode:"), address);
    set_integer(desc, SEL_FOR("setTAddressMode:"), address);
    set_integer(desc, SEL_FOR("setRAddressMode:"), address);
    set_integer(desc, SEL_FOR("setMinFilter:"), cmd->sampler.min);
    set_integer(desc, SEL_FOR("setMagFilter:"), cmd->sampler.mag);
    set_integer(desc, SEL_FOR("setMipFilter:"), 1 + cmd->sampler.mipmap);
#if EXACT_WORLD_PLANT_LIFE
    if (cmd->sampler.anisotropy)
        set_integer(desc, SEL_FOR("setMaxAnisotropy:"), cmd->sampler.anisotropy);
    if (cmd->sampler.comparison)
        set_integer(desc, SEL_FOR("setCompareFunction:"), cmd->sampler.compare);
#endif
    out->native = object_arg(gpu->device, SEL_FOR("newSamplerStateWithDescriptor:"), desc);
    RELEASE(desc);
    return out->native != nullptr;
}

static const struct game_binding_layout *binding(const struct resource *layout, uint32_t number) {
    for (uint32_t i = 0; i < layout->layout.count; ++i)
        if (layout->layout.entries[i].binding == number)
            return &layout->layout.entries[i];
    return nullptr;
}

static bool group(struct world_metal *gpu, const struct game_command *cmd, struct resource *out) {
    const struct resource *layout = metal_resource(gpu, GAME_BIND_GROUP_LAYOUT, cmd->group.layout);
    if (!layout || layout->layout.count != cmd->group.count)
        return false;
    out->group.layout = cmd->group.layout;
    out->group.entries = calloc(cmd->group.count, sizeof *out->group.entries);
    if (cmd->group.count && !out->group.entries)
        return false;
    for (uint32_t i = 0; i < cmd->group.count; ++i) {
        struct game_binding item = cmd->group.entries[i];
        const struct game_binding_layout *type = binding(layout, item.binding);
        const struct resource *resource = metal_resource(gpu, item.kind, item.handle);
        if (!type || !resource || !resource->native)
            return false;
        for (uint32_t j = 0; j < i; ++j)
            if (cmd->group.entries[j].binding == item.binding)
                return false;
        switch (type->kind) {
        case GAME_UNIFORM:
        case GAME_STORAGE_READ:
        case GAME_STORAGE_READ_WRITE:
            if (item.kind != GAME_BUFFER || item.offset >= resource->buffer.size
                || !item.size || item.size > resource->buffer.size - item.offset)
                return false;
            break;
        case GAME_SAMPLER_BINDING:
        case GAME_COMPARISON_SAMPLER:
            if (item.kind != GAME_SAMPLER)
                return false;
            break;
        default:
            if (item.kind != GAME_TEXTURE_VIEW || !(resource->texture.usage & GAME_TEXTURE_BINDING))
                return false;
        }
        out->group.entries[i] = (struct bound_item){item, GET(resource->native, "retain")};
        ++out->group.count;
    }
    return true;
}

void *metal_function(void *device, struct slice bytes, const char *symbol) {
    dispatch_data_t data = dispatch_data_create(bytes.at, bytes.length, nullptr, DISPATCH_DATA_DESTRUCTOR_DEFAULT);
    if (!data)
        return nullptr;
    void *error = nullptr;
    void *library = object_error(device, SEL_FOR("newLibraryWithData:error:"), data, &error);
    dispatch_release(data);
    if (!library)
        return nullptr;
    void *name = object_arg(objc_getClass("NSString"), SEL_FOR("stringWithUTF8String:"), symbol);
    void *function = object_arg(library, SEL_FOR("newFunctionWithName:"), name);
    RELEASE(library);
    return function;
}

static void hash_word(CC_SHA256_CTX *hash, uint64_t value, CC_LONG width) {
    CC_SHA256_Update(hash, &value, width);
}

static const struct game_metal_variant *variant_for(const struct game_metal_bundle *bundle,
                                                    struct slice key, const struct game_pipeline *desc) {
    static const char prefix[] = "exact-gpu-vertex-layouts-v1";
    CC_SHA256_CTX hash;
    CC_SHA256_Init(&hash);
    CC_SHA256_Update(&hash, prefix, sizeof prefix);
    hash_word(&hash, desc->vertex_count, 8);
    for (uint32_t i = 0; i < desc->vertex_count; ++i) {
        const struct game_vertex_layout *layout = &desc->vertices[i];
        hash_word(&hash, layout->stride, 8);
        hash_word(&hash, layout->instance, 1);
        hash_word(&hash, layout->count, 8);
        for (uint32_t j = 0; j < layout->count; ++j) {
            const struct game_attribute *a = &layout->attributes[j];
            hash_word(&hash, a->format, 1);
            hash_word(&hash, a->offset, 8);
            hash_word(&hash, a->location, 4);
        }
    }
    uint8_t digest[32];
    CC_SHA256_Final(digest, &hash);
    for (uint32_t i = 0; i < bundle->variant_count; ++i) {
        const struct game_metal_variant *v = &bundle->variants[i];
        if (slice_equal(key, v->key) && !memcmp(digest, v->layout_hash.at, 32))
            return v;
    }
    return nullptr;
}

static bool stage_layout(struct world_metal *gpu, const struct resource *layout,
                         const struct game_metal_stage *stage) {
    if (!stage)
        return false;
    for (uint32_t i = 0; i < stage->binding_count; ++i) {
        const struct game_metal_binding *b = &stage->bindings[i];
        if (b->group >= layout->pipeline_layout.count)
            return false;
        uint32_t handle = layout->pipeline_layout.groups[b->group];
        const struct resource *group = metal_resource(gpu, GAME_BIND_GROUP_LAYOUT, handle);
        const struct game_binding_layout *item = group ? binding(group, b->binding) : nullptr;
        if (!item || (item->visibility != stage->stage
                      && !(item->visibility == GAME_VERTEX_FRAGMENT && stage->stage != GAME_COMPUTE)))
            return false;
        if (item->kind != b->kind && !(item->kind == GAME_TEXTURE_SAMPLE && b->kind == GAME_TEXTURE_UNFILTERABLE))
            return false;
    }
    return true;
}

static bool blend_state(void *color, const struct game_pipeline *d) {
    if (!d->blend)
        return true;
    const uint8_t factors[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12};
    if (d->color.src >= sizeof factors || d->color.dst >= sizeof factors || d->alpha.src >= sizeof factors
        || d->alpha.dst >= sizeof factors || d->color.operation > 4 || d->alpha.operation > 4)
        return false;
    set_flag(color, SEL_FOR("setBlendingEnabled:"), true);
    set_integer(color, SEL_FOR("setSourceRGBBlendFactor:"), factors[d->color.src]);
    set_integer(color, SEL_FOR("setDestinationRGBBlendFactor:"), factors[d->color.dst]);
    set_integer(color, SEL_FOR("setRgbBlendOperation:"), d->color.operation);
    set_integer(color, SEL_FOR("setSourceAlphaBlendFactor:"), factors[d->alpha.src]);
    set_integer(color, SEL_FOR("setDestinationAlphaBlendFactor:"), factors[d->alpha.dst]);
    set_integer(color, SEL_FOR("setAlphaBlendOperation:"), d->alpha.operation);
    return true;
}

static bool pipeline(struct world_metal *gpu, const struct game_pipeline *d, struct resource *out) {
    const struct resource *shader = metal_resource(gpu, GAME_SHADER_MODULE, d->shader);
    const struct resource *layout = metal_resource(gpu, GAME_PIPELINE_LAYOUT, d->layout);
    if (!shader || !layout || d->vertex_count > VERTEX_COUNT || d->topology > GAME_TRIANGLE_STRIP
        || d->cull > 2 || !d->samples || !metal_pixel_format(d->format) || d->compare > GAME_ALWAYS)
        return false;
    const struct game_metal_variant *variant = variant_for(&gpu->shaders, shader->shader, d);
    if (!variant)
        return false;
    const struct game_metal_stage *vertex = game_metal_entry(variant, GAME_VERTEX, text_of(d->vertex));
    const struct game_metal_stage *fragment = game_metal_entry(variant, GAME_FRAGMENT, text_of(d->fragment));
    bool depth_only = d->format == GAME_DEPTH32_FLOAT;
    if ((depth_only && (!d->depth || d->write_mask)) || (!depth_only && !d->fragment.length)
        || !stage_layout(gpu, layout, vertex) || (d->fragment.length && !stage_layout(gpu, layout, fragment))
        || vertex->vertex_count != d->vertex_count)
        return false;
    out->pipeline.vertex = vertex;
    out->pipeline.fragment = fragment;
    out->pipeline.topology = d->topology;
    out->pipeline.cull = d->cull;
    out->pipeline.clockwise = d->clockwise;
    out->pipeline.samples = d->samples;
    out->pipeline.format = d->format;
    out->pipeline.depth = d->depth;
#if EXACT_WORLD_PLANT_LIFE
    out->pipeline.bias_slope = d->bias_slope;
#endif
    out->pipeline.group_count = layout->pipeline_layout.count;
    for (uint32_t i = 0; i < layout->pipeline_layout.count; ++i)
        out->pipeline.groups[i] = layout->pipeline_layout.groups[i];
    if (d->depth) {
        void *state = GET(objc_getClass("MTLDepthStencilDescriptor"), "new");
        if (!state)
            return false;
        set_integer(state, SEL_FOR("setDepthCompareFunction:"), d->compare);
        set_flag(state, SEL_FOR("setDepthWriteEnabled:"), d->depth_write);
        out->pipeline.depth_state = object_arg(gpu->device, SEL_FOR("newDepthStencilStateWithDescriptor:"), state);
        RELEASE(state);
        if (!out->pipeline.depth_state)
            return false;
    }
    void *desc = GET(objc_getClass("MTLRenderPipelineDescriptor"), "new");
    void *color = depth_only ? nullptr : color_attachment(desc);
    void *vs = metal_function(gpu->device, vertex->library, vertex->function);
    void *fs = fragment ? metal_function(gpu->device, fragment->library, fragment->function) : nullptr;
    if (desc && vs && (!fragment || fs) && (depth_only || (color && blend_state(color, d)))) {
        set_object(desc, SEL_FOR("setVertexFunction:"), vs);
        if (fs)
            set_object(desc, SEL_FOR("setFragmentFunction:"), fs);
        set_integer(desc, SEL_FOR("setRasterSampleCount:"), d->samples);
        if (d->depth)
            set_integer(desc, SEL_FOR("setDepthAttachmentPixelFormat:"), metal_pixel_format(GAME_DEPTH32_FLOAT));
        if (color) {
            set_integer(color, SEL_FOR("setPixelFormat:"), metal_pixel_format(d->format));
            set_integer(color, SEL_FOR("setWriteMask:"), __builtin_bitreverse32(d->write_mask) >> 28);
        }
        void *error = nullptr;
        out->native = object_error(gpu->device, SEL_FOR("newRenderPipelineStateWithDescriptor:error:"), desc, &error);
    }
    RELEASE(vs);
    RELEASE(fs);
    RELEASE(desc);
    return out->native != nullptr;
}

#if GAME_METAL_COMPUTE
static bool compute_pipeline(struct world_metal *gpu, const struct game_command *cmd, struct resource *out) {
    const struct resource *shader = metal_resource(gpu, GAME_SHADER_MODULE, cmd->compute_pipeline.shader);
    const struct resource *layout = metal_resource(gpu, GAME_PIPELINE_LAYOUT, cmd->compute_pipeline.layout);
    if (!shader || !layout)
        return false;
    const struct game_metal_variant *variant = variant_for(&gpu->shaders, shader->shader, &(struct game_pipeline){});
    if (!variant)
        return false;
    struct slice name = text_of(cmd->compute_pipeline.entry);
    const struct game_metal_stage *stage = game_metal_entry(variant, GAME_COMPUTE, name);
    if (!stage_layout(gpu, layout, stage))
        return false;
    void *function = metal_function(gpu->device, stage->library, stage->function);
    if (!function)
        return false;
    void *error = nullptr;
    out->native = object_error(gpu->device, SEL_FOR("newComputePipelineStateWithFunction:error:"), function, &error);
    RELEASE(function);
    if (!out->native)
        return false;
    size_t limit = integer(out->native, SEL_FOR("maxTotalThreadsPerThreadgroup"));
    for (uint32_t i = 0; i < 3; ++i) {
        if (!stage->workgroup[i] || stage->workgroup[i] > limit)
            return false;
        limit /= stage->workgroup[i];
    }
    out->pipeline.compute = stage;
    out->pipeline.group_count = layout->pipeline_layout.count;
    for (uint32_t i = 0; i < layout->pipeline_layout.count; ++i)
        out->pipeline.groups[i] = layout->pipeline_layout.groups[i];
    return true;
}
#endif

static bool create(struct world_metal *gpu, const struct game_command *cmd, struct resource *out) {
    switch (cmd->op) {
    case GAME_CREATE_BUFFER:
        out->buffer.size = cmd->buffer.size;
        out->buffer.usage = cmd->buffer.usage;
        if (!out->buffer.size || out->buffer.size > integer(gpu->device, SEL_FOR("maxBufferLength")))
            return false;
        out->native = new_buffer(gpu->device, SEL_FOR("newBufferWithLength:options:"), out->buffer.size, 0);
        return out->native != nullptr;
    case GAME_CREATE_TEXTURE:
        return texture(gpu, cmd, out);
    case GAME_CREATE_TEXTURE_VIEW: {
        const struct resource *texture = metal_resource(gpu, GAME_TEXTURE, cmd->texture_view);
        if (!texture)
            return false;
        out->texture = texture->texture;
        out->native = GET(texture->native, "retain");
        return true;
    }
    case GAME_CREATE_SAMPLER:
        return sampler(gpu, cmd, out);
    case GAME_CREATE_BAKED_SHADER_MODULE: {
        const struct shader_selection *row = shader_select(gpu->shaders.rows, gpu->shaders.row_count,
                                                         text_of(cmd->shader.name), cmd->shader.words,
                                                         cmd->shader.count);
        if (!row)
            return false;
        out->shader = row->key;
        return true;
    }
    case GAME_CREATE_BIND_GROUP_LAYOUT:
        out->layout.count = cmd->group_layout.count;
        if (out->layout.count) {
            size_t bytes = sizeof *out->layout.entries * out->layout.count;
            out->layout.entries = malloc(bytes);
            if (!out->layout.entries)
                return false;
            memcpy(out->layout.entries, cmd->group_layout.entries, bytes);
        }
        return true;
    case GAME_CREATE_BIND_GROUP:
        return group(gpu, cmd, out);
    case GAME_CREATE_PIPELINE_LAYOUT:
        out->pipeline_layout.count = cmd->pipeline_layout.count;
        if (out->pipeline_layout.count > GROUP_COUNT)
            return false;
        if (out->pipeline_layout.count) {
            size_t bytes = sizeof *out->pipeline_layout.groups * out->pipeline_layout.count;
            out->pipeline_layout.groups = malloc(bytes);
            if (!out->pipeline_layout.groups)
                return false;
            memcpy(out->pipeline_layout.groups, cmd->pipeline_layout.groups, bytes);
        }
        return true;
    case GAME_CREATE_RENDER_PIPELINE:
        return pipeline(gpu, &cmd->pipeline, out);
#if GAME_METAL_COMPUTE
    case GAME_CREATE_COMPUTE_PIPELINE:
        return compute_pipeline(gpu, cmd, out);
#endif
    default:
        return false;
    }
}

const char *metal_update(struct world_metal *gpu, const struct game_command *cmd) {
    enum game_kind kind;
    if (cmd->op == GAME_DESTROY)
        kind = cmd->destroy;
    else if (cmd->op == GAME_CREATE_BAKED_SHADER_MODULE)
        kind = GAME_SHADER_MODULE;
#if GAME_METAL_COMPUTE
    else if (cmd->op == GAME_CREATE_COMPUTE_PIPELINE)
        kind = GAME_COMPUTE_PIPELINE;
#endif
    else if (cmd->op <= GAME_CREATE_RENDER_PIPELINE)
        kind = (enum game_kind)cmd->op;
    else
        return "Unexpected Metal command outside a render pass";
    if (!cmd->handle || kind > GAME_COMPUTE_PIPELINE)
        return "Invalid Metal resource handle";
    uint64_t key = identity(kind, cmd->handle);
    size_t i = lower_bound(gpu, key);
    bool found = i < gpu->count && gpu->resources[i].key == key;
    if (cmd->op == GAME_DESTROY) {
        if (!found)
            return "Cannot destroy a missing Metal resource";
        release_resource(&gpu->resources[i]);
        --gpu->count;
        memmove(&gpu->resources[i], &gpu->resources[i + 1], (gpu->count - i) * sizeof *gpu->resources);
        return nullptr;
    }
    if (found)
        return "Metal resource handle already exists";
    if (gpu->capacity == gpu->count) {
        size_t capacity = gpu->capacity ? gpu->capacity * 2 : 32;
        void *grown = realloc(gpu->resources, capacity * sizeof *gpu->resources);
        if (!grown)
            return "Cannot allocate the Metal resource table";
        gpu->resources = grown;
        gpu->capacity = capacity;
    }
    struct resource made = {.key = key};
    if (!create(gpu, cmd, &made)) {
        release_resource(&made);
        return kind == GAME_RENDER_PIPELINE ? "Metal render pipeline does not match its shader bundle"
                                            : "Could not create Metal resource";
    }
    memmove(&gpu->resources[i + 1], &gpu->resources[i], (gpu->count++ - i) * sizeof made);
    gpu->resources[i] = made;
    return nullptr;
}
#endif
