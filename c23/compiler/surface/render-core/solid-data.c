// game/3d/src/{producer_impl,models,lamps}.rs and game/render-core/src/gpu.rs
#if EXACT_WORLD_PLANT_LIFE
#include "solids.h"
#include "pools.h"
#include "clusters.h"
#include "post.h"
#include "../plant-life/shader-words.h"
#include <stdlib.h>
#include <string.h>

void game_solids_drop(struct game_solid_state *held) {
    if (!held)
        return;
    game_post_drop(held->post);
    free(held->before.mirror);
    free(held->now.mirror);
    free(held->records.mirror);
    free(held->order.mirror);
    free(held->payloads.mirror);
    free(held->grid.mirror);
    free(held->lamps.mirror);
    free(held->grid_words);
    free(held->lamp_rows);
    free(held->geometry);
    free(held->rows);
    free(held->encoded);
    free(held->ordered);
    free(held);
}

static bool target(struct solid_frame *f, struct solid_target *t, enum game_format format, uint32_t samples) {
    if (t->texture) {
        EMIT(.op = GAME_DESTROY, .handle = t->view, .destroy = GAME_TEXTURE_VIEW);
        EMIT(.op = GAME_DESTROY, .handle = t->texture, .destroy = GAME_TEXTURE);
    }
    t->texture = game_handle(f->state);
    t->view = game_handle(f->state);
    if (!t->view)
        return false;
    uint32_t usage = GAME_RENDER_ATTACHMENT | (samples == 1 ? GAME_TEXTURE_BINDING : 0);
    EMIT(.op = GAME_CREATE_TEXTURE, .handle = t->texture,
         .texture = {.width = f->frame->width,
                     .height = f->frame->height,
                     .format = format,
                     .usage = usage,
                     .samples = samples});
    EMIT(.op = GAME_CREATE_TEXTURE_VIEW, .handle = t->view, .texture_view = t->texture);
    return true;
}

static bool layouts(struct solid_frame *f) {
    struct game_solid_state *s = f->held;
    const struct game_binding_layout own[] = {
        {0, GAME_VERTEX_FRAGMENT, GAME_STORAGE_READ}, {1, GAME_FRAGMENT, GAME_COMPARISON_SAMPLER},
        {2, GAME_FRAGMENT, GAME_TEXTURE_ARRAY},       {3, GAME_FRAGMENT, GAME_TEXTURE_ARRAY},
        {4, GAME_FRAGMENT, GAME_TEXTURE_ARRAY},       {5, GAME_FRAGMENT, GAME_TEXTURE_ARRAY},
        {6, GAME_FRAGMENT, GAME_TEXTURE_ARRAY},       {7, GAME_FRAGMENT, GAME_TEXTURE_ARRAY},
        {8, GAME_FRAGMENT, GAME_SAMPLER_BINDING},     {9, GAME_FRAGMENT, GAME_SAMPLER_BINDING},
        {10, GAME_FRAGMENT, GAME_STORAGE_READ},       {11, GAME_FRAGMENT, GAME_STORAGE_READ},
    };
    const struct game_binding_layout shadows[] = {
        {0, GAME_FRAGMENT, GAME_DEPTH_TEXTURE},
        {1, GAME_FRAGMENT, GAME_DEPTH_TEXTURE},
    };
    s->own_layout = game_handle(f->state);
    s->sun_layout = game_handle(f->state);
    s->layout = game_handle(f->state);
    s->lit_layout = game_handle(f->state);
    s->sampler = game_handle(f->state);
    s->inputs = game_handle(f->state);
    s->shader = game_handle(f->state);
    if (!s->shader)
        return false;
    EMIT(.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = s->own_layout, .group_layout = {own, 12});
    EMIT(.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = s->sun_layout, .group_layout = {shadows, 2});
    const uint32_t groups[] = {f->state->core_layout, s->own_layout, s->sun_layout};
    EMIT(.op = GAME_CREATE_PIPELINE_LAYOUT, .handle = s->layout, .pipeline_layout = {groups, 2});
    EMIT(.op = GAME_CREATE_PIPELINE_LAYOUT, .handle = s->lit_layout, .pipeline_layout = {groups, 3});
    EMIT(.op = GAME_CREATE_SAMPLER, .handle = s->sampler,
         .sampler = {.mag = 1, .min = 1, .comparison = true, .compare = GAME_GREATER_EQUAL});
    const struct game_binding inputs[] = {
        {0, GAME_TEXTURE_VIEW, s->sun[0].view, 0, 0},
        {1, GAME_TEXTURE_VIEW, s->sun[1].view, 0, 0},
    };
    EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = s->inputs, .group = {s->sun_layout, inputs, 2});
    const uint32_t selection[] = {PLANT_SOLIDS_WORDS};
    EMIT(.op = GAME_CREATE_BAKED_SHADER_MODULE, .handle = s->shader,
         .shader = {GAME_TEXT("solids"), selection, sizeof selection / sizeof *selection});
    return true;
}

static bool geometry(struct solid_frame *f) {
    struct game_solid_state *s = f->held;
    const float corners[] = {-1, -1, 3, -1, -1, 3};
    if (!game_buffer(f->state, f->frame, &s->triangle, GAME_VERTEX_BUFFER, sizeof corners)
        || !game_write(f->frame, s->triangle, 0, corners, sizeof corners))
        return false;
    s->mesh_count = f->scene->mesh_count;
    s->geometry = calloc(s->mesh_count, sizeof *s->geometry);
    if (s->mesh_count && !s->geometry)
        return false;
    for (uint32_t i = 0; i < s->mesh_count; i++) {
        const struct game_3d_mesh *mesh = &f->scene->meshes[i];
        struct solid_geometry *g = &s->geometry[i];
        if (!mesh->vertex_count || !mesh->index_count)
            continue;
        if ((mesh->stride != 28 && mesh->stride != 36) || mesh->vertex_count > UINT32_MAX / mesh->stride
            || mesh->index_count > UINT32_MAX / 4 || !mesh->vertices || !mesh->indices)
            return false;
        g->vertex_bytes = mesh->vertex_count * mesh->stride;
        g->index_bytes = mesh->index_count * 4;
        if (mesh->stride == 28) {
            const uint8_t *vertices = mesh->vertices;
            for (uint32_t v = 0; v < mesh->vertex_count; ++v) {
                float position[3];
                memcpy(position, vertices + v * mesh->stride, sizeof position);
                for (uint32_t a = 0; a < 3; ++a) {
                    if (!v || position[a] < g->bounds.limit[0][a])
                        g->bounds.limit[0][a] = position[a];
                    if (!v || position[a] > g->bounds.limit[1][a])
                        g->bounds.limit[1][a] = position[a];
                }
            }
        }
#ifdef __wasm__
        const struct game_model_upload *uploaded = f->scene->assets ? f->scene->assets->uploaded : nullptr;
        if (uploaded) {
            if (uploaded->generation != f->frame->generation || uploaded->mesh_count != s->mesh_count)
                return false;
            g->vertex = uploaded->first_buffer + 2 * i;
            g->index = g->vertex + 1;
            continue;
        }
#endif
        if (!game_buffer(f->state, f->frame, &g->vertex, GAME_VERTEX_BUFFER, g->vertex_bytes)
            || !game_write(f->frame, g->vertex, 0, mesh->vertices, g->vertex_bytes)
            || !game_buffer(f->state, f->frame, &g->index, GAME_INDEX, g->index_bytes)
            || !game_write(f->frame, g->index, 0, mesh->indices, g->index_bytes))
            return false;
    }
    return true;
}

static bool prepare_pools(struct solid_frame *f) {
    struct game_solid_state *s = f->held;
#ifdef __wasm__
    const struct game_model_upload *uploaded = f->scene->assets ? f->scene->assets->uploaded : nullptr;
    if (uploaded) {
        memcpy(s->pools, uploaded->pools, sizeof s->pools);
        memcpy(s->reads, uploaded->reads, sizeof s->reads);
        return true;
    }
#endif
    return game_model_pools(f->frame, f->scene->assets, s->pools, s->reads);
}

static bool prepare(struct solid_frame *f) {
    struct game_solid_state *s = f->held;
    s->grid_words = calloc(1, GAME_GRID_BYTES);
    s->lamp_rows = calloc(1, GAME_LAMP_BYTES);
    if (!s->grid_words || !s->lamp_rows)
        return false;
    for (unsigned i = 0; i < 2; i++)
        if (!game_texture(f->state, f->frame, 2048, 2048, GAME_DEPTH32_FLOAT,
                          GAME_RENDER_ATTACHMENT | GAME_TEXTURE_BINDING, &s->sun[i].texture, &s->sun[i].view))
            return false;
    s->grid.capacity = GAME_GRID_BYTES / 16;
    s->lamps.capacity = GAME_LAMP_BYTES / 64;
    return game_buffer(f->state, f->frame, &f->state->globals, GAME_UNIFORM_BUFFER,
                       sizeof(struct solid_globals))
           && game_buffer(f->state, f->frame, &s->grid.handle, GAME_STORAGE_BUFFER, GAME_GRID_BYTES)
           && game_buffer(f->state, f->frame, &s->lamps.handle, GAME_STORAGE_BUFFER, GAME_LAMP_BYTES)
           && prepare_pools(f) && geometry(f) && layouts(f);
}

static bool table(struct solid_frame *f, struct solid_table *t, uint32_t count, uint32_t stride) {
    if (t->capacity >= count && t->handle)
        return true;
    if (t->handle)
        EMIT(.op = GAME_DESTROY, .handle = t->handle, .destroy = GAME_BUFFER);
    uint32_t capacity = GAME_MIRROR_MIN;
    while (capacity < count) {
        if (capacity > UINT32_MAX / 2)
            return false;
        capacity *= 2;
    }
    if (capacity > UINT32_MAX / stride)
        return false;
    t->capacity = capacity;
    free(t->mirror);
    t->mirror = nullptr;
    t->written = 0;
    return game_buffer(f->state, f->frame, &t->handle, GAME_STORAGE_BUFFER, capacity * stride);
}

// game/render-core/src/mirror.rs. Emit each contiguous run of changed elements once.
// A replacement GPU buffer starts with an empty mirror, including after device loss.
static bool upload(struct solid_frame *f, struct solid_table *table, const void *data, uint32_t count,
                   uint32_t stride) {
    if (count > table->capacity || table->capacity > UINT32_MAX / stride)
        return false;
    if (!table->mirror) {
        table->mirror = malloc(table->capacity * stride);
        if (!table->mirror)
            return false;
    }
    const uint8_t *src = data;
    uint32_t bytes = count * stride;
    uint32_t common = bytes < table->written ? bytes : table->written;
    if (bytes == common && !memcmp(table->mirror, src, bytes))
        return true;
    for (uint32_t off = 0; off < bytes;) {
        if (off < common && !memcmp(table->mirror + off, src + off, stride)) {
            off += stride;
            continue;
        }
        uint32_t begin = off;
        off += stride;
        while (off < common && memcmp(table->mirror + off, src + off, stride))
            off += stride;
        if (off >= common)
            off = bytes;
        if (!game_write(f->frame, table->handle, begin, src + begin, off - begin))
            return false;
        memcpy(table->mirror + begin, src + begin, off - begin);
    }
    if (bytes > table->written)
        table->written = bytes;
    return true;
}

static bool bindings(struct solid_frame *f) {
    struct game_solid_state *s = f->held;
    const struct game_3d_scene *scene = f->scene;
    if (s->core && scene->pose_count <= s->now.capacity && scene->instance_count <= s->records.capacity
        && scene->payload_count <= s->payloads.capacity)
        return true;
    if (s->core) {
        EMIT(.op = GAME_DESTROY, .handle = s->core, .destroy = GAME_BIND_GROUP);
        EMIT(.op = GAME_DESTROY, .handle = s->own, .destroy = GAME_BIND_GROUP);
    }
    if (!table(f, &s->before, scene->pose_count, 40) || !table(f, &s->now, scene->pose_count, 40)
        || !table(f, &s->records, scene->instance_count, 20) || !table(f, &s->order, scene->instance_count, 4)
        || !table(f, &s->payloads, scene->payload_count, 128))
        return false;
    const struct game_binding core[] = {
        {0, GAME_BUFFER, f->state->globals, 0, sizeof(struct solid_globals)},
        {1, GAME_BUFFER, s->before.handle, 0, s->before.capacity * 40},
        {2, GAME_BUFFER, s->now.handle, 0, s->now.capacity * 40},
        {3, GAME_BUFFER, s->records.handle, 0, s->records.capacity * 20},
        {4, GAME_BUFFER, s->order.handle, 0, s->order.capacity * 4},
    };
    struct game_binding own[12] = {
        {0, GAME_BUFFER, s->payloads.handle, 0, s->payloads.capacity * 128},
        {1, GAME_SAMPLER, s->sampler, 0, 0},
        [10] = {10, GAME_BUFFER, s->grid.handle, 0, GAME_GRID_BYTES},
        [11] = {11, GAME_BUFFER, s->lamps.handle, 0, GAME_LAMP_BYTES},
    };
    memcpy(own + 2, s->pools, sizeof s->pools);
    s->core = game_handle(f->state);
    s->own = game_handle(f->state);
    if (!s->own)
        return false;
    EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = s->core, .group = {f->state->core_layout, core, 5});
    EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = s->own, .group = {s->own_layout, own, 12});
    return true;
}

static bool instances(struct solid_frame *f) {
    struct game_solid_state *s = f->held;
    const struct game_3d_scene *scene = f->scene;
    if (!scene->instance_count)
        return true;
    if (scene->instance_count > s->scratch_count) {
        uint32_t capacity = s->records.capacity;
        free(s->rows);
        free(s->encoded);
        free(s->ordered);
        s->rows = calloc(capacity, sizeof *s->rows);
        s->encoded = calloc(capacity, sizeof *s->encoded);
        s->ordered = calloc(capacity, sizeof *s->ordered);
        if (!s->rows || !s->encoded || !s->ordered)
            return false;
        s->scratch_count = capacity;
    }
    for (uint32_t i = 0; i < scene->instance_count; i++) {
        const struct game_3d_instance *item = &scene->instances[i];
        if (item->mesh >= s->mesh_count || item->pose >= scene->pose_count
            || item->material >= scene->payload_count || item->over >= scene->payload_count || item->cull > 2
            || (item->flags & 3) > 2 || !item->count)
            return false;
        const struct game_3d_mesh *mesh = &scene->meshes[item->mesh];
        if (item->first > mesh->index_count || item->count > mesh->index_count - item->first
            || item->base_vertex < 0 || (uint32_t)item->base_vertex >= mesh->vertex_count)
            return false;
        bool model = mesh->stride == 36;
        s->rows[i] = (struct solid_row){.instance = item, .original = i, .model = model};
        s->encoded[i] = (struct solid_record){
            .pose = item->pose,
            .payload = model ? item->over : item->material,
            .word0 = model ? item->material : 0,
            .word1 = item->over ? 0x80000000u : 0,
        };
    }
    game_solids_order(f);
    for (uint32_t i = 0; i < scene->instance_count; i++)
        s->ordered[i] = s->rows[i].original;
    return upload(f, &s->records, s->encoded, scene->instance_count, sizeof *s->encoded)
           && upload(f, &s->order, s->ordered, scene->instance_count, sizeof *s->ordered);
}

bool game_solids_prepare(struct solid_frame *f, bool fresh, bool resized) {
    struct game_solid_state *s = f->held;
    const struct game_3d_scene *scene = f->scene;
    if (fresh && !prepare(f))
        return false;
    if (resized
        && (!target(f, &s->color, GAME_RGBA16_FLOAT, 1) || !target(f, &s->msaa, GAME_RGBA16_FLOAT, 4)
            || !target(f, &s->depth, GAME_DEPTH32_FLOAT, 4)))
        return false;
    if (scene->mesh_count != s->mesh_count || !bindings(f) || !instances(f))
        return false;
    memset(s->grid_words, 0, GAME_GRID_BYTES);
    memset(s->lamp_rows, 0, GAME_LAMP_BYTES);
    if (!game_clusters(scene, (float)f->frame->width / f->frame->height, s->grid_words, s->lamp_rows))
        return false;
    if (scene->pose_count) {
        const struct game_3d_pose *before = scene->previous ? scene->previous : scene->now;
        if (!upload(f, &s->before, before, scene->pose_count, sizeof *before)
            || !upload(f, &s->now, scene->now, scene->pose_count, sizeof *scene->now))
            return false;
    }
    return upload(f, &s->payloads, scene->payloads, scene->payload_count, sizeof *scene->payloads)
           && upload(f, &s->grid, s->grid_words, s->grid.capacity, 16)
           && upload(f, &s->lamps, s->lamp_rows, s->lamps.capacity, 64);
}
#endif
