// contract/cli/src/strings.rs
#include "driver.h"

static struct slice strings_base_missing(struct slice base, bool declared, struct slice_list tables);
static bool strings_load_tables(struct slice app_root, const struct manifest *manifest,
                                struct active_policy *policy, struct strings_strings **out,
                                struct compile_error_list *error);
static bool strings_read_table(struct slice path, struct active_policy *policy, struct slice root,
                               struct slice_slice_map *out, struct slice *error);

// The arm of a key that chooses its text: the locale whose text chooses it, and the argument it chooses by.
struct strings_choice {
    struct slice locale, name;
};
MAP(strings_choice_map, struct slice, struct strings_choice, slice_order);

// A refusal of the strings pass about `file`.
static struct compile_error strings_refusal(struct slice id, struct slice file, struct slice message) {
    return (struct compile_error){
        .pass = TEXT("strings"), .id = id, .message = message, .file = {true, file}};
}

// The argument that a message with arms chooses its text by, or none.
static struct slice_option strings_selector(struct slice text) {
    struct i18n_message message = {};
    struct slice reason = {};
    if (!i18n_compile_message(text, &message, &reason) || message.kind != I18N_MESSAGE_MATCH)
        return (struct slice_option){};
    return (struct slice_option){true, message.match.selector};
}

// The order of `PathBuf`, for `sort`.
static int strings_by_path(const void *a, const void *b) {
    return path_order(*(const struct slice *)a, *(const struct slice *)b);
}

// strings.rs:18-41
// The refusal of a base locale with no table names both repairs: the base's table, or
// `strings.base` naming a table the app has.
static struct slice strings_base_missing(struct slice base, bool declared, struct slice_list tables) {
    struct slice named =
        declared
            ? format("the base locale is `{}` (app.json's `strings.base`), and it has no table", base)
            : format("the base locale is `{}` (app.json names no `strings.base`), and it has no table", base);
    if (!tables.count)
        return format("{}: add `strings/{}.json`", named, base);
    if (tables.count == 1)
        return format(
            "{}: add `strings/{}.json`, or make `{}` the base with `\"strings\": {{ \"base\": \"{}\" }}` "
            "in app.json",
            named, base, tables.at[0], tables.at[0]);
    struct slice_list quoted = {};
    EACH (table, tables)
        PUSH(&quoted, format("`{}`", *table));
    return format(
        "{}: add `strings/{}.json`, or make one of {} the base, as in `\"strings\": {{ \"base\": \"{}\" }}` "
        "in app.json",
        named, base, slice_join(quoted, TEXT(", ")), tables.at[0]);
}

// strings.rs:72-77
bool strings_load_with_manifest(struct slice app_root, const struct manifest *manifest,
                                struct strings_strings **out, struct compile_error_list *error) {
    return strings_load_tables(app_root, manifest, nullptr, out, error);
}

// strings.rs:102-273
static bool strings_load_tables(struct slice app_root, const struct manifest *manifest,
                                struct active_policy *policy, struct strings_strings **out,
                                struct compile_error_list *error) {
    struct compile_error_list errors = {};
    struct json *strings = json_get(&manifest->json, TEXT("strings"));
    struct json *base_json = strings ? json_get(strings, TEXT("base")) : nullptr;
    struct slice_option declared = {};
    if (base_json) {
        struct slice text = {};
        if (!json_is_text(base_json, &text) || !strings_is_language_tag(text)) {
            PUSH(&errors,
                 strings_refusal(TEXT("strings-base"), path_join(app_root, TEXT("app.json")),
                                 TEXT("`strings.base` is a BCP 47 locale, as in \"en\" or \"pt-BR\"")));
            *error = errors;
            return false;
        }
        declared = (struct slice_option){true, text};
    }
    struct slice dir = path_join(app_root, TEXT("strings"));
    struct slice base = declared.some ? declared.value : TEXT("en");

    struct file_error failure = {};
    struct slice_list entries = {};
    bool listed;
    if (policy) {
        struct directory root = {};
        struct slice_list names = {};
        if (text_is_utf8(dir)) {
            listed = directory_root(dir, false, &root, &failure) && directory_names(&root, &names, &failure);
        } else {
            failure = file_error_other(TEXT("source path must be UTF-8"));
            listed = false;
        }
        EACH (name, names)
            PUSH(&entries, path_join(dir, *name));
    } else {
        struct directory_entry_list found = {};
        listed = directory_entries(dir, &found, &failure);
        EACH (entry, found)
            PUSH(&entries, entry->path);
    }
    if (!listed) {
        if (failure.kind == FILE_NOT_FOUND && !declared.some) {
            *out = nullptr;
            return true;
        }
        PUSH(&errors, strings_refusal(TEXT("strings-unreadable"), dir, failure.text));
        *error = errors;
        return false;
    }

    struct slice_list paths = {};
    EACH (path, entries) {
        struct slice_option extension = path_extension(*path);
        if (extension.some && slice_is(extension.value, "json"))
            PUSH(&paths, *path);
    }
    SORT(&paths, strings_by_path);

    struct slice_slice_slice_map_map tables = {};
    EACH (path, paths) {
        struct slice_option stem = path_file_stem(*path);
        struct slice locale = stem.some ? stem.value : (struct slice){};
        if (!strings_is_language_tag(locale)) {
            PUSH(&errors,
                 strings_refusal(TEXT("strings-locale"), *path,
                                 format("`{}` is not a BCP 47 locale; name a table as in `en.json` or "
                                        "`pt-BR.json`",
                                        locale)));
            continue;
        }
        bool second = false;
        EACH (have, tables)
            second |= slice_equal_ignore_case(have->key, locale);
        if (second) {
            PUSH(&errors,
                 strings_refusal(TEXT("strings-locale"), *path, format("a second table for `{}`", locale)));
            continue;
        }
        struct slice_slice_map table = {};
        struct slice reason = {};
        if (!strings_read_table(*path, policy, app_root, &table, &reason)) {
            PUSH(&errors, strings_refusal(TEXT("strings-table"), *path, reason));
            continue;
        }
        EACH (text, table) {
            struct i18n_message message = {};
            struct slice message_error = {};
            if (!i18n_compile_message(text->value, &message, &message_error))
                PUSH(&errors, strings_refusal(TEXT("strings-message"), *path,
                                              format("\"{}\": {}", text->key, message_error)));
        }
        slice_slice_slice_map_map_put(&tables, locale, table);
    }

    struct slice_slice_map *base_table = nullptr;
    struct slice base_name = {};
    EACH (table, tables)
        if (!base_table && slice_equal_ignore_case(table->key, base)) {
            base_name = table->key;
            base_table = &table->value;
        }
    if (!base_table) {
        struct slice_list keys = {};
        EACH (table, tables)
            PUSH(&keys, table->key);
        PUSH(&errors, strings_refusal(TEXT("strings-base-missing"), path_join(dir, format("{}.json", base)),
                                      strings_base_missing(base, declared.some, keys)));
        *error = errors;
        return false;
    }

    // The first table that chooses a key's text by a value says which value that is.
    struct strings_choice_map chosen = {};
    EACH (entry, *base_table) {
        struct slice_option name = strings_selector(entry->value);
        if (name.some)
            strings_choice_map_put(&chosen, entry->key, (struct strings_choice){base_name, name.value});
    }
    // A translation may lag the base, never lead it: a key or placeholder
    // the base lacks is a typo or a leftover no `t` could ever show.
    EACH (table, tables) {
        if (slice_equal(table->key, base_name))
            continue;
        struct slice locale = table->key;
        struct slice path = path_join(dir, format("{}.json", locale));
        EACH (entry, table->value) {
            struct slice *base_text = slice_slice_map_get(*base_table, entry->key);
            if (!base_text) {
                PUSH(&errors, strings_refusal(TEXT("strings-unknown-key"), path,
                                              format("\"{}\" is not in {}.json", entry->key, base_name)));
                continue;
            }
            struct i18n_message known = {};
            struct i18n_message names = {};
            struct slice reason = {};
            if (!i18n_compile_message(*base_text, &known, &reason)
                || !i18n_compile_message(entry->value, &names, &reason))
                continue;
            struct slice_option name = strings_selector(entry->value);
            if (name.some) {
                bool fresh = false;
                struct strings_choice *choice = strings_choice_map_entry(&chosen, entry->key, &fresh);
                if (fresh)
                    *choice = (struct strings_choice){locale, name.value};
                if (!slice_equal(choice->name, name.value))
                    PUSH(&errors,
                         strings_refusal(TEXT("strings-placeholder"), path,
                                         format("\"{}\" chooses its text by `${}`, and {}.json by `${}`",
                                                entry->key, name.value, choice->locale, choice->name)));
            }
            struct slice_list known_names = i18n_message_placeholders(&known);
            struct slice_list used = i18n_message_placeholders(&names);
            SORT(&used, slice_order);
            DEDUP(&used, slice_order);
            EACH (placeholder, used)
                if (!slice_list_has(known_names, *placeholder))
                    PUSH(&errors,
                         strings_refusal(TEXT("strings-placeholder"), path,
                                         format("\"{}\" has `{{{}}}`, which its {}.json text does not",
                                                entry->key, *placeholder, base_name)));
        }
    }
    // An arm of `key` is stored under `key`, U+001F and the arm's name.
    EACH (table, tables)
        EACH (key, table->value) {
            struct slice stem = {};
            struct slice after = {};
            if (slice_split_once(key->key, TEXT("\x1f"), &stem, &after)
                && strings_choice_map_has(chosen, stem))
                PUSH(&errors,
                     strings_refusal(TEXT("strings-table"), path_join(dir, format("{}.json", table->key)),
                                     format("rename {:?}: it cannot begin with a message that has arms, and "
                                            "then U+001F",
                                            key->key)));
        }
    if (errors.count) {
        *error = errors;
        return false;
    }
    *out = BOX(((struct strings_strings){base_name, tables}));
    return true;
}

// strings.rs:275-289
static bool strings_read_table(struct slice path, struct active_policy *policy, struct slice root,
                               struct slice_slice_map *out, struct slice *error) {
    struct u8_list bytes = {};
    struct file_error failure = {};
    if (!workspace_policy_read_app_bytes(policy, root, path, &bytes, &failure)) {
        *error = failure.text;
        return false;
    }
    struct json json = {};
    if (!json_parse(text_of_bytes(bytes), &json, error))
        return false;
    struct slice flat = TEXT("a table is one flat object of texts: { \"key\": \"text\" }");
    struct slice_json_map *members = json_is_object(&json);
    if (!members) {
        *error = flat;
        return false;
    }
    *out = (struct slice_slice_map){};
    EACH (member, *members) {
        struct slice text = {};
        if (!json_is_text(&member->value, &text)) {
            *error = flat;
            return false;
        }
        slice_slice_map_put(out, member->key, text);
    }
    return true;
}
