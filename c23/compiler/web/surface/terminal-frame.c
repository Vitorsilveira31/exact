// gpu/device/src/{types,wire}.rs, gpu/surface/src/gpu.rs and gpu/cells/src/lib.rs
#include "terminal-frame.h"
#include "terminal-atlas.h"
#include "terminal-runtime.h"

static const uint8_t shader[] = {
#embed "../../../../gpu/cells/src/cells.wgsl"
};

enum command {
    CREATE_BUFFER = 0, CREATE_TEXTURE = 1, CREATE_VIEW = 2, CREATE_SHADER = 4,
    CREATE_GROUP_LAYOUT = 5, CREATE_GROUP = 6, CREATE_LAYOUT = 7, CREATE_PIPELINE = 8,
    DESTROY = 9, WRITE_BUFFER = 10, WRITE_TEXTURE = 11, BEGIN_PASS = 12,
    SET_PIPELINE = 13, SET_GROUP = 14, SET_VERTICES = 15, DRAW = 19, END_PASS = 23,
    PRESENT = 25, COPY_TEXTURE = 30,
};

enum kind { BUFFER = 0, TEXTURE = 1, VIEW = 2, GROUP = 6 };
enum format { RGBA8 = 0, R8 = 5 };
enum pipeline { GROUND, GLYPH };
enum usage { COPY_SRC = 1, COPY_DST = 2, SAMPLED = 4, RENDER = 8, VERTEX = 8, UNIFORM = 16 };

struct texture {
    uint32_t handle, width, height;
};

struct terminal_frame_state {
    struct terminal_cache *cache;
    uint32_t issued, layouts[2], pipelines[2], groups[2];
    uint32_t uniform, vertices, size;
    struct surface_uniform written;
    struct texture atlas[2], target;

    uint8_t *payload;
    uint32_t room, payload_room, commands;
    bool failed;
};

void terminal_frame_drop(struct terminal_frame *f) {
    if (f->state) {
        terminal_cache_drop(f->state->cache);
        free(f->state->payload);
        free(f->state);
    }
    free(f->bytes);
    *f = (struct terminal_frame){};
}

void terminal_frame_device(struct terminal_frame *f, uint32_t generation) {
    terminal_frame_drop(f);
    f->generation = generation;
}

static bool reserve(uint8_t **bytes, uint32_t *room, uint32_t at, uint32_t length) {
    if (length > UINT32_MAX - at)
        return false;
    uint32_t end = at + length;
    if (end <= *room)
        return true;
    uint32_t next = *room ? *room : 1024;
    while (next < end && next <= UINT32_MAX / 2)
        next *= 2;
    if (next < end)
        next = end;
    uint8_t *grown = realloc(*bytes, next);
    if (!grown)
        return false;
    *bytes = grown;
    *room = next;
    return true;
}

static void append(struct terminal_frame *f, const void *data, uint32_t length) {
    if (f->state->failed || !length)
        return;
    if (!reserve(&f->bytes, &f->state->room, f->length, length)) {
        f->state->failed = true;
        return;
    }
    memcpy(f->bytes + f->length, data, length);
    f->length += length;
}

static void byte(struct terminal_frame *f, uint8_t value) {
    append(f, &value, sizeof value);
}

static void word(struct terminal_frame *f, uint32_t value) {
    append(f, &value, sizeof value);
}

static void wide(struct terminal_frame *f, uint64_t value) {
    append(f, &value, sizeof value);
}

static void command(struct terminal_frame *f, enum command tag) {
    word(f, tag);
    f->state->commands++;
    f->staging |= tag <= CREATE_PIPELINE;
}

// The device retires indices permanently, including when a texture changes size.
static uint32_t issue(struct terminal_frame_state *s) {
    if (s->issued == UINT32_MAX) {
        s->failed = true;
        return 0;
    }
    return s->issued++;
}

static void handle(struct terminal_frame *f, uint32_t index) {
    word(f, index);
    word(f, f->generation);
}

static void destroy(struct terminal_frame *f, enum kind kind, uint32_t index) {
    command(f, DESTROY);
    word(f, kind);
    handle(f, index);
}

// Offsets in commands are relative to the first byte after the arena's length.
static void range(struct terminal_frame *f, const void *data, uint32_t length) {
    struct terminal_frame_state *s = f->state;
    if (s->failed || !reserve(&s->payload, &s->payload_room, f->arena, length)) {
        s->failed = true;
        return;
    }
    word(f, f->arena);
    word(f, length);
    memcpy(s->payload + f->arena, data, length);
    f->arena += length;
}

static void pipeline(struct terminal_frame *f, enum pipeline p) {
    struct terminal_frame_state *s = f->state;
    uint32_t source = issue(s);
    uint32_t bindings = s->layouts[p] = issue(s);
    uint32_t layout = issue(s);
    s->pipelines[p] = issue(s);
    command(f, CREATE_SHADER);
    handle(f, source);
    range(f, shader, sizeof shader);
    word(f, 0);
    command(f, CREATE_GROUP_LAYOUT);
    handle(f, bindings);
    wide(f, p == GROUND ? 1 : 3);
    word(f, 0);
    word(f, 2); // VertexFragment
    word(f, 0); // uniform buffer
    if (p == GLYPH) {
        for (uint32_t i = 1; i <= 2; ++i) {
            word(f, i);
            word(f, 1); // Fragment
            word(f, 2); // sampled texture
        }
    }
    command(f, CREATE_LAYOUT);
    handle(f, layout);
    wide(f, 1);
    handle(f, bindings);
    command(f, CREATE_PIPELINE);
    handle(f, s->pipelines[p]);
    handle(f, layout);
    handle(f, source);
    const char *vertex = p == GROUND ? "ground" : "glyph";
    const char *fragment = p == GROUND ? "fill" : "print";
    range(f, vertex, strlen(vertex));
    byte(f, 1);
    range(f, fragment, strlen(fragment));
    wide(f, 1);
    wide(f, sizeof(struct surface_cell));
    word(f, 1); // instance step
    wide(f, 4);
    for (uint32_t i = 0; i < 4; ++i) {
        word(f, i == 0 || i == 3 ? 4 : 5); // Uint32 or Unorm8x4
        wide(f, 4 * i);
        word(f, i);
    }
    wide(f, 1);
    word(f, RGBA8);
    byte(f, 1);
    for (uint32_t i = 0; i < 2; ++i) {
        word(f, 1); // One
        word(f, 5); // OneMinusSrcAlpha
        word(f, 0); // Add
    }
    word(f, 15); // all channels
    byte(f, 0); // no depth
    word(f, 4); // triangle strip
    byte(f, 0); // no indices
    word(f, 1); // one sample
    word(f, 0); // no culling
    word(f, 0); // counterclockwise
}

static uint32_t buffer(struct terminal_frame *f, uint32_t size, enum usage usage) {
    uint32_t id = issue(f->state);
    command(f, CREATE_BUFFER);
    handle(f, id);
    wide(f, size);
    word(f, COPY_DST | usage);
    return id;
}

static void write_buffer(struct terminal_frame *f, uint32_t id, uint32_t offset, const void *data, uint32_t size) {
    command(f, WRITE_BUFFER);
    handle(f, id);
    wide(f, offset);
    range(f, data, size);
}

static void group(struct terminal_frame *f, enum pipeline p) {
    struct terminal_frame_state *s = f->state;
    s->groups[p] = issue(s);
    command(f, CREATE_GROUP);
    handle(f, s->groups[p]);
    handle(f, s->layouts[p]);
    wide(f, p == GROUND ? 1 : 3);
    word(f, 0);
    word(f, 0); // Buffer
    handle(f, s->uniform);
    wide(f, 0);
    wide(f, sizeof s->written);
    if (p == GLYPH) {
        for (uint32_t i = 0; i < 2; ++i) {
            word(f, i + 1);
            word(f, 1); // Texture
            handle(f, s->atlas[i].handle + 1);
        }
    }
}

static void drop_texture(struct terminal_frame *f, struct texture texture) {
    destroy(f, VIEW, texture.handle + 1);
    destroy(f, TEXTURE, texture.handle);
}

static struct texture texture(struct terminal_frame *f, uint32_t width, uint32_t height,
                              enum format format, uint32_t usage) {
    uint32_t id = issue(f->state);
    command(f, CREATE_TEXTURE);
    handle(f, id);
    word(f, width);
    word(f, height);
    word(f, format);
    word(f, usage);
    word(f, 1);
    word(f, 0);
    command(f, CREATE_VIEW);
    handle(f, issue(f->state));
    handle(f, id);
    return (struct texture){id, width, height};
}

struct upload {
    struct terminal_frame *frame;
    struct texture texture;
};

static bool write_slot(void *context, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
                       uint32_t pitch, const uint8_t *pixels) {
    const struct upload *u = context;
    struct terminal_frame *f = u->frame;
    if (!height || pitch > UINT32_MAX / height || width > u->texture.width || x > u->texture.width - width
        || height > u->texture.height || y > u->texture.height - height)
        return false;
    command(f, WRITE_TEXTURE);
    handle(f, u->texture.handle);
    word(f, x);
    word(f, y);
    word(f, width);
    word(f, height);
    range(f, pixels, pitch * height);
    word(f, pitch);
    word(f, 0);
    return !f->state->failed;
}

static bool upload_atlas(struct terminal_frame *f, const struct terminal_atlas *page, uint32_t index) {
    struct terminal_frame_state *s = f->state;
    struct texture old = s->atlas[index];
    if (old.width != page->width || old.height != page->height) {
        if (s->groups[GLYPH]) {
            destroy(f, GROUP, s->groups[GLYPH]);
            s->groups[GLYPH] = 0;
        }
        s->atlas[index] = texture(f, page->width, page->height, index ? RGBA8 : R8, SAMPLED | COPY_DST | COPY_SRC);
        // On growth old slots keep their coordinates, so only the new glyphs need uploads.
        if (old.width > 1 && page->width >= old.width && page->height >= old.height) {
            command(f, COPY_TEXTURE);
            handle(f, old.handle);
            word(f, 0);
            word(f, 0);
            word(f, old.width);
            word(f, old.height);
            handle(f, s->atlas[index].handle);
            word(f, 0);
            word(f, 0);
        }
        if (old.width)
            drop_texture(f, old);
    }
    struct upload u = {f, s->atlas[index]};
    return terminal_atlas_each(page, &u, write_slot);
}

static bool upload_grid(struct terminal_frame *f, const struct surface_terminal_frame *grid) {
    if (!grid || !grid->rows || !grid->columns || grid->columns > UINT32_MAX / sizeof(struct surface_cell) / grid->rows)
        return false;
    struct terminal_frame_state *s = f->state;
    struct terminal_grid packed = {};
    if (!terminal_grid_prepare(&s->cache, grid, &packed))
        return false;
    bool first = !s->issued;
    if (first) {
        pipeline(f, GROUND);
        pipeline(f, GLYPH);
        s->uniform = buffer(f, sizeof s->written, UNIFORM);
        group(f, GROUND);
    }
    uint32_t stride = grid->columns * sizeof(struct surface_cell);
    uint32_t size = stride * grid->rows;
    bool resize = s->size != size;
    if (resize) {
        if (s->size)
            destroy(f, BUFFER, s->vertices);
        s->vertices = buffer(f, size, VERTEX);
        s->size = size;
    }
    if (!upload_atlas(f, &packed.alpha, 0) || !upload_atlas(f, &packed.color, 1))
        return false;
    for (uint32_t row = 0; row < grid->rows; ++row) {
        if (resize || packed.changed[row])
            write_buffer(f, s->vertices, row * stride, packed.cells + row * grid->columns, stride);
    }
    if (first || memcmp(&s->written, &grid->uniform, sizeof s->written)) {
        s->written = grid->uniform;
        write_buffer(f, s->uniform, 0, &s->written, sizeof s->written);
    }
    if (!s->groups[GLYPH])
        group(f, GLYPH);
    return !s->failed;
}

static void paint(struct terminal_frame *f, uint32_t width, uint32_t height) {
    struct terminal_frame_state *s = f->state;
    if (width != s->target.width || height != s->target.height) {
        if (s->target.width)
            drop_texture(f, s->target);
        s->target = texture(f, width, height, RGBA8, RENDER | COPY_SRC);
    }
    command(f, BEGIN_PASS);
    wide(f, 1);
    handle(f, s->target.handle + 1);
    byte(f, 0); // no resolve
    word(f, 1); // clear
    static const float ground[] = {0.05f, 0.05f, 0.07f, 1.0f};
    append(f, ground, sizeof ground);
    word(f, 0); // store
    byte(f, 0); // no depth
    wide(f, 2);
    handle(f, s->atlas[0].handle);
    handle(f, s->atlas[1].handle);
    word(f, 0); // pass number
    for (uint32_t p = GROUND; p <= GLYPH; ++p) {
        command(f, SET_PIPELINE);
        handle(f, s->pipelines[p]);
        command(f, SET_GROUP);
        word(f, 0);
        handle(f, s->groups[p]);
        command(f, SET_VERTICES);
        word(f, 0);
        handle(f, s->vertices);
        wide(f, 0);
        wide(f, s->size);
        command(f, DRAW);
        word(f, 0);
        word(f, 4);
        word(f, 0);
        word(f, s->size / sizeof(struct surface_cell));
    }
    command(f, END_PASS);
}

static bool finish(struct terminal_frame *f) {
    struct terminal_frame_state *s = f->state;
    wide(f, f->arena);
    if (s->failed)
        return false;
    memcpy(f->bytes + 8, &s->commands, sizeof s->commands);
    // A live EGPU v5 frame checks the commands and lengths only.
    uint64_t checksum = UINT64_C(0xcbf29ce484222325);
    for (uint32_t i = 0; i < f->length; ++i)
        checksum = (checksum ^ f->bytes[i]) * UINT64_C(0x100000001b3);
    append(f, s->payload, f->arena);
    wide(f, checksum);
    return !s->failed;
}

bool terminal_frame_encode(struct terminal_frame *f, const struct surface_terminal_frame *grid,
                           uint32_t width, uint32_t height, bool draw, bool present, bool present_only) {
    f->length = f->arena = 0;
    f->staging = false;
    if (!f->state)
        f->state = calloc(1, sizeof *f->state);
    struct terminal_frame_state *s = f->state;
    if (!s || s->failed)
        return false;
    s->commands = 0;
    word(f, 0x55504745); // EGPU
    word(f, 0x80000005);
    wide(f, 0);
    if (!present_only) {
        f->pictured = false;
        if (draw) {
            if (!width || !height || !upload_grid(f, grid)) {
                s->failed = true;
                return false;
            }
            paint(f, width, height);
            f->pictured = true;
        }
    }
    if (present && f->pictured) {
        command(f, PRESENT);
        word(f, 0); // surface
        word(f, 0); // worker canvas
        handle(f, s->target.handle);
    }
    return finish(f);
}
