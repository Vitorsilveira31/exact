#ifndef COMPILER_LINUX_KEYS_H
#define COMPILER_LINUX_KEYS_H
#include "remote.h"

struct linux_held {
    bool shift, control, alt, meta;
};

// Each side of a modifier gets its own bit. Other codes give zero.
uint8_t linux_held_bit(uint32_t code);
struct linux_held linux_held_of(uint8_t bits);
bool linux_held_types(struct linux_held held);

enum linux_key_kind : uint8_t { LINUX_ARROW, LINUX_OK, LINUX_BACK, LINUX_NAMED };
struct linux_key {
    enum linux_key_kind kind;
    union {
        enum linux_direction arrow;
        struct slice named;
    };
};
struct slice_option linux_key_name(struct linux_key key);

struct linux_chord {
    struct slice key;
    struct linux_held held;
};
bool linux_parse_chord(struct slice chord, struct linux_chord *out);
bool linux_chord_matches(struct slice chord, struct slice name, struct linux_held held);

struct linux_key_binding {
    uint32_t code;
    struct linux_key key;
};

// A session starts with a US keyboard. A keypad borrows the app's bindings.
struct linux_keys {
    bool keypad;
    const struct linux_key_binding *bindings;
    uint32_t count;
    uint8_t modifiers;
};
struct linux_stroke {
    struct linux_key key;
    struct linux_held held;
    bool repeat;
};

void linux_keys_held(struct linux_keys *keys, const uint32_t *codes, uint32_t count);
bool linux_key_down(struct linux_keys *keys, uint32_t code, bool repeat, struct linux_stroke *out);
void linux_key_up(struct linux_keys *keys, uint32_t code);
bool linux_keypad_reaches(const struct linux_keys *keys, struct slice shortcuts);

struct u32_option linux_tab_stop(struct u32_list reading_order, struct u32_set stops, struct u32_option focus,
                                 bool back);

// Only the inserted part of the replacement counts against the remaining UTF-16 budget.
struct slice linux_type_within_limit(struct slice old, struct slice text, struct u32_option limit);
// A missing result leaves the field alone and sends no input event.
struct slice_option linux_edit(struct slice old, struct slice name, struct u32_option limit);
#endif
