// game/fixtures/plant-life/src/{art,host}.rs and game/web/assets.mjs
#if EXACT_WORLD_PLANT_LIFE
#include "plant.h"
#include "../hosted/codec.h"
#include "../plant-life/art.h"
#include "../plant-life/draw.h"
#include "../render-core/pools.h"
#include "../render-core/render-3d.h"
#include <stdlib.h>
#include <string.h>

enum { UPLOAD_BOUND = 1 << 20 };

struct transfer {
    struct game_model_upload resources;
    struct game_frame pools, pending;
    uint32_t command, offset, buffer;
    bool ready;
};

struct web_plant_assets {
    const struct game_asset_entry **wanted;
    uint32_t order[PLANT_MODEL_COUNT - 1];
    struct transfer transfer;
    char reason[384];
};

static const char memory[] = "Could not allocate the garden's assets";

static const char *refuse(struct web_plant *p, const char *prefix, const char *name, const char *suffix) {
    size_t n = strlen(prefix), size = strlen(name), tail = strlen(suffix) + 1;
    if (n + size + tail > sizeof p->shelf->reason)
        return prefix;
    char *reason = p->shelf->reason;
    memcpy(reason, prefix, n);
    memcpy(reason + n, name, size);
    memcpy(reason + n + size, suffix, tail);
    return reason;
}

uint64_t web_plant_facts_id(void) {
    static const uint8_t name[] = "exact.asset.facts";
    return game_asset_hash(name, sizeof name - 1);
}

WEB_EXPORT(pictures_facts) uint64_t pictures_facts(struct game_web *s) {
    (void)s;
    return web_plant_facts_id();
}

const char *web_plant_shelf_new(struct web_plant *p) {
    p->shelf = calloc(1, sizeof *p->shelf);
    return p->shelf ? nullptr : memory;
}

void web_plant_assets_rebuild(struct web_plant *p) {
    if (p->assets)
        p->assets->uploaded = nullptr;
    if (p->shelf) {
        struct transfer *transfer = &p->shelf->transfer;
        game_frame_drop(&transfer->pools);
        game_frame_drop(&transfer->pending);
        *transfer = (struct transfer){};
    }
}

void web_plant_assets_drop(struct web_plant *p) {
    web_plant_assets_rebuild(p);
    if (p->assets) {
        for (size_t i = 0; i < p->assets->record_count; ++i)
            free((void *)p->assets->records[i].bytes);
        game_assets_drop(p->assets);
        p->assets = nullptr;
    }
    if (p->shelf) {
        free(p->shelf->wanted);
        free(p->shelf);
        p->shelf = nullptr;
    }
}

static bool requested(const struct game_asset_entry *e, const uint64_t *groups) {
    if (e->kind == GAME_ASSET_MODEL_PICTURE)
        return true;
    if (e->kind == GAME_ASSET_MODEL)
        for (uint32_t i = 0; i <= PLANT_KINDS; ++i)
            if (e->group == groups[i])
                return true;
    return false;
}

static int by_handle(const void *left, const void *right) {
    const struct game_asset_entry *a = *(const struct game_asset_entry *const *)left;
    const struct game_asset_entry *b = *(const struct game_asset_entry *const *)right;
    return (a->handle > b->handle) - (a->handle < b->handle);
}

static int by_digest(const void *left, const void *right) {
    const struct game_asset_entry *a = *(const struct game_asset_entry *const *)left;
    const struct game_asset_entry *b = *(const struct game_asset_entry *const *)right;
    if (a->digest == b->digest)
        return by_handle(left, right);
    return a->digest < b->digest ? -1 : 1;
}

// The family looks up by digest. A page requests records in catalogue order,
// naming the first handle when more than one entry shares a record.
static const char *request(struct game_web *s, struct web_plant *p, struct game_asset_family *family) {
    uint64_t groups[PLANT_KINDS + 1];
    const char *error = plant_art_groups(groups);
    if (error)
        return error;
    const char *missing = plant_art_order(family, groups, p->shelf->order);
    if (missing) {
        if (memcmp(missing, "art/", 4))
            return missing;
        return refuse(p, "E0192: the asset catalogue holds no model `", missing,
                      "`, which the game draws, and the game does not start; fix: make and bake the art again: "
                      "`bun game/fixtures/plant-life/build.mjs` builds a page from nothing, and "
                      "`game/fixtures/plant-life/scripts/art` bakes it for a window");
    }
    const struct game_asset_entry **wanted = calloc(family->count, sizeof *wanted);
    if (!wanted)
        return memory;
    size_t count = 0;
    for (size_t i = 0; i < family->count; ++i)
        if (requested(&family->entries[i], groups))
            wanted[count++] = &family->entries[i];
    qsort(wanted, count, sizeof *wanted, by_digest);
    size_t n = 0;
    for (size_t i = 0; i < count; ++i)
        if (!n || wanted[n - 1]->digest != wanted[i]->digest)
            wanted[n++] = wanted[i];
    family->records = calloc(n, sizeof *family->records);
    uint8_t *out = web_output(s, n * 8);
    if (n && (!family->records || !out)) {
        free(wanted);
        return memory;
    }
    family->record_count = n;
    for (size_t i = 0; i < n; ++i)
        family->records[i].digest = wanted[i]->digest;
    qsort(wanted, n, sizeof *wanted, by_handle);
    struct codec write = {.write = out, .size = n * 8};
    for (size_t i = 0; i < n; ++i)
        bits(&write, wanted[i]->digest, 8);
    p->shelf->wanted = wanted;
    return nullptr;
}

WEB_EXPORT(shelve) uint32_t shelve(struct game_web *s) {
    struct web_plant *p = s->game;
    if (!p || !p->world || !p->shelf || p->assets)
        return web_result(s, "Shelve a single asset catalogue after making the garden");
    struct game_asset_family *family = nullptr;
    const char *error = game_asset_catalogue(s->bytes, s->length, GAME_ASSET_RGBA8, &family);
    if (!error)
        error = request(s, p, family);
    else if (strcmp(error, "E0101")) {
        const char *fix = !strcmp(error, "E0823") ? "); fix: bake the assets again with this build's tool"
            : "); fix: this is not a record the bake wrote; bake the assets again";
        error = refuse(p, "E0173: the asset catalogue is refused (", error, fix);
    }
    if (error)
        game_assets_drop(family);
    else
        p->assets = family;
    return web_result(s, error);
}

static uint32_t missed(struct game_web *s, uint64_t handle, bool absent) {
    struct web_plant *p = s->game;
    const char *why = absent
        ? " is refused (E0837), and the game does not start; fix: serve every record the catalogue names beside it, or bake again"
        : " is refused (E0835), and the game does not start; fix: this is not a record the bake wrote; bake the assets again";
    char digits[17] = {};
    for (unsigned i = 0; i < 16; ++i)
        digits[i] = "0123456789abcdef"[(handle >> (60 - i * 4)) & 15];
    return web_result(s, refuse(p, "E0172: the record of asset 0x", digits, why));
}

WEB_EXPORT(record) uint32_t record(struct game_web *s, uint64_t digest) {
    struct web_plant *p = s->game;
    if (!p || !p->assets)
        return web_result(s, "E0174");
    struct game_asset_family *family = p->assets;
    const struct game_asset_record *entry = game_asset_record(family, digest);
    if (!entry)
        return web_result(s, nullptr);
    if (game_asset_digest(s->bytes, s->length) != digest) {
        for (size_t i = 0; i < family->record_count; ++i)
            if (p->shelf->wanted[i]->digest == digest)
                return missed(s, p->shelf->wanted[i]->handle, false);
        return missed(s, 0, false);
    }
    if (!entry->bytes) {
        uint8_t *bytes = malloc(s->length ? s->length : 1);
        if (!bytes)
            return web_result(s, memory);
        if (s->length)
            memcpy(bytes, s->bytes, s->length);
        family->records[entry - family->records] = (struct game_asset_record){digest, bytes, s->length};
    }
    return web_result(s, nullptr);
}

static bool missing_record(struct web_plant *p, uint64_t *handle) {
    for (size_t i = 0; i < p->assets->record_count; ++i) {
        const struct game_asset_entry *e = p->shelf->wanted[i];
        if (!game_asset_record(p->assets, e->digest)->bytes) {
            *handle = e->handle;
            return true;
        }
    }
    return false;
}

WEB_EXPORT(absent) uint32_t absent(struct game_web *s) {
    struct web_plant *p = s->game;
    if (!p || !p->assets)
        return web_result(s, "E0174");
    uint64_t handle = 0;
    missing_record(p, &handle);
    return missed(s, handle, true);
}

bool web_plant_arrived(struct game_web *s) {
    struct web_plant *p = s->game;
    return !p || !p->assets || p->assets->uploaded;
}

WEB_EXPORT(arrived) uint32_t arrived(struct game_web *s) {
    return web_plant_arrived(s);
}

// Texture rows and complete vertices or mirrored triangle pairs share one
// budget across all the groups a single upload visits.
static bool texture_rows(struct transfer *t, struct game_frame *frame, uint32_t *room) {
    while (t->command < t->pools.count) {
        struct game_command cmd = t->pools.commands[t->command];
        if (cmd.op == GAME_WRITE_TEXTURE) {
            uint32_t pitch = cmd.write_texture.bytes_per_row;
            if (!pitch || pitch > UPLOAD_BOUND)
                return false;
            uint32_t rows = *room / pitch;
            if (!rows)
                return true;
            uint32_t left = cmd.write_texture.region.height - t->offset;
            if (rows > left)
                rows = left;
            cmd.write_texture.region.y += t->offset;
            cmd.write_texture.region.height = rows;
            cmd.write_texture.data = (const uint8_t *)cmd.write_texture.data + t->offset * pitch;
            cmd.write_texture.size = rows * pitch;
            *room -= cmd.write_texture.size;
            t->offset += rows;
            if (!game_frame_push(frame, cmd))
                return false;
            if (rows < left)
                return true;
            t->offset = 0;
        } else if (!game_frame_push(frame, cmd)) {
            return false;
        }
        ++t->command;
    }
    return true;
}

static bool part(struct game_frame *frame, uint32_t handle, const uint8_t *bytes, uint32_t offset,
                 uint32_t size) {
    return game_frame_push(frame, (struct game_command){
        .op = GAME_WRITE_BUFFER, .handle = handle, .write_buffer = {offset, bytes + offset, size},
    });
}

static bool geometry(struct web_plant_assets *shelf, struct game_frame *frame,
                     const struct game_3d_mesh *meshes, uint32_t room) {
    struct transfer *t = &shelf->transfer;
    uint32_t count = t->resources.mesh_count;
    uint32_t shapes = count - (PLANT_MODEL_COUNT - 1);
    while (t->buffer < 2 * count) {
        uint32_t slot = t->buffer / 2;
        uint32_t i = slot < shapes ? slot : shapes + shelf->order[slot - shapes] - 1;
        const struct game_3d_mesh *mesh = &meshes[i];
        bool indices = (t->buffer & 1) != 0;
        uint32_t handle = GAME_MODEL_BUFFERS + 2 * i + indices;
        uint32_t stride = indices ? 24 : mesh->stride;
        uint32_t size = indices ? 4 * mesh->index_count : mesh->stride * mesh->vertex_count;
        if (!size) {
            ++t->buffer;
            continue;
        }
        if (!stride || size % stride)
            return false;
        uint32_t length = room - room % stride;
        if (!length)
            return true;
        if (length > size - t->offset)
            length = size - t->offset;
        if (!t->offset) {
            uint32_t usage = indices ? GAME_INDEX : GAME_VERTEX_BUFFER;
            if (!game_frame_push(frame, (struct game_command){
                    .op = GAME_CREATE_BUFFER, .handle = handle, .buffer = {size, GAME_COPY_DST | usage},
                }))
                return false;
        }
        if (indices) {
            const uint8_t *bytes = (const uint8_t *)mesh->indices;
            if (!part(frame, handle, bytes, t->offset / 2, length / 2)
                || !part(frame, handle, bytes, size / 2 + t->offset / 2, length / 2))
                return false;
        } else if (!part(frame, handle, mesh->vertices, t->offset, length)) {
            return false;
        }
        room -= length;
        t->offset += length;
        if (t->offset != size)
            return true;
        ++t->buffer;
        t->offset = 0;
    }
    return true;
}

const char *web_plant_advance_assets(struct game_web *s) {
    struct web_plant *p = s->game;
    struct transfer *t = &p->shelf->transfer;
    if (t->pending.count)
        return nullptr;
    // The shell advances again after the device has consumed the last upload.
    if (t->ready && t->buffer == 2 * t->resources.mesh_count) {
        game_frame_drop(&t->pools);
        p->assets->uploaded = &t->resources;
        return nullptr;
    }
    uint64_t handle;
    if (!t->ready && missing_record(p, &handle))
        return nullptr;
    uint32_t count;
    const struct game_3d_mesh *meshes;
    const char *error = plant_visual_meshes(&p->visual, p->assets, &meshes, &count);
    if (error)
        return error;
    if (!t->ready) {
        t->resources = (struct game_model_upload){
            .generation = s->generation, .first_buffer = GAME_MODEL_BUFFERS, .mesh_count = count,
        };
        if (!game_model_pools(&t->pools, p->assets, t->resources.pools, t->resources.reads)) {
            game_frame_drop(&t->pools);
            return "Could not prepare the garden texture pools";
        }
        t->ready = true;
    }
    struct transfer before = *t;
    t->pending.generation = s->generation;
    uint32_t room = UPLOAD_BOUND;
    bool ok = texture_rows(t, &t->pending, &room);
    if (ok && t->command == t->pools.count)
        ok = geometry(p->shelf, &t->pending, meshes, room);
    if (!ok) {
        game_frame_drop(&t->pending);
        *t = before;
        return memory;
    }
    return nullptr;
}

WEB_EXPORT(upload) uint32_t upload(struct game_web *s) {
    struct web_plant *p = s->game;
    if (!p || !p->assets)
        return web_result(s, "E0174");
    struct game_frame *frame = &p->shelf->transfer.pending;
    frame->generation = s->generation;
    uint32_t result = web_frame(s, frame);
    game_frame_drop(frame);
    return result;
}
#endif
