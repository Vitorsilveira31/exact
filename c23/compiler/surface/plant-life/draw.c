// game/fixtures/plant-life/src/{art,look,picture}.rs and game/3d/src/model_draw.rs
#if EXACT_WORLD_PLANT_LIFE
#include "draw.h"
#include "solids.h"
#include "look.h"
#include "../render-core/render-3d.h"
#include <stdlib.h>
#include <string.h>

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

enum {
    SHAPES = PLANT_DISC + 1,
    MESH_COUNT = SHAPES + PLANT_MODEL_COUNT - 1,
    // The solids shader selection assigns this record to the atmosphere.
    ATMOSPHERE = 236,
    EMITTERS = 2, // Weather stream and gardener burst
};

struct placed {
    plant_entity owner;
    uint32_t part;
    struct plant_piece piece;
};

struct picture {
    uint64_t tick;
    bool ready;
    struct plant_camera camera;
    struct plant_sky_light sky;
    struct placed *rows;
    uint32_t count, capacity;
    struct plant_lamp *lamps;
    uint32_t lamp_count, lamp_capacity;
    struct plant_emitter emitters[EMITTERS];
    uint32_t emitter_count;
};

struct plant_visual {
    struct game_renderer renderer;
    const struct game_asset_family *assets;
    struct game_3d_mesh meshes[MESH_COUNT];
    struct game_3d_instance *parts;
    uint32_t part_start[PLANT_MODEL_COUNT + 1];
    uint32_t catalogue[PLANT_MODEL_COUNT];
    struct game_3d_payload *payloads;
    uint32_t shared, payload_capacity;
    struct game_3d_instance *instances;
    uint32_t instance_capacity;
    struct game_3d_pose *previous, *now;
    uint32_t previous_capacity, now_capacity;
    uint32_t *lookup;
    uint32_t lookup_capacity;
    struct picture before, current;
    struct game_3d_scene scene;
    struct plant_context context;
    struct plant_vec3 emitter_previous[EMITTERS];
    bool prepared;
};

static void *reserve(void *old, size_t stride, uint32_t *capacity, uint32_t count) {
    if (*capacity >= count)
        return old;
    uint32_t room = *capacity ? *capacity : 16;
    while (room < count && room <= UINT32_MAX / 2)
        room *= 2;
    if (room < count || room > SIZE_MAX / stride)
        room = count;
    if (room > SIZE_MAX / stride)
        return nullptr;
    void *next = realloc(old, room * stride);
    if (next)
        *capacity = room;
    return next;
}

static bool piece(void *ctx, plant_entity owner, uint32_t part, const struct plant_piece *piece) {
    struct picture *p = ctx;
    if (p->count == UINT32_MAX || (unsigned)piece->model >= PLANT_MODEL_COUNT
        || (!piece->model && (unsigned)piece->shape >= SHAPES))
        return false;
    struct placed *rows = reserve(p->rows, sizeof *rows, &p->capacity, p->count + 1);
    if (!rows)
        return false;
    p->rows = rows;
    rows[p->count++] = (struct placed){owner, part, *piece};
    return true;
}

static bool lamp(void *ctx, uint32_t part, const struct plant_lamp *lamp) {
    (void)part;
    struct picture *p = ctx;
    if (p->lamp_count == UINT32_MAX)
        return false;
    struct plant_lamp *lamps = reserve(p->lamps, sizeof *lamps, &p->lamp_capacity, p->lamp_count + 1);
    if (!lamps)
        return false;
    p->lamps = lamps;
    lamps[p->lamp_count++] = *lamp;
    return true;
}

static bool emitter(void *ctx, plant_entity owner, const struct plant_emitter *emitter) {
    (void)owner;
    struct picture *p = ctx;
    if (p->emitter_count == EMITTERS)
        return false;
    p->emitters[p->emitter_count++] = *emitter;
    return true;
}

static void release_picture(struct picture *p) {
    free(p->rows);
    free(p->lamps);
}

static void release_meshes(struct plant_visual *v) {
    plant_solids_drop(v->meshes);
    for (unsigned i = SHAPES; i < MESH_COUNT; ++i)
        free((void *)v->meshes[i].indices);
    memset(v->meshes, 0, sizeof v->meshes);
    free(v->parts);
    v->parts = nullptr;
    v->assets = nullptr;
}

#if defined(__wasm__)
void plant_visual_detach(struct plant_visual *v) {
    if (v)
        game_renderer_drop(&v->renderer);
}

// A restore or look edit replaces sampled poses without changing GPU handles.
void plant_visual_invalidate(struct plant_visual *v) {
    if (v) {
        v->before.ready = false;
        v->current.ready = false;
        v->prepared = false;
    }
}
#endif

void plant_visual_drop(struct plant_visual *v) {
    if (!v)
        return;
    release_picture(&v->current);
    release_picture(&v->before);
    release_meshes(v);
    free(v->instances);
    free(v->payloads);
    free(v->previous);
    free(v->now);
    free(v->lookup);
    game_renderer_drop(&v->renderer);
    free(v);
}

const char *plant_visual_capture(struct plant_visual **visual, const struct plant_world *w) {
    struct plant_visual *v = *visual;
    if (!v) {
        v = calloc(1, sizeof *v);
        if (!v)
            return "Could not allocate the Plant Life renderer";
        *visual = v;
    }
    if (v->current.ready && v->current.tick == w->tick)
        return nullptr;
    // Build in the spare picture. Allocation failure keeps the last complete tick.
    struct picture *p = &v->before;
    p->ready = false;
    p->count = p->lamp_count = p->emitter_count = 0;
    v->prepared = false;
    if (!plant_picture(w, &(struct plant_scene){p, piece, lamp, emitter}))
        return "Could not collect the garden picture";
    p->tick = w->tick;
    p->camera = plant_camera(w);
    p->sky = plant_sky_light(w);
    p->ready = true;
    struct picture previous = v->current;
    v->current = *p;
    v->before = previous;
    if (!w->tick || previous.tick != w->tick - 1)
        v->before.ready = false;
    return nullptr;
}

// game/3d/src/model_arrival.rs. Base colour has three words. Other maps pack
// a pool, eight layer bits and four address bits in one exactly representable float.
static bool model_payload(const struct game_asset_family *assets, const struct game_model *model,
                          uint32_t index, const struct game_model_material *m, struct game_3d_payload *out) {
    *out = (struct game_3d_payload){};
    float *s = out->slots;
    memcpy(s, m->base, sizeof m->base);
    memcpy(s + 4, m->emissive, sizeof m->emissive);
    s[7] = m->metallic;
    s[8] = m->roughness;
    s[9] = (m->flags & 3) == 1 ? m->cutoff : 0;
    s[11] = (float)index;
    for (unsigned i = 0; i < 5; ++i) {
        uint32_t picture = m->pictures[i][0], address = m->pictures[i][1];
        if (picture == GAME_MODEL_NONE)
            continue;
        uint64_t handle;
        if (!game_model_picture(model, picture, &handle))
            return false;
        const struct game_asset_entry *e = game_asset_find(assets, handle);
        if (!e || e->layer > 255 || address > 15 || e->cells[0] < 9 || e->cells[0] > 11)
            return false;
        uint32_t pool = e->cells[0] - 8 + (e->border == 1 ? 0 : 3);
        if (i == 0) {
            s[12] = (float)pool;
            s[13] = (float)e->layer;
            s[14] = (float)address;
        } else {
            s[19 + i] = (float)((pool << 12) | (e->layer << 4) | address);
        }
    }
    if (m->pictures[1][0] != GAME_MODEL_NONE)
        s[24] = m->normal_scale;
    if (m->pictures[4][0] != GAME_MODEL_NONE)
        s[25] = m->occlusion_strength;
    return true;
}

static bool model_mesh(struct game_3d_mesh *mesh, const struct game_model *model) {
    uint32_t n = model->counts[1];
    if (!n || n % 3 || n > UINT32_MAX / (2 * sizeof(uint32_t)))
        return false;
    uint32_t *indices = malloc(n * 2 * sizeof *indices);
    if (!indices)
        return false;
    // Each part uses local indices. Its vertex base is supplied by the draw.
    memcpy(indices, model->indices, n * sizeof *indices);
    for (uint32_t i = 0; i < n; i += 3) {
        indices[n + i] = indices[i];
        indices[n + i + 1] = indices[i + 2];
        indices[n + i + 2] = indices[i + 1];
    }
    *mesh = (struct game_3d_mesh){model->vertices, indices, model->counts[0], n * 2, GAME_MODEL_VERTEX};
    return true;
}

static const char *load_meshes(struct plant_visual *v, const struct game_asset_family *assets) {
    struct plant_art art = {};
    const char *error = plant_art_load(assets, &art);
    if (error)
        return error;
    if (!plant_solids(v->meshes))
        return "Could not build the garden solids";
    uint32_t total = 0;
    for (unsigned i = 1; i < PLANT_MODEL_COUNT; ++i) {
        v->part_start[i] = total;
        if (art.models[i].counts[2] >= UINT32_MAX - total)
            return "Too many parts in Plant Life models";
        total += art.models[i].counts[2];
    }
    v->part_start[PLANT_MODEL_COUNT] = total;
    v->parts = calloc(total, sizeof *v->parts);
    if (!v->parts)
        return "Could not allocate the Plant Life model parts";
    if (total > UINT32_MAX - 2)
        return "Too many Plant Life materials";
    v->shared = total < ATMOSPHERE ? ATMOSPHERE + 1 : total + 2;
    struct game_3d_payload *payloads =
        reserve(v->payloads, sizeof *payloads, &v->payload_capacity, v->shared);
    if (!payloads)
        return "Could not allocate the Plant Life materials";
    v->payloads = payloads;
    memset(payloads, 0, v->shared * sizeof *payloads);
    for (unsigned i = 1; i < PLANT_MODEL_COUNT; ++i) {
        const struct game_model *model = &art.models[i];
        v->catalogue[i] = (uint32_t)(art.entries[i] - assets->entries);
        uint32_t mesh = SHAPES + i - 1;
        if (!model_mesh(&v->meshes[mesh], model))
            return "Could not build the Plant Life model mesh";
        for (uint32_t j = 0; j < model->counts[2]; ++j) {
            uint32_t index = v->part_start[i] + j;
            uint32_t material = index + 1 < ATMOSPHERE ? index + 1 : index + 2;
            struct game_model_part part;
            struct game_model_material m;
            if (!game_model_part(model, j, &part) || !game_model_material(model, part.material, &m)
                || !model_payload(assets, model, part.material, &m, &payloads[material]))
                return "Invalid material in a Plant Life model";
            v->parts[index] = (struct game_3d_instance){
                .mesh = mesh,
                .first = part.indices[0],
                .count = part.indices[1],
                .base_vertex = (int32_t)part.vertices[0],
                .material = material,
                .flags = m.flags & 7,
                .cull = m.flags & 4 ? 0 : 2,
            };
            memcpy(v->parts[index].bounds, part.bounds, sizeof part.bounds);
        }
    }
    v->assets = assets;
    return nullptr;
}

// game/render-core/src/view.rs. Evaluate the tangent's continued fraction on
// the half field of view, where 0 < x < pi/2. Round once at the lens boundary.
float plant_camera_tangent(float lens_angle) {
    double x = lens_angle * 0.5;
    double denominator = 25;
    for (int n = 23; n > 0; n -= 2)
        denominator = n - x * x / denominator;
    return (float)(x / denominator);
}

static float mix(float a, float b, float t) {
    return t == 0 ? a : t == 1 ? b : a + (b - a) * t;
}

struct plant_quat plant_rotation_at(struct plant_quat a, struct plant_quat b, float t) {
    float sign = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -1.0f : 1.0f;
    float x = mix(a.x, b.x * sign, t), y = mix(a.y, b.y * sign, t);
    float z = mix(a.z, b.z * sign, t), w = mix(a.w, b.w * sign, t);
    float k = 1 / game_sqrt(x * x + y * y + z * z + w * w);
    return (struct plant_quat){x * k, y * k, z * k, w * k};
}

static void row(float *dst, struct plant_vec3 v, struct plant_vec3 eye, float scale) {
    dst[0] = v.x * scale;
    dst[4] = v.y * scale;
    dst[8] = v.z * scale;
    dst[12] = 0.0f - (v.x * eye.x + v.y * eye.y + v.z * eye.z) * scale;
}

static void camera_at(struct plant_visual *v, struct game_view view) {
    struct plant_camera *camera = &v->context.camera;
    *camera = v->current.camera;
    const struct plant_camera *before = v->before.ready ? &v->before.camera : &v->current.camera;
    v->context.previous_camera = before;
    struct plant_vec3 a = before->pose.translation, b = camera->pose.translation;
    float t = view.phase;
    struct plant_vec3 eye = {mix(a.x, b.x, t), mix(a.y, b.y, t), mix(a.z, b.z, t)};
    struct plant_quat q = plant_rotation_at(before->pose.rotation, camera->pose.rotation, t);
    camera->pose.translation = eye;
    camera->pose.rotation = q;
    struct plant_framing *lens = &camera->framing;
    lens->lens_angle = mix(before->framing.lens_angle, lens->lens_angle, t);
    lens->near_plane = mix(before->framing.near_plane, lens->near_plane, t);
    float aspect = (float)view.width / (float)view.height;
    float f = 1 / plant_camera_tangent(lens->lens_angle);
    float *matrix = v->scene.view_projection;
    row(matrix, plant_rotate(q, (struct plant_vec3){1, 0, 0}), eye, f / aspect);
    row(matrix + 1, plant_rotate(q, (struct plant_vec3){0, 1, 0}), eye, f);
    row(matrix + 3, plant_rotate(q, (struct plant_vec3){0, 0, 1}), eye, -1);
    matrix[14] = lens->near_plane;
}

static void toward(float *dst, const float direction[3], const float colour[3], float strength) {
    float x = direction[0], y = direction[1], z = direction[2];
    float length = game_sqrt(x * x + y * y + z * z);
    if (length > 0) {
        dst[0] = -x / length;
        dst[1] = -y / length;
        dst[2] = -z / length;
    }
    dst[3] = strength;
    memcpy(dst + 4, colour, 3 * sizeof(float));
}

// game/3d/src/{producer,effects}.rs
static void daylight(struct game_3d_payload *payloads, const struct plant_sky_light *sky) {
    payloads[0] = (struct game_3d_payload){};
    float *s = payloads[0].slots;
    toward(s, sky->sun_direction, sky->sun_colour, sky->sun_strength);
    s[7] = sky->sun_disc;
    toward(s + 8, sky->fill_direction, sky->fill_colour, sky->fill_strength);
    memcpy(s + 16, sky->zenith, sizeof sky->zenith);
    s[19] = sky->ambient;
    memcpy(s + 20, sky->horizon, sizeof sky->horizon);
    s[23] = sky->fog_density;
    memcpy(s + 24, sky->ground, sizeof sky->ground);
    s[27] = sky->fog_falloff;
    s[28] = sky->fog_base;
    s[29] = 1;
    s = payloads[ATMOSPHERE].slots;
    memcpy(s, sky->wind, sizeof sky->wind);
    memcpy(s + 4, sky->dusk_colour, sizeof sky->dusk_colour);
    s[7] = sky->dusk_strength;
    memcpy(s + 8, sky->linear_fog, sizeof sky->linear_fog);
    s[11] = sky->tick_hz < 1 ? 1 : sky->tick_hz;
    memcpy(s + 12, sky->rim_colour, sizeof sky->rim_colour);
    s[15] = sky->rim_strength;
}

static struct game_3d_payload solid_payload(const struct plant_piece *p) {
    struct game_3d_payload out = {{1, 1, 1, 1}};
    float *s = out.slots;
    if (p->material == PLANT_SOIL_PAD) {
        s[8] = 0.92f;
        s[24] = 2;
        s[25] = 0.055f;
        s[26] = 0.28f;
    } else if (p->material == PLANT_WATER_MAT) {
        s[0] = 0.12f;
        s[1] = 0.42f;
        s[2] = 0.72f;
        s[8] = 0.08f;
        s[27] = 0.95f;
    } else {
        s[8] = 0.9f;
    }
    if (p->has_base)
        memcpy(s, p->base, sizeof p->base);
    if (p->has_emissive)
        memcpy(s + 4, p->emissive, sizeof p->emissive);
    return out;
}

// game/3d/src/model_look.rs. One override is shared by all the owner's model parts.
static bool override_payload(const struct plant_piece *p, struct game_3d_payload *out) {
    uint32_t flags = p->has_base | (p->has_emissive << 1) | ((p->metallic != 0) << 2)
                   | ((p->roughness != 0) << 3);
    *out = (struct game_3d_payload){};
    float *s = out->slots;
    if (p->has_base) {
        memcpy(s, p->base, sizeof p->base);
        s[3] = 1;
    }
    if (p->has_emissive)
        memcpy(s + 4, p->emissive, sizeof p->emissive);
    s[7] = p->metallic;
    s[8] = p->roughness;
    if (p->grow.duration_ticks) {
        flags |= 16;
        memcpy(s + 20, &p->grow.start_tick, sizeof p->grow.start_tick);
        s[22] = (float)p->grow.duration_ticks;
        s[23] = p->grow.from_scale;
        s[24] = p->grow.to_scale;
    }
    if (p->sway) {
        flags |= 32;
        s[17] = p->sway;
    }
    if (p->effect != PLANT_EFFECT_NONE) {
        flags |= 64;
        s[11] = -1;
        s[18] = (float)p->effect;
        s[19] = p->effect_strength;
    }
    if (p->clearcoat) {
        flags |= 256;
        s[13] = p->clearcoat;
    }
    if (p->range) {
        flags |= 1024;
        s[25] = p->range;
    }
    s[12] = (float)flags;
    return flags != 0;
}

// Resolve poses by the full owner generation and its local part. A removed
// plant's place must not be inherited when the slot is used for new growth.
static uint32_t place_hash(const struct placed *row) {
    uint32_t key = (uint32_t)row->owner * 2654435761u;
    key ^= (uint32_t)(row->owner >> 32) * 2246822519u;
    return key + row->part * 3266489917u;
}

static bool index_previous(struct plant_visual *v) {
    const struct picture *before = &v->before;
    if (!before->ready || !before->count)
        return true;
    if (before->count > (1u << 30))
        return false;
    uint32_t *lookup = reserve(v->lookup, sizeof *lookup, &v->lookup_capacity, before->count * 2);
    if (!lookup)
        return false;
    v->lookup = lookup;
    memset(lookup, 0, v->lookup_capacity * sizeof *lookup);
    for (uint32_t i = 0; i < before->count; ++i) {
        uint32_t at = place_hash(&before->rows[i]) % v->lookup_capacity;
        while (lookup[at])
            at = (at + 1) % v->lookup_capacity;
        lookup[at] = i + 1;
    }
    return true;
}

static struct game_3d_pose pose_of(const struct plant_piece *piece) {
    struct plant_pose p = piece->pose;
    return (struct game_3d_pose){
        .translation = {p.translation.x, p.translation.y, p.translation.z},
        .rotation = {p.rotation.x, p.rotation.y, p.rotation.z, p.rotation.w},
        .scale = {p.scale.x, p.scale.y, p.scale.z},
    };
}

static struct game_3d_pose previous_pose(const struct plant_visual *v, const struct placed *current) {
    if (v->before.ready && v->before.count) {
        uint32_t at = place_hash(current) % v->lookup_capacity;
        while (v->lookup[at]) {
            const struct placed *old = &v->before.rows[v->lookup[at] - 1];
            if (old->owner == current->owner && old->part == current->part)
                return pose_of(&old->piece);
            at = (at + 1) % v->lookup_capacity;
        }
    }
    return pose_of(&current->piece);
}

static bool scene_storage(struct plant_visual *v) {
    uint32_t count = v->current.count;
    if (!count || count > UINT32_MAX - v->shared || !index_previous(v))
        return false;
    uint32_t total = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t id = v->current.rows[i].piece.model;
        uint32_t parts = id ? v->part_start[id + 1] - v->part_start[id] : 1;
        if (parts > UINT32_MAX - total)
            return false;
        total += parts;
    }
    struct game_3d_instance *instances =
        reserve(v->instances, sizeof *instances, &v->instance_capacity, total);
    if (!instances)
        return false;
    v->instances = instances;
    struct game_3d_payload *payloads =
        reserve(v->payloads, sizeof *payloads, &v->payload_capacity, v->shared + count);
    if (!payloads)
        return false;
    v->payloads = payloads;
    struct game_3d_pose *now = reserve(v->now, sizeof *now, &v->now_capacity, count);
    if (!now)
        return false;
    v->now = now;
    struct game_3d_pose *previous = reserve(v->previous, sizeof *previous, &v->previous_capacity, count);
    if (!previous)
        return false;
    v->previous = previous;
    return true;
}

static void instances_for(struct plant_visual *v, uint32_t index) {
    struct game_3d_scene *scene = &v->scene;
    const struct placed *row = &v->current.rows[index];
    const struct plant_piece *piece = &row->piece;
    v->now[index] = pose_of(piece);
    v->previous[index] = previous_pose(v, row);
    struct plant_vec3 size = piece->pose.scale;
    bool mirror = (size.x < 0) ^ (size.y < 0) ^ (size.z < 0);
    if (piece->model == PLANT_MODEL_NONE) {
        uint32_t count = v->meshes[piece->shape].index_count / 2;
        uint32_t material = scene->payload_count++;
        v->payloads[material] = solid_payload(piece);
        v->instances[scene->instance_count++] = (struct game_3d_instance){
            .mesh = piece->shape,
            .first = mirror ? count : 0,
            .count = count,
            .pose = index,
            .material = material,
            .cull = 2,
        };
        return;
    }
    uint32_t over = 0;
    if (override_payload(piece, &v->payloads[scene->payload_count]))
        over = scene->payload_count++;
    uint32_t end = v->part_start[piece->model + 1];
    for (uint32_t i = v->part_start[piece->model]; i < end; ++i) {
        struct game_3d_instance instance = v->parts[i];
        instance.pose = index;
        instance.over = over;
        if (mirror)
            instance.first += v->meshes[instance.mesh].index_count / 2;
        v->instances[scene->instance_count++] = instance;
    }
}

static bool prepare_scene(struct plant_visual *v) {
    if (!scene_storage(v))
        return false;
    const struct picture *p = &v->current;
    v->context = (struct plant_context){
        .sky = p->sky,
        .lamps = p->lamps,
        .lamp_count = p->lamp_count,
        .emitters = p->emitters,
        .emitter_count = p->emitter_count,
        .emitter_previous = v->emitter_previous,
    };
    for (uint32_t i = 0; i < p->emitter_count; ++i) {
        v->emitter_previous[i] = p->emitters[i].at;
        if (v->before.ready)
            for (uint32_t j = 0; j < v->before.emitter_count; ++j)
                if (v->before.emitters[j].burst == p->emitters[i].burst)
                    v->emitter_previous[i] = v->before.emitters[j].at;
    }
    v->scene = (struct game_3d_scene){
        .tick = p->tick,
        .previous = v->previous,
        .now = v->now,
        .pose_count = p->count,
        .meshes = v->meshes,
        .mesh_count = MESH_COUNT,
        .instances = v->instances,
        .payloads = v->payloads,
        .payload_count = v->shared,
        .plant = &v->context,
        .assets = v->assets,
    };
    daylight(v->payloads, &p->sky);
    for (uint32_t i = 0; i < p->count; ++i)
        instances_for(v, i);
    v->prepared = true;
    return true;
}

const char *plant_visual_meshes(struct plant_visual **visual, const struct game_asset_family *assets,
                               const struct game_3d_mesh **meshes, uint32_t *count) {
    if (!*visual) {
        *visual = calloc(1, sizeof **visual);
        if (!*visual)
            return "Could not allocate the Plant Life renderer";
    }
    struct plant_visual *v = *visual;
    if (!v->assets) {
        const char *error = load_meshes(v, assets);
        if (error) {
            release_meshes(v);
            return error;
        }
    } else if (v->assets != assets) {
        return "Reset the Plant Life renderer before replacing its assets";
    }
    if (meshes)
        *meshes = v->meshes;
    if (count)
        *count = MESH_COUNT;
    return nullptr;
}

uint64_t plant_report_key(const struct plant_visual *v, uint32_t instance, uint64_t *owner) {
    const struct game_3d_instance *draw = &v->instances[instance];
    const struct placed *row = &v->current.rows[draw->pose];
    const struct plant_piece *piece = &row->piece;
    uint32_t tie = row->part == UINT32_MAX ? (uint32_t)row->owner : UINT32_MAX;
    // Equal instance keys are ordered by scope, then by the little-endian
    // bytes of the sub-part. The world uses UINT32_MAX as its scope index.
    *owner = (row->owner << 32) | __builtin_bswap32(row->part);
    uint32_t index = piece->shape;
    if (piece->model != PLANT_MODEL_NONE) {
        // Each model has at most 256 parts. Their keys follow catalogue order.
        uint32_t material = draw->material - 1 - (draw->material > ATMOSPHERE);
        index = (v->catalogue[piece->model] << 8) + material - v->part_start[piece->model];
    }
    return (uint64_t)index << 32 | tie;
}

const char *plant_report_scene(struct plant_visual **visual, const struct game_asset_family *assets,
                               const struct plant_world *w, struct game_view view, const struct game_3d_scene **out) {
    if (!assets || !view.width || !view.height || !(view.phase >= 0 && view.phase <= 1))
        return "Plant Life needs assets and a valid game view";
    const char *error = plant_visual_capture(visual, w);
    if (!error)
        error = plant_visual_meshes(visual, assets, nullptr, nullptr);
    if (error)
        return error;
    struct plant_visual *v = *visual;
    if (!v->prepared && !prepare_scene(v))
        return "Could not allocate the garden scene";
    camera_at(v, view);
    v->scene.indirect = view.indirect;
    v->scene.away = w->clock.away;
    *out = &v->scene;
    return nullptr;
}

const char *plant_draw(struct plant_visual **visual, struct game_asset_family *assets, struct plant_world *w,
                       struct game_frame *frame, struct game_view view) {
    const struct game_3d_scene *scene;
    const char *error = plant_report_scene(visual, assets, w, view, &scene);
    if (error)
        return error;
    error = game_3d_frame(&(*visual)->renderer, frame, view, scene);
    if (error)
        return error;
    return game_present(frame) ? nullptr : "Could not present the garden";
}
#endif
