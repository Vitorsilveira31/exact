// game/fixtures/plant-life/src/picture.rs
#include "look.h"

static const struct plant_vec3 stall = {-6.2f, 0, -2};
static const struct {
    uint8_t kind, side;
    float along, distance, size;
} orchard[] = {
    {7, 0, .05f, 6, 2.3f}, {12, 0, .3f, 9, 2.6f}, {7, 0, .55f, 5.5f, 2.1f},
    {9, 0, .75f, 8, 1.9f}, {12, 0, .95f, 7, 2.4f}, {7, 1, .85f, 6.5f, 2.2f},
    {9, 1, .6f, 11, 2}, {12, 1, 0, 12, 2.5f}, {7, 1, .25f, 7, 2},
    {7, 2, .2f, 7, 2.3f}, {12, 2, .65f, 9, 2.6f}, {9, 2, .95f, 6, 1.8f},
};

static bool near_stall(struct plant_vec3 at, float dx, float dz) {
    return __builtin_fabsf(at.x - stall.x) < dx && __builtin_fabsf(at.z - stall.z) < dz;
}

static float scatter(uint32_t i, uint32_t k) {
    return (float)((i * 2654435761u + k * 40503u) >> 8) / 16777216.f;
}

static bool grove(struct plant_scope *scope, float span) {
    float east = span + 1, north = -east;
    for (uint32_t i = 0; i < sizeof orchard / sizeof *orchard; ++i) {
        uint8_t kind = orchard[i].kind;
        float t = orchard[i].along, d = orchard[i].distance;
        struct plant_vec3 at;
        if (orchard[i].side == 0)
            at = v(-3 + t * (east + 3), 0, north - d);
        else
            at = v(orchard[i].side == 1 ? -3 - d : east + d, 0, 3 - t * (3 - north));
        if (near_stall(at, 4.5f, 4))
            continue;
        float angle = i * 1.7f;
        struct plant_vec3 size = splat(orchard[i].size);
        if (!plant_declare(scope, model(plant_mound(kind), at, angle, size)))
            return false;
        at.y += PLANT_MOUND_TOP * orchard[i].size;
        struct plant_piece tree = model(plant_crop_model(kind, PLANT_MATURE), at, angle, size);
        tree.sway = .14f;
        if (!plant_declare(scope, tree))
            return false;
    }
    return true;
}

struct fence_light {
    struct plant_lamp lamps[49];
    uint32_t count;
    float colour[3], strength;
};

static void add_lamp(struct fence_light *lights, struct plant_vec3 at, float strength, float radius) {
    lights->lamps[lights->count++] = (struct plant_lamp){
        .at = at,
        .colour = {lights->colour[0], lights->colour[1], lights->colour[2]},
        .strength = strength, .radius = radius,
    };
}

static bool fence(struct plant_scope *scope, float span, float gate, const struct plant_night *night) {
    struct fence_light light = {.strength = 4.8f * gate};
    for (uint32_t i = 0; i < 3; ++i)
        light.colour[i] = night->lantern_colour[i] * night->lantern_strength * gate;
    const float east = span + 1, north = -east, half_pi = PLANT_PI * .5f;
    const struct {
        struct plant_vec3 origin, along;
        float length, yaw;
    } sides[] = {
        {{-3, 0, 3}, {1, 0, 0}, east + 3, 0},
        {{east, 0, 3}, {0, 0, -1}, 3 - north, half_pi},
        {{east, 0, north}, {-1, 0, 0}, east + 3, PLANT_PI},
        {{-3, 0, north}, {0, 0, 1}, 3 - north, -half_pi},
    };
    for (uint32_t side = 0; side < 4; ++side) {
        struct plant_vec3 origin = sides[side].origin, along = sides[side].along;
        struct plant_vec3 outward = v(-along.z, 0, along.x);
        float length = sides[side].length, angle = sides[side].yaw;
        uint32_t posts = (uint32_t)game_round(length * .5f);
        if (posts < 2)
            posts = 2;
        float step = length / posts;
        for (uint32_t n = 0; n < posts; ++n) {
            struct plant_vec3 post = add(origin, scale(along, n * step));
            struct plant_vec3 mid = add(post, scale(along, step * .5f));
            bool entrance = side == 3 && __builtin_fabsf(mid.z + 2) < 1.65f;
            if ((!entrance || __builtin_fabsf(post.z + 2) > 1)
                && !plant_declare(scope, model(PLANT_FENCE_POST, post, 0, splat(1))))
                return false;
            if (!entrance && !plant_declare(scope, model(PLANT_FENCE_RAIL, mid, angle, splat(1))))
                return false;
            if (!entrance && n % 4 == 2) {
                struct plant_piece lantern = model(PLANT_LANTERN, post, angle + half_pi, splat(1));
                if (gate > 0) {
                    lantern.has_emissive = true;
                    for (uint32_t j = 0; j < 3; ++j)
                        lantern.emissive[j] = light.colour[j];
                    if (light.count < 48) {
                        struct plant_vec3 at = sub(add(post, v(0, 2.05f, 0)), scale(outward, .35f));
                        add_lamp(&light, at, light.strength, 11.5f);
                    }
                }
                if (!plant_declare(scope, lantern))
                    return false;
            }
            uint32_t i = side * 256 + n;
            float t = (n + scatter(i, 1)) / posts;
            struct plant_vec3 at = add(origin, scale(along, t * length));
            at = add(at, scale(outward, 1.2f + scatter(i, 2) * 8));
            if (near_stall(at, 3.5f, 3))
                continue;
            struct plant_piece tuft = model(PLANT_TUFT_0 + i % 4, at, scatter(i, 4) * PLANT_TAU,
                                            splat(.8f + scatter(i, 3) * .7f));
            tuft.sway = .32f;
            tuft.range = 56;
            if (!plant_declare(scope, tuft))
                return false;
        }
        uint32_t patches = posts / 5 ? posts / 5 : 1;
        for (uint32_t n = 0; n < patches; ++n) {
            float t = (n + .5f) / patches;
            struct plant_vec3 at = add(add(origin, scale(along, t * length)), scale(outward, 9));
            at.y -= .02f;
            struct plant_piece grass = model(PLANT_GRASS_0 + (side + n) % 2, at, angle, splat(1));
            grass.sway = .28f;
            grass.range = 68;
            if (!plant_declare(scope, grass))
                return false;
        }
    }
    if (gate > 0)
        add_lamp(&light, add(stall, v(.8f, 2.3f, 0)), light.strength * 1.15f, 11);
    if (!grove(scope, span))
        return false;
    if (scope->scene->lamp)
        for (uint32_t i = 0; i < light.count; ++i)
            if (!scope->scene->lamp(scope->scene->context, 1000000u + i, &light.lamps[i]))
                return false;
    return true;
}

static bool scenery(const struct plant_world *w, const struct plant_scene *scene) {
    float span = w->light.size * PLANT_TILE, half = (w->light.size - 1.f) * PLANT_TILE * .5f;
    struct plant_vec3 middle = v(half, 0, -half);
    float meadow = (4 * span + 80) / 600;
    if (meadow < 1)
        meadow = 1;
    struct plant_scope scope = {.scene = scene, .owner = PLANT_NONE, .frame = pose(splat(0), 0, splat(1))};
    struct plant_piece slab = part(PLANT_CUBE, rgb(110, 78, 50), sub(middle, v(0, .05f, 0)), v(span, .1f, span), 0);
    slab.material = PLANT_SOIL_PAD;
    struct plant_piece water = part(PLANT_DISC, v(.16f, .52f, .85f), add(PLANT_BARREL, v(0, .78f, 0)),
                                    v(.58f, .03f, .58f), 0);
    water.material = PLANT_WATER_MAT;
    struct plant_piece ground = model(PLANT_MEADOW, sub(middle, v(0, .06f, 0)), 0, v(meadow, 1, meadow));
    struct plant_piece barrel = model(PLANT_BARREL_MODEL, add(PLANT_BARREL, v(0, .45f, 0)), 0, v(.7f, .9f, .7f));
    if (!plant_declare(&scope, ground) || !plant_declare(&scope, slab)
        || !plant_declare(&scope, barrel) || !plant_declare(&scope, water))
        return false;
    struct plant_piece stand = model(PLANT_STALL, stall, PLANT_PI * .5f, splat(1));
    if (!plant_declare(&scope, stand))
        return false;
    scope.frame = stand.pose;
    scope.frame.translation = add(stall, plant_rotate(stand.pose.rotation, v(-.4f, 0, -.62f)));
    if (!plant_draw_keeper(&scope))
        return false;
    scope.frame = pose(splat(0), 0, splat(1));
    for (unsigned i = 0; i < 3; ++i) {
        struct plant_vec3 at = add(stall, v(2.1f + 1.35f * i, .01f, .45f * i));
        if (!plant_declare(&scope, model(PLANT_PATH_0 + i, at, (float)i, splat(1))))
            return false;
    }
    return fence(&scope, span, w->light.step * .25f, &plant_tuning_for(w)->night);
}

bool plant_picture(const struct plant_world *w, const struct plant_scene *scene) {
    if (!w || w->failed || !scene || !scene->piece || !scenery(w, scene))
        return false;
    for (uint32_t i = 0; i < w->count; ++i) {
        const struct plant_slot *slot = &w->slots[i];
        struct plant_scope scope = {.scene = scene, .owner = slot->id};
        if (slot->kind == PLANT_SLOT_PLANT && !plant_draw_plant(&scope, w, &slot->plant))
            return false;
    }
    for (uint32_t i = 0; i < w->count; ++i) {
        const struct plant_slot *slot = &w->slots[i];
        struct plant_scope scope = {.scene = scene, .owner = slot->id};
        if (slot->kind == PLANT_SLOT_FRUIT && !plant_draw_fruit(&scope, w, &slot->fruit))
            return false;
    }
    plant_entity owner = plant_gardener_entity(w);
    struct plant_scope gardener = {.scene = scene, .owner = owner};
    if (owner != PLANT_NONE && !plant_draw_gardener(&gardener, w))
        return false;
    return plant_emitters(w, scene);
}
