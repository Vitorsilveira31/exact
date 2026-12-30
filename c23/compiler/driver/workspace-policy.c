// contract/cli/src/workspace_policy.rs
#include "driver.h"

// The static data read error of an I/O failure: its text is what Rust's `Io` variant prints.
static struct static_data_read_error workspace_policy_read_io(struct file_error failure) {
    return (struct static_data_read_error){.kind = STATIC_DATA_READ_ERROR_IO, .io = failure.text};
}

// `usize::saturating_sub` of the bytes left in the policy's total.
static size_t workspace_policy_remaining(const struct active_policy *policy) {
    return policy->max_total_read_bytes > policy->total_read_bytes
               ? policy->max_total_read_bytes - policy->total_read_bytes
               : 0;
}

static size_t workspace_policy_smaller(size_t a, size_t b) {
    return a < b ? a : b;
}

// The text of Rust's `Utf8Error` for `text`, which is not valid UTF-8.
static struct slice workspace_policy_utf8_error(struct slice text) {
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

// workspace_policy.rs:34-41
struct active_policy active_policy_from_policy(const struct workspace_policy *policy) {
    return (struct active_policy){policy->root, policy->max_file_bytes, policy->max_total_read_bytes, 0};
}

// workspace_policy.rs:352-393
bool workspace_policy_read_static_data_bytes(struct active_policy *policy, struct slice root,
                                             struct slice key, size_t max_bytes, struct u8_list *out,
                                             struct static_data_read_error *error) {
    struct slice effective_root = root;
    size_t cap = max_bytes;
    if (policy) {
        if (!path_starts_with(key, policy->root)) {
            *error = (struct static_data_read_error){.kind = STATIC_DATA_READ_ERROR_OUTSIDE_POLICY_ROOT};
            return false;
        }
        size_t remaining = workspace_policy_remaining(policy);
        cap =
            workspace_policy_smaller(workspace_policy_smaller(max_bytes, policy->max_file_bytes), remaining);
        effective_root = policy->root;
    }
    struct file_error failure = {};
    struct slice root_str = {};
    if (!workspace_policy_utf8(effective_root, &root_str, &failure)) {
        *error = workspace_policy_read_io(failure);
        return false;
    }
    struct slice_option relative = path_strip_prefix(key, effective_root);
    if (!relative.some) {
        if (policy)
            *error = (struct static_data_read_error){.kind = STATIC_DATA_READ_ERROR_OUTSIDE_POLICY_ROOT};
        else
            *error = workspace_policy_read_io(file_error_other(TEXT("source leaves its authorized root")));
        return false;
    }
    struct directory directory = {};
    if (!directory_root(root_str, false, &directory, &failure)) {
        *error = workspace_policy_read_io(failure);
        return false;
    }
    struct u8_list bytes = {};
    if (!workspace_policy_read_relative_bounded(directory, relative.value, cap, &bytes, &failure)) {
        if (failure.kind == FILE_OTHER && slice_contains(failure.text, TEXT("-byte read limit")))
            *error = (struct static_data_read_error){.kind = STATIC_DATA_READ_ERROR_TOO_LARGE,
                                                     .too_large = {.limit = cap}};
        else
            *error = workspace_policy_read_io(failure);
        return false;
    }
    if (policy) {
        size_t total = policy->total_read_bytes + bytes.count;
        policy->total_read_bytes = total < policy->total_read_bytes ? SIZE_MAX : total;
    }
    *out = bytes;
    return true;
}

// workspace_policy.rs:396-405
bool workspace_policy_read_app_bytes(struct active_policy *policy, struct slice root, struct slice path,
                                     struct u8_list *out, struct file_error *error) {
    if (!policy)
        return file_read(path, out, error);
    struct slice text = {};
    if (!workspace_policy_read_bounded_under(policy, root, path, false, &text, error))
        return false;
    *out = bytes_of_text(text);
    return true;
}

// workspace_policy.rs:416-453
bool workspace_policy_read_bounded_under(struct active_policy *policy, struct slice root, struct slice key,
                                         bool allow_pinned, struct slice *out, struct file_error *error) {
    if (policy) {
        struct slice effective_root = root;
        if (!allow_pinned) {
            if (!path_starts_with(key, policy->root)) {
                *error = file_error_other(TEXT("source read leaves active workspace policy root"));
                return false;
            }
            effective_root = policy->root;
        }
        size_t remaining = workspace_policy_remaining(policy);
        size_t cap = workspace_policy_smaller(policy->max_file_bytes, remaining);
        struct slice root_str = {};
        if (!workspace_policy_utf8(effective_root, &root_str, error))
            return false;
        struct slice_option relative = path_strip_prefix(key, effective_root);
        if (!relative.some) {
            *error = file_error_other(TEXT("source leaves its authorized root"));
            return false;
        }
        struct directory directory = {};
        if (!directory_root(root_str, false, &directory, error))
            return false;
        struct u8_list bytes = {};
        if (!workspace_policy_read_relative_bounded(directory, relative.value, cap, &bytes, error))
            return false;
        size_t total = policy->total_read_bytes + bytes.count;
        policy->total_read_bytes = total < policy->total_read_bytes ? SIZE_MAX : total;
        struct slice text = text_of_bytes(bytes);
        if (!text_is_utf8(text)) {
            *error = file_error_of(FILE_INVALID_DATA, workspace_policy_utf8_error(text));
            return false;
        }
        *out = text;
        return true;
    }
    struct slice root_name = {};
    if (!workspace_policy_utf8(root, &root_name, error))
        return false;
    struct slice_option relative = path_strip_prefix(key, root);
    if (!relative.some) {
        *error = file_error_other(TEXT("source leaves its authorized root"));
        return false;
    }
    struct directory directory = {};
    if (!directory_root(root_name, false, &directory, error))
        return false;
    return entry_file_read_relative(directory, relative.value, out, error);
}

// workspace_policy.rs:458-471
struct slice_option workspace_policy_read_for_diagnostics(struct active_policy *policy, struct slice path) {
    struct file_error failure = {};
    if (policy) {
        struct slice canon = {};
        if (!path_canonical(path, &canon, &failure) || !path_starts_with(canon, policy->root))
            return (struct slice_option){};
        struct slice text = {};
        if (!workspace_policy_read_bounded_under(policy, policy->root, canon, false, &text, &failure))
            return (struct slice_option){};
        return (struct slice_option){true, text};
    }
    struct slice text = {};
    if (!file_read_text(path, &text, &failure))
        return (struct slice_option){};
    return (struct slice_option){true, text};
}

// workspace_policy.rs:475-493
struct slice_option workspace_policy_diagnostic_source(struct active_policy *policy, struct slice path,
                                                       struct slice_option captured) {
    if (!captured.some)
        return workspace_policy_read_for_diagnostics(policy, path);
    if (policy) {
        size_t remaining = workspace_policy_remaining(policy);
        if (!path_starts_with(path, policy->root)
            || captured.value.length > workspace_policy_smaller(policy->max_file_bytes, remaining))
            return (struct slice_option){};
        policy->total_read_bytes += captured.value.length;
    }
    return (struct slice_option){true, captured.value};
}

// workspace_policy.rs:495-514
bool workspace_policy_read_relative_bounded(struct directory directory, struct slice relative,
                                            size_t max_bytes, struct u8_list *out, struct file_error *error) {
    struct path_component_list parts = path_components(relative);
    for (uint32_t i = 0; i < parts.count; i++) {
        struct path_component part = parts.at[i];
        if (part.kind != PATH_NORMAL) {
            *error = file_error_other(TEXT("source path must be relative to its root"));
            return false;
        }
        struct slice leaf = {};
        if (!workspace_policy_utf8(part.text, &leaf, error))
            return false;
        if (i + 1 == parts.count)
            return directory_read_bounded(&directory, leaf, max_bytes, out, error);
        struct directory child = {};
        if (!directory_child(&directory, leaf, false, &child, error))
            return false;
        directory = child;
    }
    *error = file_error_other(TEXT("entry must name a regular file"));
    return false;
}

// workspace_policy.rs:516-519
bool workspace_policy_utf8(struct slice path, struct slice *out, struct file_error *error) {
    if (!text_is_utf8(path)) {
        *error = file_error_other(TEXT("source path must be UTF-8"));
        return false;
    }
    *out = path;
    return true;
}
