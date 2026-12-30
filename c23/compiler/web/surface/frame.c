// The worker gives gpu/ring a live EGPU frame. Its byte ranges address the arena after the commands.
#include "frame.h"

static const uint8_t shader[] = {
#embed "../../../../apps/surface-meter/src/bar.wgsl"
};
static_assert(sizeof shader + 1024 < sizeof(((struct meter_frame *)0)->bytes));

enum command {
    CREATE_BUFFER = 0, CREATE_TEXTURE = 1, CREATE_VIEW = 2, CREATE_SHADER = 4,
    CREATE_LAYOUT = 7, CREATE_PIPELINE = 8, DESTROY = 9, WRITE = 10, BEGIN_PASS = 12,
    SET_PIPELINE = 13, SET_VERTICES = 15, DRAW = 19, END_PASS = 23, PRESENT = 25,
};

enum handle_index { SHADER, LAYOUT, PIPELINE, VERTICES, FIRST_TEXTURE };

static void byte(struct meter_frame *f, uint8_t value) {
    f->bytes[f->length++] = value;
}

static void word(struct meter_frame *f, uint32_t value) {
    __builtin_memcpy(f->bytes + f->length, &value, sizeof value);
    f->length += sizeof value;
}

static void wide(struct meter_frame *f, uint64_t value) {
    __builtin_memcpy(f->bytes + f->length, &value, sizeof value);
    f->length += sizeof value;
}

static void command(struct meter_frame *f, enum command tag) {
    word(f, tag);
    f->commands++;
}

static void handle(struct meter_frame *f, uint32_t index) {
    word(f, index);
    word(f, f->generation);
}

static void range(struct meter_frame *f, uint32_t bytes) {
    word(f, f->arena);
    word(f, bytes);
    f->arena += bytes;
}

static void pipeline(struct meter_frame *f) {
    f->made = f->staging = true;
    command(f, CREATE_SHADER);
    handle(f, SHADER);
    range(f, sizeof shader);
    word(f, 0); // capabilities
    command(f, CREATE_LAYOUT);
    handle(f, LAYOUT);
    wide(f, 0); // bind groups
    command(f, CREATE_PIPELINE);
    handle(f, PIPELINE);
    handle(f, LAYOUT);
    handle(f, SHADER);
    range(f, sizeof "corner" - 1);
    byte(f, 1);
    range(f, sizeof "fill" - 1);
    wide(f, 1); // one per-instance buffer
    wide(f, sizeof(struct surface_bar));
    word(f, 1);
    wide(f, 2);
    word(f, 3); // Float32x4
    wide(f, 0);
    word(f, 0);
    word(f, 5); // Unorm8x4
    wide(f, 16);
    word(f, 1);
    wide(f, 1); // one Rgba8Unorm target
    word(f, 0);
    byte(f, 1);
    for (uint32_t i = 0; i < 2; i++) {
        word(f, 1); // One
        word(f, 5); // OneMinusSrcAlpha
        word(f, 0); // Add
    }
    word(f, 15); // all channels
    byte(f, 0); // no depth
    word(f, 4); // triangle strip
    byte(f, 0); // no indices
    word(f, 1); // samples
    word(f, 0); // no culling
    word(f, 0); // counterclockwise
    command(f, CREATE_BUFFER);
    handle(f, VERTICES);
    wide(f, sizeof(struct surface_bar));
    word(f, 8 | 2); // VERTEX | COPY_DST
}

static void target(struct meter_frame *f, uint32_t width, uint32_t height) {
    if (f->texture && f->width == width && f->height == height)
        return;
    if (f->texture) {
        command(f, DESTROY);
        word(f, 2);
        handle(f, f->texture + 1);
        command(f, DESTROY);
        word(f, 1);
        handle(f, f->texture);
        f->texture += 2;
    } else {
        f->texture = FIRST_TEXTURE;
    }
    f->staging = true;
    f->width = width;
    f->height = height;
    command(f, CREATE_TEXTURE);
    handle(f, f->texture);
    word(f, width);
    word(f, height);
    word(f, 0); // Rgba8Unorm
    word(f, 8 | 1); // RENDER_ATTACHMENT | COPY_SRC
    word(f, 1); // samples
    word(f, 0); // layers
    command(f, CREATE_VIEW);
    handle(f, f->texture + 1);
    handle(f, f->texture);
}

static void draw_bar(struct meter_frame *f, uint32_t width, uint32_t height) {
    command(f, WRITE);
    handle(f, VERTICES);
    wide(f, 0);
    range(f, sizeof(struct surface_bar));
    target(f, width, height);
    command(f, BEGIN_PASS);
    wide(f, 1);
    handle(f, f->texture + 1);
    byte(f, 0); // no resolve
    word(f, 1); // clear
    word(f, 0x3f4ccccd); // 0.8
    word(f, 0x3f4ccccd);
    word(f, 0x3f4ccccd);
    word(f, 0x3f800000);
    word(f, 0); // store
    byte(f, 0); // no depth
    wide(f, 0); // no reads
    word(f, 0); // pass number
    command(f, SET_PIPELINE);
    handle(f, PIPELINE);
    command(f, SET_VERTICES);
    word(f, 0);
    handle(f, VERTICES);
    wide(f, 0);
    wide(f, sizeof(struct surface_bar));
    command(f, DRAW);
    word(f, 0);
    word(f, 4);
    word(f, 0);
    word(f, 1);
    command(f, END_PASS);
}

static void append(struct meter_frame *f, const void *data, uint32_t bytes) {
    const uint8_t *src = data;
    for (uint32_t i = 0; i < bytes; i++)
        byte(f, src[i]);
}

void meter_frame_encode(struct meter_frame *f, const struct surface_meter *meter,
                        uint32_t width, uint32_t height, bool draw, bool present, bool present_only) {
    f->length = f->commands = f->arena = 0;
    f->staging = false;
    word(f, 0x55504745); // EGPU
    word(f, 0x80000005); // live handoff, version 5
    wide(f, 0);
    if (!present_only)
        f->pictured = draw;
    bool declare = draw && !f->made;
    if (declare)
        pipeline(f);
    if (draw)
        draw_bar(f, width, height);
    if (present && f->pictured) {
        command(f, PRESENT);
        word(f, 0); // Surface
        word(f, 0); // worker canvas
        handle(f, f->texture);
    }
    __builtin_memcpy(f->bytes + 8, &f->commands, sizeof f->commands);
    wide(f, f->arena);
    uint64_t checksum = 0xcbf29ce484222325;
    for (uint32_t i = 0; i < f->length; i++)
        checksum = (checksum ^ f->bytes[i]) * 0x100000001b3;
    if (declare) {
        append(f, shader, sizeof shader);
        append(f, "cornerfill", sizeof "cornerfill" - 1);
    }
    if (draw) {
        struct surface_bar bar = surface_meter_bar(meter);
        append(f, &bar, sizeof bar);
    }
    wide(f, checksum);
}
