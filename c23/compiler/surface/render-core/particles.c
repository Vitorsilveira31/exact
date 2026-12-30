// game/3d/src/particles.rs and game/render-core/src/phases.rs
#if EXACT_WORLD_PLANT_LIFE
#include "particles.h"
#include "render-internal.h"
#include "../plant-life/draw.h"
#include "../plant-life/shader-words.h"
#include <math.h>
#include <string.h>

#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif

// Plant Life has one gardener burst and one weather stream.
enum {
    EMITTERS = 2,
    PREVIOUS = 0x08000000,
    CURRENT,
    RECORDS,
    ORDER,
    PAYLOADS,
    CORE_GROUP,
    OWN_GROUP,
    OWN_LAYOUT,
    PIPELINE_LAYOUT,
    SHADER,
    ALPHA_PIPELINE,
    ADD_PIPELINE
};

struct record {
    uint32_t pose, payload, word0, word1, clip;
};

// The shader recovers the seed and start tick with bitcasts, including NaN bit patterns.
struct payload {
    struct plant_vec3 extent;
    float spawn;
    struct plant_vec3 velocity;
    float spread;
    struct plant_vec3 acceleration;
    float drag, colour[2][4], size[2], stretch, turbulence, life[2], tick_hz, shape;
    uint32_t start_lo, start_hi;
    float count;
    uint32_t seed;
    float flags;
    struct plant_vec3 origin;
    float reserved[4];
};
static_assert(sizeof(struct game_3d_pose) == 40);
static_assert(sizeof(struct record) == 20);
static_assert(sizeof(struct payload) == 160 && offsetof(struct payload, start_lo) == 112);

static bool valid(struct plant_vec3 v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static bool nonnegative(float v) {
    return isfinite(v) && v >= 0;
}

static uint32_t count(const struct plant_emitter *e) {
    return e->count < 1 ? 1 : e->count > 4096 ? 4096 : e->count;
}

static bool encode(const struct plant_emitter *e, struct payload *out) {
    if (!valid(e->at) || !valid(e->velocity) || !valid(e->acceleration) || !nonnegative(e->spread)
        || !nonnegative(e->stretch) || !nonnegative(e->turbulence) || !nonnegative(e->life[0])
        || !isfinite(e->life[1]) || e->life[1] < e->life[0]
        || (e->burst && !isfinite(fmaxf(e->life[1], 0.05f) * PLANT_HZ)))
        return false;
    for (unsigned i = 0; i < 2; ++i) {
        if (!nonnegative(e->size[i]))
            return false;
        for (unsigned j = 0; j < 4; ++j)
            if (!isfinite(e->colour[i][j]))
                return false;
    }

    static const float shapes[] = {
        [PLANT_DROPLET] = 1, [PLANT_STREAK] = 2, [PLANT_SPARKLE] = 3, [PLANT_SOFT_DISC] = 0};
    if ((uint32_t)e->shape >= sizeof shapes / sizeof shapes[0])
        return false;
    uint64_t tick = e->burst ? e->began : 0;
    *out = (struct payload){
        .velocity = e->velocity,
        .spread = e->spread,
        .acceleration = e->acceleration,
        .drag = 0.5f,
        .size = {e->size[0], e->size[1]},
        .stretch = e->stretch,
        .turbulence = e->turbulence,
        .life = {e->life[0], e->life[1]},
        .tick_hz = PLANT_HZ,
        .shape = shapes[e->shape],
        .start_lo = (uint32_t)tick,
        .start_hi = (uint32_t)(tick >> 32),
        .count = (float)count(e),
        .seed = e->seed,
        .flags = e->burst ? 2 : 5, // World-space burst, or local loop with fade-in.
        .origin = e->at,
    };
    memcpy(out->colour, e->colour, sizeof out->colour);
    switch (e->spawn) {
    case PLANT_SPAWN_BOX:
        out->extent = e->half_size;
        break;
    case PLANT_SPAWN_CONE:
        out->spawn = 2;
        out->extent = (struct plant_vec3){e->radius, 0, e->radius};
        break;
    case PLANT_SPAWN_SPHERE:
        out->spawn = 1;
        out->extent = (struct plant_vec3){e->radius, e->radius, e->radius};
        break;
    default:
        return false;
    }
    return nonnegative(out->extent.x) && nonnegative(out->extent.y) && nonnegative(out->extent.z);
}

static bool pipeline(struct game_frame *frame, bool additive) {
    enum game_blend_factor dst = additive ? GAME_ONE : GAME_ONE_MINUS_SRC_ALPHA;
    return game_emit(frame, (struct game_command){
                                .op = GAME_CREATE_RENDER_PIPELINE,
                                .handle = additive ? ADD_PIPELINE : ALPHA_PIPELINE,
                                .pipeline =
                                    {
                                        .layout = PIPELINE_LAYOUT,
                                        .shader = SHADER,
                                        .vertex = GAME_TEXT("p3d_vertex"),
                                        .fragment = GAME_TEXT("p3d_fragment"),
                                        .format = GAME_RGBA16_FLOAT,
                                        .blend = true,
                                        .color = {GAME_SRC_ALPHA, dst, 0},
                                        .alpha = {additive ? GAME_ZERO : GAME_ONE, dst, 0},
                                        .write_mask = 15,
                                        .depth = true,
                                        .compare = GAME_GREATER_EQUAL,
                                        .topology = GAME_TRIANGLE_LIST,
                                        .samples = 4,
                                    },
                            });
}

static bool storage(struct game_frame *frame, uint32_t handle, uint32_t size) {
    return game_emit(frame, (struct game_command){
                                .op = GAME_CREATE_BUFFER,
                                .handle = handle,
                                .buffer = {size, GAME_COPY_DST | GAME_STORAGE_BUFFER},
                            });
}

static bool resources(struct game_frame *frame, uint32_t core_layout, uint32_t globals) {
    const uint32_t words[] = {PLANT_PARTICLES_WORDS};
    const struct game_binding_layout binding = {0, GAME_VERTEX, GAME_STORAGE_READ};
    const uint32_t groups[] = {core_layout, OWN_LAYOUT};
    const struct record records[EMITTERS] = {{}, {.pose = 1, .payload = 1}};
    const uint32_t order[EMITTERS] = {0, 1};
    enum { poses_size = sizeof(struct game_3d_pose) * EMITTERS, bytes = sizeof(struct payload) * EMITTERS };
    const struct game_binding core[] = {
        {0, GAME_BUFFER, globals, 0, 352},        {1, GAME_BUFFER, PREVIOUS, 0, poses_size},
        {2, GAME_BUFFER, CURRENT, 0, poses_size}, {3, GAME_BUFFER, RECORDS, 0, sizeof records},
        {4, GAME_BUFFER, ORDER, 0, sizeof order},
    };
    const struct game_binding own = {0, GAME_BUFFER, PAYLOADS, 0, bytes};
    return storage(frame, PREVIOUS, poses_size) && storage(frame, CURRENT, poses_size)
           && storage(frame, RECORDS, sizeof records) && storage(frame, ORDER, sizeof order)
           && storage(frame, PAYLOADS, bytes) && game_write(frame, RECORDS, 0, records, sizeof records)
           && game_write(frame, ORDER, 0, order, sizeof order)
           && game_emit(frame, (struct game_command){.op = GAME_CREATE_BIND_GROUP_LAYOUT,
                                                     .handle = OWN_LAYOUT,
                                                     .group_layout = {&binding, 1}})
           && game_emit(frame, (struct game_command){.op = GAME_CREATE_BIND_GROUP,
                                                     .handle = CORE_GROUP,
                                                     .group = {core_layout, core, 5}})
           && game_emit(frame, (struct game_command){.op = GAME_CREATE_BIND_GROUP,
                                                     .handle = OWN_GROUP,
                                                     .group = {OWN_LAYOUT, &own, 1}})
           && game_emit(frame, (struct game_command){.op = GAME_CREATE_PIPELINE_LAYOUT,
                                                     .handle = PIPELINE_LAYOUT,
                                                     .pipeline_layout = {groups, 2}})
           && game_emit(frame, (struct game_command){.op = GAME_CREATE_BAKED_SHADER_MODULE,
                                                     .handle = SHADER,
                                                     .shader = {GAME_TEXT("particles3d"), words,
                                                                sizeof words / sizeof *words}})
           && pipeline(frame, false) && pipeline(frame, true);
}

static struct game_3d_pose pose(struct plant_vec3 at) {
    return (struct game_3d_pose){
        .translation = {at.x, at.y, at.z},
        .rotation = {0, 0, 0, 1},
        .scale = {1, 1, 1},
    };
}

static struct plant_vec3 previous(const struct plant_context *plant, uint32_t i) {
    return plant->emitter_previous ? plant->emitter_previous[i] : plant->emitters[i].at;
}

uint32_t game_particle_depth(const struct game_3d_scene *scene, uint32_t i, float phase) {
    struct plant_vec3 a = previous(scene->plant, i), b = scene->plant->emitters[i].at;
    return game_depth_key(scene->view_projection, (float[3]){a.x, a.y, a.z}, (float[3]){b.x, b.y, b.z},
                          phase);
}

static bool emit_particle(struct game_frame *frame, const struct plant_emitter *e, uint32_t i,
                          uint32_t *bound) {
    uint32_t next = e->additive ? ADD_PIPELINE : ALPHA_PIPELINE;
    if (*bound != next) {
        if (!game_emit(frame, (struct game_command){.op = GAME_SET_PIPELINE, .handle = next})
            || !game_emit(frame, (struct game_command){.op = GAME_SET_BIND_GROUP, .handle = CORE_GROUP})
            || !game_emit(frame, (struct game_command){
                                     .op = GAME_SET_BIND_GROUP, .handle = OWN_GROUP, .group_index = 1}))
            return false;
        *bound = next;
    }
    return game_emit(
        frame, (struct game_command){.op = GAME_DRAW,
                                     .draw = {.count = count(e) * 6, .first_instance = i, .instances = 1}});
}

bool game_particle_draw(struct game_frame *frame, const struct game_3d_scene *scene, uint32_t i) {
    uint32_t bound = 0;
    return emit_particle(frame, &scene->plant->emitters[i], i, &bound);
}

static bool draw(struct game_frame *frame, const struct game_3d_scene *scene, uint32_t n, float phase) {
    const struct plant_emitter *emitters = scene->plant->emitters;
    // Additive draws run before deferred alpha draws. Reversed depth puts the smaller key farther away.
    bool swap = n == 2 && !emitters[0].additive
                && (emitters[1].additive
                    || game_particle_depth(scene, 1, phase) < game_particle_depth(scene, 0, phase));
    uint32_t bound = 0;
    for (uint32_t j = 0; j < n; ++j) {
        uint32_t i = swap ? 1 - j : j;
        if (!emit_particle(frame, &emitters[i], i, &bound))
            return false;
    }
    return true;
}

const char *game_particles(struct game_frame *frame, const struct game_3d_scene *scene, bool fresh,
                           uint32_t core_layout, uint32_t globals, bool prepare, float phase) {
    const struct plant_context *plant = scene->plant;
    uint32_t n = plant ? plant->emitter_count : 0;
    if (n > EMITTERS || (n && !plant->emitters))
        return "Invalid Plant Life emitter list";
    if (!prepare)
        return !n || draw(frame, scene, n, phase) ? nullptr : "Cannot draw 3D particles";

    struct game_3d_pose before[EMITTERS], now[EMITTERS];
    struct payload payloads[EMITTERS];
    for (uint32_t i = 0; i < n; ++i) {
        struct plant_vec3 old = previous(plant, i);
        if (!valid(old) || !encode(&plant->emitters[i], &payloads[i]))
            return "Invalid 3D particle emitter";
        before[i] = pose(old);
        now[i] = pose(plant->emitters[i].at);
    }
    if (fresh && !resources(frame, core_layout, globals))
        return "Cannot create 3D particle resources";
    if (n
        && (!game_write(frame, PREVIOUS, 0, before, n * sizeof *before)
            || !game_write(frame, CURRENT, 0, now, n * sizeof *now)
            || !game_write(frame, PAYLOADS, 0, payloads, n * sizeof *payloads)))
        return "Cannot upload 3D particles";
    return nullptr;
}
#endif
