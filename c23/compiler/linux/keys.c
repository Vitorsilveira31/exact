// host/linux/src/keys.rs and host/typing.rs (LLP 1231 D4, D10)
#include "keys.h"
#include "keymap.h"

uint8_t linux_held_bit(uint32_t code) {
    static const uint32_t modifiers[] = {42, 54, 29, 97, 56, 100, 125, 126};
    for (size_t i = 0; i < sizeof modifiers / sizeof *modifiers; i++)
        if (modifiers[i] == code)
            return (uint8_t)(1u << i);
    return 0;
}

struct linux_held linux_held_of(uint8_t bits) {
    return (struct linux_held){
        .shift = (bits & 0x03) != 0,
        .control = (bits & 0x0c) != 0,
        .alt = (bits & 0x30) != 0,
        .meta = (bits & 0xc0) != 0,
    };
}

bool linux_held_types(struct linux_held held) {
    return !(held.control || held.alt || held.meta);
}

struct slice_option linux_key_name(struct linux_key key) {
    static const struct slice arrows[] = {
        [LINUX_UP] = TEXT("ArrowUp"),
        [LINUX_DOWN] = TEXT("ArrowDown"),
        [LINUX_LEFT] = TEXT("ArrowLeft"),
        [LINUX_RIGHT] = TEXT("ArrowRight"),
    };
    switch (key.kind) {
    case LINUX_ARROW:
        return (struct slice_option){true, arrows[key.arrow]};
    case LINUX_OK:
        return (struct slice_option){true, TEXT("Enter")};
    case LINUX_NAMED:
        return (struct slice_option){true, key.named};
    case LINUX_BACK:
        // Back belongs to the system and cannot appear in a shortcut.
        return (struct slice_option){};
    }
    UNREACHABLE("invalid keypad key");
}

static bool function_key(struct slice key) {
    if (key.length < 2 || key.length > 3 || key.at[0] != 'F' || key.at[1] == '0')
        return false;
    uint8_t n;
    return slice_u8(slice_from(key, 1), &n) && n >= 1 && n <= 35;
}

static bool named_key(struct slice key) {
    return slice_in(key, "Enter", "Tab", "Escape", "Backspace", "Delete", "Insert", "ArrowUp", "ArrowDown",
                    "ArrowLeft", "ArrowRight", "Home", "End", "PageUp", "PageDown", "BrowserBack",
                    "BrowserForward", "MediaPlay", "MediaPause", "MediaPlayPause", "MediaTrackNext",
                    "MediaTrackPrevious");
}

bool linux_parse_chord(struct slice chord, struct linux_chord *out) {
    struct linux_held held = {};
    struct slice part;
    // Leave the last plus intact in "+" and "Meta++".
    while (chord.length > 1 && slice_split_once(chord, TEXT("+"), &part, &chord)) {
        if (slice_is(part, "Meta"))
            held.meta = true;
        else if (slice_is(part, "Control"))
            held.control = true;
        else if (slice_is(part, "Alt"))
            held.alt = true;
        else if (slice_is(part, "Shift"))
            held.shift = true;
        else
            return false;
    }
    if (slice_is(chord, "Plus"))
        chord = TEXT("+");
    else if (slice_is(chord, "Space"))
        chord = TEXT(" ");
    else if (slice_characters(chord) != 1 && !named_key(chord) && !function_key(chord))
        return false;
    *out = (struct linux_chord){chord, held};
    return true;
}

static bool ascii_name(struct slice name) {
    for (uint32_t i = 0; i < name.length; i++)
        if ((unsigned char)name.at[i] >= 0x80)
            return false;
    return true;
}

bool linux_chord_matches(struct slice chord, struct slice name, struct linux_held held) {
    struct linux_chord parsed;
    if (!linux_parse_chord(chord, &parsed))
        return false;
    if (parsed.held.shift != held.shift || parsed.held.control != held.control || parsed.held.alt != held.alt
        || parsed.held.meta != held.meta)
        return false;
    if (ascii_name(parsed.key) && ascii_name(name))
        return slice_equal_ignore_case(parsed.key, name);
    return slice_equal(slice_lower(parsed.key), slice_lower(name));
}

void linux_keys_held(struct linux_keys *keys, const uint32_t *codes, uint32_t count) {
    keys->modifiers = 0;
    for (uint32_t i = 0; i < count; i++)
        keys->modifiers |= linux_held_bit(codes[i]);
}

bool linux_key_down(struct linux_keys *keys, uint32_t code, bool repeat, struct linux_stroke *out) {
    if (keys->keypad) {
        for (uint32_t i = 0; i < keys->count; i++) {
            if (keys->bindings[i].code == code) {
                *out = (struct linux_stroke){.key = keys->bindings[i].key, .repeat = repeat};
                return true;
            }
        }
        return false;
    }
    uint8_t bit = linux_held_bit(code);
    keys->modifiers |= bit;
    if (repeat && bit)
        return false;
    struct linux_held held = linux_held_of(keys->modifiers);
    struct slice_slice_pair_option key = linux_keymap_key(code, held.shift);
    if (!key.some)
        return false;
    *out = (struct linux_stroke){
        .key = {.kind = LINUX_NAMED, .named = key.value.second}, .held = held, .repeat = repeat};
    return true;
}

void linux_key_up(struct linux_keys *keys, uint32_t code) {
    keys->modifiers &= (uint8_t)~linux_held_bit(code);
}

// host/linux/src/host/focus.rs. The D-pad skips buttons with their own keypad key.
bool linux_keypad_reaches(const struct linux_keys *keys, struct slice shortcuts) {
    if (!keys->keypad || !keys->count || !shortcuts.length)
        return false;
    struct slice_list chords = slice_split_ascii_whitespace(shortcuts);
    EACH(chord, chords) {
        for (uint32_t i = 0; i < keys->count; i++) {
            struct slice_option name = linux_key_name(keys->bindings[i].key);
            if (name.some && linux_chord_matches(*chord, name.value, (struct linux_held){}))
                return true;
        }
    }
    return false;
}

struct u32_option linux_tab_stop(struct u32_list reading_order, struct u32_set stops, struct u32_option focus,
                                 bool back) {
    struct u32_option first = {};
    bool passed = !focus.some;
    for (uint32_t i = 0; i < reading_order.count; i++) {
        uint32_t node = reading_order.at[back ? reading_order.count - 1 - i : i];
        if (u32_set_has(stops, node)) {
            if (passed)
                return (struct u32_option){true, node};
            if (!first.some)
                first = (struct u32_option){true, node};
        }
        if (focus.some && node == focus.value)
            passed = true;
    }
    return first;
}

// The keyboard can replace a selection. Preserve both ends, including text set by the app
// before it lowered the limit (engine/core-engine/src/terminal_companion/facts.rs).
struct slice linux_type_within_limit(struct slice old, struct slice text, struct u32_option limit) {
    if (!limit.some || text.length <= limit.value)
        return text;

    uint32_t common = min_u32(old.length, text.length);
    uint32_t start = 0;
    while (start < common && old.at[start] == text.at[start])
        start++;
    while (!slice_is_boundary(text, start))
        start--;

    uint32_t suffix = 0;
    while (suffix < common - start && old.at[old.length - 1 - suffix] == text.at[text.length - 1 - suffix])
        suffix++;
    uint32_t end = text.length - suffix;
    while (!slice_is_boundary(text, end))
        end++;

    struct slice prefix = slice_to(text, start);
    struct slice tail = slice_from(text, end);
    struct slice inserted = slice_range(text, start, end);
    uint32_t kept = utf16_length(prefix) + utf16_length(tail);
    uint32_t room = limit.value > kept ? limit.value - kept : 0;
    uint32_t fits = utf16_offset(inserted, room);
    if (fits == inserted.length)
        return text;
    if (!tail.length)
        return slice_to(text, start + fits);
    struct builder result = {};
    put(&result, slice_to(text, start + fits));
    put(&result, tail);
    return built(&result);
}

struct slice_option linux_edit(struct slice old, struct slice name, struct u32_option limit) {
    if (old.length && slice_is(name, "Backspace")) {
        uint32_t end = old.length - character_length(slice_last(old));
        return (struct slice_option){true, slice_to(old, end)};
    }
    if (slice_characters(name) != 1)
        return (struct slice_option){};
    if (limit.some && (uint64_t)utf16_length(old) + utf16_length(name) > limit.value)
        return (struct slice_option){};
    struct builder result = {};
    put(&result, old);
    put(&result, name);
    return (struct slice_option){true, built(&result)};
}
