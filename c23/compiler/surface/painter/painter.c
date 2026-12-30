// gpu/painter/src/{gpu,encode}.rs. One frame contains the complete overlay.
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM
#include "resources.h"
#include "glyph.h"
#include <stdlib.h>
#include <string.h>

enum {
    SLOT_BYTES = PAINT_VERTEX_BYTES / 2,
    SLOT_TEXELS = PAINT_ATLAS_DIM * PAINT_ATLAS_DIM / 2,
    PER_BUFFER = SLOT_BYTES / PAINT_INSTANCE_BYTES,
    MAX_BUFFERS = 3,
    STAGING_BYTES = 2 * 1024 * 1024,
    AUXILIARY_BYTES = 1024 * 1024,
    PAINTER_BYTES = PAINT_ATLAS_DIM * PAINT_ATLAS_DIM + MAX_BUFFERS * PAINT_VERTEX_BYTES + AUXILIARY_BYTES
                    + 2 * STAGING_BYTES,
};
static_assert(PAINTER_BYTES == 12 * 1024 * 1024);

struct instance {
    float rect[4];
    uint32_t origin;
    float rgba[4];
};
static_assert(sizeof(struct instance) == PAINT_INSTANCE_BYTES && offsetof(struct instance, rgba) == 20);

struct draw {
    uint32_t pipeline, start, count;
};

// Only consecutive rows of a single shape can share a coverage run. A wider
// row still draws every span, skipping the optimization after this prefix.
struct row {
    uint32_t count, index[64];
};

struct paint_batch {
    struct instance *quads;
    uint32_t used, uploaded, capacity, buffers, staging;
    uint8_t *mask;
    uint32_t texels, mask_start, reserved;
    struct draw *draws;
    uint32_t count, room;
    struct row rows[2];
    uint32_t y, cursor;
    bool blurred;
};

static bool emit(struct game_painter *p, struct game_command cmd) {
    uint32_t bytes = cmd.op == GAME_WRITE_BUFFER    ? cmd.write_buffer.size
                     : cmd.op == GAME_WRITE_TEXTURE ? cmd.write_texture.size
                                                    : 0;
    if (bytes > STAGING_BYTES - p->batch->staging)
        return false;
    p->batch->staging += bytes;
    return game_frame_push(p->frame, cmd);
}

uint32_t painter_charged_kib(const struct game_painter *p) {
    return p->ready ? PAINTER_BYTES / 1024 : 0;
}

void painter_close(struct game_painter *p) {
    if (p->batch) {
        free(p->batch->quads);
        free(p->batch->mask);
        free(p->batch->draws);
        free(p->batch);
    }
    if (p->glyphs)
        painter_glyph_close(p->glyphs);
    *p = (struct game_painter){};
}

void painter_shape_start(struct game_painter *p) {
    struct paint_batch *b = p->batch;
    b->rows[0].count = b->rows[1].count = b->cursor = 0;
    b->y = UINT32_MAX;
}

bool painter_begin(struct game_painter *p, struct game_frame *frame) {
    if (!frame || !frame->picture || !frame->view || !frame->width || !frame->height)
        return false;
    if (p->ready && p->generation != frame->generation)
        painter_close(p);
    if (p->ready && (p->format != frame->format || p->frame))
        return false;
    p->frame = frame;
    if (!p->ready) {
        if (!p->batch)
            p->batch = calloc(1, sizeof *p->batch);
        if (!p->batch || !painter_setup(frame))
            return false;
        p->generation = frame->generation;
        p->format = frame->format;
        p->batch->buffers = 1;
        p->ready = true;
    }
    struct paint_batch *b = p->batch;
    b->used = b->uploaded = b->count = b->mask_start = b->texels = 0;
    b->staging = 0;
    b->blurred = false;
    painter_shape_start(p);
    const float viewport[] = {(float)frame->width, (float)frame->height, 0, 0};
    return emit(p, (struct game_command){.op = GAME_WRITE_BUFFER,
                                         .handle = PAINT_BASE + 1,
                                         .write_buffer = {p->slot * 256, viewport, sizeof viewport}});
}

static struct instance instance(float x, float y, float w, float h, uint32_t origin,
                                struct paint_color color) {
    float a = color.a / 255.0f;
    return (struct instance){
        {x, y, w, h}, origin, {color.r / 255.0f * a, color.g / 255.0f * a, color.b / 255.0f * a, a}};
}

static uint32_t vertex_handle(uint32_t buffer) {
    // The first three buffer handles are the primary vertices, viewport and blur uniforms.
    return buffer ? PAINT_BASE + 2 + buffer : PAINT_BASE;
}

static bool append(struct paint_batch *b, uint32_t pipeline, struct instance quad) {
    if (b->used == b->capacity) {
        if (b->capacity >= PER_BUFFER * MAX_BUFFERS)
            return false;
        uint32_t capacity = b->capacity + PER_BUFFER;
        struct instance *quads = realloc(b->quads, capacity * sizeof *quads);
        if (!quads)
            return false;
        b->quads = quads;
        b->capacity = capacity;
    }
    if (!b->count || b->draws[b->count - 1].pipeline != pipeline || b->used % PER_BUFFER == 0) {
        if (b->count == b->room) {
            uint32_t room = b->room ? b->room * 2 : 16;
            struct draw *draws = realloc(b->draws, room * sizeof *draws);
            if (!draws)
                return false;
            b->draws = draws;
            b->room = room;
        }
        b->draws[b->count++] = (struct draw){pipeline, b->used, 0};
    }
    ++b->draws[b->count - 1].count;
    b->quads[b->used++] = quad;
    return true;
}

static bool extend_span(struct game_painter *p, struct row *previous, struct row *row,
                        const struct instance *quad, const uint8_t *coverage, uint32_t width) {
    struct paint_batch *b = p->batch;
    while (b->cursor < previous->count) {
        uint32_t index = previous->index[b->cursor];
        struct instance *prior = &b->quads[index];
        if (prior->rect[0] > quad->rect[0])
            break;
        ++b->cursor;
        if (prior->rect[0] != quad->rect[0] || prior->rect[2] != quad->rect[2]
            || memcmp(prior->rgba, quad->rgba, sizeof prior->rgba))
            continue;
        if ((prior->origin != UINT32_MAX) != (coverage != nullptr))
            continue;
        if (coverage && memcmp(b->mask + (prior->origin - p->slot * SLOT_TEXELS), coverage, width))
            continue;
        prior->rect[3] += 1;
        row->index[row->count++] = index;
        return true;
    }
    return false;
}

bool painter_span(struct game_painter *p, uint32_t x, uint32_t y, uint32_t width, const uint8_t *coverage,
                  struct paint_color color) {
    if (!width || !color.a)
        return true;
    if (y >= p->frame->height || x >= p->frame->width || width > p->frame->width - x)
        return false;
    struct paint_batch *b = p->batch;
    struct row *row = &b->rows[y & 1], *previous = &b->rows[(y & 1) ^ 1];
    if (b->y != y) {
        row->count = 0;
        if (b->y + 1 != y)
            previous->count = 0;
        b->y = y;
        b->cursor = 0;
    }
    struct instance quad = instance((float)x, (float)y, (float)width, 1, UINT32_MAX, color);
    if (row->count < sizeof row->index / sizeof row->index[0]) {
        if (extend_span(p, previous, row, &quad, coverage, width))
            return true;
        row->index[row->count++] = b->used;
    }
    if (coverage) {
        if (width > SLOT_TEXELS - b->texels)
            return false;
        if (b->texels + width > b->reserved) {
            uint32_t capacity = b->reserved ? b->reserved : 4096;
            while (capacity < b->texels + width)
                capacity *= 2;
            uint8_t *mask = realloc(b->mask, capacity);
            if (!mask)
                return false;
            b->mask = mask;
            b->reserved = capacity;
        }
        quad.origin = p->slot * SLOT_TEXELS + b->texels;
        memcpy(b->mask + b->texels, coverage, width);
        b->texels += width;
    }
    return append(b, PAINT_BASE, quad);
}

static bool glyph_ready(struct game_painter *p) {
    if (!p->glyph_ready)
        p->glyph_ready = painter_setup_glyphs(p->frame);
    return p->glyph_ready;
}

bool painter_glyph_upload(struct game_painter *p, bool rgba, struct game_rect region, const uint8_t *pixels,
                          uint32_t bytes_per_row) {
    if (region.x >= PAINT_GLYPH_DIM || region.y >= PAINT_GLYPH_DIM || !region.width || !region.height
        || region.width > PAINT_GLYPH_DIM - region.x || region.height > PAINT_GLYPH_DIM - region.y
        || bytes_per_row < region.width * (rgba ? 4u : 1u) || bytes_per_row > UINT32_MAX / region.height
        || !pixels || !glyph_ready(p))
        return false;
    return emit(p, (struct game_command){
                       .op = GAME_WRITE_TEXTURE,
                       .handle = rgba ? PAINT_GLYPH_COLOR_TEXTURE : PAINT_GLYPH_ALPHA_TEXTURE,
                       .write_texture = {region, pixels, region.height * bytes_per_row, bytes_per_row, 0}});
}

bool painter_glyph_instance(struct game_painter *p, bool rgba, float x, float y, float w, float h,
                            uint32_t origin, struct paint_color color) {
    return glyph_ready(p)
           && append(p->batch, rgba ? PAINT_GLYPH_COLOR_PIPELINE : PAINT_GLYPH_ALPHA_PIPELINE,
                     instance(x, y, w, h, origin, color));
}

static bool upload(struct game_painter *p) {
    struct paint_batch *b = p->batch;
    uint32_t cursor = b->mask_start;
    while (cursor < b->texels) {
        const uint32_t left = b->texels - cursor;
        uint32_t rows = left / PAINT_ATLAS_DIM, width = PAINT_ATLAS_DIM;
        if (!rows) {
            rows = 1;
            width = left;
        }
        uint32_t row = (p->slot * SLOT_TEXELS + cursor) / PAINT_ATLAS_DIM;
        struct game_rect region = {0, row, width, rows};
        if (!emit(p,
                  (struct game_command){.op = GAME_WRITE_TEXTURE,
                                        .handle = PAINT_BASE,
                                        .write_texture = {region, b->mask + cursor, width * rows, width, 0}}))
            return false;
        cursor += rows * width;
    }
    // A pass after a blur starts on a new row, so its upload never overwrites earlier masks.
    b->mask_start = b->texels = (cursor + PAINT_ATLAS_DIM - 1) / PAINT_ATLAS_DIM * PAINT_ATLAS_DIM;
    while (b->uploaded < b->used) {
        uint32_t buffer = b->uploaded / PER_BUFFER;
        uint32_t start = b->uploaded % PER_BUFFER;
        uint32_t count = b->used - b->uploaded;
        if (count > PER_BUFFER - start)
            count = PER_BUFFER - start;
        if (buffer >= b->buffers) {
            if (!emit(p, (struct game_command){
                             .op = GAME_CREATE_BUFFER,
                             .handle = vertex_handle(buffer),
                             .buffer = {PAINT_VERTEX_BYTES, GAME_VERTEX_BUFFER | GAME_COPY_DST}}))
                return false;
            b->buffers++;
        }
        uint32_t offset = p->slot * SLOT_BYTES + start * PAINT_INSTANCE_BYTES;
        if (!emit(p, (struct game_command){
                         .op = GAME_WRITE_BUFFER,
                         .handle = vertex_handle(buffer),
                         .write_buffer = {offset, b->quads + b->uploaded, count * PAINT_INSTANCE_BYTES}}))
            return false;
        b->uploaded += count;
    }
    return true;
}

static bool flush(struct game_painter *p) {
    struct paint_batch *b = p->batch;
    if (!b->count)
        return true;
    if (!upload(p))
        return false;
    const uint32_t reads[] = {PAINT_BASE, PAINT_GLYPH_ALPHA_TEXTURE, PAINT_GLYPH_COLOR_TEXTURE};
    if (!emit(p,
              (struct game_command){
                  .op = GAME_BEGIN_RENDER_PASS,
                  .pass = {.view = p->frame->view, .reads = reads, .read_count = p->glyph_ready ? 3u : 1u}}))
        return false;
    uint32_t bound = 0;
    for (uint32_t i = 0; i < b->count; ++i) {
        struct draw d = b->draws[i];
        uint32_t group = (d.pipeline == PAINT_BASE ? PAINT_BASE : PAINT_GLYPH_GROUP_BASE) + p->slot;
        if (group != bound && !emit(p, (struct game_command){.op = GAME_SET_BIND_GROUP, .handle = group}))
            return false;
        bound = group;
        uint32_t offset = p->slot * SLOT_BYTES + d.start % PER_BUFFER * PAINT_INSTANCE_BYTES;
        uint32_t buffer = vertex_handle(d.start / PER_BUFFER);
        if (!emit(p, (struct game_command){.op = GAME_SET_PIPELINE, .handle = d.pipeline})
            || !emit(p, (struct game_command){.op = GAME_SET_SCISSOR,
                                              .scissor = {0, 0, p->frame->width, p->frame->height}})
            || !emit(p,
                     (struct game_command){.op = GAME_SET_VERTEX_BUFFER,
                                           .handle = buffer,
                                           .set_buffer = {0, offset, d.count * PAINT_INSTANCE_BYTES, false}})
            || !emit(p, (struct game_command){.op = GAME_DRAW, .draw = {.count = 6, .instances = d.count}}))
            return false;
    }
    b->count = 0;
    painter_shape_start(p);
    return emit(p, (struct game_command){.op = GAME_END_RENDER_PASS});
}

bool painter_before_blur(struct game_painter *p) {
    // Blur uploads uniforms directly into the frame.
    uint32_t uniforms = PAINT_BLUR_TILES * 2 * 256;
    if (p->batch->blurred || !flush(p) || uniforms > STAGING_BYTES - p->batch->staging)
        return false;
    p->batch->staging += uniforms;
    p->batch->blurred = true;
    if (!p->blur_ready)
        p->blur_ready = painter_setup_blur(p->frame);
    return p->blur_ready;
}

bool painter_end(struct game_painter *p) {
    if (!p->frame || !flush(p))
        return false;
    p->frame = nullptr;
    p->slot ^= 1;
    return true;
}
#endif
