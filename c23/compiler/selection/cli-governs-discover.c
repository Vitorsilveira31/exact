// cli/governs/src/discover.rs
#include "cli-governs-internal.h"

static struct slice_option json_object_text(const struct json *object, struct slice key) {
    struct slice_option result = {};
    if (!object || object->kind != JSON_OBJECT)
        return result;
    const struct json *value = json_get(object, key);
    if (value && value->kind == JSON_STRING) {
        result.some = true;
        result.value = value->string;
    }
    return result;
}

static bool json_object_flag(const struct json *table, struct slice key, bool fallback) {
    if (!table || table->kind != JSON_OBJECT)
        return fallback;
    const struct json *value = json_get(table, key);
    if (value && value->kind == JSON_BOOL)
        return value->boolean;
    return fallback;
}

static bool manifest(struct slice dir, struct json *out, struct slice *error) {
    struct slice path = path_join(dir, TEXT("Cargo.toml"));
    struct slice text = {};
    struct file_error io = {};
    if (!file_read_text(path, &text, &io)) {
        *error = format("`{}`: {}", path, io.text);
        return false;
    }
    struct slice parse_error = {};
    if (!toml_parse(text, out, &parse_error)) {
        *error = format("`{}`: {}", path, governs_toml_message(parse_error));
        return false;
    }
    if (out->kind != JSON_OBJECT) {
        *error = format("`{}`: expected a table", path);
        return false;
    }
    return true;
}

static bool read_features(const struct json *manifest_json, struct slice_slice_list_map *out,
                          struct slice *error) {
    const struct json *value = json_get(manifest_json, TEXT("features"));
    if (!value)
        return true;
    if (value->kind != JSON_OBJECT) {
        *error = TEXT("invalid features: expected a table of string lists");
        return false;
    }
    EACH (member, value->object) {
        if (member->value.kind != JSON_ARRAY) {
            *error = TEXT("invalid features: expected a table of string lists");
            return false;
        }
        struct slice_list flags = {};
        EACH (item, member->value.array) {
            if (item->kind != JSON_STRING) {
                *error = TEXT("invalid features: expected a table of string lists");
                return false;
            }
            PUSH(&flags, item->string);
        }
        slice_slice_list_map_put(out, member->key, flags);
    }
    return true;
}

static struct slice replace_dash_underscore(struct slice text) {
    char *out = allocate(text.length + 1);
    for (uint32_t i = 0; i < text.length; i++)
        out[i] = text.at[i] == '-' ? '_' : text.at[i];
    return (struct slice){out, text.length};
}

// ---- lexer --------------------------------------------------------------------------

enum governs_token_kind : uint8_t {
    GOVERNS_TOKEN_IDENT,
    GOVERNS_TOKEN_ATTR,
    GOVERNS_TOKEN_INCLUDE,
    GOVERNS_TOKEN_OPEN,
    GOVERNS_TOKEN_CLOSE,
    GOVERNS_TOKEN_SEMI,
    GOVERNS_TOKEN_OTHER,
};
struct governs_token {
    enum governs_token_kind kind;
    struct slice text;
};
LIST(governs_token_list, struct governs_token);

static uint32_t scan_ident(struct slice text, uint32_t start) {
    uint32_t at = start;
    while (at < text.length) {
        uint32_t before = at;
        uint32_t code = next_code_point(text, &at);
        if (!(is_alphanumeric(code) || code == '_'))
            return before;
    }
    return text.length;
}

static uint32_t skip_block_comment(struct slice text, uint32_t i) {
    size_t depth = 0;
    while (i < text.length) {
        if (i + 1 < text.length && text.at[i] == '/' && text.at[i + 1] == '*') {
            depth++;
            i += 2;
        } else if (i + 1 < text.length && text.at[i] == '*' && text.at[i + 1] == '/') {
            depth--;
            i += 2;
            if (depth == 0)
                return i;
        } else {
            i++;
        }
    }
    return i;
}

static uint32_t skip_string(struct slice text, uint32_t i) {
    while (i < text.length) {
        if (text.at[i] == '\\')
            i += 1 + (i + 1 < text.length ? 1 : 0);
        else if (text.at[i] == '"')
            return i + 1;
        else
            i++;
    }
    return i;
}

static uint32_t skip_raw_string(struct slice text, uint32_t i, size_t hashes) {
    while (i < text.length) {
        if (text.at[i] == '"' && (size_t)i + 1 + hashes <= text.length) {
            bool all = true;
            for (size_t h = 0; h < hashes; h++)
                if (text.at[i + 1 + h] != '#') {
                    all = false;
                    break;
                }
            if (all)
                return i + 1 + (uint32_t)hashes;
        }
        i++;
    }
    return i;
}

static uint32_t skip_quote(struct slice text, uint32_t i) {
    if (i + 1 < text.length && text.at[i + 1] == '\\') {
        uint32_t j = i + 3;
        if (j > text.length)
            j = text.length;
        uint32_t found = slice_find(text, TEXT("'"), j);
        return found == NONE ? text.length : found + 1;
    }
    uint32_t after = i + 1;
    if (after >= text.length)
        return after;
    uint32_t at = after;
    next_code_point(text, &at);
    if (at < text.length && text.at[at] == '\'')
        return at + 1;
    return after;
}

static uint32_t skip_brackets(struct slice text, uint32_t i) {
    size_t depth = 0;
    while (i < text.length) {
        char c = text.at[i];
        if (c == '[') {
            depth++;
        } else if (c == ']') {
            depth--;
            if (depth == 0)
                return i + 1;
        } else if (c == '"') {
            i = skip_string(text, i + 1);
            continue;
        }
        i++;
    }
    return i;
}

static bool excluded_punctuation(unsigned char c) {
    switch (c) {
    case ':': case '<': case '>': case '(': case ')': case ',': case '!': case '-': case '&': case '*':
    case '.':
        return true;
    default:
        return false;
    }
}

static struct governs_token_list lex(struct slice text) {
    struct governs_token_list out = {};
    uint32_t i = 0;
    while (i < text.length) {
        unsigned char byte = (unsigned char)text.at[i];
        int next = i + 1 < text.length ? (unsigned char)text.at[i + 1] : -1;
        uint32_t at = i;
        uint32_t code = next_code_point(text, &at);
        uint32_t char_length = at - i;
        if (is_whitespace(code)) {
            i = at;
        } else if (byte == '/' && next == '/') {
            uint32_t end = slice_find(text, TEXT("\n"), i);
            i = end == NONE ? text.length : end;
        } else if (byte == '/' && next == '*') {
            i = skip_block_comment(text, i);
        } else if (byte == '"') {
            i = skip_string(text, i + 1);
        } else if (byte == '\'') {
            i = skip_quote(text, i);
        } else if (byte == '#' && (next == '[' || (next == '!' && i + 2 < text.length && text.at[i + 2] == '['))) {
            uint32_t open = i + (next == '[' ? 1 : 2);
            i = skip_brackets(text, open);
            if (next == '[') {
                if (open + 1 <= i) {
                    struct slice attr = slice_range(text, open + 1, i);
                    if (attr.length && attr.at[attr.length - 1] == ']')
                        attr.length--;
                    PUSH(&out, ((struct governs_token){GOVERNS_TOKEN_ATTR, attr}));
                }
            }
        } else if (is_alphabetic(code) || code == '_') {
            uint32_t start = i;
            i = scan_ident(text, at);
            struct slice word = slice_range(text, start, i);
            if (slice_is(word, "include") && i + 3 <= text.length && text.at[i] == '!'
                && text.at[i + 1] == '(' && text.at[i + 2] == '"') {
                uint32_t end = skip_string(text, i + 3);
                if (end < text.length && text.at[end] == ')') {
                    PUSH(&out, ((struct governs_token){GOVERNS_TOKEN_INCLUDE,
                                                       slice_range(text, i + 3, end - 1)}));
                    i = end + 1;
                    continue;
                }
            }
            if (slice_in(word, "r", "br", "cr")) {
                uint32_t j = i;
                while (j < text.length && text.at[j] == '#')
                    j++;
                size_t hashes = j - i;
                if (j < text.length && text.at[j] == '"') {
                    i = skip_raw_string(text, j + 1, hashes);
                    continue;
                }
                if (slice_is(word, "r") && hashes == 1 && j < text.length) {
                    uint32_t ident_at = j;
                    uint32_t ident_code = next_code_point(text, &ident_at);
                    if (is_alphabetic(ident_code) || ident_code == '_') {
                        i = scan_ident(text, ident_at);
                        PUSH(&out, ((struct governs_token){GOVERNS_TOKEN_IDENT, slice_range(text, j, i)}));
                        continue;
                    }
                }
            }
            if ((slice_is(word, "b") || slice_is(word, "c")) && i < text.length && text.at[i] == '"') {
                i = skip_string(text, i + 1);
            } else if (slice_is(word, "b") && i < text.length && text.at[i] == '\'') {
                i = skip_quote(text, i);
            } else {
                PUSH(&out, ((struct governs_token){GOVERNS_TOKEN_IDENT, word}));
            }
        } else if (is_digit((char)byte)) {
            i = scan_ident(text, i + 1);
        } else {
            if (!excluded_punctuation(byte)) {
                enum governs_token_kind kind = GOVERNS_TOKEN_OTHER;
                if (byte == '{')
                    kind = GOVERNS_TOKEN_OPEN;
                else if (byte == '}')
                    kind = GOVERNS_TOKEN_CLOSE;
                else if (byte == ';')
                    kind = GOVERNS_TOKEN_SEMI;
                PUSH(&out, ((struct governs_token){kind, {}}));
            }
            i += char_length;
        }
    }
    return out;
}

static struct slice attr_path(struct slice attr) {
    uint32_t end = attr.length;
    for (uint32_t i = 0; i < attr.length; i++)
        if (attr.at[i] == '(' || attr.at[i] == '=' || attr.at[i] == ']') {
            end = i;
            break;
        }
    return slice_trim(slice_to(attr, end));
}

static struct slice_option path_attribute(const struct slice_list *attrs) {
    struct slice_option result = {};
    EACH (attr, *attrs) {
        struct slice inner = slice_trim(*attr);
        if (!slice_starts(inner, TEXT("path")))
            continue;
        inner = slice_from(inner, 4);
        inner = slice_trim_start(inner);
        if (!inner.length || inner.at[0] != '=')
            continue;
        inner = slice_trim(slice_from(inner, 1));
        if (!inner.length || inner.at[0] != '"')
            continue;
        inner = slice_from(inner, 1);
        uint32_t quote = slice_find(inner, TEXT("\""), 0);
        if (quote == NONE)
            continue;
        result.some = true;
        result.value = slice_to(inner, quote);
        return result;
    }
    return result;
}

#define MAX_DEPTH 32

static void read_module(struct slice file, struct slice_list prefix, struct slice_option children,
                        struct governs_test_list *out, size_t depth) {
    if (depth > MAX_DEPTH)
        return;
    struct slice text = {};
    struct file_error error = {};
    if (!file_read_text(file, &text, &error))
        return;
    struct slice_option parent_option = path_parent(file);
    struct slice parent = parent_option.some ? parent_option.value : (struct slice){"", 0};
    struct slice children_value = {};
    if (children.some) {
        children_value = children.value;
    } else {
        struct slice_option stem_option = path_file_stem(file);
        struct slice stem = stem_option.some ? stem_option.value : (struct slice){"", 0};
        if (depth == 0 || slice_is(stem, "mod"))
            children_value = parent;
        else
            children_value = path_join(parent, stem);
    }
    struct governs_token_list tokens = lex(text);
    struct slice_list path = COPY(prefix);
    struct u32_list inline_stack = {};
    struct slice_list attrs = {};
    size_t braces = 0;
    for (uint32_t i = 0; i < tokens.count; i++) {
        const struct governs_token *token = &tokens.at[i];
        if (token->kind == GOVERNS_TOKEN_ATTR) {
            PUSH(&attrs, token->text);
            continue;
        }
        bool handled = false;
        if (token->kind == GOVERNS_TOKEN_OPEN) {
            braces++;
            handled = true;
        } else if (token->kind == GOVERNS_TOKEN_CLOSE) {
            if (inline_stack.count && inline_stack.at[inline_stack.count - 1] == braces) {
                inline_stack.count--;
                if (path.count)
                    path.count--;
            }
            if (braces)
                braces--;
            handled = true;
        } else if (token->kind == GOVERNS_TOKEN_INCLUDE) {
            struct slice target = path_join(parent, token->text);
            struct slice_option dir = path_parent(target);
            read_module(target, path, dir, out, depth + 1);
            handled = true;
        } else if (token->kind == GOVERNS_TOKEN_IDENT && i + 1 < tokens.count
                   && tokens.at[i + 1].kind == GOVERNS_TOKEN_IDENT
                   && (slice_is(token->text, "mod") || slice_is(token->text, "fn"))) {
            const struct governs_token *name_token = &tokens.at[i + 1];
            const struct governs_token *third = i + 2 < tokens.count ? &tokens.at[i + 2] : nullptr;
            if (slice_is(token->text, "mod") && third && third->kind == GOVERNS_TOKEN_OPEN) {
                PUSH(&inline_stack, (uint32_t)(braces + 1));
                PUSH(&path, name_token->text);
                handled = true;
            } else if (slice_is(token->text, "mod") && third && third->kind == GOVERNS_TOKEN_SEMI) {
                struct slice here = children_value;
                for (uint32_t p = prefix.count; p < path.count; p++)
                    here = path_join(here, path.at[p]);
                struct slice_option attr_path_value = path_attribute(&attrs);
                struct slice target = {};
                struct slice_option dir = {};
                if (attr_path_value.some) {
                    struct slice base = inline_stack.count ? here : parent;
                    target = path_join(base, attr_path_value.value);
                    dir = path_parent(target);
                } else {
                    struct slice flat = path_with_extension(path_join(here, name_token->text), TEXT("rs"));
                    target = path_is_file(flat) ? flat
                                                : path_join(path_join(here, name_token->text), TEXT("mod.rs"));
                }
                PUSH(&path, name_token->text);
                read_module(target, path, dir, out, depth + 1);
                if (path.count)
                    path.count--;
                handled = true;
            } else if (slice_is(token->text, "fn")) {
                bool is_test = false, ignored = false;
                EACH (attr, attrs) {
                    struct slice p = attr_path(*attr);
                    if (slice_is(p, "test") || slice_ends(p, TEXT("::test")))
                        is_test = true;
                    if (slice_is(p, "ignore"))
                        ignored = true;
                }
                if (is_test) {
                    PUSH(&path, name_token->text);
                    PUSH(out, ((struct governs_test){slice_join(path, TEXT("::")), ignored}));
                    if (path.count)
                        path.count--;
                }
                handled = true;
            }
        }
        if (!handled && token->kind == GOVERNS_TOKEN_IDENT)
            continue;
        attrs.count = 0;
    }
}

static void add_target(struct governs_package *out, enum governs_target_kind kind, struct slice name,
                       struct slice root, const struct json *table) {
    struct governs_target target = {
        .kind = kind,
        .name = name,
        .harness = json_object_flag(table, TEXT("harness"), true),
        .by_default = json_object_flag(table, TEXT("test"), kind != GOVERNS_TARGET_EXAMPLE),
    };
    if (table && table->kind == JSON_OBJECT) {
        const struct json *required = json_get(table, TEXT("required-features"));
        if (required && required->kind == JSON_ARRAY)
            EACH (item, required->array)
                if (item->kind == JSON_STRING)
                    PUSH(&target.required, item->string);
    }
    struct slice_list prefix = {};
    struct slice_option children = {};
    read_module(root, prefix, children, &target.tests, 0);
    PUSH(&out->targets, target);
}

static struct slice_slice_map auto_targets(struct slice dir) {
    struct slice_slice_map out = {};
    struct directory_entry_list entries = {};
    struct file_error error = {};
    if (!directory_entries(dir, &entries, &error))
        return out;
    EACH (entry, entries) {
        struct slice name = entry->name;
        if (name.length && name.at[0] == '.')
            continue;
        struct slice path = entry->path;
        if (path_is_directory(path)) {
            struct slice main = path_join(path, TEXT("main.rs"));
            if (path_is_file(main))
                slice_slice_map_put(&out, name, main);
        } else if (name.length >= 3 && slice_ends(name, TEXT(".rs"))) {
            slice_slice_map_put(&out, slice_to(name, name.length - 3), path);
        }
    }
    return out;
}

static bool slice_list_contains_slice(struct slice_list list, struct slice item) {
    EACH (each, list)
        if (slice_equal(*each, item))
            return true;
    return false;
}

bool governs_discover_package(struct slice dir, struct governs_package *out, struct slice *error) {
    struct json manifest_json = {};
    if (!manifest(dir, &manifest_json, error))
        return false;
    *out = (struct governs_package){};
    if (!read_features(&manifest_json, &out->features, error))
        return false;
    const struct json *package = json_get(&manifest_json, TEXT("package"));
    struct slice_option package_name = json_object_text(package, TEXT("name"));
    if (!package_name.some) {
        *error = TEXT("the manifest names no package");
        return false;
    }
    out->default_run = json_object_text(package, TEXT("default-run"));
    const struct json *edition = package && package->kind == JSON_OBJECT ? json_get(package, TEXT("edition")) : nullptr;
    bool modern = edition && !(edition->kind == JSON_STRING && slice_is(edition->string, "2015"));

    const struct json *lib = json_get(&manifest_json, TEXT("lib"));
    struct slice_option lib_path = json_object_text(lib, TEXT("path"));
    struct slice lib_root = path_join(dir, lib_path.some ? lib_path.value : TEXT("src/lib.rs"));
    if (path_is_file(lib_root))
        add_target(out, GOVERNS_TARGET_LIB, replace_dash_underscore(package_name.value), lib_root, lib);

    struct {
        struct slice key;
        enum governs_target_kind kind;
        struct slice dir_name;
    } groups[] = {
        {TEXT("bin"), GOVERNS_TARGET_BIN, TEXT("src/bin")},
        {TEXT("test"), GOVERNS_TARGET_TEST, TEXT("tests")},
        {TEXT("example"), GOVERNS_TARGET_EXAMPLE, TEXT("examples")},
    };
    for (size_t g = 0; g < sizeof groups / sizeof *groups; g++) {
        struct slice key = groups[g].key;
        enum governs_target_kind kind = groups[g].kind;
        struct slice_slice_map inferred = auto_targets(path_join(dir, groups[g].dir_name));
        if (kind == GOVERNS_TARGET_BIN) {
            struct slice main = path_join(dir, TEXT("src/main.rs"));
            if (path_is_file(main))
                slice_slice_map_put(&inferred, package_name.value, main);
        }
        struct slice_list paths = {};
        const struct json *declared_holder = json_get(&manifest_json, key);
        const struct json *declared = declared_holder && declared_holder->kind == JSON_ARRAY
                                           ? declared_holder
                                           : nullptr;
        if (declared) {
            EACH (item, declared->array) {
                struct slice_option name = json_object_text(item, TEXT("name"));
                if (!name.some) {
                    *error = format("unnamed {} target", key);
                    return false;
                }
                struct slice implicit = {};
                bool has_implicit = slice_slice_map_remove(&inferred, name.value, &implicit);
                struct slice_option path = json_object_text(item, TEXT("path"));
                struct slice root = {};
                if (path.some) {
                    root = path_join(dir, path.value);
                } else if (has_implicit) {
                    root = implicit;
                } else {
                    *error = format("no source for {} target `{}`", key, name.value);
                    return false;
                }
                add_target(out, kind, name.value, root, item);
                PUSH(&paths, root);
            }
        }
        struct slice auto_key = format("auto{}s", key);
        bool default_auto = modern || !declared;
        if (json_object_flag(package, auto_key, default_auto)) {
            EACH (entry, inferred) {
                if (slice_list_contains_slice(paths, entry->value))
                    continue;
                add_target(out, kind, entry->key, entry->value, nullptr);
            }
        }
    }
    return true;
}
