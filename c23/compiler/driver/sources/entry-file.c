// contract/cli/src/sources/entry_file.rs
#include "../driver.h"

static bool entry_file_resolve_entry(struct slice root, struct slice path, struct validated_entry *out,
                                     struct compile_error *error);
static struct compile_error entry_file_entry_error(struct slice path, struct slice id, struct slice message);

// entry_file.rs:11-17
bool entry_file_read_entry_source(struct compile_cx *cx, struct slice root, struct slice path,
                                  struct entry_source *out, struct compile_error *error) {
    struct validated_entry entry = {};
    TRY(entry_file_resolve_entry(root, path, &entry, error));
    return validated_entry_read(entry, cx, out, error);
}

// entry_file.rs:27-50
bool validated_entry_read(struct validated_entry self, struct compile_cx *cx, struct entry_source *out,
                          struct compile_error *error) {
    struct slice_option stripped = path_strip_prefix(self.key, self.root);
    if (!stripped.some)
        UNREACHABLE("entry checked inside its root");
    struct slice relative = stripped.value;
    struct slice_option held = compile_cx_held_contract_text(cx, self.key);
    if (!held.some)
        held = compile_cx_held_contract_text(cx, self.path);
    struct slice text = {};
    struct file_error failure = {};
    if (held.some) {
        text = held.value;
    } else if (cx->policy.some) {
        if (!workspace_policy_read_bounded_under(&cx->policy.value, self.root, self.key, false, &text,
                                                 &failure)) {
            *error = entry_file_entry_error(self.path, TEXT("contract-use-unreadable"), failure.text);
            return false;
        }
    } else if (!entry_file_read_relative(self.directory, relative, &text, &failure)) {
        *error = entry_file_entry_error(self.path, TEXT("contract-use-unreadable"), failure.text);
        return false;
    }
    *out = (struct entry_source){self.key, text};
    return true;
}

// entry_file.rs:53-85
static bool entry_file_resolve_entry(struct slice root, struct slice path, struct validated_entry *out,
                                     struct compile_error *error) {
    struct file_error failure = {};
    struct slice root_text = {};
    if (!entry_file_utf8(root, &root_text, &failure)) {
        *error = entry_file_entry_error(path, TEXT("contract-use-unreadable"), failure.text);
        return false;
    }
    struct directory directory = {};
    if (!directory_root(root_text, false, &directory, &failure)) {
        *error = entry_file_entry_error(path, TEXT("contract-use-unreadable"), failure.text);
        return false;
    }
    // An unsaved buffer can introduce a file. Its canonical parent still
    // has to be in the source directory.
    struct slice key = {};
    if (!path_canonical(path, &key, &failure)) {
        struct compile_error_list parent_error = {};
        struct slice parent = {};
        if (failure.kind != FILE_NOT_FOUND || !driver_entry_parent(path, &parent, &parent_error)) {
            *error = entry_file_entry_error(path, TEXT("contract-use-unreadable"), failure.text);
            return false;
        }
        struct slice_option leaf = path_file_name(path);
        key = path_join(parent, leaf.some ? leaf.value : (struct slice){});
    }
    if (!path_starts_with(key, root)) {
        *error = entry_file_entry_error(
            path, TEXT("contract-use-path"),
            format("{} leaves the app directory; move the entry inside the app", path));
        return false;
    }
    *out = (struct validated_entry){directory, root, path, key};
    return true;
}

// entry_file.rs:87-91
static struct compile_error entry_file_entry_error(struct slice path, struct slice id, struct slice message) {
    struct compile_error error = helpers_name_error(id, message, (struct syntax_span){});
    error.file = (struct slice_option){true, path};
    return error;
}

// entry_file.rs:93-96
bool entry_file_utf8(struct slice path, struct slice *out, struct file_error *error) {
    if (!text_is_utf8(path)) {
        *error = file_error_other(TEXT("entry path must be UTF-8"));
        return false;
    }
    *out = path;
    return true;
}

// The text of Rust's `Utf8Error` for `text`, which is not valid UTF-8.
static struct slice entry_file_utf8_error(struct slice text) {
    uint32_t at = 0;
    while (at < text.length) {
        uint8_t first = text.at[at];
        if (first < 0x80) {
            at++;
            continue;
        }
        uint32_t width = first >= 0xC2 && first <= 0xDF   ? 2
                         : first >= 0xE0 && first <= 0xEF ? 3
                         : first >= 0xF0 && first <= 0xF4 ? 4
                                                          : 0;
        if (!width)
            return format("invalid utf-8 sequence of {} bytes from index {}", 1, at);
        for (uint32_t k = 1; k < width; k++) {
            if (at + k >= text.length)
                return format("incomplete utf-8 byte sequence from index {}", at);
            uint8_t next = text.at[at + k];
            uint8_t low = 0x80, high = 0xBF;
            if (k == 1) {
                if (first == 0xE0)
                    low = 0xA0;
                else if (first == 0xED)
                    high = 0x9F;
                else if (first == 0xF0)
                    low = 0x90;
                else if (first == 0xF4)
                    high = 0x8F;
            }
            if (next < low || next > high)
                return format("invalid utf-8 sequence of {} bytes from index {}", k, at);
        }
        at += width;
    }
    return TEXT("");
}

// entry_file.rs:98-114
bool entry_file_read_relative(struct directory directory, struct slice relative, struct slice *out,
                              struct file_error *error) {
    struct path_component_list parts = path_components(relative);
    for (uint32_t i = 0; i < parts.count; i++) {
        struct path_component part = parts.at[i];
        if (part.kind != PATH_NORMAL) {
            *error = file_error_other(TEXT("source path must be relative to its root"));
            return false;
        }
        struct slice leaf = {};
        if (!entry_file_utf8(part.text, &leaf, error))
            return false;
        if (i + 1 == parts.count) {
            struct u8_list bytes = {};
            if (!directory_read(&directory, leaf, &bytes, error))
                return false;
            struct slice text = text_of_bytes(bytes);
            if (!text_is_utf8(text)) {
                *error = file_error_of(FILE_INVALID_DATA, entry_file_utf8_error(text));
                return false;
            }
            *out = text;
            return true;
        }
        struct directory child = {};
        if (!directory_child(&directory, leaf, false, &child, error))
            return false;
        directory = child;
    }
    *error = file_error_other(TEXT("entry must name a regular file"));
    return false;
}
