// contract/cli/src/sources/settings.rs
#include "../driver.h"

static const struct slice FILES_1[] = {TEXT(".env.local"), TEXT(".env")};
static const struct slice_list FILES = {(void *)FILES_1, 2, 0};

static bool settings_valid_base(struct slice value);
static bool settings_read_bases(struct slice root, const struct json *manifest,
                                struct slice_syntax_span_map reads, struct active_policy *policy,
                                struct slice_slice_map *out, struct compile_error *error);

// settings.rs:12-37
bool settings_declared(const struct json *manifest, struct slice_bool_map *out, struct slice *error) {
    *out = (struct slice_bool_map){};
    const struct json *env = json_get(manifest, TEXT("env"));
    if (!env)
        return true;
    struct json_list *entries = json_is_array(env);
    if (!entries) {
        *error = TEXT("List public settings in app.json env");
        return false;
    }
    EACH (entry, *entries) {
        struct slice name = {};
        if (!json_is_text(entry, &name)) {
            const struct json *named = json_get(entry, TEXT("name"));
            if (!named || !json_is_text(named, &name)) {
                *error = TEXT("Give each app.json env entry a name");
                return false;
            }
        }
        const struct json *flag = json_get(entry, TEXT("launch"));
        bool flag_value = false;
        bool launch = flag && json_is_bool(flag, &flag_value) && flag_value;
        bool valid = name.length > 0 && name.at[0] >= 'A' && name.at[0] <= 'Z';
        for (uint32_t i = 0; valid && i < name.length; i++) {
            char c = name.at[i];
            valid = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        }
        bool fresh = false;
        bool *launches = slice_bool_map_entry(out, name, &fresh);
        if (!valid || (launch && slice_starts(name, TEXT("EXACT_"))) || !fresh) {
            *error = format("Invalid or duplicate app.json env name {:?}", name);
            return false;
        }
        *launches = launch;
    }
    return true;
}

// settings.rs:52-85
bool settings_resolve(struct slice app, struct slice_list keys, struct active_policy *policy,
                      struct slice_slice_option_map *out, struct slice *error) {
    struct slice_slice_option_map values = {};
    EACH (name, keys) {
        struct slice_option value = environment(*name);
        if (value.some && !text_is_utf8(value.value)) {
            *error = format("Set {} to UTF-8 text", *name);
            return false;
        }
        slice_slice_option_map_put(&values, *name, value);
    }
    EACH (file, FILES) {
        bool all_set = true;
        EACH (entry, values) {
            all_set = all_set && entry->value.some;
        }
        if (all_set)
            break;
        struct slice path = {};
        struct file_error canonical_error = {};
        if (!path_canonical(path_join(app, *file), &path, &canonical_error)) {
            if (canonical_error.kind == FILE_NOT_FOUND)
                continue;
            *error = format("Keep {} inside the app directory", *file);
            return false;
        }
        if (!path_starts_with(path, app) || !path_is_file(path)) {
            *error = format("Keep {} inside the app directory", *file);
            return false;
        }
        struct slice text = {};
        struct file_error read_error = {};
        if (!workspace_policy_read_bounded_under(policy, app, path, false, &text, &read_error)) {
            *error = format("Cannot read {}: {}", *file, read_error.text);
            return false;
        }
        EACH (line, slice_lines(text)) {
            struct slice name = {};
            struct slice value = {};
            if (slice_split_once(*line, TEXT("="), &name, &value)) {
                struct slice_option *slot = slice_slice_option_map_get(values, slice_trim(name));
                if (slot && !slot->some)
                    *slot = (struct slice_option){true, slice_trim_of(slice_trim(value), TEXT("\"'"))};
            }
        }
    }
    *out = values;
    return true;
}

// settings.rs:115-125
static bool settings_valid_base(struct slice value) {
    for (uint32_t i = 0; i < value.length; i++) {
        char c = value.at[i];
        if (c == '{' || c == '}' || c == '?' || c == '#' || c == '\\' || c == '"' || c == '<' || c == '>')
            return false;
        // Every `%` is followed by two hex digits.
        if (c == '%'
            && (i + 2 >= value.length || !is_ascii_hex((uint8_t)value.at[i + 1])
                || !is_ascii_hex((uint8_t)value.at[i + 2])))
            return false;
    }
    for (uint32_t offset = 0; offset < value.length;) {
        uint32_t code = next_code_point(value, &offset);
        if (is_whitespace(code) || is_control(code))
            return false;
    }
    struct slice normalized = {};
    struct slice normalize_error = {};
    if (!url_normalize_http_origin(value, &normalized, &normalize_error))
        return false;
    struct grants_origin origin = {};
    struct slice origin_error = {};
    return grants_origin_of(value, &origin, &origin_error);
}

// settings.rs:127-129
struct compile_error settings_refused(struct syntax_span span, struct slice arg1) {
    return helpers_name_error(TEXT("source-line"), arg1, span);
}

// settings.rs:132-162
// Each setting `reads` names, with where it is read first, as an API base.
static bool settings_read_bases(struct slice root, const struct json *manifest,
                                struct slice_syntax_span_map reads, struct active_policy *policy,
                                struct slice_slice_map *out, struct compile_error *error) {
    *out = (struct slice_slice_map){};
    if (!reads.count)
        return true;
    struct syntax_span span = reads.at[0].value;
    struct slice_bool_map keys = {};
    struct slice message = {};
    if (!settings_declared(manifest, &keys, &message)) {
        *error = settings_refused(span, message);
        return false;
    }
    EACH (read, reads) {
        bool *declared = slice_bool_map_get(keys, read->key);
        if (declared && !*declared)
            continue;
        struct slice why =
            declared
                ? format("Remove launch from {} in app.json to fix the API base at build time", read->key)
                : format("Declare {} in app.json env", read->key);
        *error = settings_refused(read->value, why);
        return false;
    }
    struct slice_list names = {};
    EACH (read, reads) {
        PUSH(&names, read->key);
    }
    struct slice_slice_option_map values = {};
    if (!settings_resolve(root, names, policy, &values, &message)) {
        *error = settings_refused(span, message);
        return false;
    }
    struct slice_slice_map bases = {};
    EACH (entry, values) {
        if (!entry->value.some || !settings_valid_base(entry->value.value)) {
            *error = settings_refused(
                *slice_syntax_span_map_get(reads, entry->key),
                format("Set {} to an absolute HTTP(S) API base with an optional path prefix", entry->key));
            return false;
        }
        slice_slice_map_put(&bases, entry->key, entry->value.value);
    }
    *out = bases;
    return true;
}

// settings.rs:203-245
bool loader_load_api_bases(struct loader *self, struct compile_error_list *error) {
    struct slice_syntax_span_map reads = {};
    EACH (unit, self->units) {
        const struct v_next_syntax *vnext = ast_file_vnext(&unit->file);
        if (vnext) {
            EACH (pair, vnext->api_settings) {
                bool fresh = false;
                struct syntax_span *span = slice_syntax_span_map_entry(&reads, pair->first, &fresh);
                if (fresh)
                    *span = pair->second;
            }
        }
    }
    if (!reads.count)
        return true;
    struct syntax_span span = reads.at[0].value;
    struct slice root = self->manifest_root;
    struct active_policy *policy = self->cx->policy.some ? &self->cx->policy.value : nullptr;
    if (!self->sources.manifest.some) {
        struct manifest_u8_list_pair read = {};
        struct slice message = {};
        if (!manifest_read_with_source_in(root, policy, &read, &message)) {
            *error = LIST_OF(struct compile_error_list, settings_refused(span, message));
            return false;
        }
        self->sources.manifest = (struct manifest_option){true, read.first};
        self->sources.manifest_bytes = read.second;
    }
    const struct manifest *manifest = &self->sources.manifest.value;
    if (self->cx->observed_paths) {
        EACH (file, FILES) {
            PUSH(self->cx->observed_paths, path_join(root, *file));
        }
    }
    struct slice_slice_map bases = {};
    struct compile_error base_error = {};
    if (!settings_read_bases(root, &manifest->json, reads, policy, &bases, &base_error)) {
        *error = LIST_OF(struct compile_error_list, base_error);
        return false;
    }
    self->sources.api_bases = bases;
    EACH (unit, self->units) {
        EACH (source, unit->file.sources) {
            EACH (line, source->lines) {
                struct slice key = {};
                struct slice_option path = {};
                const struct source_word *words = line->words.at;
                if (line->words.count == 1 && words[0].kind == SOURCE_WORD_API_BASE) {
                    key = words[0].api_base;
                } else if (line->words.count == 2 && words[0].kind == SOURCE_WORD_API_BASE
                           && words[1].kind == SOURCE_WORD_QUOTED) {
                    key = words[0].api_base;
                    path = (struct slice_option){true, words[1].quoted};
                } else {
                    continue;
                }
                struct slice *base = slice_slice_map_get(self->sources.api_bases, key);
                if (!base)
                    UNREACHABLE("an API base is read in a line before its setting is resolved");
                struct source_word url = {.kind = SOURCE_WORD_QUOTED,
                                          .quoted = source_word_api_url(*base, path)};
                line->words = LIST_OF(struct source_word_list, url);
            }
        }
    }
    return true;
}
