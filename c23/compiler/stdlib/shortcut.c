// engine/stdlib/src/shortcut.rs
#include "stdlib.h"

static const struct slice GAMEPAD_1[] = {
    TEXT("GamepadA"),
    TEXT("GamepadB"),
    TEXT("GamepadX"),
    TEXT("GamepadY"),
    TEXT("GamepadLeftShoulder"),
    TEXT("GamepadRightShoulder"),
    TEXT("GamepadLeftTrigger"),
    TEXT("GamepadRightTrigger"),
    TEXT("GamepadView"),
    TEXT("GamepadMenu"),
    TEXT("GamepadLeftThumbstick"),
    TEXT("GamepadRightThumbstick"),
    TEXT("GamepadDPadUp"),
    TEXT("GamepadDPadDown"),
    TEXT("GamepadDPadLeft"),
    TEXT("GamepadDPadRight"),
};
const struct slice_list GAMEPAD = {(void *)GAMEPAD_1, 16, 0};
static const struct slice_slice_x3_pair KEYS_1[] = {
    {TEXT("ArrowUp"), {{TEXT("↑"), TEXT("Up arrow"), TEXT("Up")}}},
    {TEXT("ArrowDown"), {{TEXT("↓"), TEXT("Down arrow"), TEXT("Down")}}},
    {TEXT("ArrowLeft"), {{TEXT("←"), TEXT("Left arrow"), TEXT("Left")}}},
    {TEXT("ArrowRight"), {{TEXT("→"), TEXT("Right arrow"), TEXT("Right")}}},
    {TEXT("Enter"), {{TEXT("↩"), TEXT("Enter"), TEXT("Enter")}}},
    {TEXT("Escape"), {{TEXT("⎋"), TEXT("Esc"), TEXT("Esc")}}},
    {TEXT("Space"), {{TEXT("Space"), TEXT("Spacebar"), TEXT("Space")}}},
    {TEXT("Tab"), {{TEXT("⇥"), TEXT("Tab"), TEXT("Tab")}}},
    {TEXT("Backspace"), {{TEXT("⌫"), TEXT("Backspace"), TEXT("Backspace")}}},
    {TEXT("Delete"), {{TEXT("⌦"), TEXT("Delete"), TEXT("Delete")}}},
    {TEXT("Home"), {{TEXT("↖"), TEXT("Home"), TEXT("Home")}}},
    {TEXT("End"), {{TEXT("↘"), TEXT("End"), TEXT("End")}}},
    {TEXT("PageUp"), {{TEXT("⇞"), TEXT("Page up"), TEXT("Page Up")}}},
    {TEXT("PageDown"), {{TEXT("⇟"), TEXT("Page down"), TEXT("Page Down")}}},
    {TEXT("Insert"), {{TEXT("Insert"), TEXT("Insert"), TEXT("Insert")}}},
    {TEXT("PrintScreen"), {{TEXT("Print Screen"), TEXT("Print Screen"), TEXT("Print")}}},
    {TEXT("Plus"), {{TEXT("+"), TEXT("Plus sign"), TEXT("+")}}},
    {TEXT(","), {{TEXT(","), TEXT("Comma"), TEXT(",")}}},
    {TEXT("."), {{TEXT("."), TEXT("Period"), TEXT(".")}}},
    {TEXT("-"), {{TEXT("-"), TEXT("Minus sign"), TEXT("-")}}},
};
const struct slice_slice_x3_pair_list KEYS = {(void *)KEYS_1, 20, 0};

static const struct slice SHORTCUT_MODIFIERS[] = {TEXT("Control"), TEXT("Alt"), TEXT("Shift"), TEXT("Meta")};
static const uint32_t SHORTCUT_ORDER[] = {0, 1, 2, 3};
static const uint32_t SHORTCUT_WINDOWS_ORDER[] = {3, 0, 1, 2};

// Whether the text has a whitespace character.
static bool shortcut_has_space(struct slice text) {
    for (uint32_t i = 0; i < text.length;)
        if (is_whitespace(next_code_point(text, &i)))
            return true;
    return false;
}

// Whether the text has a control character or U+FEFF.
static bool shortcut_has_control(struct slice text) {
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if (is_control(c) || c == 0xfeff)
            return true;
    }
    return false;
}

// Whether `key` is `F1` to `F35`, spelled without a sign or a leading zero.
static bool shortcut_is_function_key(struct slice key) {
    struct slice digits;
    uint32_t n;
    return slice_strip_prefix(key, TEXT("F"), &digits) && slice_u32(digits, &n) && n >= 1 && n <= 35
           && slice_equal(key, format("F{}", n));
}

// Whether every item of `list` is in `other`.
static bool shortcut_all_in(struct slice_list list, struct slice_list other) {
    EACH (item, list)
        if (!slice_list_has(other, *item))
            return false;
    return true;
}

// shortcut.rs:5-11
struct slice_option shortcut_modifier(struct slice_option host) {
    if (host.some && slice_is(host.value, "ios"))
        return (struct slice_option){true, TEXT("Meta")};
    if (host.some && slice_is(host.value, "macos"))
        return (struct slice_option){true, TEXT("Meta")};
    if (host.some && slice_is(host.value, "tvos"))
        return (struct slice_option){true, TEXT("Meta")};
    if (host.some && slice_is(host.value, "web"))
        return (struct slice_option){};
    return (struct slice_option){true, TEXT("Control")};
}

// shortcut.rs:15-45
bool shortcut_split_chord(struct slice chord, struct slice command, struct slice_list_slice_pair *out,
                          struct slice *error) {
    struct slice held = {}, key = chord;
    bool has_held = false;
    struct slice before, after;
    if (slice_is(chord, "+")) {
        key = TEXT("+");
    } else if (slice_strip_suffix(chord, TEXT("++"), &held)) {
        has_held = true;
        key = TEXT("+");
    } else if (slice_rsplit_once(chord, TEXT("+"), &before, &after)) {
        has_held = true;
        held = before;
        key = after;
    }
    struct slice_list modifiers = has_held ? slice_split(held, TEXT("+")) : (struct slice_list){};
    bool mod = false, meta_or_control = false, unknown = false;
    EACH (m, modifiers) {
        mod |= slice_is(*m, "Mod");
        meta_or_control |= slice_in(*m, "Meta", "Control");
        unknown |= !slice_in(*m, "Mod", "Meta", "Control", "Alt", "Shift");
    }
    if (key.length == 0 || slice_is(key, "Mod") || shortcut_has_space(chord) || unknown
        || (mod && meta_or_control)) {
        *error = format("Invalid shortcut `{}`. Use Mod, Control, Alt, Shift or Meta before the key. "
                        "Use Mod without Control or Meta in the same chord.",
                        chord);
        return false;
    }
    EACH (m, modifiers)
        if (slice_is(*m, "Mod"))
            *m = command;
    *out = (struct slice_list_slice_pair){modifiers, key};
    return true;
}

// shortcut.rs:49-59
bool shortcut_same_chord(struct slice a, struct slice b) {
    struct slice_list_slice_pair a_split, b_split;
    struct slice error;
    bool a_ok = shortcut_split_chord(a, TEXT("Control"), &a_split, &error);
    bool b_ok = shortcut_split_chord(b, TEXT("Control"), &b_split, &error);
    if (!a_ok || !b_ok)
        return false;
    struct slice a_key = slice_is(a_split.second, "+") ? TEXT("Plus") : a_split.second;
    struct slice b_key = slice_is(b_split.second, "+") ? TEXT("Plus") : b_split.second;
    return shortcut_all_in(a_split.first, b_split.first) && shortcut_all_in(b_split.first, a_split.first)
           && slice_equal_ignore_case(a_key, b_key);
}

// shortcut.rs:112-171
struct slice shortcut_label(struct slice chord, struct slice platform) {
    struct slice_option modifier = shortcut_modifier((struct slice_option){true, platform});
    if (!modifier.some)
        return (struct slice){};
    struct slice command = modifier.value;
    if (platform.length == 0 || shortcut_has_control(chord))
        return (struct slice){};
    struct slice_list_slice_pair split;
    struct slice error;
    if (!shortcut_split_chord(chord, command, &split, &error))
        return (struct slice){};
    bool apple = slice_is(command, "Meta");
    bool windows = slice_is(platform, "windows");
    struct slice key = slice_is(split.second, "+") ? TEXT("Plus") : split.second;
    const struct slice_slice_x3_pair *found = nullptr;
    EACH (pair, KEYS)
        if (slice_equal(pair->first, key)) {
            found = pair;
            break;
        }
    uint32_t column = apple ? 0 : windows ? 1 : 2;
    struct slice name;
    if (found)
        name = found->second.at[column];
    else if (text_length(key) == 1 || shortcut_is_function_key(key))
        name = key;
    else
        return (struct slice){};
    struct slice meta = TEXT("Meta");
    if (windows)
        meta = TEXT("Windows logo key");
    else if (slice_is(platform, "linux"))
        meta = TEXT("Super");
    struct slice names[4] = {TEXT("Ctrl"), TEXT("Alt"), TEXT("Shift"), meta};
    if (apple) {
        names[0] = TEXT("⌃");
        names[1] = TEXT("⌥");
        names[2] = TEXT("⇧");
        names[3] = TEXT("⌘");
    }
    const uint32_t *order = windows ? SHORTCUT_WINDOWS_ORDER : SHORTCUT_ORDER;
    struct builder out = {};
    for (uint32_t k = 0; k < 4; k++) {
        uint32_t i = order[k];
        if (slice_list_has(split.first, SHORTCUT_MODIFIERS[i])) {
            put(&out, names[i]);
            if (!apple)
                put_byte(&out, '+');
        }
    }
    if (name.length == 1) {
        char c = name.at[0];
        if (c >= 'a' && c <= 'z')
            c = (char)(c - ('a' - 'A'));
        put_byte(&out, c);
    } else
        put(&out, name);
    return built(&out);
}
