// contract/cli/src/cx.rs
#include "driver.h"

// The text of Rust's `Utf8Error` for `text`, which is not valid UTF-8.
static struct slice cx_utf8_error(struct slice text) {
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

// cx.rs:53-55
struct slice_option compile_cx_held_contract_text(const struct compile_cx *self, struct slice key) {
    // The keys are paths: they match by component, which the text order of the map does not give.
    EACH (entry, self->contract_overlays)
        if (path_same(entry->key, key))
            return (struct slice_option){true, entry->value};
    return (struct slice_option){};
}

// cx.rs:65-68
bool compile_cx_has_design_overlay(const struct compile_cx *self, struct slice path) {
    struct slice key = cx_design_key(path);
    return self->design_overlay.some && path_same(self->design_overlay.value.first, key);
}

// cx.rs:71-75
struct slice_option compile_cx_design_text(const struct compile_cx *self, struct slice path) {
    struct slice key = cx_design_key(path);
    if (!self->design_overlay.some || !path_same(self->design_overlay.value.first, key))
        return (struct slice_option){};
    return (struct slice_option){true, self->design_overlay.value.second};
}

// cx.rs:94-104
struct ast_file_file_ref_summary_shared_pair_partial_result_option compile_cx_try_parse_cached(
    struct compile_cx *self, struct file_load *load, struct slice path, struct slice src,
    uint32_t source_id) {
    struct ast_file_file_ref_summary_shared_pair_partial_result_option result = {};
    if (!self->cache)
        return result;
    struct ast_file_file_ref_summary_shared_pair value = {};
    struct partial error = {};
    result.some = true;
    result.value.ok = session_cache_parse_unit(self->cache, load, path, src, source_id, &value, &error);
    if (result.value.ok)
        result.value.value = value;
    else
        result.value.error = error;
    return result;
}

// cx.rs:107-117
bool compile_cx_intern_cached_data_bytes(struct compile_cx *self, struct slice canonical_path,
                                         struct u8_list bytes, struct slice *out, struct slice *error) {
    if (self->cache)
        return session_cache_intern_data_bytes(self->cache, canonical_path, bytes, out, error);
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text)) {
        *error = cx_utf8_error(text);
        return false;
    }
    *out = text;
    return true;
}

// cx.rs:120-122
struct slice_option compile_cx_policy_root(const struct compile_cx *self) {
    return self->policy.some ? (struct slice_option){true, self->policy.value.root} : (struct slice_option){};
}

// cx.rs:138-150
struct slice_option cx_missing_file_key(struct slice path) {
    struct file_information info = {};
    struct file_error failure = {};
    if (file_link_status(path, &info, &failure) || failure.kind != FILE_NOT_FOUND)
        return (struct slice_option){};
    struct slice_option name = path_file_name(path);
    if (!name.some)
        return (struct slice_option){};
    struct slice_option parent = path_parent(path);
    struct slice dir = parent.some && parent.value.length ? parent.value : TEXT(".");
    struct slice canonical = {};
    struct file_error ignored = {};
    if (!path_canonical(dir, &canonical, &ignored) || !path_is_directory(canonical))
        return (struct slice_option){};
    return (struct slice_option){true, path_join(canonical, name.value)};
}

// cx.rs:152-159
struct slice cx_design_key(struct slice path) {
    struct slice canonical = {};
    struct file_error ignored = {};
    if (path_canonical(path, &canonical, &ignored))
        return canonical;
    struct slice_option parent = path_parent(path);
    struct slice_option name = path_file_name(path);
    if (parent.some && name.some && path_canonical(parent.value, &canonical, &ignored))
        return path_join(canonical, name.value);
    return path;
}
