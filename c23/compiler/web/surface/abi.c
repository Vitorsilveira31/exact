#include <stddef.h>
// gpu/surface/web/src/{session,exports}.rs. Each worker owns one WebAssembly instance.
#include "frame.h"
#define EXPORT(name) __attribute__((export_name(#name)))

enum phase { DOWN, MOVE, UP, CANCEL, HOVER, LEAVE };
struct pinch_step {
    uint32_t phase;
    float scale;
};

struct session {
    struct meter_frame frame;
    struct surface_meter meter;
    uint32_t width, height;
    float scale;
    bool focused, hidden, dirty, pinching, hover;
    bool contact[256];
    struct pinch_step steps[6];
    uint32_t count, taps;
    bool wheel, hovering;
    uint8_t hover_contact;

    uint8_t *input;
    uint32_t capacity, length;
    bool accepted, argued, fresh, failed;
    uint64_t level;
    char description[64], record[32];
    uint32_t described, recorded;
    const char *text;
    uint32_t text_len;
};

enum { PAGE = 65536 };
static_assert(sizeof(struct session) < PAGE);

EXPORT(session_new) struct session *session_new(uint32_t generation, uint64_t row) {
    if (row != 0)
        return nullptr;
    size_t at = __builtin_wasm_memory_grow(0, 1);
    if (at == (size_t)-1)
        return nullptr;
    struct session *s = (struct session *)(at * PAGE);
    s->input = (uint8_t *)(s + 1);
    s->capacity = PAGE - sizeof *s;
    s->frame.generation = generation;
    return s;
}

EXPORT(open) void session_open(struct session *s) {
    s->meter = surface_meter_new();
    s->focused = s->dirty = true;
    s->scale = 1;
    s->recorded = sizeof "{\"zoom\":1}" - 1;
    __builtin_memcpy(s->record, "{\"zoom\":1}", sizeof "{\"zoom\":1}");
}

EXPORT(device) void device(struct session *s, uint32_t generation) {
    s->frame.generation = generation;
    s->frame.texture = 0;
    s->frame.made = s->frame.pictured = false;
    s->dirty = true;
}

EXPORT(put) uint8_t *put(struct session *s, uint32_t length) {
    if (length > s->capacity) {
        uint32_t pages = 1 + (length - s->capacity - 1) / PAGE;
        if (__builtin_wasm_memory_grow(0, pages) == (size_t)-1)
            __builtin_trap();
        s->capacity += pages * PAGE;
    }
    s->length = length;
    return s->input;
}

EXPORT(args) void args(struct session *s) {
    // The declared signature fixes the name, type and length of this one argument.
    static const uint8_t prefix[] = "\5\0\0\0level\6\0\0\0number\10\0\0\0";
    s->accepted = s->length == sizeof prefix - 1 + sizeof(double);
    for (uint32_t i = 0; s->accepted && i < sizeof prefix - 1; ++i)
        s->accepted = prefix[i] == s->input[i];
    if (!s->accepted) {
        s->fresh = true;
        return;
    }
    uint64_t bits;
    __builtin_memcpy(&bits, s->input + sizeof prefix - 1, sizeof bits);
    s->fresh |= !s->argued || bits != s->level;
    s->level = bits;
}

EXPORT(resize) void resize(struct session *s, uint32_t width, uint32_t height, float scale) {
    s->dirty |= s->width != width || s->height != height || s->scale != scale;
    s->width = width;
    s->height = height;
    s->scale = scale;
}

static void zoom(struct session *s, uint32_t phase, float scale) {
    if (s->hidden || (phase == DOWN) == s->pinching)
        return;
    s->pinching = phase == DOWN || phase == MOVE;
    surface_meter_pinch(&s->meter, scale);
    s->recorded = surface_meter_record(&s->meter, s->record);
    s->dirty = true;
}

static void passed(struct session *s) {
    if (s->fresh) {
        s->fresh = false;
        if (!s->accepted)
            s->failed = true;
        else {
            double level;
            __builtin_memcpy(&level, &s->level, sizeof level);
            s->meter.level = (float)level;
            s->described = surface_meter_description(&s->meter, s->description);
            s->dirty = s->argued = true;
        }
    }
    if (!s->hidden) {
        if (s->hovering && !s->contact[s->hover_contact])
            s->hover = s->dirty = true;
        s->dirty |= s->wheel;
    }
    s->hovering = s->wheel = false;
    for (uint32_t i = 0; i < s->count; i++)
        zoom(s, s->steps[i].phase, s->steps[i].scale);
    s->count = 0;
}

static void release(struct session *s) {
    for (uint32_t i = 0; i < 256; ++i)
        s->contact[i] = false;
}

EXPORT(hide) void hide(struct session *s, uint32_t hidden) {
    if (hidden) {
        release(s);
        zoom(s, CANCEL, 1);
        s->hover = false;
    }
    s->hidden = hidden != 0;
    s->dirty = true;
}

EXPORT(focus) void focus(struct session *s, uint32_t focused) {
    passed(s);
    if (s->focused != (focused != 0)) {
        release(s);
        s->focused = focused != 0;
        s->dirty = true;
    }
}

EXPORT(message) void message(struct session *s) {
    passed(s);
    s->dirty = true;
}

EXPORT(key) void key(struct session *s, uint32_t down) {
    passed(s);
    if (!down || (!s->hidden && s->focused))
        s->dirty = true;
}

EXPORT(pointer) void pointer(struct session *s, uint32_t phase, uint32_t contact, uint32_t, uint32_t, float, float) {
    uint8_t index = (uint8_t)contact;
    if (phase == HOVER) {
        s->hover_contact = index;
        s->hovering = true;
        return;
    }
    passed(s);
    if (phase == DOWN && !s->contact[index] && s->focused && !s->hidden) {
        s->contact[index] = true;
        if (s->taps < 64)
            s->taps++;
    } else if ((phase == MOVE || phase == UP || phase == CANCEL) && s->contact[index]) {
        s->contact[index] = phase == MOVE;
    } else if (phase == LEAVE && s->hover) {
        s->hover = false;
    } else {
        return;
    }
    s->dirty = true;
}

EXPORT(wheel) void wheel(struct session *s, uint32_t, float, float, float, float) {
    s->wheel = true;
}

EXPORT(pinch) void pinch(struct session *s, uint32_t phase, float, float, float scale) {
    // Coalesce equal phases. After two gestures, an unheard end joins the next start.
    if (s->count == 6 && phase == DOWN && (s->steps[5].phase == UP || s->steps[5].phase == CANCEL)) {
        scale *= s->steps[--s->count].scale;
        phase = MOVE;
    }
    if (s->count && s->steps[s->count - 1].phase == phase)
        s->steps[s->count - 1].scale *= scale;
    else if (s->count < 6)
        s->steps[s->count++] = (struct pinch_step){phase, scale};
}

EXPORT(clock) void tick(struct session *, double) {}

EXPORT(due) double due(const struct session *s, uint32_t lost) {
    if (s->failed)
        return 0;
    bool visible = s->width && s->height && !s->hidden;
    bool pending = s->fresh || s->wheel || s->hovering || s->count;
    return visible && (lost || pending || (s->argued && s->dirty)) ? 0 : -1;
}

EXPORT(frame) uint32_t frame(struct session *s, uint32_t what, float) {
    bool draw = false;
    if (what != 2) {
        passed(s);
        if (s->failed) {
            static const char why[] = "The canvas passes no number named level. Declare it in ARGS.";
            s->text = why;
            s->text_len = sizeof why - 1;
            return 1;
        }
        draw = s->dirty && s->argued && s->width && s->height && !s->hidden;
        if (draw)
            s->dirty = false;
    }
    meter_frame_encode(&s->frame, &s->meter, s->width, s->height, draw, what != 1, what == 2);
    return 0;
}

EXPORT(pictured) uint32_t pictured(const struct session *s) { return s->frame.pictured; }
EXPORT(output) const uint8_t *output(const struct session *s) { return s->frame.bytes; }
EXPORT(output_len) uint32_t output_len(const struct session *s) { return s->frame.length; }
EXPORT(output_arena_len) uint32_t output_arena_len(const struct session *s) { return s->frame.arena; }
EXPORT(output_staged) uint32_t output_staged(const struct session *s) { return s->frame.staging; }

EXPORT(take) uint32_t take(struct session *s) {
    if (s->recorded) {
        s->text = s->record;
        s->text_len = s->recorded;
        s->recorded = 0;
        return 2;
    }
    if (s->described) {
        s->text = s->description;
        s->text_len = s->described;
        s->described = 0;
        return 3;
    }
    if (s->taps) {
        s->text = "tap";
        s->text_len = 3;
        --s->taps;
        return 1;
    }
    return 0;
}

EXPORT(text) const char *text(const struct session *s) { return s->text; }
EXPORT(text_len) uint32_t text_len(const struct session *s) { return s->text_len; }
