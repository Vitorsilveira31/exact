// game/fixtures/plant-life/src/look.rs and game/math/src/vector.rs
#include "look.h"

static struct plant_vec3 cross(struct plant_vec3 a, struct plant_vec3 b) {
    return v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

struct plant_vec3 plant_rotate(struct plant_quat q, struct plant_vec3 p) {
    struct plant_vec3 axis = v(q.x, q.y, q.z);
    struct plant_vec3 t = scale(cross(axis, p), 2);
    return add(add(p, scale(t, q.w)), cross(axis, t));
}

static struct plant_pose compose(struct plant_pose parent, struct plant_pose child) {
    struct plant_quat a = parent.rotation, b = child.rotation;
    struct plant_vec3 p = plant_rotate(a, times(parent.scale, child.translation));
    return (struct plant_pose){
        .translation = add(parent.translation, p),
        .rotation = {
            a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
        },
        .scale = times(parent.scale, child.scale),
    };
}

bool plant_declare(struct plant_scope *scope, struct plant_piece piece) {
    piece.pose = compose(scope->frame, piece.pose);
    // Match ModelLook's packed fields before handing the row to the renderer.
    piece.grow.from_scale = (uint16_t)(piece.grow.from_scale * 1000.f) * .001f;
    piece.grow.to_scale = (uint16_t)(piece.grow.to_scale * 1000.f) * .001f;
    piece.sway = (uint16_t)(piece.sway * 1000.f) * .001f;
    piece.range = (uint16_t)(piece.range * 10.f) * .1f;
    piece.effect_strength = (uint8_t)(piece.effect_strength * 127.5f) / 127.5f;
    piece.clearcoat = (uint8_t)(piece.clearcoat * 255.f) / 255.f;
    uint32_t key = scope->next;
    if (key != UINT32_MAX)
        ++scope->next;
    return scope->scene->piece(scope->scene->context, scope->owner, key, &piece);
}

static const struct {
    struct plant_vec3 colour;
    float radius;
} fruits[PLANT_KINDS] = {
    {{.95f, .5f, .1f}, .22f}, {{.9f, .12f, .15f}, .14f}, {{.25f, .3f, .85f}, .12f},
    {{.85f, .15f, .1f}, .2f}, {{.95f, .85f, .25f}, .18f}, {{.2f, .6f, .25f}, .55f},
    {{.95f, .55f, .1f}, .5f}, {{.8f, .1f, .12f}, .2f}, {{.5f, .8f, .35f}, .25f},
    {{.45f, .3f, .15f}, .28f}, {{.9f, .4f, .6f}, .2f}, {{.95f, .2f, .55f}, .24f},
    {{1.f, .65f, .15f}, .24f}, {{.45f, .15f, .55f}, .16f},
};

enum crop_kind {
    CARROT, STRAWBERRY, BLUEBERRY, TOMATO, CORN, WATERMELON, PUMPKIN, APPLE,
    BAMBOO, COCONUT, CACTUS, DRAGON, MANGO, GRAPE,
};

enum plant_model plant_mound(uint8_t kind) {
    return kind == APPLE || kind == MANGO || kind == COCONUT ? PLANT_MOUND_TREE : PLANT_MOUND;
}

static struct plant_pose plant_frame(struct plant_tile tile) {
    uint32_t hash = tile.x * 73856093u + tile.z * 19349663u;
    float angle = (float)((hash >> 8) % 360) * PLANT_PI / 180.f;
    return pose(plant_anchor(tile), angle, splat(1));
}

static struct plant_grow_track track(uint64_t since, uint64_t until, uint64_t away, float from, float to) {
    uint64_t span = until > since ? until - since : 1;
    return (struct plant_grow_track){since > away ? since - away : 0,
                                     span > UINT32_MAX ? UINT32_MAX : (uint32_t)span, from, to};
}

static float sway(uint8_t kind, uint8_t stage) {
    float base = .24f;
    if (kind == CACTUS || kind == PUMPKIN || kind == WATERMELON)
        base = .08f;
    else if (plant_mound(kind) == PLANT_MOUND_TREE)
        base = .16f;
    else if (kind == BAMBOO || kind == CORN)
        base = .34f;
    return base * (.45f + .14f * stage);
}

bool plant_draw_plant(struct plant_scope *scope, const struct plant_world *w, const struct plant_plant *p) {
    if (p->kind >= PLANT_KINDS)
        return false;
    uint8_t stage = p->stage < PLANT_MATURE ? p->stage : PLANT_MATURE;
    scope->frame = plant_frame(p->tile);
    struct plant_piece crop = model(plant_crop_model(p->kind, stage), v(0, PLANT_MOUND_TOP, 0), 0, splat(1));
    crop.sway = sway(p->kind, stage);
    if (stage < PLANT_MATURE && w->shown.smooth) {
        uint64_t start = p->planted + p->grow * stage / PLANT_MATURE;
        uint64_t end = p->planted + p->grow * (stage + 1) / PLANT_MATURE;
        float drawn = stage / 4.f;
        float factor = (.3f + .7f * (drawn + .25f)) / (.3f + .7f * drawn);
        crop.grow = track(start, end, w->clock.away, 1, factor);
    }
    scope->next = UINT32_MAX;
    if (!plant_declare(scope, crop))
        return false;
    scope->next = 0;
    struct plant_piece soil = model(plant_mound(p->kind), splat(0), 0, splat(1));
    if (p->watered) {
        soil.has_base = true;
        soil.base[0] = .52f;
        soil.base[1] = .50f;
        soil.base[2] = .48f;
        soil.roughness = .32f;
        soil.clearcoat = .55f;
    }
    return plant_declare(scope, soil);
}

// Fruit hangs on the rotated artwork. Its simulation position serves a different purpose.
static struct plant_vec3 fruit_offset(uint8_t kind, uint8_t slot) {
    const struct plant_crop *c = plant_crop(kind);
    float h = c->height, size = fruits[kind].radius, k = (slot % 3) * .5f;
    float s, co;
    game_sin_cos((float)slot / c->slots * PLANT_TAU + .4f, &s, &co);
    float r, y;
    switch (kind) {
    case CARROT: return v(0, .04f, 0);
    case WATERMELON: return v(0, size * .78f + .03f, 0);
    case PUMPKIN: return v(0, size * .7f + .03f, 0);
    case BAMBOO: return v(.3f, .06f, .18f);
    case STRAWBERRY:
        r = .36f;
        y = .13f + .12f * k;
        break;
    case BLUEBERRY:
        r = .33f;
        y = .2f + .22f * k;
        break;
    case TOMATO:
        r = .27f;
        y = .3f + h * .48f * k;
        break;
    case CORN:
        return v((slot - 1.5f) * .14f + .05f, PLANT_MOUND_TOP + h * (.4f + .12f * slot),
                 (slot % 2) * .1f - .05f + .07f);
    case APPLE:
    case MANGO: {
        static const float angles[] = {-.35f, .05f, .4f};
        float se, ce;
        game_sin_cos(angles[slot % 3], &se, &ce);
        float canopy = kind == APPLE ? .8f : .85f;
        y = (kind == APPLE ? 1.78f : 1.95f) + canopy * .9f * se;
        r = canopy * ce * .98f;
        break;
    }
    case COCONUT: {
        float sl, cl;
        game_sin_cos(.12f, &sl, &cl);
        return v(-sl * 2.88f + co * .2f, PLANT_MOUND_TOP + cl * 2.88f - .2f, s * .2f);
    }
    case GRAPE: return v(((float)slot / (c->slots - 1.f) - .5f) * .8f, h * .88f, -.24f);
    case CACTUS:
        r = .21f;
        y = PLANT_MOUND_TOP + h * (.5f + .3f * k);
        break;
    default:
        r = .17f;
        y = PLANT_MOUND_TOP + h * (.5f + .35f * k);
        break;
    }
    return v(co * r, y, s * r);
}

static struct plant_vec3 mix(struct plant_vec3 a, struct plant_vec3 b, float ratio) {
    return add(a, scale(sub(b, a), ratio));
}

static float rainbow(float hue, float n) {
    float k = n + hue * 6.f;
    if (k >= 6.f)
        k -= 6.f;
    float value = k < 4.f - k ? k : 4.f - k;
    float c = 1.f - .7f * (value < 0 ? 0 : value > 1 ? 1 : value);
    return c * c;
}

static void skin(struct plant_piece *p, const struct plant_fruit *fruit, float gate) {
    struct plant_vec3 color = fruits[fruit->kind].colour;
    color = times(color, color);
    struct plant_vec3 light = {};
    uint8_t muts = fruit->muts;
    if (!fruit->ripe) {
        struct plant_vec3 leaf = v(.55f, .78f, .3f);
        color = mix(color, times(leaf, leaf), .72f);
    } else if (muts & PLANT_RAINBOW) {
        float hue = (float)fruit->kind / PLANT_KINDS;
        color = v(rainbow(hue, 5), rainbow(hue, 3), rainbow(hue, 1));
        light = scale(color, .7f);
        p->effect = PLANT_EFFECT_RAINBOW;
        p->effect_strength = .85f;
    } else if (muts & PLANT_GOLD) {
        color = v(1, .7f, .16f);
        light = scale(v(.14f, .09f, .012f), .55f + 9.45f * gate);
        p->metallic = .95f;
        p->roughness = .22f;
        p->effect = PLANT_EFFECT_GOLD;
        p->effect_strength = .75f;
    } else if (muts & PLANT_SHOCKED) {
        color = v(1, .95f, .55f);
        light = v(2.4f, 2.1f, .5f);
        p->effect = PLANT_EFFECT_SHOCKED;
        p->effect_strength = .85f;
    } else if (muts & PLANT_FROZEN) {
        color = v(.62f, .86f, 1);
        light = v(.08f, .22f, .42f);
        p->clearcoat = .85f;
    } else if (muts & PLANT_WET) {
        color = add(scale(color, .6f), splat(.015f));
        p->clearcoat = .85f;
    } else if (muts & PLANT_CHILLED) {
        color = mix(color, v(.7f, .86f, 1), .45f);
    } else {
        return;
    }
    p->has_base = true;
    p->has_emissive = fruit->ripe;
    p->base[0] = color.x;
    p->base[1] = color.y;
    p->base[2] = color.z;
    p->emissive[0] = light.x;
    p->emissive[1] = light.y;
    p->emissive[2] = light.z;
}

bool plant_draw_fruit(struct plant_scope *scope, const struct plant_world *w, const struct plant_fruit *f) {
    if (f->kind >= PLANT_KINDS)
        return false;
    const struct plant_plant *p = plant_get_plant(w, f->plant);
    struct plant_vec3 at;
    if (p) {
        struct plant_pose parent = plant_frame(p->tile);
        at = add(parent.translation, plant_rotate(parent.rotation, fruit_offset(f->kind, f->slot)));
    } else {
        at = plant_world_position(w, scope->owner);
    }
    scope->frame = pose(at, 0, splat(1));
    scope->next = UINT32_MAX;
    float size = game_sqrt(f->weight / plant_crop(f->kind)->weight);
    if (!f->ripe && !w->shown.smooth)
        size *= .35f + .55f * .5f;
    struct plant_piece fruit = model(plant_fruit_model(f->kind), splat(0), 0, splat(size));
    if (!f->ripe && w->shown.smooth)
        fruit.grow = track(f->set_at, f->ripe_at, w->clock.away, .35f, .9f);
    skin(&fruit, f, w->light.step * .25f);
    return plant_declare(scope, fruit);
}

static bool turned(struct plant_scope *scope, enum plant_model id, struct plant_vec3 at, float angle) {
    struct plant_piece p = model(id, at, 0, splat(1));
    game_sin_cos(angle * .5f, &p.pose.rotation.x, &p.pose.rotation.w);
    return plant_declare(scope, p);
}

static bool rig(struct plant_scope *scope, enum plant_model body, const float arms[2], float swing,
                float bob, float lean) {
    if (!turned(scope, body, v(0, .9f + bob, 0), lean))
        return false;
    for (unsigned i = 0; i < 2; ++i) {
        float side = i ? 1.f : -1.f;
        if (!turned(scope, body + 2, v(.18f * side, .62f + bob * .4f, 0), swing * side)
            || !turned(scope, body + 1, v(.38f * side, 1.08f + bob, .1f * lean), arms[i]))
            return false;
    }
    return true;
}

bool plant_draw_keeper(struct plant_scope *scope) {
    float wave, sway;
    game_sin_cos(.35f, &wave, &sway);
    float arms[] = {.08f * sway, -1.9f + .32f * wave};
    return rig(scope, PLANT_KEEPER_BODY, arms, 0, .015f * __builtin_fabsf(wave), .04f * sway);
}

static float progress(const struct plant_gardener *g, uint64_t tick) {
    uint64_t duration = plant_gesture_ticks(g->gesture);
    if (!duration)
        return 1;
    uint64_t elapsed = tick > g->began ? tick - g->began : 0;
    if (elapsed >= duration)
        return 1;
    return (float)(elapsed * 32 / duration) / 32.f;
}

static bool tool(struct plant_scope *scope, const struct plant_gardener *g, struct plant_vec3 hand,
                 float t, float reach) {
    switch (g->gesture) {
    case PLANT_GESTURE_NONE:
        return true;
    case PLANT_GESTURE_WATER:
    case PLANT_GESTURE_REFILL:
        return turned(scope, PLANT_CAN, hand, -.58f * reach);
    case PLANT_GESTURE_FEED:
        return plant_declare(scope, part(PLANT_CUBE, rgb(150, 100, 160), hand, splat(.14f), 0));
    case PLANT_GESTURE_PLANT:
        return plant_declare(scope, part(PLANT_BALL, rgb(200, 170, 100), hand, splat(.07f), 0));
    case PLANT_GESTURE_HARVEST: {
        struct plant_vec3 arc = v(.35f * (1 - t), .45f + .72f * t + 1.15f * t * (1 - t),
                                  .65f * (1 - t) - .18f * t);
        struct plant_vec3 size = splat(.22f * (1 - .35f * t));
        struct plant_piece fruit = part(PLANT_BALL, rgb(250, 195, 55), arc, size, .65f);
        fruit.pose.rotation = yaw(t * PLANT_TAU * 2);
        return plant_declare(scope, fruit);
    }
    }
    return false;
}

static bool plot(struct plant_scope *scope, const struct plant_world *w) {
    const struct plant_gardener *g = &w->gardener;
    struct plant_care care = plant_care(w, g->position);
    if (!care.has_plot)
        return true;
    static const uint8_t colors[][3] = {
        {80, 220, 230}, {240, 180, 50}, {70, 130, 240}, {170, 90, 220}, {80, 220, 90},
    };
    static const float edges[][4] = {
        {0, .95f, 2, .1f}, {0, -.95f, 2, .1f}, {.95f, 0, .1f, 2}, {-.95f, 0, .1f, 2},
    };
    const uint8_t *c = colors[care.tended];
    struct plant_quat undo = yaw(-g->heading);
    struct plant_vec3 center = sub(plant_tile_center(care.tile), g->position);
    for (unsigned i = 0; i < 4; ++i) {
        struct plant_vec3 at = plant_rotate(undo, add(center, v(edges[i][0], .02f, edges[i][1])));
        struct plant_vec3 size = v(edges[i][2], .04f, edges[i][3]);
        struct plant_piece edge = part(PLANT_CUBE, rgb(c[0], c[1], c[2]), at, size, .8f);
        edge.pose.rotation = undo;
        if (!plant_declare(scope, edge))
            return false;
    }
    return true;
}

bool plant_draw_gardener(struct plant_scope *scope, const struct plant_world *w) {
    const struct plant_gardener *g = &w->gardener;
    scope->frame = pose(g->position, g->heading, splat(1));
    float pace = g->position.y <= .05f ? g->pace : g->pace * .25f;
    float t = g->gesture == PLANT_GESTURE_NONE ? 0 : progress(g, w->tick);
    float reach = game_sin(t * PLANT_PI);
    float s = game_sin(g->stride);
    float swing = s * .6f * pace;
    float bob = __builtin_fabsf(s) * .055f * pace;
    float lean = .09f * pace + .24f * reach;
    float arms[] = {swing - 1.4f * reach, -swing - 1.4f * reach};
    if (!rig(scope, PLANT_FARMER_BODY, arms, swing, bob, lean))
        return false;
    float sine, cosine;
    game_sin_cos(arms[1], &sine, &cosine);
    struct plant_vec3 hand = v(.38f, 1.08f + bob - .5f * cosine, -.5f * sine + .1f * lean);
    return tool(scope, g, hand, t, reach) && plot(scope, w);
}
