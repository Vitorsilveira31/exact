// game/core/src/input.rs and game/data/src/codec.rs (LLP 1183.000 F3, F8)
#ifndef EXACT_SURFACE_GAME_INPUT_H
#define EXACT_SURFACE_GAME_INPUT_H
#include <stdint.h>

struct game_text {
    const char *at;
    uint32_t length;
};
#define GAME_TEXT(literal) ((struct game_text){(literal), sizeof(literal) - 1})

struct game_message {
    struct game_text topic;
    const uint8_t *payload; // Data encoding, including the length of a String
    uint32_t size;
};

enum game_pointer_phase : uint8_t {
    GAME_POINTER_DOWN, GAME_POINTER_MOVE, GAME_POINTER_UP, GAME_POINTER_CANCEL,
};
struct game_pointer {
    int32_t position[2]; // sixty-fourths of a point
    uint32_t view_size[2];
    uint32_t view;
    enum game_pointer_phase phase;
    uint32_t player;
};
struct game_action {
    struct game_text name;
    uint32_t player;
    bool held, pressed, released;
    float axis[2];
};

// The host owns the slices for one fixed tick. Events have already been grouped
// by tick, in delivery order. Actions hold each player's state for this tick.
struct game_input {
    uint64_t tick;
    const struct game_message *messages;
    uint32_t message_count;
    const struct game_pointer *pointers;
    uint32_t pointer_count;
    const struct game_action *actions;
    uint32_t action_count;
};

static inline bool game_text_equal(struct game_text left, struct game_text right) {
    if (left.length != right.length)
        return false;
    for (uint32_t i = 0; i < left.length; ++i)
        if (left.at[i] != right.at[i])
            return false;
    return true;
}

enum game_origin : uint8_t {
    GAME_ORIGIN_DEVICE, GAME_ORIGIN_WAKE, GAME_ORIGIN_TOOL, GAME_ORIGIN_APP,
};

// game/host/src/lib.rs. Only a complete prefix contributes an origin.
static inline struct game_text game_read_origin(struct game_text body, uint8_t *origin) {
    struct game_text prefix = GAME_TEXT("\1origin:");
    *origin = GAME_ORIGIN_APP;
    if (body.length < prefix.length || !game_text_equal((struct game_text){body.at, prefix.length}, prefix))
        return body;
    for (uint32_t i = prefix.length; i < body.length; ++i) {
        if (body.at[i] != 1)
            continue;
        struct game_text mark = {body.at + prefix.length, i - prefix.length};
        *origin = game_text_equal(mark, GAME_TEXT("tool")) ? GAME_ORIGIN_TOOL
                  : game_text_equal(mark, GAME_TEXT("wake")) ? GAME_ORIGIN_WAKE
                                                             : GAME_ORIGIN_DEVICE;
        return (struct game_text){body.at + i + 1, body.length - i - 1};
    }
    return body;
}

static inline bool game_next_scalar(struct game_text text, uint32_t *cursor, uint32_t *code) {
    if (*cursor >= text.length)
        return false;
    uint8_t lead = (uint8_t)text.at[(*cursor)++];
    if (lead < 0x80) {
        *code = lead;
        return true;
    }
    if (lead < 0xc2 || lead > 0xf4)
        return false;
    unsigned extra = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    if (extra > text.length - *cursor)
        return false;
    uint32_t value = lead & (0x3fu >> extra);
    for (unsigned i = 0; i < extra; i++) {
        uint8_t byte = (uint8_t)text.at[(*cursor)++];
        if ((byte & 0xc0) != 0x80)
            return false;
        value = (value << 6) | (byte & 0x3f);
    }
    if ((extra == 2 && value < 0x800) || (extra == 3 && value < 0x10000)
        || (value >= 0xd800 && value <= 0xdfff) || value > 0x10ffff)
        return false;
    *code = value;
    return true;
}

static inline bool game_message_text(const struct game_message *message, struct game_text *out) {
    if (message->size < 4 || !message->payload)
        return false;
    const uint8_t *p = message->payload;
    uint32_t len = p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    if (len != message->size - 4)
        return false;
    struct game_text text = {(const char *)p + 4, len};
    uint32_t cursor = 0, code;
    while (cursor < len)
        if (!game_next_scalar(text, &cursor, &code))
            return false;
    *out = text;
    return true;
}

// The White_Space property used by str::trim, independent of the host locale.
static inline bool game_space(uint32_t c) {
    return (c >= 9 && c <= 13) || c == 0x20 || c == 0x85 || c == 0xa0 || c == 0x1680
           || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f
           || c == 0x205f || c == 0x3000;
}

static inline struct game_text game_text_trim(struct game_text text) {
    uint32_t start = 0, end = 0, cursor = 0;
    while (cursor < text.length) {
        uint32_t at = cursor, code;
        if (!game_next_scalar(text, &cursor, &code))
            return (struct game_text){};
        if (!game_space(code)) {
            if (!end)
                start = at;
            end = cursor;
        }
    }
    return end ? (struct game_text){text.at + start, end - start} : (struct game_text){};
}
#endif
