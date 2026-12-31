// cli/governs/src/copied.rs
#include "cli-governs-internal.h"

bool governs_copy_touches(const struct governs_copy *copy, struct slice path) {
    struct slice own = copy->path;
    while (own.length && own.at[own.length - 1] == '/')
        own.length--;
    if (slice_equal(path, own))
        return true;
    struct slice own_prefix = format("{}/", own);
    if (slice_starts(path, own_prefix))
        return true;
    if (!path.length)
        return true;
    struct slice path_prefix = format("{}/", path);
    return slice_starts(own, path_prefix);
}

// Returns false when malformed. `present` is false when the file does not exist.
static bool read_text(struct slice root, struct slice file, struct slice what, struct slice *out,
                      bool *present, struct governs_malformed *malformed) {
    *present = false;
    struct u8_list bytes = {};
    struct file_error error = {};
    if (!file_read(path_join(root, file), &bytes, &error)) {
        if (error.kind == FILE_NOT_FOUND)
            return true;
        malformed->file = file;
        malformed->message = format("{} cannot be read: {}", what, error.text);
        return false;
    }
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text)) {
        size_t valid = valid_utf8_length(bytes.count ? (const char *)bytes.at : "", bytes.count);
        malformed->file = file;
        malformed->message = format("{} is not UTF-8: byte {} is not valid", what, valid);
        return false;
    }
    *present = true;
    *out = text;
    return true;
}

static bool copy_field(const struct json *item, struct slice key, struct slice *out) {
    const struct json *value = json_get(item, key);
    if (!value)
        return false;
    if (value->kind != JSON_STRING)
        return false;
    *out = value->string;
    return true;
}

static bool parse_copy_file(struct slice text, struct slice file, struct governs_copy_list *out,
                            struct slice *error) {
    struct json doc = {};
    struct slice parse_error = {};
    if (!toml_parse(text, &doc, &parse_error)) {
        *error = governs_toml_message(parse_error);
        return false;
    }
    if (doc.kind != JSON_OBJECT) {
        *error = TEXT("expected a table");
        return false;
    }
    const struct json *copy = json_get(&doc, TEXT("copy"));
    if (!copy)
        return true;
    if (copy->kind != JSON_ARRAY) {
        *error = TEXT("invalid type for `copy`: expected an array");
        return false;
    }
    struct governs_copy_list parsed = {};
    EACH (item, copy->array) {
        if (item->kind != JSON_OBJECT) {
            *error = TEXT("invalid type for `copy`: expected a table");
            return false;
        }
        struct governs_copy entry = {};
        if (!copy_field(item, TEXT("path"), &entry.path)) {
            *error = json_get(item, TEXT("path")) ? TEXT("invalid type for `path`") : TEXT("missing field `path`");
            return false;
        }
        if (!copy_field(item, TEXT("from"), &entry.from)) {
            *error = json_get(item, TEXT("from")) ? TEXT("invalid type for `from`") : TEXT("missing field `from`");
            return false;
        }
        if (!copy_field(item, TEXT("oracle"), &entry.oracle)) {
            *error = json_get(item, TEXT("oracle")) ? TEXT("invalid type for `oracle`")
                                                    : TEXT("missing field `oracle`");
            return false;
        }
        if (!copy_field(item, TEXT("check"), &entry.check)) {
            *error = json_get(item, TEXT("check")) ? TEXT("invalid type for `check`")
                                                   : TEXT("missing field `check`");
            return false;
        }
        const struct json *gate = json_get(item, TEXT("gate"));
        if (!gate || gate->kind != JSON_BOOL) {
            *error = gate ? TEXT("invalid type for `gate`") : TEXT("missing field `gate`");
            return false;
        }
        entry.gate = gate->boolean;
        entry.file = file;
        PUSH(&parsed, entry);
    }
    EXTEND(out, parsed);
    return true;
}

void governs_copied_read(struct slice root, struct governs_copy_list *copies,
                         struct governs_malformed_list *malformed) {
    struct directory_entry_list entries = {};
    struct file_error error = {};
    if (!directory_entries(path_join(root, TEXT("copied")), &entries, &error)) {
        if (error.kind == FILE_NOT_FOUND)
            return;
        PUSH(malformed, ((struct governs_malformed){
                            TEXT("copied"),
                            format("the copy records cannot be listed: {}", error.text),
                         }));
        if (!entries.count)
            return;
    }
    struct slice_list names = {};
    EACH (entry, entries) {
        if (entry->name.length >= 5 && slice_ends(entry->name, TEXT(".toml")))
            PUSH(&names, entry->name);
    }
    SORT(&names, slice_order);
    EACH (name, names) {
        struct slice file = format("copied/{}", *name);
        struct slice text = {};
        bool present = false;
        struct governs_malformed failure = {};
        if (!read_text(root, file, TEXT("a copy record"), &text, &present, &failure)) {
            PUSH(malformed, failure);
            continue;
        }
        if (!present)
            continue;
        struct slice reason = {};
        if (!parse_copy_file(text, file, copies, &reason)) {
            PUSH(malformed, ((struct governs_malformed){
                                file,
                                format("a copy record is `[[copy]]` with path, from, oracle, check and gate: {}",
                                       reason),
                             }));
            continue;
        }
    }
}

static const struct json *owner_entry(const struct json *map, struct slice path) {
    const struct json *best = nullptr;
    size_t best_len = 0;
    struct slot {
        const struct json *value;
    };
    // A stack of values to visit, in the same order as the Rust Vec.
    struct json_ref_list stack = {};
    PUSH(&stack, map);
    while (stack.count) {
        const struct json *value = stack.at[--stack.count];
        if (!value)
            continue;
        if (value->kind == JSON_OBJECT) {
            const struct json *path_value = json_get(value, TEXT("path"));
            bool has_path = path_value && path_value->kind == JSON_STRING;
            if (has_path) {
                struct slice p = path_value->string;
                if (piece_table_under(path, p) && (!best || p.length > best_len)) {
                    best = value;
                    best_len = p.length;
                }
            }
            const struct json *paths = json_get(value, TEXT("paths"));
            if (paths && paths->kind == JSON_ARRAY) {
                EACH (item, paths->array) {
                    if (item->kind != JSON_STRING)
                        continue;
                    struct slice p = item->string;
                    if (piece_table_under(path, p) && (!best || p.length > best_len)) {
                        best = value;
                        best_len = p.length;
                    }
                }
            }
            EACH (member, value->object)
                PUSH(&stack, &member->value);
        } else if (value->kind == JSON_ARRAY) {
            EACH (item, value->array)
                PUSH(&stack, item);
        }
    }
    return best;
}

struct governs_owner governs_copied_owner(struct slice root, struct slice path) {
    struct governs_owner result = {};
    struct slice text = {};
    bool present = false;
    struct governs_malformed failure = {};
    if (!read_text(root, TEXT("owners.toml"), TEXT("the ownership map"), &text, &present, &failure)) {
        result.kind = GOVERNS_OWNER_MALFORMED;
        result.malformed = failure;
        return result;
    }
    if (!present) {
        result.kind = GOVERNS_OWNER_ABSENT;
        return result;
    }
    struct json value = {};
    struct slice parse_error = {};
    if (!toml_parse(text, &value, &parse_error)) {
        result.kind = GOVERNS_OWNER_MALFORMED;
        result.malformed.file = TEXT("owners.toml");
        result.malformed.message =
            format("the ownership map does not parse: {}", governs_toml_message(parse_error));
        return result;
    }
    result.kind = GOVERNS_OWNER_ENTRY;
    const struct json *entry = owner_entry(&value, path);
    result.entry = entry ? json_clone(*entry) : json_null();
    return result;
}
