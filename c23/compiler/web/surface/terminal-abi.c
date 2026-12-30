// gpu/surface/web/src/{exports,session}.rs and gpu/surface/src/{runner,link,steps}.rs
#include "terminal-atlas.h"
#include "terminal-frame.h"
#include "terminal-runtime.h"

#define EXPORT(name) __attribute__((export_name(#name)))
__attribute__((import_module("exact_surface"), import_name("wake"))) void worker_wake(void);
__attribute__((import_module("exact_surface"), import_name("panicked")))
void worker_panicked(const char *text, size_t length);

enum phase { DOWN, MOVE, UP, CANCEL, HOVER, LEAVE };
enum { MAX_MESSAGES = 64, MAX_MESSAGE_BYTES = 65536, MAX_PINCH_STEPS = 6 };
struct bytes {
    char *at;
    size_t length, capacity;
};
struct field {
    const char *at;
    size_t length;
};
struct key_code {
    struct key_code *next;
    size_t length;
    char code[];
};
struct pinch_step {
    uint32_t phase;
    float scale;
};

// All storage belongs to this worker instance. Terminating the worker releases it.
struct session {
    struct surface_terminal *terminal;
    struct terminal_frame frame;
    struct bytes input, arguments;
    struct field answer;
    const char *failure;
    bool argued, fresh, focused, hidden, dirty;
    uint32_t width, height;
    float scale;
    float measured, metrics[3];
    uint64_t now, start, next_source, next_grid;
    bool started, next_frame, source_changed;

    struct key_code *keys;
    bool contact[256];
    float finger;
    bool hover, hovering, wheel, pinching;
    uint8_t hover_contact;
    float hover_y, scroll;
    struct pinch_step pinches[MAX_PINCH_STEPS];
    uint32_t steps;

    struct bytes messages[MAX_MESSAGES];
    size_t first, count, total;
};

static bool reserve(struct bytes *buffer, size_t length) {
    if (length > buffer->capacity) {
        char *at = realloc(buffer->at, length);
        if (!at)
            return false;
        buffer->at = at;
        buffer->capacity = length;
    }
    buffer->length = length;
    return true;
}

static void wake(void *owner) {
    struct session *s = owner;
    s->dirty = true;
    worker_wake();
}

static void send_message(void *owner, const char *text, size_t length) {
    struct session *s = owner;
    if (s->count == MAX_MESSAGES || length > MAX_MESSAGE_BYTES - s->total)
        return;
    struct bytes *entry = &s->messages[(s->first + s->count) % MAX_MESSAGES];
    if (!reserve(entry, length))
        return;
    if (length)
        memcpy(entry->at, text, length);
    s->total += length;
    s->count++;
    worker_wake();
}

EXPORT(session_new) struct session *session_new(uint32_t generation, uint64_t row) {
    if (row)
        return nullptr;
    struct session *s = calloc(1, sizeof *s);
    if (s)
        terminal_frame_device(&s->frame, generation);
    return s;
}

EXPORT(open) void session_open(struct session *s) {
    s->terminal = surface_terminal_new(s, wake, send_message);
    if (!s->terminal)
        s->failure = "The terminal could not open its grid.";
    s->scale = 1;
    s->focused = true;
    s->dirty = true;
}

EXPORT(device) void session_device(struct session *s, uint32_t generation) {
    terminal_frame_device(&s->frame, generation);
    s->dirty = true;
}

EXPORT(put) char *session_put(struct session *s, size_t length) {
    if (!reserve(&s->input, length)) {
        static const char why[] = "The terminal cannot allocate its input buffer.";
        worker_panicked(why, sizeof why - 1);
        __builtin_trap();
    }
    return s->input.at;
}

EXPORT(args) void session_args(struct session *s) {
    if ((s->fresh || s->argued) && s->input.length == s->arguments.length
        && (!s->input.length || !memcmp(s->input.at, s->arguments.at, s->input.length)))
        return;
    struct bytes old = s->arguments;
    s->arguments = s->input;
    s->input = old;
    s->fresh = true;
}

static bool next_field(struct field *rest, struct field *out) {
    if (rest->length < sizeof(uint32_t))
        return false;
    uint32_t size;
    memcpy(&size, rest->at, sizeof size);
    if (size > rest->length - sizeof size)
        return false;
    *out = (struct field){rest->at + sizeof size, size};
    rest->at += sizeof size + size;
    rest->length -= sizeof size + size;
    return true;
}

static bool matches(struct field field, const char *literal) {
    return field.length == strlen(literal) && !memcmp(field.at, literal, field.length);
}

static const char *apply_arguments(struct session *s) {
    struct field rest = {s->arguments.at, s->arguments.length};
    struct field key, kind, value, name = {}, work = {};
    while (next_field(&rest, &key) && next_field(&rest, &kind) && next_field(&rest, &value)) {
        bool named = matches(key, "name");
        if (!named && !matches(key, "work"))
            return "surface terminal takes name and work, each by its name.";
        if (kind.length && !matches(kind, "string"))
            return named ? "surface terminal takes name as a string." : "surface terminal takes work as a string.";
        struct field *slot = named ? &name : &work;
        if (slot->at)
            return named ? "surface terminal takes name once." : "surface terminal takes work once.";
        *slot = value;
    }
    if (!name.at)
        return "surface terminal takes name and work. Pass name.";
    if (!work.at)
        return "surface terminal takes name and work. Pass work.";
    if (!surface_terminal_args(s->terminal, name.at, name.length, work.at, work.length))
        return "The terminal refused its arguments.";
    // Events can supply new arguments after a long rest. The next frame has the current clock.
    s->next_source = 0;
    s->source_changed = true;
    s->dirty = s->argued = true;
    return nullptr;
}

EXPORT(resize) void session_resize(struct session *s, uint32_t width, uint32_t height, float scale) {
    s->dirty |= s->width != width || s->height != height || s->scale != scale;
    s->width = width;
    s->height = height;
    s->scale = scale;
}

static void zoom(struct session *s, uint32_t phase, float scale) {
    if (s->hidden || (phase == DOWN) == s->pinching)
        return;
    s->pinching = phase == DOWN || phase == MOVE;
    surface_terminal_pinch(s->terminal, scale);
    s->dirty = true;
}

static void passed(struct session *s) {
    if (s->failure)
        return;
    if (s->fresh) {
        s->fresh = false;
        s->failure = apply_arguments(s);
    }
    if (!s->hidden) {
        if (s->hovering && !s->contact[s->hover_contact]) {
            surface_terminal_pointer(s->terminal, s->hover_contact, HOVER, s->hover_y);
            s->hover = s->dirty = true;
        }
        if (s->wheel) {
            surface_terminal_scroll(s->terminal, s->scroll);
            s->dirty = true;
        }
    }
    s->hovering = s->wheel = false;
    s->scroll = 0;
    for (uint32_t i = 0; i < s->steps; i++)
        zoom(s, s->pinches[i].phase, s->pinches[i].scale);
    s->steps = 0;
}

static void session_release(struct session *s) {
    if (s->contact[0])
        surface_terminal_pointer(s->terminal, 0, CANCEL, s->finger);
    memset(s->contact, 0, sizeof s->contact);
    while (s->keys) {
        struct key_code *key = s->keys;
        s->keys = key->next;
        free(key);
    }
}

EXPORT(hide) void session_hide(struct session *s, uint32_t hidden) {
    if (hidden) {
        session_release(s);
        zoom(s, CANCEL, 1);
        s->hover = false;
    }
    s->hidden = hidden != 0;
    s->dirty = true;
}

EXPORT(focus) void session_focus(struct session *s, uint32_t focused) {
    passed(s);
    if (s->focused != (focused != 0)) {
        session_release(s);
        s->focused = focused != 0;
        s->dirty = true;
    }
}

EXPORT(message) void session_message(struct session *s) {
    passed(s);
    if (!s->failure && matches((struct field){s->input.at, s->input.length}, "newest"))
        surface_terminal_newest(s->terminal);
    s->dirty = true;
}

EXPORT(key) void session_key(struct session *s, uint32_t down) {
    passed(s);
    if (down && (s->hidden || !s->focused))
        return;
    size_t length = s->input.length;
    struct key_code **slot = &s->keys;
    while (*slot && ((*slot)->length != length || (length && memcmp((*slot)->code, s->input.at, length))))
        slot = &(*slot)->next;
    if (!down) {
        if (!*slot)
            return;
        struct key_code *key = *slot;
        *slot = key->next;
        free(key);
    } else if (!*slot) {
        struct key_code *key = malloc(sizeof *key + length);
        if (!key)
            return;
        key->length = length;
        key->next = nullptr;
        if (length)
            memcpy(key->code, s->input.at, length);
        *slot = key;
    }
    s->dirty = true;
}

EXPORT(pointer) void session_pointer(struct session *s, uint32_t phase, uint32_t contact,
                                     uint32_t, uint32_t, float, float y) {
    uint8_t id = (uint8_t)contact;
    if (phase == HOVER) {
        s->hovering = true;
        s->hover_contact = id;
        s->hover_y = y;
        return;
    }
    passed(s);
    if (s->failure)
        return;
    if (phase == DOWN && !s->contact[id] && !s->hidden && s->focused)
        s->contact[id] = true;
    else if ((phase == MOVE || phase == UP || phase == CANCEL) && s->contact[id])
        s->contact[id] = phase == MOVE;
    else if (phase == LEAVE && s->hover)
        s->hover = false;
    else
        return;
    if (id == 0)
        s->finger = y;
    surface_terminal_pointer(s->terminal, id, phase, y);
    s->dirty = true;
}

EXPORT(wheel) void session_wheel(struct session *s, uint32_t, float, float, float, float down) {
    s->wheel = true;
    s->scroll += down;
}

EXPORT(pinch) void session_pinch(struct session *s, uint32_t phase, float, float, float scale) {
    // A new start can join an unheard end once two full gestures are waiting.
    if (s->steps == MAX_PINCH_STEPS && phase == DOWN) {
        uint32_t end = s->pinches[s->steps - 1].phase;
        if (end == UP || end == CANCEL) {
            scale *= s->pinches[--s->steps].scale;
            phase = MOVE;
        }
    }
    if (s->steps && s->pinches[s->steps - 1].phase == phase)
        s->pinches[s->steps - 1].scale *= scale;
    else if (s->steps < MAX_PINCH_STEPS)
        s->pinches[s->steps++] = (struct pinch_step){phase, scale};
}

EXPORT(clock) void session_clock(struct session *s, double milliseconds) {
    s->now = milliseconds > 0 && milliseconds < 0x1p64 / 1000000.0
                 ? (uint64_t)(milliseconds * 1000000.0 + 0.5) : 0;
    if (s->terminal && s->next_source && s->now >= s->next_source)
        s->next_source = surface_terminal_tick(s->terminal, s->now);
}

EXPORT(due) double session_due(const struct session *s, uint32_t lost) {
    if (s->failure)
        return 0;
    if (!s->width || !s->height || s->hidden || !s->terminal)
        return -1;
    if (lost || s->fresh || s->hovering || s->wheel || s->steps || s->next_frame || (s->argued && s->dirty))
        return 0;
    uint64_t due = s->next_source;
    if (s->next_grid && (!due || s->next_grid < due))
        due = s->next_grid;
    return due ? (double)due / 1000000.0 : -1;
}

static const char *draw_grid(struct session *s, struct surface_terminal_frame *grid) {
    float size = surface_terminal_size(s->terminal, s->scale);
    if (!s->started || s->measured != size) {
        if (!terminal_metrics(size, s->metrics))
            return "The terminal font could not be measured.";
        s->measured = size;
    }
    if (!s->started) {
        s->started = true;
        s->start = s->now;
    }
    uint64_t elapsed = s->now > s->start ? s->now - s->start : 0;
    // The browser worker never registers a service for reading individual rows.
    if (!surface_terminal_draw(s->terminal, s->width, s->height, s->scale, elapsed,
                               s->metrics[0], s->metrics[1], s->metrics[2], false, grid))
        return "The terminal grid cannot fit the canvas.";
    s->next_grid = grid->due_ns ? s->start + grid->due_ns : 0;
    s->next_frame = grid->next_frame;
    return nullptr;
}

EXPORT(frame) uint32_t session_frame(struct session *s, uint32_t what, float) {
    bool draw = false;
    struct surface_terminal_frame grid = {};
    if (what != 2) {
        passed(s);
        if (!s->failure && s->source_changed) {
            s->source_changed = false;
            s->next_source = surface_terminal_tick(s->terminal, s->now);
        }
        if (!s->failure && s->argued && !s->hidden && s->width && s->height
            && (s->dirty || s->next_frame || (s->next_grid && s->now >= s->next_grid))) {
            s->dirty = false;
            s->failure = draw_grid(s, &grid);
            draw = true;
        }
    }
    if (!s->failure && !terminal_frame_encode(&s->frame, &grid, s->width, s->height, draw, what != 1, what == 2))
        s->failure = "The terminal could not encode the GPU frame.";
    if (s->failure) {
        s->answer = (struct field){s->failure, strlen(s->failure)};
        return 1;
    }
    return 0;
}

EXPORT(pictured) uint32_t session_pictured(const struct session *s) { return s->frame.pictured; }
EXPORT(output) const uint8_t *session_output(const struct session *s) { return s->frame.bytes; }
EXPORT(output_len) uint32_t session_output_len(const struct session *s) { return s->frame.length; }
EXPORT(output_arena_len) uint32_t session_output_arena_len(const struct session *s) { return s->frame.arena; }
EXPORT(output_staged) uint32_t session_output_staged(const struct session *s) { return s->frame.staging; }

EXPORT(take) uint32_t session_take(struct session *s) {
    if (!s->count)
        return 0;
    const struct bytes *entry = &s->messages[s->first];
    s->answer = (struct field){entry->at, entry->length};
    s->total -= entry->length;
    s->first = (s->first + 1) % MAX_MESSAGES;
    s->count--;
    return 1;
}

EXPORT(text) const char *session_text(const struct session *s) { return s->answer.at; }
EXPORT(text_len) uint32_t session_text_len(const struct session *s) { return s->answer.length; }
