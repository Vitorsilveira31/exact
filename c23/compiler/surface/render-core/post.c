// game/post/src/{lib,schedule,steps}.rs. The lit garden retains linear colour until tone mapping.
#if EXACT_WORLD_PLANT_LIFE
#include "post.h"
#include "render-internal.h"
#include "../plant-life/draw.h"
#include "../plant-life/shader-words.h"
#include <stdlib.h>
#include <string.h>

enum stage {
    AO_SINGLE,
    AO_TRACE,
    AO_BLUR,
    AO_COMPOSITE,
    OUTLINE,
    BLOOM_SINGLE,
    BLOOM_EXTRACT,
    BLOOM_REDUCE,
    BLOOM_EXPAND,
    BLOOM_COMPOSE,
    GRADE,
    TONE_MAP,
    STAGES,
};
enum image {
    SCENE,
    DEPTH,
    OUTPUT,
    TEMP_A,
    TEMP_B,
    AO_RAW,
    AO_FILTERED,
    GLOW_1,
    GLOW_2,
    GLOW_3,
    GLOW_4,
    GLOW_5,
    GLOW_6,
    IMAGES,
};
enum effect { OCCLUSION, EDGE, BLOOM, COLOUR, TRANSFER, EFFECTS };
enum input { COLOR = 1, Z = 2, EXTRA = 4, FILTER = 8 };

struct step {
    struct game_text fragment;
    uint8_t inputs;
};
static const struct step steps[STAGES] = {
    [AO_SINGLE] = {GAME_TEXT("ao_single"), COLOR | Z},
    [AO_TRACE] = {GAME_TEXT("ao_trace"), Z},
    [AO_BLUR] = {GAME_TEXT("ao_blur_h"), COLOR},
    [AO_COMPOSITE] = {GAME_TEXT("ao_composite"), COLOR | Z | EXTRA},
    [OUTLINE] = {GAME_TEXT("post_fragment_3"), COLOR | Z},
    [BLOOM_SINGLE] = {GAME_TEXT("bloom_single"), COLOR},
    [BLOOM_EXTRACT] = {GAME_TEXT("bloom_extract"), COLOR},
    [BLOOM_REDUCE] = {GAME_TEXT("bloom_reduce"), COLOR | FILTER},
    [BLOOM_EXPAND] = {GAME_TEXT("bloom_expand"), COLOR | FILTER},
    [BLOOM_COMPOSE] = {GAME_TEXT("bloom_compose"), COLOR | EXTRA | FILTER},
    [GRADE] = {GAME_TEXT("post_fragment_7"), COLOR},
    [TONE_MAP] = {GAME_TEXT("post_fragment_8"), COLOR},
};

struct globals {
    float projection[16], viewport[2], phase;
    uint32_t instance_base;
    float reads[4][16];
};
struct record {
    uint32_t pose, payload, word0, word1, clip;
};
struct parameters {
    float slot[8][4];
};
struct payload {
    struct parameters before, now;
    uint32_t stepped, from_srgb, to_srgb, padding;
};
static_assert(sizeof(struct globals) == 336);
static_assert(sizeof(struct record) == 20);
static_assert(sizeof(struct payload) == 272);

struct target {
    uint32_t texture, view;
};
struct program {
    uint32_t inputs, pipeline;
    uint32_t group[IMAGES];
};
struct post {
    uint32_t next, shader, sampler, globals, payloads, triangle;
    uint32_t global_layout, global_group, own_layout, own_group;
    struct target image[IMAGES];
    struct program programs[STAGES];
};

#define TRY_POST(expr)                                                                                       \
    do {                                                                                                     \
        if (!(expr))                                                                                         \
            return false;                                                                                    \
    } while (0)
#define EMIT(...) TRY_POST(game_emit(f, (struct game_command){__VA_ARGS__}))

static uint32_t handle(struct post *p) {
    return p->next++;
}

static bool buffer(struct post *p, struct game_frame *f, uint32_t *out, uint32_t usage, uint32_t size,
                   const void *initial) {
    *out = handle(p);
    EMIT(.op = GAME_CREATE_BUFFER, .handle = *out, .buffer = {size, usage | GAME_COPY_DST});
    return !initial || game_write(f, *out, 0, initial, size);
}

static bool setup(struct post *p, struct game_frame *f) {
    static const uint32_t words[] = {PLANT_POST_WORDS};
    p->next = 0x10000000;
    p->shader = handle(p);
    EMIT(.op = GAME_CREATE_BAKED_SHADER_MODULE, .handle = p->shader,
         .shader = {GAME_TEXT("post"), words, sizeof words / sizeof words[0]});
    const float triangle[3] = {};
    struct record records[EFFECTS] = {};
    uint32_t order[EFFECTS];
    for (uint32_t i = 0; i < EFFECTS; ++i) {
        records[i].payload = i;
        order[i] = i;
    }
    uint32_t record_buffer, order_buffer;
    TRY_POST(buffer(p, f, &p->triangle, GAME_VERTEX_BUFFER, sizeof triangle, triangle));
    TRY_POST(buffer(p, f, &p->globals, GAME_UNIFORM_BUFFER, sizeof(struct globals), nullptr));
    TRY_POST(buffer(p, f, &record_buffer, GAME_STORAGE_BUFFER, sizeof records, records));
    TRY_POST(buffer(p, f, &order_buffer, GAME_STORAGE_BUFFER, sizeof order, order));
    TRY_POST(buffer(p, f, &p->payloads, GAME_STORAGE_BUFFER, EFFECTS * sizeof(struct payload), nullptr));

    const struct game_binding_layout global_layout[] = {
        {0, GAME_FRAGMENT, GAME_UNIFORM},
        {3, GAME_VERTEX, GAME_STORAGE_READ},
        {4, GAME_VERTEX, GAME_STORAGE_READ},
    };
    const struct game_binding globals[] = {
        {0, GAME_BUFFER, p->globals, 0, sizeof(struct globals)},
        {3, GAME_BUFFER, record_buffer, 0, sizeof records},
        {4, GAME_BUFFER, order_buffer, 0, sizeof order},
    };
    p->global_layout = handle(p);
    p->global_group = handle(p);
    EMIT(.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = p->global_layout, .group_layout = {global_layout, 3});
    EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = p->global_group, .group = {p->global_layout, globals, 3});
    const struct game_binding_layout own_layout = {0, GAME_FRAGMENT, GAME_STORAGE_READ};
    const struct game_binding own = {0, GAME_BUFFER, p->payloads, 0, EFFECTS * sizeof(struct payload)};
    p->own_layout = handle(p);
    p->own_group = handle(p);
    EMIT(.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = p->own_layout, .group_layout = {&own_layout, 1});
    EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = p->own_group, .group = {p->own_layout, &own, 1});
    p->sampler = handle(p);
    EMIT(.op = GAME_CREATE_SAMPLER, .handle = p->sampler, .sampler = {.mag = 1, .min = 1, .anisotropy = 1});
    return true;
}

static bool pipeline(struct post *p, struct game_frame *f, enum stage stage) {
    struct program *prog = &p->programs[stage];
    if (prog->pipeline)
        return true;
    uint32_t flags = steps[stage].inputs;
    bool filter_first = stage == BLOOM_REDUCE || stage == BLOOM_EXPAND;
    struct game_binding_layout bindings[4];
    uint32_t n = 0;
    if (flags & COLOR)
        bindings[n++] = (struct game_binding_layout){
            0, GAME_FRAGMENT, filter_first ? GAME_TEXTURE_SAMPLE : GAME_TEXTURE_UNFILTERABLE};
    if (flags & Z)
        bindings[n++] = (struct game_binding_layout){1, GAME_FRAGMENT, GAME_DEPTH_TEXTURE};
    if (flags & EXTRA)
        bindings[n++] = (struct game_binding_layout){
            2, GAME_FRAGMENT, (flags & FILTER) ? GAME_TEXTURE_SAMPLE : GAME_TEXTURE_UNFILTERABLE};
    if (flags & FILTER)
        bindings[n++] = (struct game_binding_layout){6, GAME_FRAGMENT, GAME_SAMPLER_BINDING};
    prog->inputs = handle(p);
    EMIT(.op = GAME_CREATE_BIND_GROUP_LAYOUT, .handle = prog->inputs, .group_layout = {bindings, n});
    uint32_t layout = handle(p);
    const uint32_t groups[] = {p->global_layout, p->own_layout, prog->inputs};
    EMIT(.op = GAME_CREATE_PIPELINE_LAYOUT, .handle = layout, .pipeline_layout = {groups, 3});

    const struct game_attribute position = {.format = GAME_FLOAT32};
    const struct game_vertex_layout vertices = {.stride = 4, .attributes = &position, .count = 1};
    struct game_pipeline desc = {
        .layout = layout,
        .shader = p->shader,
        .vertex = stage >= BLOOM_SINGLE && stage <= BLOOM_COMPOSE ? GAME_TEXT("bloom_vertex")
                                                                  : GAME_TEXT("post_vertex"),
        .fragment = steps[stage].fragment,
        .vertices = &vertices,
        .vertex_count = 1,
        .format = stage == TONE_MAP ? f->format : GAME_RGBA16_FLOAT,
        .blend = stage == BLOOM_EXPAND,
        .color = {GAME_SRC_ALPHA, GAME_ONE_MINUS_SRC_ALPHA, 0},
        .alpha = {GAME_ONE, GAME_ONE_MINUS_SRC_ALPHA, 0},
        .write_mask = 15,
        .topology = GAME_TRIANGLE_LIST,
        .samples = 1,
    };
    prog->pipeline = handle(p);
    EMIT(.op = GAME_CREATE_RENDER_PIPELINE, .handle = prog->pipeline, .pipeline = desc);
    return true;
}

static bool discard_images(struct post *p, struct game_frame *f) {
    for (unsigned i = 0; i < STAGES; ++i) {
        for (unsigned j = 0; j < IMAGES; ++j) {
            uint32_t *group = &p->programs[i].group[j];
            if (*group) {
                EMIT(.op = GAME_DESTROY, .handle = *group, .destroy = GAME_BIND_GROUP);
                *group = 0;
            }
        }
    }
    for (unsigned i = TEMP_A; i < IMAGES; ++i) {
        struct target *image = &p->image[i];
        if (!image->texture)
            continue;
        EMIT(.op = GAME_DESTROY, .handle = image->view, .destroy = GAME_TEXTURE_VIEW);
        EMIT(.op = GAME_DESTROY, .handle = image->texture, .destroy = GAME_TEXTURE);
        *image = (struct target){};
    }
    return true;
}

static bool allocate_target(struct post *p, struct game_frame *f, enum image into) {
    struct target *target = &p->image[into];
    if (target->view)
        return true;
    if (into < TEMP_A)
        return false;
    uint32_t shift = into >= GLOW_1 ? 1 + into - GLOW_1 : (into == AO_RAW || into == AO_FILTERED);
    uint32_t width = f->width >> shift, height = f->height >> shift;
    if (!width || !height)
        return false;
    target->texture = handle(p);
    target->view = handle(p);
    EMIT(.op = GAME_CREATE_TEXTURE, .handle = target->texture,
         .texture = {.width = width,
                     .height = height,
                     .format = GAME_RGBA16_FLOAT,
                     .usage = GAME_RENDER_ATTACHMENT | GAME_TEXTURE_BINDING,
                     .samples = 1,
                     .levels = 1});
    EMIT(.op = GAME_CREATE_TEXTURE_VIEW, .handle = target->view, .texture_view = target->texture);
    return true;
}

static bool draw(struct post *p, struct game_frame *f, enum stage stage, enum effect effect, enum image from,
                 enum image into) {
    TRY_POST(allocate_target(p, f, into));
    TRY_POST(pipeline(p, f, stage));
    struct program *prog = &p->programs[stage];
    uint32_t flags = steps[stage].inputs;
    uint32_t reads[3], count = 0;
    struct game_binding bindings[4];
    uint32_t n = 0;
    const enum image inputs[] = {from, DEPTH, stage == AO_COMPOSITE ? AO_FILTERED : GLOW_1};
    for (uint32_t slot = 0; slot < 3; ++slot) {
        if (!(flags & (1u << slot)))
            continue;
        struct target source = p->image[inputs[slot]];
        if (!source.view || source.view == p->image[into].view)
            return false;
        bindings[n++] = (struct game_binding){slot, GAME_TEXTURE_VIEW, source.view, 0, 0};
        reads[count++] = source.texture;
    }
    if (flags & FILTER)
        bindings[n++] = (struct game_binding){6, GAME_SAMPLER, p->sampler, 0, 0};

    // Each step has fixed secondary inputs. Only its first colour can vary with the selected look.
    uint32_t *group = &prog->group[from];
    if (!*group) {
        *group = handle(p);
        EMIT(.op = GAME_CREATE_BIND_GROUP, .handle = *group, .group = {prog->inputs, bindings, n});
    }
    EMIT(.op = GAME_BEGIN_RENDER_PASS, .pass = {.view = p->image[into].view,
                                                .reads = reads,
                                                .read_count = count,
                                                .clear = stage != BLOOM_EXPAND});
    EMIT(.op = GAME_SET_PIPELINE, .handle = prog->pipeline);
    EMIT(.op = GAME_SET_BIND_GROUP, .handle = p->global_group, .group_index = 0);
    EMIT(.op = GAME_SET_BIND_GROUP, .handle = p->own_group, .group_index = 1);
    EMIT(.op = GAME_SET_BIND_GROUP, .handle = *group, .group_index = 2);
    EMIT(.op = GAME_SET_VERTEX_BUFFER, .handle = p->triangle, .set_buffer = {.size = 12});
    EMIT(.op = GAME_DRAW, .draw = {.count = 3, .first_instance = effect, .instances = 1});
    EMIT(.op = GAME_END_RENDER_PASS);
    return true;
}

static bool occlusion(struct post *p, struct game_frame *f, enum image from, enum image into) {
    if (f->width < 2 || f->height < 2)
        return draw(p, f, AO_SINGLE, OCCLUSION, from, into);
    return draw(p, f, AO_TRACE, OCCLUSION, DEPTH, AO_RAW)
           && draw(p, f, AO_BLUR, OCCLUSION, AO_RAW, AO_FILTERED)
           && draw(p, f, AO_COMPOSITE, OCCLUSION, from, into);
}

static bool bloom(struct post *p, struct game_frame *f, enum image from, enum image into) {
    uint32_t size = f->width < f->height ? f->width : f->height;
    if (size < 2)
        return draw(p, f, BLOOM_SINGLE, BLOOM, from, into);
    TRY_POST(draw(p, f, BLOOM_EXTRACT, BLOOM, from, GLOW_1));
    enum image level = GLOW_1;
    for (size >>= 1; level < GLOW_6 && size >= 2; size >>= 1) {
        TRY_POST(draw(p, f, BLOOM_REDUCE, BLOOM, level, level + 1));
        ++level;
    }
    for (; level > GLOW_1; --level)
        TRY_POST(draw(p, f, BLOOM_EXPAND, BLOOM, level, level - 1));
    return draw(p, f, BLOOM_COMPOSE, BLOOM, from, into);
}

static struct parameters values(const struct plant_camera *camera, enum effect effect) {
    const struct plant_tone *tone = &camera->tone;
    struct parameters result = {};
    switch (effect) {
    case OCCLUSION: {
        bool medium = camera->ao == PLANT_AO_MEDIUM;
        result.slot[0][0] = medium ? 0.95f : 0.85f;
        result.slot[1][0] = medium ? 0.6f : 0.55f;
        result.slot[2][0] = 0.08f;
        result.slot[3][0] = medium ? 12 : 8;
        break;
    }
    case EDGE:
        result.slot[0][0] = camera->outline_width;
        for (unsigned i = 0; i < 4; ++i)
            result.slot[1][i] = (float)camera->outline_color[i] / 255.0f;
        result.slot[2][0] = camera->outline_threshold;
        break;
    case BLOOM:
        result.slot[0][0] = tone->bloom.threshold;
        result.slot[1][0] = tone->bloom.intensity;
        result.slot[2][0] = tone->bloom.radius;
        break;
    case COLOUR:
        result.slot[0][0] = tone->exposure;
        result.slot[1][0] = tone->contrast;
        result.slot[2][0] = tone->saturation;
        result.slot[3][0] = tone->lift;
        result.slot[4][0] = tone->gain;
        break;
    case TRANSFER:
        result.slot[0][0] = (float)tone->curve;
        break;
    case EFFECTS:
        break;
    }
    return result;
}

static unsigned effects(const struct plant_camera *camera, enum effect out[EFFECTS]) {
    unsigned count = 0;
    if (camera->ao != PLANT_AO_NONE)
        out[count++] = OCCLUSION;
    if (camera->outline)
        out[count++] = EDGE;
    out[count++] = BLOOM;
    out[count++] = COLOUR;
    out[count++] = TRANSFER;
    return count;
}

static bool chain(struct post *p, struct game_frame *f, const struct game_3d_scene *scene, float phase) {
    struct globals globals = {.viewport = {(float)f->width, (float)f->height}, .phase = phase};
    memcpy(globals.projection, scene->view_projection, sizeof globals.projection);
    for (unsigned i = 0; i < 4; ++i)
        memcpy(globals.reads[i], scene->view_projection, sizeof globals.projection);
    TRY_POST(game_write(f, p->globals, 0, &globals, sizeof globals));

    const struct plant_camera *camera = &scene->plant->camera;
    const struct plant_camera *prior = scene->plant->previous_camera;
    enum effect current[EFFECTS], previous[EFFECTS];
    unsigned count = effects(camera, current), old_count = prior ? effects(prior, previous) : 0;
    struct payload data[EFFECTS] = {};
    for (unsigned i = 0; i < count; ++i) {
        enum effect e = current[i];
        // Ordered effects retain their previous values only at the same ordinal.
        data[e].now = values(camera, e);
        data[e].before = i < old_count && previous[i] == e ? values(prior, e) : data[e].now;
    }
    data[OCCLUSION].stepped = 1u << 3;
    data[TRANSFER].stepped = 1;
    data[TRANSFER].to_srgb = 1;
    TRY_POST(game_write(f, p->payloads, 0, data, sizeof data));

    enum image from = SCENE;
    for (unsigned i = 0; i < count; ++i) {
        enum image into = i + 1 == count ? OUTPUT : (i & 1) ? TEMP_B : TEMP_A;
        switch (current[i]) {
        case OCCLUSION:
            TRY_POST(occlusion(p, f, from, into));
            break;
        case EDGE:
            TRY_POST(draw(p, f, OUTLINE, EDGE, from, into));
            break;
        case BLOOM:
            TRY_POST(bloom(p, f, from, into));
            break;
        case COLOUR:
            TRY_POST(draw(p, f, GRADE, COLOUR, from, into));
            break;
        case TRANSFER:
            TRY_POST(draw(p, f, TONE_MAP, TRANSFER, from, into));
            break;
        case EFFECTS:
            return false;
        }
        from = into;
    }
    return true;
}

const char *game_post(struct game_frame *frame, const struct game_3d_scene *scene,
                      const struct game_scene_targets *targets, bool fresh, bool resized, void **post) {
    if (!scene->plant || !frame->width || !frame->height || !frame->view || !targets->color_view)
        return "Plant Life requires a scene and output for post-processing";
    // Publish the new bindings only after every draw was appended successfully.
    struct post next = {};
    struct post *p = &next;
    if (fresh || !*post) {
        if (!setup(p, frame))
            return "Could not set up post-processing";
    } else {
        next = *(struct post *)*post;
        if (next.next >= 0x20000000u - 128)
            return "Post-processing exhausted its handles in this device generation";
        bool replaced =
            p->image[SCENE].view != targets->color_view || p->image[DEPTH].view != targets->depth_view;
        if ((resized || replaced) && !discard_images(p, frame))
            return "Could not release post-processing targets";
    }
    p->image[SCENE] = (struct target){targets->color, targets->color_view};
    p->image[DEPTH] = (struct target){targets->depth, targets->depth_view};
    p->image[OUTPUT] = (struct target){frame->picture, frame->view};
    if (!chain(p, frame, scene, targets->phase))
        return "Could not encode the Plant Life post-processing chain";
    if (!*post) {
        *post = malloc(sizeof next);
        if (!*post)
            return "Could not store the post-processing resources";
    }
    *(struct post *)*post = next;
    return nullptr;
}

void game_post_drop(void *post) {
    free(post);
}
#endif
