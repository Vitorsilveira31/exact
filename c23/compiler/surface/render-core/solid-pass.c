// game/3d/src/{producer,producer_impl,model_draw,cascade}.rs
#if EXACT_WORLD_PLANT_LIFE
#include "solids.h"
#include "particles.h"
#include "../plant-life/draw.h"
#include <string.h>

static struct game_text fragment(enum solid_pass pass, uint32_t alpha) {
    if (alpha == 2)
        return pass == LIT_SCENE_SUN ? GAME_TEXT("lit_blended_sun") : GAME_TEXT("lit_blended");
    bool cutout = alpha == 1;
    switch (pass) {
    case SUN_DEPTH:
        return cutout ? GAME_TEXT("lit_cutout_depth") : (struct game_text){};
    case VIEW_DEPTH:
        return cutout ? GAME_TEXT("fx_cutout_depth") : GAME_TEXT("fx_opaque_depth");
    case LIT_SCENE:
        return cutout ? GAME_TEXT("lit_cutout") : GAME_TEXT("lit_opaque");
    case LIT_SCENE_SUN:
        return cutout ? GAME_TEXT("lit_cutout_sun") : GAME_TEXT("lit_opaque_sun");
    }
}

static uint32_t *pipeline_id(struct game_solid_state *s, enum solid_pass pass, const struct solid_row *row) {
    return &s->pipelines[pass][row->model][row->instance->flags & 3][row->instance->cull];
}

static bool pipeline(struct solid_frame *f, enum solid_pass pass, const struct solid_row *row) {
    uint32_t *handle = pipeline_id(f->held, pass, row);
    if (*handle)
        return true;
    bool color = pass == LIT_SCENE || pass == LIT_SCENE_SUN;
    bool blend = (row->instance->flags & 3) == 2;
    const struct game_attribute attrs[] = {
        {GAME_FLOAT32X3, 0, 0},
        {GAME_FLOAT32X3, 12, 1},
        {GAME_UNORM8X4, 24, 2},
        {GAME_FLOAT32X2, 28, 3},
    };
    const struct game_vertex_layout layout = {
        .stride = row->model ? 36 : 28,
        .attributes = attrs,
        .count = row->model ? 4 : 3,
    };
    struct game_pipeline desc = {
        .layout = pass == LIT_SCENE_SUN ? f->held->lit_layout : f->held->layout,
        .shader = f->held->shader,
        .vertex = row->model ? GAME_TEXT("model_vertex") : GAME_TEXT("lit_vertex"),
        .fragment = fragment(pass, row->instance->flags & 3),
        .vertices = &layout,
        .vertex_count = 1,
        .format = color ? GAME_RGBA16_FLOAT : GAME_DEPTH32_FLOAT,
        .write_mask = color ? 15 : 0,
        .blend = blend,
        .color = {GAME_SRC_ALPHA, GAME_ONE_MINUS_SRC_ALPHA, 0},
        .alpha = {GAME_ONE, GAME_ONE_MINUS_SRC_ALPHA, 0},
        .depth = true,
        .depth_write = !blend,
        .compare = GAME_GREATER_EQUAL,
        .topology = GAME_TRIANGLE_LIST,
        .samples = color ? 4 : 1,
        .cull = row->instance->cull,
        .bias_slope = pass == SUN_DEPTH ? -1.5f : 0,
    };
    *handle = game_handle(f->state);
    if (!*handle)
        return false;
    EMIT(.op = GAME_CREATE_RENDER_PIPELINE, .handle = *handle, .pipeline = desc);
    return true;
}

bool game_solids_pipelines(struct solid_frame *f, bool shadows) {
    for (uint32_t i = 0; i < f->scene->instance_count; ++i) {
        const struct solid_row *row = &f->held->rows[i];
        if ((i < f->opaque && (row->passes & 4) && !pipeline(f, VIEW_DEPTH, row))
            || ((row->passes & 4) && !pipeline(f, shadows ? LIT_SCENE_SUN : LIT_SCENE, row))
            || (i < f->opaque && (row->passes & 3) && !pipeline(f, SUN_DEPTH, row)))
            return false;
    }
    if (!f->held->sky) {
        f->held->sky = game_handle(f->state);
        if (!f->held->sky)
            return false;
        const struct game_attribute corner = {.format = GAME_FLOAT32X2};
        const struct game_vertex_layout layout = {.stride = 8, .attributes = &corner, .count = 1};
        EMIT(.op = GAME_CREATE_RENDER_PIPELINE, .handle = f->held->sky,
             .pipeline = {.layout = f->held->layout,
                          .shader = f->held->shader,
                          .vertex = GAME_TEXT("lit_sky_vertex"),
                          .fragment = GAME_TEXT("lit_sky_fragment"),
                          .vertices = &layout,
                          .vertex_count = 1,
                          .format = GAME_RGBA16_FLOAT,
                          .write_mask = 15,
                          .depth = true,
                          .compare = GAME_GREATER_EQUAL,
                          .topology = GAME_TRIANGLE_LIST,
                          .samples = 4});
    }
    return true;
}

static bool same_batch(const struct game_3d_instance *a, const struct game_3d_instance *b) {
    return a->mesh == b->mesh && a->first == b->first && a->count == b->count
           && a->base_vertex == b->base_vertex && a->flags == b->flags && a->cull == b->cull;
}

struct bound_state {
    uint32_t pipeline, vertex;
};

static bool batch(struct solid_frame *f, enum solid_pass pass, struct bound_state *bound, uint32_t first,
                  uint32_t count) {
    struct game_solid_state *s = f->held;
    const struct solid_row *row = &s->rows[first];
    const struct game_3d_instance *item = row->instance;
    uint32_t pipe = *pipeline_id(s, pass, row);
    if (pipe != bound->pipeline) {
        EMIT(.op = GAME_SET_PIPELINE, .handle = pipe);
        if (!bound->pipeline) {
            EMIT(.op = GAME_SET_BIND_GROUP, .handle = s->core);
            EMIT(.op = GAME_SET_BIND_GROUP, .group_index = 1, .handle = s->own);
            if (pass == LIT_SCENE_SUN)
                EMIT(.op = GAME_SET_BIND_GROUP, .group_index = 2, .handle = s->inputs);
        }
        bound->pipeline = pipe;
    }
    const struct solid_geometry *g = &s->geometry[item->mesh];
    if (g->vertex != bound->vertex) {
        EMIT(.op = GAME_SET_VERTEX_BUFFER, .handle = g->vertex, .set_buffer = {.size = g->vertex_bytes});
        EMIT(.op = GAME_SET_INDEX_BUFFER, .handle = g->index,
             .set_buffer = {.size = g->index_bytes, .index32 = true});
        bound->vertex = g->vertex;
    }
    EMIT(.op = GAME_DRAW_INDEXED, .draw = {.first = item->first,
                                           .count = item->count,
                                           .first_instance = first,
                                           .instances = count,
                                           .base_vertex = item->base_vertex});
    return true;
}

// Additive particles precede the deferred phase. A depth tie preserves producer order.
static bool transparent(struct solid_frame *f, enum solid_pass pass) {
    const struct game_3d_scene *scene = f->scene;
    if (f->opaque == scene->instance_count)
        return !game_particles(f->frame, scene, false, f->state->core_layout, f->state->globals, false,
                               f->phase);
    uint32_t emitters[2], keys[2], n = 0;
    if (scene->plant->emitter_count > 2)
        return false;
    for (uint32_t i = 0; i < scene->plant->emitter_count; ++i) {
        if (scene->plant->emitters[i].additive) {
            if (!game_particle_draw(f->frame, scene, i))
                return false;
            continue;
        }
        uint32_t key = game_particle_depth(scene, i, f->phase);
        uint32_t at = n;
        if (n && key < keys[0]) {
            keys[1] = keys[0];
            emitters[1] = emitters[0];
            at = 0;
        }
        emitters[at] = i;
        keys[at] = key;
        ++n;
    }
    struct bound_state bound = {};
    uint32_t next = 0;
    for (uint32_t i = f->opaque; i < scene->instance_count; ++i) {
        const struct solid_row *row = &f->held->rows[i];
        if (!(row->passes & 4))
            continue;
        while (next < n && keys[next] < row->depth) {
            if (!game_particle_draw(f->frame, scene, emitters[next++]))
                return false;
            bound = (struct bound_state){};
        }
        if (!batch(f, pass, &bound, i, 1))
            return false;
    }
    while (next < n)
        if (!game_particle_draw(f->frame, scene, emitters[next++]))
            return false;
    return true;
}

static bool draw(struct solid_frame *f, enum solid_pass pass, uint32_t cascade) {
    const struct game_solid_state *s = f->held;
    struct bound_state bound = {};
    uint8_t bit = pass == SUN_DEPTH ? 1u << cascade : 4;
    for (uint32_t first = 0, end; first < f->opaque; first = end) {
        end = first + 1;
        if (!(s->rows[first].passes & bit))
            continue;
        while (end < f->opaque && (s->rows[end].passes & bit)
               && same_batch(s->rows[first].instance, s->rows[end].instance))
            ++end;
        if (!batch(f, pass, &bound, first, end - first))
            return false;
    }
    if (pass == LIT_SCENE || pass == LIT_SCENE_SUN) {
        EMIT(.op = GAME_SET_PIPELINE, .handle = s->sky);
        EMIT(.op = GAME_SET_BIND_GROUP, .handle = s->core);
        EMIT(.op = GAME_SET_BIND_GROUP, .group_index = 1, .handle = s->own);
        EMIT(.op = GAME_SET_VERTEX_BUFFER, .handle = s->triangle, .set_buffer = {.size = 24});
        EMIT(.op = GAME_DRAW, .draw = {.count = 3, .instances = 1});
        return transparent(f, pass);
    }
    return true;
}

// The displayed tick and phase byte match game/render-core/src/time.rs.
static bool globals(struct solid_frame *f, enum solid_pass pass, uint32_t cascade) {
    const struct game_3d_scene *scene = f->scene;
    const float *matrix = pass == SUN_DEPTH ? f->cascades[cascade] : scene->view_projection;
    bool interpolating = f->phase != 1 && scene->tick;
    uint64_t displayed = scene->tick - interpolating;
    struct solid_globals g = {
        .viewport = {pass == SUN_DEPTH ? 2048 : f->frame->width, pass == SUN_DEPTH ? 2048 : f->frame->height},
        .phase = f->phase,
        .instance_base = f->held->now.capacity,
        .time = {(uint32_t)displayed, (uint32_t)(displayed >> 32),
                 interpolating ? (uint32_t)(f->phase * 256) : 0, 0},
    };
    memcpy(g.matrix, matrix, sizeof g.matrix);
    if (pass == LIT_SCENE_SUN)
        memcpy(g.reads, f->cascades, sizeof f->cascades);
    return game_write(f->frame, f->state->globals, 0, &g, sizeof g);
}

bool game_solids_pass(struct solid_frame *f, enum solid_pass pass, uint32_t cascade) {
    if (!globals(f, pass, cascade))
        return false;
    struct game_solid_state *s = f->held;
    uint32_t reads[8];
    memcpy(reads, s->reads, sizeof s->reads);
    struct game_pass desc = {.clear_depth = true, .reads = reads, .read_count = 6};
    if (pass == SUN_DEPTH) {
        desc.depth = s->sun[cascade].view;
        desc.pass = cascade;
    } else if (pass == VIEW_DEPTH) {
        desc.depth = f->state->depth_view;
        desc.pass = 2;
    } else {
        desc.pass = 3;
        desc.view = s->msaa.view;
        desc.resolve = s->color.view;
        desc.depth = s->depth.view;
        desc.discard_depth = true;
        desc.clear = true;
        desc.discard = true;
        desc.color[3] = 1;
        if (pass == LIT_SCENE_SUN) {
            reads[6] = s->sun[0].texture;
            reads[7] = s->sun[1].texture;
            desc.read_count = 8;
        }
    }
    EMIT(.op = GAME_BEGIN_RENDER_PASS, .pass = desc);
    if (!draw(f, pass, cascade))
        return false;
    EMIT(.op = GAME_END_RENDER_PASS);
    return true;
}
#endif
