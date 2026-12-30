// gpu/painter/src/gpu_blur.rs and encode.rs. The overlay clips against the canvas.
#if EXACT_WORLD_CHRONOBOUNCE || EXACT_WORLD_VECTOR_SWARM
#include "blur.h"
#include <math.h>
#include <string.h>

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

enum { TILE = 128, MAX_RADIUS = 32, STRIPE = 1024, STRIPE_HEIGHT = 1152 };

struct blur_uniform {
    float dst[4], inverse_size[2], src_offset[2], src_max[2];
    float radius, has_tint, tint[4], weights[36], padding[12];
};
static_assert(sizeof(struct blur_uniform) == 256);

struct blur_tile {
    struct game_rect inside, halo;
    uint32_t left, right;
};

static uint32_t smaller(uint32_t a, uint32_t b) {
    return a < b ? a : b;
}

static uint32_t larger(uint32_t a, uint32_t b) {
    return a > b ? a : b;
}

static uint32_t kernel(float sigma, float weights[36]) {
    uint32_t radius = (uint32_t)fminf(ceilf(3.0f * sigma), MAX_RADIUS);
    double inverse = 1.0 / (2.0 * (double)sigma * sigma);
    double raw[MAX_RADIUS + 1] = {1.0}, sum = 1.0;
    for (uint32_t i = 1; i <= radius; i++) {
        raw[i] = exp(-(double)i * i * inverse);
        sum += 2.0 * raw[i];
    }
    for (uint32_t i = 0; i <= radius; i++)
        weights[i] = (float)(raw[i] / sum);
    return radius;
}

static struct game_rect halo_rect(struct game_rect rect, const struct game_frame *frame, uint32_t radius) {
    uint32_t left = smaller(rect.x, radius);
    uint32_t top = smaller(rect.y, radius);
    uint32_t right = smaller(frame->width - rect.x - rect.width, radius);
    uint32_t bottom = smaller(frame->height - rect.y - rect.height, radius);
    return (struct game_rect){rect.x - left, rect.y - top, left + rect.width + right,
                              top + rect.height + bottom};
}

static struct blur_uniform uniform(struct game_rect rect, struct game_rect halo, uint32_t width,
                                   uint32_t height, uint32_t radius, const float weights[36]) {
    struct blur_uniform u = {
        .dst = {(float)rect.x, (float)rect.y, (float)rect.width, (float)rect.height},
        .inverse_size = {1.0f / width, 1.0f / height},
        .src_max = {(float)(halo.width - 1), (float)(halo.height - 1)},
        .radius = (float)radius,
    };
    memcpy(u.weights, weights, sizeof u.weights);
    return u;
}

static bool copy(struct game_frame *frame, uint32_t source, struct game_rect rect, uint32_t target,
                 uint32_t x, uint32_t y) {
    return game_frame_push(
        frame, (struct game_command){.op = GAME_COPY_TEXTURE, .copy = {source, rect, target, x, y}});
}

static bool prepare(struct game_frame *frame, const struct blur_tile *tile, struct game_rect area,
                    uint32_t radius) {
    struct game_rect rect = tile->inside, halo = tile->halo;
    uint32_t left = rect.x - halo.x, top = rect.y - halo.y;
    if (!copy(frame, frame->picture, halo, PAINT_BLUR_TEX_A, 0, 0))
        return false;
    if (rect.y > area.y) {
        uint32_t start = larger(halo.x, tile->left);
        uint32_t end = smaller(halo.x + halo.width, tile->right);
        struct game_rect row = {start - tile->left, 0, end - start, top};
        if (!copy(frame, PAINT_BLUR_ROW_HALO, row, PAINT_BLUR_TEX_A, start - halo.x, 0))
            return false;
    }
    // The column covers the top-left corner whose row storage the previous tile just reused.
    if (rect.x > tile->left) {
        struct game_rect column = {0, 0, left, halo.height};
        if (!copy(frame, PAINT_BLUR_COL_HALO, column, PAINT_BLUR_TEX_A, 0, 0))
            return false;
    } else if (tile->left > area.x) {
        uint32_t start = larger(halo.y, area.y);
        uint32_t end = smaller(halo.y + halo.height, area.y + area.height);
        struct game_rect stripe = {0, start - area.y, left, end - start};
        if (!copy(frame, PAINT_BLUR_STRIPE_HALO, stripe, PAINT_BLUR_TEX_A, 0, start - halo.y))
            return false;
    }
    bool another_row = rect.y + rect.height < area.y + area.height;
    if (rect.x + rect.width < tile->right) {
        struct game_rect edge = {left + rect.width - radius, 0, radius, halo.height};
        if (!copy(frame, PAINT_BLUR_TEX_A, edge, PAINT_BLUR_COL_HALO, 0, 0))
            return false;
    } else if (tile->right < area.x + area.width) {
        // Leave the last rows intact until the next row has read the previous stripe.
        uint32_t start = larger(halo.y, area.y);
        uint32_t end = rect.y + rect.height - (another_row ? radius : 0);
        struct game_rect edge = {left + rect.width - radius, start - halo.y, radius, end - start};
        if (!copy(frame, PAINT_BLUR_TEX_A, edge, PAINT_BLUR_STRIPE_HALO, 0, start - area.y))
            return false;
    }
    if (another_row) {
        struct game_rect edge = {left, top + rect.height - radius, rect.width, radius};
        if (!copy(frame, PAINT_BLUR_TEX_A, edge, PAINT_BLUR_ROW_HALO, rect.x - tile->left, 0))
            return false;
    }
    return true;
}

static bool pass(struct game_frame *frame, uint32_t group, struct game_rect scissor, bool vertical) {
    const uint32_t textures[] = {PAINT_BLUR_TEX_B, PAINT_BLUR_TEX_A, PAINT_BASE};
    struct game_pass target = {
        .view = vertical ? frame->view : PAINT_BLUR_VIEW_B,
        .reads = vertical ? textures : &textures[1],
        .read_count = vertical ? 3 : 1,
    };
    uint32_t pipeline = vertical ? PAINT_BLUR_V_PIPELINE : PAINT_BLUR_H_PIPELINE;
    return game_frame_push(frame, (struct game_command){.op = GAME_BEGIN_RENDER_PASS, .pass = target})
           && game_frame_push(frame, (struct game_command){.op = GAME_SET_PIPELINE, .handle = pipeline})
           && game_frame_push(frame, (struct game_command){.op = GAME_SET_BIND_GROUP, .handle = group})
           && game_frame_push(frame, (struct game_command){.op = GAME_SET_SCISSOR, .scissor = scissor})
           && game_frame_push(frame,
                              (struct game_command){.op = GAME_DRAW, .draw = {.count = 6, .instances = 1}})
           && game_frame_push(frame, (struct game_command){.op = GAME_END_RENDER_PASS});
}

bool painter_blur(struct game_painter *p, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                  float sigma, struct paint_color tint) {
    if (!p || !p->frame || !isfinite(sigma) || sigma < 0.0f)
        return false;
    struct game_frame *frame = p->frame;
    if (sigma == 0.0f || !width || !height || x >= frame->width || y >= frame->height)
        return true;
    width = smaller(width, frame->width - x);
    height = smaller(height, frame->height - y);
    if (width > STRIPE && height > STRIPE_HEIGHT)
        return false;
    struct game_rect area = {x, y, width, height};
    float weights[36] = {};
    uint32_t radius = kernel(sigma, weights);
    uint32_t step = TILE - 2 * radius;
    struct blur_tile tiles[PAINT_BLUR_TILES];
    uint32_t count = 0;
    for (uint32_t left = x, right; left < x + width; left = right) {
        right = left + smaller(STRIPE, x + width - left);
        for (uint32_t row = y, h; row < y + height; row += h) {
            h = smaller(step, y + height - row);
            for (uint32_t col = left, w; col < right; col += w) {
                if (count == PAINT_BLUR_TILES)
                    return false;
                w = smaller(step, right - col);
                struct game_rect inside = {col, row, w, h};
                tiles[count++] = (struct blur_tile){inside, halo_rect(inside, frame, radius), left, right};
            }
        }
    }
    if (!painter_before_blur(p))
        return false;

    struct blur_uniform uniforms[2 * PAINT_BLUR_TILES];
    for (uint32_t i = 0; i < count; i++) {
        struct game_rect halo = tiles[i].halo;
        struct game_rect scratch = {0, 0, halo.width, halo.height};
        uniforms[i * 2] = uniform(scratch, halo, TILE, TILE, radius, weights);
        struct blur_uniform *v = &uniforms[i * 2 + 1];
        *v = uniform(tiles[i].inside, halo, frame->width, frame->height, radius, weights);
        v->src_offset[0] = (float)-(int64_t)halo.x;
        v->src_offset[1] = (float)-(int64_t)halo.y;
        v->has_tint = 1.0f;
        float alpha = tint.a / 255.0f;
        v->tint[0] = tint.r / 255.0f * alpha;
        v->tint[1] = tint.g / 255.0f * alpha;
        v->tint[2] = tint.b / 255.0f * alpha;
        v->tint[3] = alpha;
    }
    uint32_t start = p->slot * (2 * PAINT_BLUR_TILES);
    struct game_command upload = {
        .op = GAME_WRITE_BUFFER,
        .handle = PAINT_BLUR_UNIFORM_BUFFER,
        .write_buffer = {.offset = start * sizeof *uniforms,
                         .data = uniforms,
                         .size = (uint32_t)(2 * count * sizeof *uniforms)},
    };
    if (!game_frame_push(frame, upload))
        return false;
    for (uint32_t i = 0; i < count; i++) {
        const struct blur_tile *tile = &tiles[i];
        uint32_t group = PAINT_BLUR_GROUP_BASE + start + 2 * i;
        struct game_rect scratch = {0, 0, tile->halo.width, tile->halo.height};
        if (!prepare(frame, tile, area, radius) || !pass(frame, group, scratch, false)
            || !pass(frame, group + 1, tile->inside, true))
            return false;
    }
    return true;
}
#endif
