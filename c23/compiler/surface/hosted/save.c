// game/hosted/src/lib.rs and game/core/src/save.rs
#include "save.h"
#include "codec.h"

// Shape kinds and canonical record field order from game/data/src/shape.rs.
enum shape {
    BOOL = 0, U8 = 1, U16 = 2, U32 = 3, F32 = 9, OPTIONAL = 14, RECORD = 15,
    ENTITY = 17, VEC2, VEC3, QUAT, POSE, TRANSFORM, LINKS, ORB, CHIME, BUMPER,
    AIM, ARGS, SCORE_V1, SCORE_V2,
};

struct record {
    const char *name;
    uint8_t count;
    enum shape fields[5];
};

static const struct record records[] = {
    [ENTITY] = {"Entity", 2, {U32, U32}},
    [VEC2] = {"Vec2", 2, {F32, F32}},
    [VEC3] = {"Vec3", 3, {F32, F32, F32}},
    [QUAT] = {"Quat", 4, {F32, F32, F32, F32}},
    [POSE] = {"Pose", 3, {VEC3, QUAT, VEC3}},
    [TRANSFORM] = {"Transform", 1, {POSE}},
    [LINKS] = {"exact.links", 5, {OPTIONAL, OPTIONAL, OPTIONAL, OPTIONAL, OPTIONAL}},
    [ORB] = {"Orb", 4, {VEC2, VEC2, BOOL, U16}},
    [CHIME] = {"Chime", 3, {VEC2, F32, BOOL}},
    [BUMPER] = {"Bumper", 2, {VEC2, F32}},
    [AIM] = {"AimState", 4, {F32, U32, U32, U32}},
    [ARGS] = {"Args", 1, {U8}},
    [SCORE_V1] = {"ScoreV1", 2, {U32, U8}},
    [SCORE_V2] = {"ScoreV2", 5, {U32, U8, U16, U16, U16}},
};

static void shape(struct codec *c, enum shape type) {
    if (type < RECORD) {
        fixed(c, type, 1);
        if (type == OPTIONAL)
            shape(c, ENTITY);
        return;
    }
    const struct record *r = &records[type];
    fixed(c, RECORD, 1);
    fixed(c, name_id(r->name), 8);
    fixed(c, r->count, 4);
    for (uint8_t i = 0; i < r->count; ++i) {
        fixed(c, i, 4);
        shape(c, r->fields[i]);
    }
}

// The arena's columns and resources each fit below the 512-byte LZ4 threshold.
static void entry(struct codec *c, enum shape type) {
    fixed(c, name_id(records[type].name), 8);
    fixed(c, 0, 1);
    shape(c, type);
}

static void position(struct codec *c, struct chrono_vec2 *p) {
    number(c, &p->x);
    number(c, &p->y);
}

static void run(struct codec *c, uint32_t first, uint32_t count) {
    fixed(c, 1, 4);
    fixed(c, first, 4);
    fixed(c, count, 4);
}

static void allocator(struct codec *c) {
    // Setup spawns the orb, then the bumpers and chimes. Every entity stays live.
    const uint32_t count = 1 + CHRONOBOUNCE_BUMPERS + CHRONOBOUNCE_CHIMES;
    fixed(c, 4 + 12 + 4 * count + 12, 4);
    fixed(c, count, 4);
    run(c, 0, count);
    for (uint32_t i = 0; i < count; ++i)
        fixed(c, 0, 4);
    run(c, 0, count);
}

static void columns(struct codec *c, struct chronobounce *world) {
    fixed(c, 12 + 13 * CHRONOBOUNCE_CHIMES, 4);
    run(c, 1 + CHRONOBOUNCE_BUMPERS, CHRONOBOUNCE_CHIMES);
    for (uint32_t i = 0; i < CHRONOBOUNCE_CHIMES; ++i) {
        struct chrono_chime *chime = &world->chimes[i];
        position(c, &chime->pos);
        number(c, &chime->pitch_scale);
        chime->hit = flag(c, chime->hit);
    }
    fixed(c, 12 + 19, 4);
    run(c, 0, 1);
    position(c, &world->orb.pos);
    position(c, &world->orb.vel);
    world->orb.active = flag(c, world->orb.active);
    world->orb.ticks_flying = (uint16_t)bits(c, world->orb.ticks_flying, 2);

    // Empty links and transforms each carry a zero run count.
    for (unsigned i = 0; i < 2; ++i) {
        fixed(c, 4, 4);
        fixed(c, 0, 4);
    }
    fixed(c, 12 + 12 * CHRONOBOUNCE_BUMPERS, 4);
    run(c, 1, CHRONOBOUNCE_BUMPERS);
    for (uint32_t i = 0; i < CHRONOBOUNCE_BUMPERS; ++i) {
        position(c, &world->bumpers[i].pos);
        number(c, &world->bumpers[i].bounce);
    }
}

static void resources(struct codec *c, struct chronobounce *world, bool legacy) {
    fixed(c, 2, 4);
    fixed(c, 1, 1);
    fixed(c, world->shots, 1);
    fixed(c, legacy ? 6 : 12, 4);
    fixed(c, 1, 1);
    struct chrono_score *score = &world->score;
    score->points = (uint32_t)bits(c, score->points, 4);
    score->shots_left = (uint8_t)bits(c, score->shots_left, 1);
    if (legacy) {
        *score = chronobounce_migrate_score(score->points, score->shots_left);
    } else {
        score->combo = (uint16_t)bits(c, score->combo, 2);
        score->best_streak = (uint16_t)bits(c, score->best_streak, 2);
        score->shards_carried = (uint16_t)bits(c, score->shards_carried, 2);
    }
    fixed(c, 17, 4);
    fixed(c, 1, 1);
    number(c, &world->aim.angle_rad);
    world->aim.wall_hits = (uint32_t)bits(c, world->aim.wall_hits, 4);
    world->aim.bumper_hits = (uint32_t)bits(c, world->aim.bumper_hits, 4);
    world->aim.chime_hits = (uint32_t)bits(c, world->aim.chime_hits, 4);
}

static bool simulation(struct codec *c, struct chronobounce *world) {
    literal(c, "EXACT3GS");
    fixed(c, 5, 4);
    uint64_t logic = bits(c, CHRONOBOUNCE_LOGIC_V2, 8);
    bool legacy = logic == CHRONOBOUNCE_LOGIC_V1;
    if (!legacy && logic != CHRONOBOUNCE_LOGIC_V2)
        return false;
    fixed(c, CHRONOBOUNCE_CONTENT, 8);
    fixed(c, CHRONOBOUNCE_HZ, 4);
    fixed(c, name_id("exact.chance.mix64.1"), 8);
    shape(c, ARGS);

    // Both groups are ordered by the unsigned IDs of their registered names.
    fixed(c, 5, 4);
    entry(c, CHIME);
    entry(c, ORB);
    entry(c, LINKS);
    entry(c, TRANSFORM);
    entry(c, BUMPER);
    fixed(c, 3, 4);
    entry(c, ARGS);
    entry(c, legacy ? SCORE_V1 : SCORE_V2);
    entry(c, AIM);

    world->tick = bits(c, world->tick, 8);
    world->seed = bits(c, world->seed, 8);
    fixed(c, 1, 4);
    world->shots = (uint8_t)bits(c, world->shots, 1);
    allocator(c);
    columns(c, world);
    resources(c, world, legacy);

    // Posts and focus changes are in the host queue. At the tick boundary the
    // simulation has no held devices, future events, presses, contacts or outbox.
    fixed(c, 16, 4);
    for (unsigned i = 0; i < 4; ++i)
        fixed(c, 0, 4);
    for (unsigned i = 0; i < 2; ++i) {
        fixed(c, 4, 4);
        fixed(c, 0, 4);
    }
    fixed(c, 0, 8);
    fixed(c, 0, 4);
    return !c->failed && (!c->read || c->at == c->size);
}

// A ChronoBounce mount installs an empty bindings table. The HUD is produced
// by its record callback, so there are no per-field publication values to retain.
static const uint8_t settings[18] = "EXACT3PS\001\001";
static const uint8_t record[] = "{}";

bool chrono_save(const struct chronobounce *world, uint64_t since, uint64_t returning,
                 uint8_t least_origin, bool focused, const uint8_t *queue, size_t queue_len,
                 uint8_t **out, size_t *len) {
    if (!world || !out || !len)
        return false;
    uint8_t bytes[2048];
    struct codec c = {.write = bytes, .size = sizeof bytes};
    struct chronobounce copy = *world;
    if (!simulation(&c, &copy))
        return false;
    struct hosted_save save = {
        .since = since,
        .returning = returning,
        .least_origin = least_origin,
        .focused = focused,
        .simulation = {bytes, c.at},
        .settings = {settings, sizeof settings},
        .queue = {queue, queue_len},
        .record = {record, sizeof record - 1},
    };
    return hosted_pack(&save, out, len);
}

bool chrono_restore(struct chronobounce *world, const uint8_t *bytes, size_t len, uint64_t *since,
                    uint64_t *returning, uint8_t *least_origin, bool *focused,
                    const uint8_t **queue, size_t *queue_len) {
    struct hosted_save save;
    if (!world || !since || !returning || !least_origin || !focused || !queue || !queue_len
        || !hosted_unpack(bytes, len, &save)
        || save.settings.size != sizeof settings || memcmp(save.settings.bytes, settings, sizeof settings)
        || save.record.size != sizeof record - 1 || memcmp(save.record.bytes, record, sizeof record - 1))
        return false;
    struct codec c = {.read = save.simulation.bytes, .size = save.simulation.size};
    struct chronobounce restored = {};
    if (!simulation(&c, &restored))
        return false;
    *world = restored;
    *since = save.since;
    *returning = save.returning;
    *least_origin = save.least_origin;
    *focused = save.focused;
    *queue = save.queue.bytes;
    *queue_len = save.queue.size;
    return true;
}
