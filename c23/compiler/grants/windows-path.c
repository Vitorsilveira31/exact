// grants/src/windows_path.rs
#include "grants.h"

// The reserved device names, with or without an extension.
static bool windows_path_is_device(struct slice base) {
    if (slice_in(base, "CON", "PRN", "AUX", "NUL", "CLOCK$"))
        return true;
    static const struct slice PREFIXES[] = {TEXT("COM"), TEXT("LPT")};
    for (uint32_t i = 0; i < sizeof PREFIXES / sizeof PREFIXES[0]; i++) {
        struct slice suffix;
        if (slice_strip_prefix(base, PREFIXES[i], &suffix)
            && slice_in(suffix, "1", "2", "3", "4", "5", "6", "7", "8", "9", "¹", "²", "³"))
            return true;
    }
    return false;
}

// The characters a Windows file name may not contain.
static bool windows_path_is_reserved(uint32_t c) {
    switch (c) {
    case '/':
    case '\\':
    case ':':
    case '\0':
    case '*':
    case '?':
    case '"':
    case '<':
    case '>':
    case '|':
        return true;
    default:
        return false;
    }
}

// windows_path.rs:5-7
struct slice windows_path_refuse(struct slice message) {
    return message;
}

// windows_path.rs:18-47
bool windows_path_validate_component(struct slice value, struct file_error *error) {
    uint32_t dot = slice_find(value, TEXT("."), 0);
    struct slice base = slice_ascii_upper(dot == NONE ? value : slice_to(value, dot));
    bool bad_character = false;
    for (uint32_t i = 0; i < value.length && !bad_character;) {
        uint32_t c = next_code_point(value, &i);
        bad_character = windows_path_is_reserved(c) || is_control(c);
    }
    uint32_t last = slice_last(value);
    if (!value.length || slice_is(value, ".") || slice_is(value, "..") || bad_character || last == '.'
        || last == ' ' || windows_path_is_device(base)) {
        *error = file_error_other(windows_path_refuse(TEXT("not a native filesystem name")));
        return false;
    }
    if (utf16_length(value) > 255) {
        *error = file_error_other(windows_path_refuse(TEXT("filesystem name too long")));
        return false;
    }
    return true;
}

// windows_path.rs:50-80
bool windows_path_parse(struct slice path, bool normalize, struct windows_path *out,
                        struct file_error *error) {
    struct slice rest;
    if (slice_strip_prefix(path, TEXT("\\\\?\\"), &rest))
        path = rest;
    if (path.length < 3 || !is_ascii_letter((uint8_t)path.at[0]) || path.at[1] != ':'
        || (path.at[2] != '/' && path.at[2] != '\\')) {
        *error =
            file_error_other(windows_path_refuse(TEXT("path must be a fully qualified local drive path")));
        return false;
    }
    struct slice_list parts = {};
    struct slice tail = slice_from(path, 3);
    uint32_t start = 0;
    for (uint32_t i = 0; i <= tail.length; i++) {
        if (i < tail.length && tail.at[i] != '/' && tail.at[i] != '\\')
            continue;
        struct slice part = slice_range(tail, start, i);
        start = i + 1;
        if (!part.length || (slice_is(part, ".") && normalize))
            continue;
        if (slice_is(part, "..") && normalize) {
            if (!POP(&parts)) {
                *error = file_error_other(windows_path_refuse(TEXT("path escapes its drive root")));
                return false;
            }
            continue;
        }
        TRY(windows_path_validate_component(part, error));
        PUSH(&parts, part);
    }
    *out = (struct windows_path){.drive = ascii_upper((uint8_t)path.at[0]), .parts = parts};
    return true;
}

// windows_path.rs:87-91
struct slice_list windows_path_grant_components(struct windows_path self) {
    struct slice_list result = {};
    PUSH(&result, format("win:{}", CHAR(self.drive)));
    EXTEND(&result, self.parts);
    return result;
}
