// game/asset-bake/src/bake.rs and model_picture.rs
#include "assets.h"
#include "../../assets/mips.h"
#include "../../plant-life/paths.h"
#include <errno.h>
#include <stdio.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { MODELS = PLANT_MODEL_COUNT - 1, FAMILIES = 2, POOL_LIMIT = 256 };

struct row {
    struct game_asset_entry entries[FAMILIES];
    const char *name;
    char *group;
};

struct catalogue {
    struct baked_web *web;
    struct row *rows;
    struct game_asset_record *records;
    size_t count, record_count;
    uint64_t layers[6][POOL_LIMIT];
    uint32_t used[6];
};

static int picture_order(const void *a, const void *b) {
    const struct baked_picture *p = a, *q = b;
    int order = strcmp(p->path, q->path);
    return order ? order : (int)p->srgb - (int)q->srgb;
}

static int handle_order(const void *a, const void *b) {
    const struct row *p = a, *q = b;
    uint64_t x = p->entries[0].handle, y = q->entries[0].handle;
    return (x > y) - (x < y);
}

static int digest_order(const void *a, const void *b) {
    const struct game_asset_record *p = a, *q = b;
    return (p->digest > q->digest) - (p->digest < q->digest);
}

static char *file_path(const char *root, const char *path, const char *suffix) {
    char *result;
    if (asprintf(&result, "%s/%s%s", root, path, suffix) < 0)
        stop("Cannot allocate a Plant Life asset path");
    return result;
}

static struct writer read_asset(const char *root, const char *path) {
    char *name = file_path(root, path, "");
    struct writer data = read_file(name);
    free(name);
    return data;
}

static uint64_t handle(const char *name) {
    return game_asset_hash((const uint8_t *)name, strlen(name));
}

static char *group(const char *root, const char *path) {
    char *file = file_path(root, path, ".import");
    struct stat st;
    if (stat(file, &st) && errno == ENOENT) {
        free(file);
        return strdup("start");
    }
    struct writer source = read_file(file);
    const char *s = (const char *)source.data;
    size_t n = source.size;
    while (n && strchr(" \t\r\n", s[n - 1]))
        --n;
    if (n < 8 || memcmp(s, "group \"", 7) || s[n - 1] != '"' || memchr(s + 7, '"', n - 8))
        stop(file);
    char *name = strndup(s + 7, n - 8);
    free(source.data);
    free(file);
    return name;
}

static struct game_asset_entry add_record(struct catalogue *c, struct game_asset_entry e, struct writer data) {
    if (data.size > UINT32_MAX)
        stop("Plant Life asset record exceeds the wire limit");
    e.digest = game_asset_digest(data.data, data.size);
    e.bytes = (uint32_t)data.size;
    c->records[c->record_count++] = (struct game_asset_record){e.digest, data.data, data.size};
    return e;
}

static void add_model(struct catalogue *c, const char *root, const char *path, struct writer data) {
    struct game_model model;
    const char *error = game_model_decode(data.data, data.size, &model);
    if (error)
        stop(error);
    char *name = group(root, path);
    if (!name)
        stop("Cannot allocate model group name");
    struct game_asset_entry entry = {
        .handle = handle(path),
        .group = handle(name),
        .kind = GAME_ASSET_MODEL,
        .place = 3,
        .size = {model.counts[0], model.counts[1]},
        .cells = {model.counts[2], model.counts[3]},
    };
    entry = add_record(c, entry, data);
    c->rows[c->count++] = (struct row){.entries = {entry, entry}, .name = path, .group = name};
}

static struct writer mip_record(struct writer levels, uint32_t side, bool srgb,
                                enum game_asset_encoding encoding) {
    uint32_t index = game_mip_class(side);
    if (index == UINT32_MAX || levels.size != game_mip_length(encoding, side))
        stop("Invalid Plant Life mip chain");
    struct writer data = {};
    raw(&data, "EXAR", 4);
    byte(&data, GAME_ASSET_MODEL_PICTURE);
    byte(&data, encoding == GAME_ASSET_RGBA8 ? 1 : 2);
    byte(&data, (uint8_t)index);
    byte(&data, srgb);
    u64(&data, encoding);
    raw(&data, levels.data, levels.size);
    free(levels.data);
    return data;
}

static uint32_t place(struct catalogue *c, uint32_t index, uint64_t key) {
    uint32_t n = c->used[index];
    for (uint32_t i = 0; i < n; ++i)
        if (c->layers[index][i] == key)
            return i;
    if (n >= POOL_LIMIT)
        stop("Plant Life model pictures exceed the target layer limit");
    c->layers[index][n] = key;
    ++c->used[index];
    return n;
}

static void add_picture(struct catalogue *c, const char *root, struct baked_picture p) {
    struct writer png = read_asset(root, p.path);
    uint32_t side;
    struct writer rgba = bake_rgba_chain(png, p.srgb, &side);
    free(png.data);
    struct writer astc = c->web ? (struct writer){} : bake_astc_chain(rgba, side, p.srgb);
    char *name;
    if (asprintf(&name, "%s#%s", p.path, p.srgb ? "colour" : "data") < 0)
        stop("Cannot allocate model picture name");
    uint32_t index = game_mip_class(side);
    struct game_asset_entry entry = {
        .handle = handle(name),
        .group = handle("model-pictures"),
        .kind = GAME_ASSET_MODEL_PICTURE,
        .place = 3,
        .sampling = 1,
        .border = p.srgb,
        .size = {side, side},
        .cells = {9 + index, 1},
    };
    entry = add_record(c, entry, mip_record(rgba, side, p.srgb, GAME_ASSET_RGBA8));
    entry.layer = place(c, index + (p.srgb ? 0 : 3), entry.digest);
    struct row *row = &c->rows[c->count++];
    row->name = name;
    row->entries[GAME_ASSET_RGBA8] = entry;
    if (c->web)
        return;
    entry.keepers = GAME_ASSET_ASTC4X4;
    row->entries[GAME_ASSET_ASTC4X4] = add_record(c, entry, mip_record(astc, side, p.srgb, GAME_ASSET_ASTC4X4));
}

static void write_catalogue(struct writer *out, const struct catalogue *c, uint8_t encoding) {
    if (c->count > (UINT32_MAX - 28) / 64)
        stop("Plant Life catalogue exceeds the wire limit");
    byte(out, encoding);
    u32(out, (uint32_t)(28 + 64 * c->count));
    raw(out, "EXAC", 4);
    u32(out, 2);
    u32(out, (uint32_t)c->count);
    u32(out, 0);
    u32(out, 1024);
    u64(out, 0);
    for (size_t i = 0; i < c->count; ++i) {
        const struct game_asset_entry *e = &c->rows[i].entries[encoding];
        u64(out, e->handle);
        u64(out, e->digest);
        u64(out, e->group);
        u32(out, e->bytes);
        byte(out, e->kind);
        byte(out, e->place);
        byte(out, e->sampling);
        byte(out, 0);
        byte(out, (uint8_t)e->border);
        byte(out, (uint8_t)e->keepers);
        byte(out, 0);
        byte(out, 0);
        u32(out, e->layer);
        u64(out, 0);
        u32(out, e->size[0]);
        u32(out, e->size[1]);
        u32(out, e->cells[0]);
        u32(out, e->cells[1]);
    }
}

static int name_order(const void *a, const void *b) {
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

static void path_line(struct writer *out, const char *prefix, const char *name) {
    char text[18];
    snprintf(text, sizeof text, "%016" PRIx64 " ", handle(name));
    if (*prefix)
        raw(out, prefix, strlen(prefix));
    raw(out, text, 17);
    raw(out, name, strlen(name));
    byte(out, '\n');
}

static void write_names(struct catalogue *c) {
    const char *groups[MODELS + 1];
    size_t n = 0;
    for (size_t i = 0; i < c->count; ++i) {
        const struct row *row = &c->rows[i];
        path_line(&c->web->names, "", row->name);
        if (row->group && strcmp(row->group, "start"))
            groups[n++] = row->group;
    }
    if (c->count > MODELS)
        groups[n++] = "model-pictures";
    qsort(groups, n, sizeof *groups, name_order);
    path_line(&c->web->names, "group ", "start");
    for (size_t i = 0; i < n; ++i)
        if (!i || strcmp(groups[i], groups[i - 1]))
            path_line(&c->web->names, "group ", groups[i]);
}

static struct writer encode(struct catalogue *c) {
    qsort(c->rows, c->count, sizeof *c->rows, handle_order);
    qsort(c->records, c->record_count, sizeof *c->records, digest_order);
    struct writer out = {};
    raw(&out, "EXASBND1", 8);
    byte(&out, c->web ? 1 : FAMILIES);
    write_catalogue(&out, c, GAME_ASSET_RGBA8);
    if (c->web)
        write_names(c);
    else
        write_catalogue(&out, c, GAME_ASSET_ASTC4X4);
    uint32_t count = 0;
    for (size_t i = 0; i < c->record_count; ++i) {
        const struct game_asset_record *r = &c->records[i];
        if (i && r->digest == r[-1].digest) {
            if (r->len != r[-1].len || memcmp(r->bytes, r[-1].bytes, r->len))
                stop("Two different asset records have the same digest");
        } else {
            ++count;
        }
    }
    u32(&out, count);
    for (size_t i = 0; i < c->record_count; ++i) {
        const struct game_asset_record *r = &c->records[i];
        if (!i || r->digest != r[-1].digest) {
            u64(&out, r->digest);
            u32(&out, (uint32_t)r->len);
            raw(&out, r->bytes, r->len);
        }
        free((void *)r->bytes);
    }
    free(c->records);
    for (size_t i = 0; i < c->count; ++i) {
        if (c->rows[i].entries[0].kind == GAME_ASSET_MODEL_PICTURE)
            free((void *)c->rows[i].name);
        free(c->rows[i].group);
    }
    free(c->rows);
    struct game_asset_family *checked;
    const char *why = game_select_assets(out.data, out.size, false, &checked);
    if (why)
        stop(why);
    if (c->web)
        c->web->family = checked;
    else
        game_assets_drop(checked);
    return out;
}

struct writer bake_plant_assets(const char *root, struct baked_web *web) {
    struct baked_model models[MODELS];
    size_t count = 0;
    for (size_t i = 0; i < MODELS; ++i) {
        const char *path = paths[i + 1];
        struct writer source = read_asset(root, path);
        models[i] = bake_glb(source, path);
        free(source.data);
        if (models[i].count > (UINT32_MAX - MODELS) / 2 - count)
            stop("Too many Plant Life picture references");
        count += models[i].count;
    }
    struct catalogue c = {
        .web = web,
        .rows = calloc(MODELS + count, sizeof *c.rows),
        .records = calloc(MODELS + 2 * count, sizeof *c.records),
    };
    struct baked_picture *pictures = calloc(count ? count : 1, sizeof *pictures);
    if (!pictures || !c.rows || !c.records)
        stop("Cannot allocate Plant Life catalogue");
    size_t next = 0;
    for (size_t i = 0; i < MODELS; ++i) {
        add_model(&c, root, paths[i + 1], models[i].record);
        for (size_t j = 0; j < models[i].count; ++j)
            pictures[next++] = models[i].pictures[j];
        free(models[i].pictures);
    }
    // Assign layers in (path, colour space) order, then sort the finished rows by handle.
    qsort(pictures, count, sizeof *pictures, picture_order);
    for (size_t i = 0; i < count; ++i)
        if (!i || picture_order(&pictures[i - 1], &pictures[i]))
            add_picture(&c, root, pictures[i]);
    for (size_t i = 0; i < count; ++i)
        free(pictures[i].path);
    free(pictures);
    return encode(&c);
}
