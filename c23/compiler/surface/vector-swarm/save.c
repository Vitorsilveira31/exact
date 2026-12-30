// game/core/src/save.rs, game/store/src/{capture,column/codec}.rs
#include "save.h"
#include "../hosted/codec.h"
#include "../hosted/lz.h"
#ifdef __wasm__
#include "../hosted/digest.h"
#include <stdlib.h>
#endif

enum {
    PACKED = 0, COMPACT = 2,
    // Each of the 64 drones has 25 bytes and may start a new run.
    DRONE_BYTES = 4 + VECTOR_SWARM_MAX_DRONES * (8 + 25),
    SIM_BYTES = DRONE_BYTES + 2048,
};

// Record shapes use field ordinals, never native offsets or padding.
enum shape {
    BOOL = 0, U32 = 3, F32 = 9, OPTIONAL = 14, RECORD = 15,
    ENTITY, VEC3, QUAT, POSE, TRANSFORM, LINKS, ARGS, DRONE, BACKDROP, ARENA,
};

static const struct {
    const char *name;
    uint8_t count;
    enum shape fields[12];
} records[] = {
    [ENTITY] = {"Entity", 2, {U32, U32}},
    [VEC3] = {"Vec3", 3, {F32, F32, F32}},
    [QUAT] = {"Quat", 4, {F32, F32, F32, F32}},
    [POSE] = {"Pose", 3, {VEC3, QUAT, VEC3}},
    [TRANSFORM] = {"Transform", 1, {POSE}},
    [LINKS] = {"exact.links", 5, {OPTIONAL, OPTIONAL, OPTIONAL, OPTIONAL, OPTIONAL}},
    [ARGS] = {"Args", 1, {U32}},
    [DRONE] = {"Drone", 7, {F32, F32, F32, F32, F32, U32, BOOL}},
    [BACKDROP] = {"BackdropMarker", 0, {}},
    [ARENA] = {"ArenaState", 12, {F32, F32, F32, F32, F32, F32, U32, U32, U32, U32, BOOL, U32}},
};

static void shape(struct codec *c, enum shape type) {
    if (type < RECORD) {
        fixed(c, type, 1);
        if (type == OPTIONAL)
            shape(c, ENTITY);
        return;
    }
    fixed(c, RECORD, 1);
    fixed(c, name_id(records[type].name), 8);
    fixed(c, records[type].count, 4);
    for (uint32_t i = 0; i < records[type].count; i++) {
        fixed(c, i, 4);
        shape(c, records[type].fields[i]);
    }
}

static void entry(struct codec *c, enum shape type) {
    fixed(c, name_id(records[type].name), 8);
    fixed(c, PACKED, 1);
    shape(c, type);
}

static void single_run(struct codec *c, uint32_t count) {
    fixed(c, 1, 4);
    fixed(c, 0, 4);
    fixed(c, count, 4);
}

// Entity zero is the backdrop. Drone slot i corresponds to entity i + 1.
static bool occupied(const struct vector_swarm *sim, uint32_t entity) {
    return !entity || (sim->occupied & (UINT64_C(1) << (entity - 1))) != 0;
}

static uint32_t run_count(const struct vector_swarm *sim, uint32_t first) {
    uint32_t count = 0;
    for (uint32_t i = first; i <= sim->allocated; i++)
        if (occupied(sim, i) && (i == first || !occupied(sim, i - 1)))
            count++;
    return count;
}

static void runs(struct codec *c, const struct vector_swarm *sim, uint32_t first) {
    fixed(c, run_count(sim, first), 4);
    uint32_t i = first;
    while (i <= sim->allocated) {
        if (!occupied(sim, i)) {
            i++;
            continue;
        }
        uint32_t start = i++;
        while (i <= sim->allocated && occupied(sim, i))
            i++;
        fixed(c, start, 4);
        fixed(c, i - start, 4);
    }
}

static bool allocator(struct codec *c, struct vector_swarm *sim) {
    uint32_t bytes = c->read ? 0 : 20 + 4 * (sim->allocated + 1) + 8 * run_count(sim, 0);
    bytes = (uint32_t)bits(c, bytes, 4);
    size_t start = c->at;
    uint32_t count = (uint32_t)bits(c, sim->allocated + 1, 4);
    if (count <= 1 || count > VECTOR_SWARM_MAX_DRONES + 1)
        return false;
    sim->allocated = count - 1;
    single_run(c, count);
    fixed(c, 0, 4); // the backdrop never despawns
    for (uint32_t i = 0; i < sim->allocated; ++i) {
        sim->generation[i] = (uint32_t)bits(c, sim->generation[i], 4);
        if (sim->generation[i] == UINT32_MAX)
            return false;
    }
    if (c->read) {
        uint32_t n = (uint32_t)bits(c, 0, 4);
        if (!n || n > count)
            return false;
        uint32_t end = 0;
        sim->occupied = 0;
        for (uint32_t r = 0; r < n; ++r) {
            uint32_t first = (uint32_t)bits(c, 0, 4);
            uint32_t length = (uint32_t)bits(c, 0, 4);
            if ((!r && first != 0) || (r && first <= end) || first >= count || !length || length > count - first)
                return false;
            end = first + length;
            for (uint32_t i = first ? first : 1; i < end; i++)
                sim->occupied |= UINT64_C(1) << (i - 1);
        }
    } else {
        runs(c, sim, 0);
    }
    return !c->failed && c->at - start == bytes && sim->occupied;
}

static bool drones(struct codec *c, struct vector_swarm *sim) {
    runs(c, sim, 1);
    for (uint32_t i = 0; i < sim->allocated; ++i) {
        if (!occupied(sim, i + 1))
            continue;
        struct vector_swarm_drone *d = &sim->slots[i];
        number(c, &d->x);
        number(c, &d->y);
        number(c, &d->vx);
        number(c, &d->vy);
        number(c, &d->radius);
        d->kind = (uint32_t)bits(c, d->kind, 4);
        d->alive = flag(c, d->alive);
        if (d->kind > 2)
            return false;
    }
    return !c->failed && (!c->read || c->at == c->size);
}

static void backdrop(struct codec *c) {
    fixed(c, 4, 4);
    fixed(c, 0, 4); // no hierarchy links
    fixed(c, 12, 4);
    single_run(c, 1); // BackdropMarker has no fields
    fixed(c, 12 + 40, 4);
    single_run(c, 1);
    // Identity pose: translation, quaternion xyzw and scale.
    for (uint32_t i = 0; i < 10; ++i)
        fixed(c, i < 6 ? 0 : UINT32_C(0x3f800000), 4);
}

static void arena(struct codec *c, struct vector_swarm_arena *a) {
    fixed(c, 46, 4);
    fixed(c, 1, 1);
    number(c, &a->player_x);
    number(c, &a->player_y);
    number(c, &a->target_x);
    number(c, &a->target_y);
    number(c, &a->pulse_radius);
    number(c, &a->pulse_alpha);
    a->wave = (uint32_t)bits(c, a->wave, 4);
    a->score = (uint32_t)bits(c, a->score, 4);
    a->combo = (uint32_t)bits(c, a->combo, 4);
    a->destroyed = (uint32_t)bits(c, a->destroyed, 4);
    a->blur_enabled = flag(c, a->blur_enabled);
    a->phase_ticks = (uint32_t)bits(c, a->phase_ticks, 4);
}

// The mounted game has one primary pointer. Device samples still waiting for
// a tick are owned by the host, while an admitted contact keeps its press anchor.
static bool pending(struct codec *c, struct vector_swarm *sim, uint32_t version) {
    uint32_t size = sim->pointer_down ? (sim->missing_anchor ? 22 : 43) : 16;
    size = (uint32_t)bits(c, size, 4);
    if (version == 3 ? size != 8 : (size != 16 && size != 22 && size != 43))
        return false;
    sim->pointer_down = size >= 22;
    sim->missing_anchor = size == 22;
    fixed(c, 0, 4); // held actions
    fixed(c, 0, 4); // pending simulation events
    if (version >= 4) {
        fixed(c, 0, 4); // buffered presses
        fixed(c, sim->pointer_down, 4);
    }
    if (sim->pointer_down) {
        fixed(c, 0, 1);
        sim->pointer_view = (uint32_t)bits(c, sim->pointer_view, 4);
        fixed(c, 1, 1);
    }
    // Older saves omit the anchor even when the contact was held.
    if (size == 43) {
        fixed(c, 0, 4); // held moves
        fixed(c, 1, 4);
        fixed(c, 0, 1);
        fixed(c, sim->pointer_view, 4);
        for (unsigned i = 0; i < 2; ++i)
            sim->pointer_anchor[i] = (int32_t)bits(c, (uint32_t)sim->pointer_anchor[i], 4);
    }
    return !c->failed;
}

static bool outbox(struct codec *c) {
    for (unsigned i = 0; i < 2; ++i) {
        fixed(c, 4, 4);
        fixed(c, 0, 4); // messages and cues
    }
    fixed(c, 0, 8);
    fixed(c, 0, 4); // no saved capabilities
    return !c->failed;
}

static bool simulation(struct codec *c, struct vector_swarm *sim, uint64_t *tick,
                       struct hosted_section *web_pending) {
    uint8_t raw[DRONE_BYTES], compact[DRONE_BYTES];
    struct hosted_section column = {};
    uint8_t storage = PACKED;
    if (!c->read) {
        if (!sim->allocated || sim->allocated > VECTOR_SWARM_MAX_DRONES
            || (sim->allocated < 64 && sim->occupied >> sim->allocated))
            return false;
        struct codec d = {.write = raw, .size = sizeof raw};
        if (!drones(&d, sim))
            return false;
        size_t packed = hosted_lz_compress(raw, d.at, compact, sizeof compact);
        storage = packed ? COMPACT : PACKED;
        column = packed ? (struct hosted_section){compact, packed} : (struct hosted_section){raw, d.at};
    }
    literal(c, "EXACT3GS");
    uint32_t version = (uint32_t)bits(c, 5, 4);
    if (version < 3 || version > 5)
        return false;
    fixed(c, VECTOR_SWARM_LOGIC, 8);
    fixed(c, VECTOR_SWARM_CONTENT, 8);
    fixed(c, VECTOR_SWARM_HZ, 4);
    fixed(c, name_id("exact.chance.mix64.1"), 8);
    shape(c, ARGS);

    // Registered column and resource tables are ordered by unsigned name ID.
    fixed(c, 4, 4);
    fixed(c, name_id(records[DRONE].name), 8);
    storage = (uint8_t)bits(c, storage, 1);
    if (storage != PACKED && storage != COMPACT)
        return false;
    shape(c, DRONE);
    entry(c, LINKS);
    entry(c, BACKDROP);
    entry(c, TRANSFORM);
    fixed(c, 1, 4);
    entry(c, ARENA);

    *tick = bits(c, *tick, 8);
    sim->seed = bits(c, sim->seed, 8);
    fixed(c, 4, 4);
    sim->initial_drones = (uint32_t)bits(c, sim->initial_drones, 4);
    if (!allocator(c, sim))
        return false;
    section(c, &column);
    if (c->failed)
        return false;
    if (c->read) {
        struct codec d = {.read = column.bytes, .size = column.size};
        if (storage == COMPACT) {
            if (!hosted_lz_decompress(column.bytes, column.size, raw, sizeof raw, &d.size))
                return false;
            d.read = raw;
        }
        if (!drones(&d, sim))
            return false;
    }
    backdrop(c);
    arena(c, &sim->arena);
    if (web_pending) {
        section(c, web_pending);
    } else if (!pending(c, sim, version))
        return false;
    return outbox(c) && (!c->read || c->at == c->size);
}

#ifndef __wasm__
// A mount installs an empty bindings table. The second tag marks it present.
static const uint8_t settings[18] = "EXACT3PS\001\001";
static const uint8_t empty_publications[] = "{}";

bool vector_swarm_save(const struct vector_swarm *sim, uint64_t tick, const struct hosted_save *save,
                       uint8_t **out, size_t *len) {
    if (!sim || !save || !out || !len)
        return false;
    uint8_t bytes[SIM_BYTES];
    struct codec c = {.write = bytes, .size = sizeof bytes};
    struct vector_swarm copy = *sim;
    if (!simulation(&c, &copy, &tick, nullptr))
        return false;
    struct hosted_save packed = *save;
    packed.simulation = (struct hosted_section){bytes, c.at};
    packed.settings = (struct hosted_section){settings, sizeof settings};
    packed.record = (struct hosted_section){empty_publications, sizeof empty_publications - 1};
    return hosted_pack(&packed, out, len);
}

bool vector_swarm_restore(struct vector_swarm *sim, uint64_t *tick, struct hosted_save *save,
                          const uint8_t *bytes, size_t len) {
    struct hosted_save packed;
    if (!sim || !tick || !save || !hosted_unpack(bytes, len, &packed)
        || packed.settings.size != sizeof settings || memcmp(packed.settings.bytes, settings, sizeof settings)
        || packed.record.size != sizeof empty_publications - 1
        || memcmp(packed.record.bytes, empty_publications, sizeof empty_publications - 1))
        return false;
    struct vector_swarm restored = {};
    uint64_t at = 0;
    struct codec c = {.read = packed.simulation.bytes, .size = packed.simulation.size};
    if (!simulation(&c, &restored, &at, nullptr))
        return false;
    *sim = restored;
    *tick = at;
    *save = packed;
    return true;
}

#else
bool swarm_sim_save(const struct vector_swarm *sim, uint64_t tick, struct hosted_section input, uint8_t **out,
                    size_t *len) {
    if (input.size > SIZE_MAX - SIM_BYTES)
        return false;
    struct codec c = {.write = malloc(SIM_BYTES + input.size), .size = SIM_BYTES + input.size};
    struct vector_swarm copy = *sim;
    if (!c.write || !simulation(&c, &copy, &tick, &input)) {
        free(c.write);
        return false;
    }
    *out = c.write;
    *len = c.at;
    return true;
}

bool swarm_sim_restore(struct vector_swarm *sim, uint64_t *tick, struct hosted_section *input,
                       const uint8_t *bytes, size_t len) {
    if (!bytes)
        return false;
    struct codec c = {.read = bytes, .size = len};
    struct vector_swarm copy = {};
    uint64_t at = 0;
    if (!simulation(&c, &copy, &at, input))
        return false;
    *sim = copy;
    *tick = at;
    return true;
}

static uint64_t allocator_hash(const struct vector_swarm *sim) {
    uint64_t generations = 0, alive = 0;
    for (uint32_t i = 0; i <= sim->allocated; ++i) {
        uint32_t generation = i ? sim->generation[i - 1] : 0;
        generations += row_hash(i, (const uint8_t *)&generation, sizeof generation);
        if (occupied(sim, i))
            alive += row_hash(i, nullptr, 0);
    }
    struct digest h = begin_digest();
    add_word(&h, sim->allocated + 1);
    add_word(&h, column_root("exact.generations", generations));
    add_word(&h, column_root("exact.alive", alive));
    return finish_digest(&h);
}

static void add_root(struct digest *h, enum shape type, uint64_t sum) {
    uint64_t root = column_root(records[type].name, sum);
    if (root)
        add_word(h, root);
}

uint64_t swarm_sim_hash(const struct vector_swarm *sim, uint64_t tick, struct hosted_section input,
                        struct hosted_section moves, struct hosted_section anchors) {
    struct digest h = begin_digest();
    add_word(&h, tick);
    add_word(&h, VECTOR_SWARM_HZ);
    add_word(&h, sim->seed);
    add_word(&h, name_id("exact.chance.mix64.1"));
    add_word(&h, sizeof sim->initial_drones);
    add_bytes(&h, (const uint8_t *)&sim->initial_drones, sizeof sim->initial_drones);
    add_word(&h, allocator_hash(sim));

    // Reuse the canonical Data encoders. Resource and column lengths belong
    // to the save container, not to their payloads.
    struct vector_swarm copy = *sim;
    uint8_t raw[DRONE_BYTES];
    struct codec c = {.write = raw, .size = sizeof raw};
    arena(&c, &copy.arena);
    add_word(&h, name_id(records[ARENA].name));
    add_word(&h, row_hash(c.at - 4, raw + 4, c.at - 4));
    add_word(&h, row_hash(input.size, input.bytes, input.size));
    if (moves.size) {
        add_word(&h, moves.size);
        add_bytes(&h, moves.bytes, moves.size);
    }
    if (anchors.size) {
        add_word(&h, anchors.size);
        add_bytes(&h, anchors.bytes, anchors.size);
    }
    add_word(&h, 0); // No emitted messages or cues.

    c.at = 0;
    if (!drones(&c, &copy))
        return 0;
    const uint8_t *row = raw + 4 + 8 * run_count(sim, 1);
    uint64_t sum = 0;
    for (uint32_t i = 1; i <= sim->allocated; ++i) {
        if (occupied(sim, i)) {
            sum += row_hash(i, row, 25);
            row += 25;
        }
    }
    add_root(&h, DRONE, sum);
    add_root(&h, BACKDROP, row_hash(0, nullptr, 0));
    c.at = 0;
    backdrop(&c);
    add_root(&h, TRANSFORM, row_hash(0, raw + c.at - 40, 40));
    return finish_digest(&h);
}
#endif
