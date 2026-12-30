// gpu/metal/src/{render,ffi/encode}.rs
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM || EXACT_WORLD_PLANT_LIFE
#include "runtime.h"
#include <math.h>

struct metal_clear { double red, green, blue, alpha; };
struct metal_viewport { double x, y, width, height, near, far; };
struct metal_scissor { size_t x, y, width, height; };
MESSAGE(void, set_color, struct metal_clear);
MESSAGE(void, set_double, double);
MESSAGE(void, set_viewport, struct metal_viewport);
MESSAGE(void, set_scissor, struct metal_scissor);
MESSAGE(void, set_blend, float, float, float, float);
MESSAGE(void, set_bias, float, float, float);
MESSAGE(void, set_binding, void *, size_t);
MESSAGE(void, set_buffer, const void *, size_t, size_t);
MESSAGE(void, draw_vertices, size_t, size_t, size_t, size_t, size_t);
MESSAGE(void, draw_indexed, size_t, size_t, size_t, void *, size_t, size_t, ptrdiff_t, size_t);
#if GAME_METAL_COMPUTE
MESSAGE(void, dispatch_groups, struct metal_point, struct metal_point);
MESSAGE(void, draw_indirect, size_t, size_t, void *, size_t, void *, size_t);
#endif

struct span {
    void *native;
    uint64_t offset, size;
};

struct pass {
    void *encoder;
    const struct resource *pipeline, *groups[GROUP_COUNT];
    struct span vertices[VERTEX_COUNT], index;
    uint32_t width, height, samples;
    enum game_format format;
    bool index32, depth, empty;
#if GAME_METAL_COMPUTE
    void *indirect;
    size_t offset;
#endif
};

static bool attach(struct pass *pass, const struct resource *target) {
    if (!target || !(target->texture.usage & GAME_RENDER_ATTACHMENT))
        return false;
    if (!pass->width) {
        pass->width = target->texture.width;
        pass->height = target->texture.height;
        pass->samples = target->texture.samples;
    }
    return pass->width == target->texture.width && pass->height == target->texture.height
           && pass->samples == target->texture.samples;
}

static bool attach_color(struct world_metal *gpu, void *descriptor, const struct game_pass *d, struct pass *pass) {
    if (!d->view) {
        pass->format = GAME_DEPTH32_FLOAT;
        return d->depth && !d->resolve;
    }
    const struct resource *target = metal_resource(gpu, GAME_TEXTURE_VIEW, d->view);
    if (!attach(pass, target))
        return false;
    pass->format = target->texture.format;
    void *color = color_attachment(descriptor);
    if (!color)
        return false;
    set_object(color, SEL_FOR("setTexture:"), target->native);
    if (d->clear) {
        struct metal_clear clear = {d->color[0], d->color[1], d->color[2], d->color[3]};
        set_color(color, SEL_FOR("setClearColor:"), clear);
    }
    set_integer(color, SEL_FOR("setLoadAction:"), d->clear ? 2 : 1);
    if (d->resolve) {
        const struct resource *resolve = metal_resource(gpu, GAME_TEXTURE_VIEW, d->resolve);
        if (!resolve || pass->samples == 1 || resolve->texture.samples != 1
            || resolve->texture.width != pass->width || resolve->texture.height != pass->height
            || resolve->texture.format != pass->format)
            return false;
        set_object(color, SEL_FOR("setResolveTexture:"), resolve->native);
        set_integer(color, SEL_FOR("setStoreAction:"), d->discard ? 2 : 3);
    } else {
        set_integer(color, SEL_FOR("setStoreAction:"), d->discard ? 0 : 1);
    }
    return true;
}

static bool begin_pass(struct world_metal *gpu, void *command, const struct game_pass *d, struct pass *pass) {
    void *descriptor = GET(objc_getClass("MTLRenderPassDescriptor"), "renderPassDescriptor");
    if (!descriptor || !attach_color(gpu, descriptor, d, pass))
        return false;
    if (d->depth) {
        const struct resource *z = metal_resource(gpu, GAME_TEXTURE_VIEW, d->depth);
        void *depth = GET(descriptor, "depthAttachment");
        if (!depth || !attach(pass, z) || z->texture.format != GAME_DEPTH32_FLOAT)
            return false;
        pass->depth = true;
        set_object(depth, SEL_FOR("setTexture:"), z->native);
        set_integer(depth, SEL_FOR("setLoadAction:"), d->clear_depth ? 2 : 1);
        if (d->clear_depth)
            set_double(depth, SEL_FOR("setClearDepth:"), d->depth_value);
        set_integer(depth, SEL_FOR("setStoreAction:"), d->discard_depth ? 0 : 1);
    }
    pass->encoder = object_arg(command, SEL_FOR("renderCommandEncoderWithDescriptor:"), descriptor);
    if (!pass->encoder)
        return false;
    set_viewport(pass->encoder, SEL_FOR("setViewport:"),
                 (struct metal_viewport){0, 0, pass->width, pass->height, 0, 1});
    set_scissor(pass->encoder, SEL_FOR("setScissorRect:"), (struct metal_scissor){0, 0, pass->width, pass->height});
    return true;
}

static bool bind_pipeline(struct world_metal *gpu, struct pass *pass, const struct resource *pipeline) {
    if (!pipeline || pipeline->pipeline.samples != pass->samples || pipeline->pipeline.format != pass->format
        || pipeline->pipeline.depth != pass->depth)
        return false;
    pass->pipeline = pipeline;
    set_object(pass->encoder, SEL_FOR("setRenderPipelineState:"), pipeline->native);
    set_integer(pass->encoder, SEL_FOR("setFrontFacingWinding:"), pipeline->pipeline.clockwise ? 0 : 1);
    set_integer(pass->encoder, SEL_FOR("setCullMode:"), pipeline->pipeline.cull);
    void *depth = pipeline->pipeline.depth_state;
    set_object(pass->encoder, SEL_FOR("setDepthStencilState:"), depth ? depth : gpu->no_depth);
#if EXACT_WORLD_PLANT_LIFE
    set_bias(pass->encoder, SEL_FOR("setDepthBias:slopeScale:clamp:"), 0, pipeline->pipeline.bias_slope, 0);
#endif
    return true;
}

static const struct bound_item *find_binding(const struct resource *group, uint32_t binding) {
    for (uint32_t i = 0; i < group->group.count; ++i)
        if (group->group.entries[i].binding.binding == binding)
            return &group->group.entries[i];
    return nullptr;
}

static uint32_t bound_length(uint64_t size) {
    return size > UINT32_MAX ? UINT32_MAX : (uint32_t)size;
}

// Pipeline and group commands may arrive in either order. The baked stage selects the slots at draw.
static bool bind_stage(const struct pass *pass, const struct game_metal_stage *stage) {
    if (!stage)
        return pass->format == GAME_DEPTH32_FLOAT;
    uint32_t lengths[GAME_METAL_BUFFERS] = {};
    bool vertex = stage->stage == GAME_VERTEX;
    bool compute = stage->stage == GAME_COMPUTE;
    SEL buffer = SEL_FOR(compute ? "setBuffer:offset:atIndex:" : vertex ? "setVertexBuffer:offset:atIndex:"
                                                                        : "setFragmentBuffer:offset:atIndex:");
    for (uint32_t i = 0; i < stage->binding_count; ++i) {
        const struct game_metal_binding *b = &stage->bindings[i];
        if (b->group >= pass->pipeline->pipeline.group_count)
            return false;
        const struct resource *group = pass->groups[b->group];
        if (!group || group->group.layout != pass->pipeline->pipeline.groups[b->group])
            return false;
        const struct bound_item *item = find_binding(group, b->binding);
        if (!item)
            return false;
        switch (b->space) {
        case GAME_METAL_BUFFER:
            if (item->binding.kind != GAME_BUFFER || item->binding.size < b->minimum_size)
                return false;
            set_buffer(pass->encoder, buffer, item->native, item->binding.offset, b->slot);
            lengths[b->slot] = bound_length(item->binding.size);
            break;
        case GAME_METAL_TEXTURE:
            if (item->binding.kind != GAME_TEXTURE_VIEW)
                return false;
            set_binding(pass->encoder, SEL_FOR(compute ? "setTexture:atIndex:" : vertex ? "setVertexTexture:atIndex:"
                                                                                        : "setFragmentTexture:atIndex:"),
                        item->native, b->slot);
            break;
        case GAME_METAL_SAMPLER:
            if (item->binding.kind != GAME_SAMPLER)
                return false;
            set_binding(pass->encoder, SEL_FOR(compute ? "setSamplerState:atIndex:"
                                                : vertex ? "setVertexSamplerState:atIndex:"
                                                         : "setFragmentSamplerState:atIndex:"), item->native, b->slot);
            break;
        }
    }
    for (uint32_t i = 0; i < stage->vertex_count; ++i) {
        const struct span *span = &pass->vertices[i];
        if (!span->native)
            return false;
        uint8_t slot = stage->vertices[i];
        set_buffer(pass->encoder, buffer, span->native, span->offset, slot);
        lengths[slot] = bound_length(span->size);
    }
    if (stage->size_count) {
        uint32_t words[1024];
        for (uint32_t i = 0; i < stage->size_count; ++i) {
            uint8_t slot = stage->sizes[i];
            words[i] = slot == UINT8_MAX ? 0 : lengths[slot];
        }
        SEL sizes = SEL_FOR(compute ? "setBytes:length:atIndex:" : vertex ? "setVertexBytes:length:atIndex:"
                                                                         : "setFragmentBytes:length:atIndex:");
        set_buffer(pass->encoder, sizes, words, stage->size_count * sizeof *words, 30);
    }
    return true;
}

#if GAME_METAL_COMPUTE
static bool compute_step(struct world_metal *gpu, struct pass *pass, const struct game_command *cmd) {
    switch (cmd->op) {
    case GAME_SET_COMPUTE_PIPELINE:
        pass->pipeline = metal_resource(gpu, GAME_COMPUTE_PIPELINE, cmd->handle);
        if (!pass->pipeline)
            return false;
        set_object(pass->encoder, SEL_FOR("setComputePipelineState:"), pass->pipeline->native);
        return true;
    case GAME_SET_COMPUTE_BIND_GROUP:
        if (cmd->group_index >= GROUP_COUNT)
            return false;
        pass->groups[cmd->group_index] = metal_resource(gpu, GAME_BIND_GROUP, cmd->handle);
        return pass->groups[cmd->group_index] != nullptr;
    case GAME_DISPATCH_WORKGROUPS: {
        if (!pass->pipeline || !bind_stage(pass, pass->pipeline->pipeline.compute))
            return false;
        const uint32_t *size = pass->pipeline->pipeline.compute->workgroup;
        struct metal_point groups = {cmd->dispatch.x, cmd->dispatch.y, cmd->dispatch.z};
        if (groups.x && groups.y && groups.z)
            dispatch_groups(pass->encoder, SEL_FOR("dispatchThreadgroups:threadsPerThreadgroup:"),
                            groups, (struct metal_point){size[0], size[1], size[2]});
        return true;
    }
    default:
        return false;
    }
}

const char *metal_compute(struct world_metal *gpu, void *command, const struct game_frame *frame, uint32_t *at) {
    struct pass pass = {.encoder = GET(command, "computeCommandEncoder")};
    if (!pass.encoder)
        return "Metal compute command encoder unavailable";
    const char *error = "Unfinished Metal compute pass";
    while (++*at < frame->count) {
        const struct game_command *cmd = &frame->commands[*at];
        if (cmd->op == GAME_END_COMPUTE_PASS) {
            error = nullptr;
            break;
        }
        if (!compute_step(gpu, &pass, cmd)) {
            error = "Invalid command or incomplete bindings in a Metal compute pass";
            break;
        }
    }
    send(pass.encoder, SEL_FOR("endEncoding"));
    return error;
}

static bool prepare_clamp(struct world_metal *gpu, size_t bytes) {
    if (!gpu->clamp) {
        static const char library[] = {
#embed EXACT_WORLD_CLAMP
        };
        void *function = metal_function(gpu->device, (struct slice){library, sizeof library},
                                        "exact_clamp_indexed_indirect");
        if (!function)
            return false;
        void *error = nullptr;
        gpu->clamp = object_error(gpu->device, SEL_FOR("newComputePipelineStateWithFunction:error:"), function, &error);
        RELEASE(function);
        if (!gpu->clamp)
            return false;
    }
    void **scratch = &gpu->scratch[gpu->flight];
    if (gpu->cursor + bytes > integer(*scratch, SEL_FOR("length"))) {
        size_t room = (bytes + 4095) & ~(size_t)4095;
        void *buffer = new_buffer(gpu->device, SEL_FOR("newBufferWithLength:options:"), room, 2 << 4);
        if (!buffer)
            return false;
        RELEASE(*scratch);
        *scratch = buffer;
        gpu->cursor = 0;
    }
    return true;
}

// gpu/metal/src/indirect.rs. Check GPU-produced arguments against the bound index slice.
enum { INDIRECT_BYTES = 20 };
static bool clamp_pass(struct world_metal *gpu, void *command, struct pass *pass, const struct game_frame *frame,
                       uint32_t at) {
    uint32_t count = 0, end = at + 1;
    while (end < frame->count && frame->commands[end].op != GAME_END_RENDER_PASS) {
        if (frame->commands[end].op == GAME_DRAW_INDEXED_INDIRECT)
            ++count;
        ++end;
    }
    if (!count)
        return true;
    size_t bytes = (size_t)count * INDIRECT_BYTES;
    if (!world_metal_indirect(gpu) || !prepare_clamp(gpu, bytes))
        return false;
    void *encoder = GET(command, "computeCommandEncoder");
    if (!encoder)
        return false;
    pass->indirect = gpu->scratch[gpu->flight];
    pass->offset = gpu->cursor;
    gpu->cursor += bytes;
    set_object(encoder, SEL_FOR("setComputePipelineState:"), gpu->clamp);
    set_buffer(encoder, SEL_FOR("setBuffer:offset:atIndex:"), pass->indirect, pass->offset, 1);
    struct metal_point one = {1, 1, 1};
    uint32_t args[2] = {};
    for (uint32_t i = at + 1; i < end; ++i) {
        const struct game_command *cmd = &frame->commands[i];
        if (cmd->op == GAME_SET_INDEX_BUFFER) {
            args[1] = bound_length(cmd->set_buffer.size / (cmd->set_buffer.index32 ? 4 : 2));
        } else if (cmd->op == GAME_DRAW_INDEXED_INDIRECT) {
            const struct resource *source = metal_resource(gpu, GAME_BUFFER, cmd->handle);
            if (!source || !(source->buffer.usage & GAME_INDIRECT) || (cmd->indirect_offset & 3)
                || source->buffer.size < INDIRECT_BYTES || cmd->indirect_offset > source->buffer.size - INDIRECT_BYTES)
                break;
            set_buffer(encoder, SEL_FOR("setBuffer:offset:atIndex:"), source->native, cmd->indirect_offset, 0);
            set_buffer(encoder, SEL_FOR("setBytes:length:atIndex:"), args, sizeof args, 2);
            dispatch_groups(encoder, SEL_FOR("dispatchThreadgroups:threadsPerThreadgroup:"), one, one);
            ++args[0];
        }
    }
    send(encoder, SEL_FOR("endEncoding"));
    return args[0] == count;
}

static bool issue_indirect(struct pass *pass) {
    const struct resource *p = pass->pipeline;
    if (!p || !pass->index.native || !pass->indirect)
        return false;
    if (!pass->empty) {
        if (!bind_stage(pass, p->pipeline.vertex) || !bind_stage(pass, p->pipeline.fragment))
            return false;
        SEL issue = SEL_FOR("drawIndexedPrimitives:indexType:indexBuffer:indexBufferOffset:"
                            "indirectBuffer:indirectBufferOffset:");
        draw_indirect(pass->encoder, issue, p->pipeline.topology, pass->index32, pass->index.native,
                      pass->index.offset, pass->indirect, pass->offset);
    }
    pass->offset += INDIRECT_BYTES;
    return true;
}
#endif

static bool draw(struct pass *pass, const struct game_command *cmd) {
    if (!cmd->draw.count || !cmd->draw.instances || pass->empty)
        return true;
    const struct resource *p = pass->pipeline;
    if (!p || !bind_stage(pass, p->pipeline.vertex) || !bind_stage(pass, p->pipeline.fragment))
        return false;
    if (cmd->op == GAME_DRAW) {
        SEL issue = SEL_FOR("drawPrimitives:vertexStart:vertexCount:instanceCount:baseInstance:");
        draw_vertices(pass->encoder, issue, p->pipeline.topology, cmd->draw.first, cmd->draw.count,
                      cmd->draw.instances, cmd->draw.first_instance);
    } else {
        uint64_t width = pass->index32 ? 4 : 2;
        uint64_t start = width * cmd->draw.first;
        if (!pass->index.native || start > pass->index.size || width * cmd->draw.count > pass->index.size - start)
            return false;
        SEL issue = SEL_FOR("drawIndexedPrimitives:indexCount:indexType:indexBuffer:indexBufferOffset:"
                            "instanceCount:baseVertex:baseInstance:");
        draw_indexed(pass->encoder, issue, p->pipeline.topology, cmd->draw.count, pass->index32,
                     pass->index.native, pass->index.offset + start, cmd->draw.instances,
                     cmd->draw.base_vertex, cmd->draw.first_instance);
    }
    return true;
}

static bool render_step(struct world_metal *gpu, struct pass *pass, const struct game_command *cmd) {
    switch (cmd->op) {
    case GAME_SET_PIPELINE:
        return bind_pipeline(gpu, pass, metal_resource(gpu, GAME_RENDER_PIPELINE, cmd->handle));
    case GAME_SET_BIND_GROUP: {
        if (cmd->group_index >= GROUP_COUNT)
            return false;
        const struct resource *group = metal_resource(gpu, GAME_BIND_GROUP, cmd->handle);
        pass->groups[cmd->group_index] = group;
        return group != nullptr;
    }
    case GAME_SET_VERTEX_BUFFER:
    case GAME_SET_INDEX_BUFFER: {
        const struct resource *buf = metal_resource(gpu, GAME_BUFFER, cmd->handle);
        bool index = cmd->op == GAME_SET_INDEX_BUFFER;
        uint64_t offset = cmd->set_buffer.offset, size = cmd->set_buffer.size;
        if (!buf || !(buf->buffer.usage & (index ? GAME_INDEX : GAME_VERTEX_BUFFER))
            || offset > buf->buffer.size || size > buf->buffer.size - offset)
            return false;
        struct span span = {buf->native, offset, size};
        if (index) {
            pass->index = span;
            pass->index32 = cmd->set_buffer.index32;
        } else if (cmd->set_buffer.slot < VERTEX_COUNT) {
            pass->vertices[cmd->set_buffer.slot] = span;
        } else {
            return false;
        }
        return true;
    }
    case GAME_SET_SCISSOR: {
        struct game_rect s = cmd->scissor;
        if (s.x > pass->width)
            s.x = pass->width;
        if (s.y > pass->height)
            s.y = pass->height;
        if (s.width > pass->width - s.x)
            s.width = pass->width - s.x;
        if (s.height > pass->height - s.y)
            s.height = pass->height - s.y;
        pass->empty = !s.width || !s.height;
        if (!pass->empty)
            set_scissor(pass->encoder, SEL_FOR("setScissorRect:"), (struct metal_scissor){s.x, s.y, s.width, s.height});
        return true;
    }
    case GAME_SET_VIEWPORT: {
        struct game_viewport v = cmd->viewport;
        if (!isfinite(v.x) || !isfinite(v.y) || !(v.width > 0 && v.height > 0) || !isfinite(v.width)
            || !isfinite(v.height) || !isfinite(v.min_depth) || !isfinite(v.max_depth))
            return false;
        struct metal_viewport viewport = {v.x, v.y, v.width, v.height, v.min_depth, v.max_depth};
        set_viewport(pass->encoder, SEL_FOR("setViewport:"), viewport);
        return true;
    }
    case GAME_SET_BLEND_CONSTANT: {
        const float *v = cmd->blend_constant;
        set_blend(pass->encoder, SEL_FOR("setBlendColorRed:green:blue:alpha:"), v[0], v[1], v[2], v[3]);
        return true;
    }
    case GAME_DRAW:
    case GAME_DRAW_INDEXED:
        return draw(pass, cmd);
#if GAME_METAL_COMPUTE
    case GAME_DRAW_INDEXED_INDIRECT:
        return issue_indirect(pass);
#endif
    default:
        return false;
    }
}

const char *metal_render(struct world_metal *gpu, void *command, const struct game_frame *frame, uint32_t *at) {
    struct pass pass = {};
#if GAME_METAL_COMPUTE
    if (!clamp_pass(gpu, command, &pass, frame, *at))
        return "Could not prepare Metal indexed indirect arguments";
#endif
    if (!begin_pass(gpu, command, &frame->commands[*at].pass, &pass))
        return "Metal render pass attachments unavailable";
    const char *error = "Unfinished Metal render pass";
    while (++*at < frame->count) {
        const struct game_command *cmd = &frame->commands[*at];
        if (cmd->op == GAME_END_RENDER_PASS) {
            error = nullptr;
            break;
        }
        if (!render_step(gpu, &pass, cmd)) {
            error = "Invalid command or incomplete bindings in a Metal render pass";
            break;
        }
    }
    send(pass.encoder, SEL_FOR("endEncoding"));
    return error;
}
#endif
