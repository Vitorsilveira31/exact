// gpu/device/src/{types,wire}.rs and game/web/src/lib.rs
#include "frame.h"
#if EXACT_WORLD_PLANT_LIFE
#include "../render-core/pools.h"
#endif
#include <stdlib.h>
#include <string.h>

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__);
static const uint8_t shaders[] = {
#embed EXACT_WEB_WGSL
};

// Count headers and arena separately, then write each range straight to its
// final offset. Large texture uploads only cross this boundary once.
struct wire {
    uint8_t *headers, *arena;
    struct web_indices *indices;
    uint32_t header_len, arena_len, generation;
    bool staged, failed;
};

static void put(struct wire *w, const void *p, uint32_t n) {
    if (n > UINT32_MAX - w->header_len) {
        w->failed = true;
        return;
    }
    if (w->headers)
        memcpy(w->headers + w->header_len, p, n);
    w->header_len += n;
}

static void word(struct wire *w, uint32_t n) {
    put(w, &n, sizeof n);
}

static void wide(struct wire *w, uint64_t n) {
    put(w, &n, sizeof n);
}

static void byte(struct wire *w, uint8_t n) {
    put(w, &n, sizeof n);
}

static void scalar(struct wire *w, float n) {
    put(w, &n, sizeof n);
}

// A renderer starts at fixed indices when its view is attached. The ring
// retires each destroyed index until the device generation changes. After
// detach, map the sparse producer ranges to fresh pages above that high mark.
struct index_page {
    uint32_t source, target;
};

static bool remap(struct web_indices *map, uint32_t *index) {
#if EXACT_WORLD_PLANT_LIFE
    if (game_model_resident(*index))
        return true;
#endif
    enum { PAGE = 256 };
    uint32_t source = *index / PAGE;
    uint32_t lo = 0, hi = map->count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (map->pages[mid].source < source)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo == map->count || map->pages[lo].source != source) {
        if (map->highest > UINT32_MAX - PAGE)
            return false;
        if (map->capacity == map->count) {
            uint32_t capacity = map->capacity ? map->capacity * 2 : 8;
            struct index_page *pages = realloc(map->pages, capacity * sizeof *pages);
            if (!pages)
                return false;
            map->pages = pages;
            map->capacity = capacity;
        }
        struct index_page *at = map->pages + lo;
        memmove(at + 1, at, (map->count - lo) * sizeof *at);
        *at = (struct index_page){source, map->highest + 1};
        map->highest += PAGE;
        ++map->count;
    }
    *index = map->pages[lo].target + *index % PAGE;
    return true;
}

static void handle(struct wire *w, uint32_t index) {
    if (w->indices) {
        if (w->indices->remap) {
            if (!remap(w->indices, &index))
                w->failed = true;
        } else if (index > w->indices->highest) {
            w->indices->highest = index;
        }
    }
    word(w, index);
    word(w, w->generation);
}

static void range(struct wire *w, const void *p, uint32_t n) {
    if (n > UINT32_MAX - w->arena_len || (n && !p)) {
        w->failed = true;
        return;
    }
    word(w, w->arena_len);
    word(w, n);
    if (w->arena && n)
        memcpy(w->arena + w->arena_len, p, n);
    w->arena_len += n;
}

static void rectangle(struct wire *w, struct game_rect r) {
    word(w, r.x);
    word(w, r.y);
    word(w, r.width);
    word(w, r.height);
}

static bool source(struct wire *w, const struct game_command *c) {
    if (sizeof shaders < 4 || memcmp(shaders, "EWG1", 4))
        return false;
    const uint8_t *p = shaders + 4;
    const uint8_t *end = shaders + sizeof shaders;
    while (end - p >= 12) {
        uint32_t name, count, length;
        memcpy(&name, p, 4);
        memcpy(&count, p + 4, 4);
        memcpy(&length, p + 8, 4);
        p += 12;
        const uint64_t row = (uint64_t)name + 4ULL * count + length;
        if (row > (size_t)(end - p))
            return false;
        if (name == c->shader.name.length && count == c->shader.count &&
            !memcmp(p, c->shader.name.at, name) && !memcmp(p + name, c->shader.words, count * 4)) {
            range(w, p + name + count * 4, length);
            return true;
        }
        p += row;
    }
    return false;
}

static void blend(struct wire *w, struct game_blend_component c) {
    word(w, c.src);
    word(w, c.dst);
    word(w, c.operation);
}

static void pipeline(struct wire *w, const struct game_pipeline *p) {
    handle(w, p->layout);
    handle(w, p->shader);
    range(w, p->vertex.at, p->vertex.length);
    byte(w, p->fragment.length != 0);
    if (p->fragment.length)
        range(w, p->fragment.at, p->fragment.length);
    wide(w, p->vertex_count);
    for (uint32_t i = 0; i < p->vertex_count; ++i) {
        const struct game_vertex_layout *v = &p->vertices[i];
        wide(w, v->stride);
        word(w, v->instance);
        wide(w, v->count);
        for (uint32_t j = 0; j < v->count; ++j) {
            const struct game_attribute *a = &v->attributes[j];
            word(w, a->format);
            wide(w, a->offset);
            word(w, a->location);
        }
    }
    // Cutout fragments can discard pixels in a depth-only pass.
    bool color = p->fragment.length && p->format != GAME_DEPTH32_FLOAT;
    wide(w, color);
    if (color) {
        word(w, p->format);
        byte(w, p->blend);
        if (p->blend) {
            blend(w, p->color);
            blend(w, p->alpha);
        }
        word(w, p->write_mask);
    }
    byte(w, p->depth);
    if (p->depth) {
        word(w, GAME_DEPTH32_FLOAT);
        byte(w, p->depth_write);
        word(w, p->compare);
        for (int face = 0; face < 2; ++face) {
            word(w, GAME_ALWAYS);
            word(w, 0); // keep on stencil failure, depth failure and success
            word(w, 0);
            word(w, 0);
        }
        word(w, 0); // read and write masks
        word(w, 0);
        word(w, 0); // constant bias
#if EXACT_WORLD_PLANT_LIFE
        scalar(w, p->bias_slope);
#else
        scalar(w, 0);
#endif
    }
    word(w, p->topology);
    byte(w, 0); // no strip index
    word(w, p->samples);
    word(w, p->cull);
    word(w, p->clockwise);
}

static void pass(struct wire *w, const struct game_pass *p) {
    wide(w, p->view != 0);
    if (p->view) {
        handle(w, p->view);
        byte(w, p->resolve != 0);
        if (p->resolve)
            handle(w, p->resolve);
        word(w, p->clear);
        if (p->clear)
            put(w, p->color, sizeof p->color);
        word(w, p->discard);
    }
    byte(w, p->depth != 0);
    if (p->depth) {
        handle(w, p->depth);
        word(w, p->clear_depth);
        if (p->clear_depth)
            scalar(w, p->depth_value);
        word(w, p->discard_depth);
    }
    wide(w, p->read_count);
    for (uint32_t i = 0; i < p->read_count; ++i)
        handle(w, p->reads[i]);
    word(w, p->pass);
}

static bool binding(struct wire *w, const struct game_binding *b) {
    word(w, b->binding);
    switch (b->kind) {
    case GAME_BUFFER:
        word(w, 0);
        handle(w, b->handle);
        wide(w, b->offset);
        wide(w, b->size);
        return true;
    case GAME_TEXTURE_VIEW:
    case GAME_SAMPLER:
        word(w, b->kind == GAME_TEXTURE_VIEW ? 1 : 2);
        handle(w, b->handle);
        return true;
    default:
        return false;
    }
}

static uint32_t opcode(const struct game_command *c) {
    if (c->op == GAME_CREATE_BAKED_SHADER_MODULE)
        return 4; // CreateShaderModule carries WGSL on the web.
#if EXACT_WORLD_PLANT_LIFE
    if (c->op == GAME_CREATE_TEXTURE && c->texture.levels > 1)
        return 26;
    if (c->op == GAME_WRITE_TEXTURE && c->write_texture.level)
        return 27;
    if (c->op == GAME_CREATE_SAMPLER && c->sampler.anisotropy > 1)
        return 40;
#endif
    return c->op;
}

static bool command(struct wire *w, const struct game_command *c) {
    word(w, opcode(c));
    if (c->op <= GAME_CREATE_RENDER_PIPELINE || c->op == GAME_CREATE_BAKED_SHADER_MODULE ||
        c->op == GAME_CREATE_COMPUTE_PIPELINE) {
        w->staged = true;
        handle(w, c->handle);
    }
    switch (c->op) {
    case GAME_CREATE_BUFFER:
        wide(w, c->buffer.size);
        word(w, c->buffer.usage);
        break;
    case GAME_CREATE_TEXTURE:
        word(w, c->texture.width);
        word(w, c->texture.height);
        word(w, c->texture.format);
        word(w, c->texture.usage);
        word(w, c->texture.samples);
        word(w, c->texture.layers);
#if EXACT_WORLD_PLANT_LIFE
        if (c->texture.levels > 1)
            word(w, c->texture.levels);
#endif
        break;
    case GAME_CREATE_TEXTURE_VIEW:
        handle(w, c->texture_view);
        break;
    case GAME_CREATE_SAMPLER:
        word(w, c->sampler.address);
        word(w, c->sampler.mag);
        word(w, c->sampler.min);
        word(w, c->sampler.mipmap);
#if EXACT_WORLD_PLANT_LIFE
        byte(w, c->sampler.comparison);
        if (c->sampler.comparison)
            word(w, c->sampler.compare);
        if (c->sampler.anisotropy > 1)
            byte(w, c->sampler.anisotropy);
#else
        byte(w, 0);
#endif
        break;
    case GAME_CREATE_BAKED_SHADER_MODULE:
        if (!source(w, c))
            return false;
        word(w, 0); // no optional WGSL capabilities
        break;
    case GAME_CREATE_BIND_GROUP_LAYOUT:
        wide(w, c->group_layout.count);
        for (uint32_t i = 0; i < c->group_layout.count; ++i) {
            const struct game_binding_layout *b = &c->group_layout.entries[i];
            word(w, b->binding);
            word(w, b->visibility);
            word(w, b->kind);
        }
        break;
    case GAME_CREATE_BIND_GROUP:
        handle(w, c->group.layout);
        wide(w, c->group.count);
        for (uint32_t i = 0; i < c->group.count; ++i)
            if (!binding(w, &c->group.entries[i]))
                return false;
        break;
    case GAME_CREATE_PIPELINE_LAYOUT:
        wide(w, c->pipeline_layout.count);
        for (uint32_t i = 0; i < c->pipeline_layout.count; ++i)
            handle(w, c->pipeline_layout.groups[i]);
        break;
    case GAME_CREATE_RENDER_PIPELINE:
        pipeline(w, &c->pipeline);
        break;
    case GAME_CREATE_COMPUTE_PIPELINE:
        handle(w, c->compute_pipeline.layout);
        handle(w, c->compute_pipeline.shader);
        range(w, c->compute_pipeline.entry.at, c->compute_pipeline.entry.length);
        break;
    case GAME_DESTROY:
        word(w, c->destroy);
        handle(w, c->handle);
        break;
    case GAME_WRITE_BUFFER:
        handle(w, c->handle);
        wide(w, c->write_buffer.offset);
        range(w, c->write_buffer.data, c->write_buffer.size);
        break;
    case GAME_WRITE_TEXTURE:
        handle(w, c->handle);
        rectangle(w, c->write_texture.region);
        range(w, c->write_texture.data, c->write_texture.size);
        word(w, c->write_texture.bytes_per_row);
        word(w, c->write_texture.layer);
#if EXACT_WORLD_PLANT_LIFE
        if (c->write_texture.level)
            word(w, c->write_texture.level);
#endif
        break;
    case GAME_BEGIN_RENDER_PASS:
        pass(w, &c->pass);
        break;
    case GAME_BEGIN_COMPUTE_PASS:
        wide(w, 0); // read and write views
        wide(w, 0);
        word(w, 0); // both cullers run their single dispatch in pass zero
        break;
    case GAME_SET_PIPELINE:
    case GAME_SET_COMPUTE_PIPELINE:
        handle(w, c->handle);
        break;
    case GAME_SET_BIND_GROUP:
    case GAME_SET_COMPUTE_BIND_GROUP:
        word(w, c->group_index);
        handle(w, c->handle);
        break;
    case GAME_SET_VERTEX_BUFFER:
    case GAME_SET_INDEX_BUFFER:
        if (c->op == GAME_SET_VERTEX_BUFFER)
            word(w, c->set_buffer.slot);
        handle(w, c->handle);
        if (c->op == GAME_SET_INDEX_BUFFER)
            word(w, c->set_buffer.index32);
        wide(w, c->set_buffer.offset);
        wide(w, c->set_buffer.size);
        break;
    case GAME_SET_VIEWPORT:
        scalar(w, c->viewport.x);
        scalar(w, c->viewport.y);
        scalar(w, c->viewport.width);
        scalar(w, c->viewport.height);
        scalar(w, c->viewport.min_depth);
        scalar(w, c->viewport.max_depth);
        break;
    case GAME_SET_SCISSOR:
        rectangle(w, c->scissor);
        break;
    case GAME_DRAW:
    case GAME_DRAW_INDEXED:
        if (c->draw.count > UINT32_MAX - c->draw.first ||
            c->draw.instances > UINT32_MAX - c->draw.first_instance)
            return false;
        word(w, c->draw.first);
        word(w, c->draw.first + c->draw.count);
        if (c->op == GAME_DRAW_INDEXED)
            word(w, (uint32_t)c->draw.base_vertex);
        word(w, c->draw.first_instance);
        word(w, c->draw.first_instance + c->draw.instances);
        break;
    case GAME_DRAW_INDEXED_INDIRECT:
        handle(w, c->handle);
        wide(w, c->indirect_offset);
        break;
    case GAME_DISPATCH_WORKGROUPS:
        word(w, c->dispatch.x);
        word(w, c->dispatch.y);
        word(w, c->dispatch.z);
        break;
    case GAME_SET_BLEND_CONSTANT:
        put(w, c->blend_constant, sizeof c->blend_constant);
        break;
    case GAME_COPY_TEXTURE:
        handle(w, c->copy.source);
        rectangle(w, c->copy.region);
        handle(w, c->copy.target);
        word(w, c->copy.x);
        word(w, c->copy.y);
        break;
#ifdef __wasm__
    case GAME_READ_TEXTURE:
        handle(w, c->handle);
        wide(w, c->readback);
        break;
#endif
    case GAME_PRESENT:
        word(w, 0); // PresentTarget::Surface
        word(w, c->present.surface);
        handle(w, c->present.texture);
        break;
    case GAME_END_COMPUTE_PASS:
    case GAME_END_RENDER_PASS:
        break;
    default:
        return false;
    }
    return !w->failed;
}

static bool frame_wire(const struct game_frame *frame, struct wire *w, bool live) {
    w->generation = frame->generation;
    put(w, "EGPU", 4);
    word(w, live ? 0x80000005 : 5);
    wide(w, frame->count);
    for (uint32_t i = 0; i < frame->count; ++i)
        if (!command(w, &frame->commands[i]))
            return false;
    wide(w, w->arena_len);
    return !w->failed;
}

static bool encode(const struct game_frame *frame, struct web_encoded *out, bool live) {
    struct wire sizes = {};
    if (!frame_wire(frame, &sizes, live))
        return false;
    uint64_t length = (uint64_t)sizes.header_len + sizes.arena_len + 8;
    if (length > UINT32_MAX)
        return false;
    if (length > out->capacity) {
        uint8_t *bytes = realloc(out->bytes, length);
        if (!bytes)
            return false;
        out->bytes = bytes;
        out->capacity = length;
    }
    if (out->indices.generation != frame->generation) {
        free(out->indices.pages);
        out->indices = (struct web_indices){.generation = frame->generation};
    }
    struct wire w = {.headers = out->bytes, .arena = out->bytes + sizes.header_len, .indices = &out->indices};
    if (!frame_wire(frame, &w, live))
        return false;
    // Ring handoff shares memory and checks the full header, including range
    // offsets and lengths. The payload is outside the live checksum.
    uint64_t sum = UINT64_C(0xcbf29ce484222325);
    const uint32_t checked = live ? w.header_len : w.header_len + w.arena_len;
    for (uint32_t i = 0; i < checked; ++i)
        sum = (sum ^ out->bytes[i]) * UINT64_C(0x100000001b3);
    memcpy(w.arena + w.arena_len, &sum, sizeof sum);
    out->length = length;
    out->arena_len = w.arena_len;
    out->staged = w.staged;
    return true;
}

bool web_encode_frame(const struct game_frame *frame, struct web_encoded *out) {
    return encode(frame, out, true);
}

bool web_encode_owned(const struct game_frame *frame, struct web_encoded *out) {
    return encode(frame, out, false);
}

void web_encoded_detach(struct web_encoded *out) {
    out->indices.count = 0;
    out->indices.remap = true;
#if EXACT_WORLD_PLANT_LIFE
    if (out->indices.highest < GAME_MODEL_END)
        out->indices.highest = GAME_MODEL_END - 1;
#endif
}

void web_encoded_drop(struct web_encoded *out) {
    free(out->indices.pages);
    free(out->bytes);
    *out = (struct web_encoded){};
}
