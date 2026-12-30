// contract/cli/src/native.rs
#include "driver.h"

static bool native_hatch_table(const struct manifest *manifest, struct slice_slice_list_option_pair_list *out,
                               struct slice *error);
static struct compile_error_list native_check_words(struct slice_syntax_span_pair_list used,
                                                    const struct native_words *kind,
                                                    const struct manifest *manifest);
static bool native_check_modules(const struct ast_file *file, const struct manifest *manifest,
                                 struct slice_package_view_map packages, struct package_view_list *out,
                                 struct compile_error_list *error);

// native.rs:86-86
#define HATCH_PLATFORMS PLATFORMS

static bool native_hatch_never_reserved(struct slice word) {
    (void)word;
    return false;
}

// native.rs:595-601
const struct native_words NATIVE_WORDS_DATA = {
    TEXT("data"), TEXT("data-*"), {TEXT("data-"), TEXT("")}, TEXT("bake-undeclared-data"), dataset_reserved};

// native.rs:602-608
const struct native_words NATIVE_WORDS_HATCHES = {
    TEXT("hatches"),
    TEXT("hatch"),
    {TEXT("hatch=\""), TEXT("\"")},
    TEXT("bake-undeclared-hatch"),
    native_hatch_never_reserved,
};

static struct compile_error native_refusal(struct slice id, struct slice message, struct syntax_span span) {
    return (struct compile_error){.pass = TEXT("bake"), .id = id, .message = message, .span = span};
}

static int hatch_row_order(const void *a, const void *b) {
    return slice_u16_pair_compare(*(const struct slice_u16_pair *)a, *(const struct slice_u16_pair *)b);
}

// native.rs:54-70
bool native_roster(const struct manifest *manifest, struct slice_list *out, struct slice *error) {
    *out = (struct slice_list){};
    struct json *value = json_get(&manifest->json, TEXT("modules"));
    if (!value)
        return true;
    struct json_list *names = json_is_array(value);
    if (!names) {
        *error = TEXT("app.json `modules` is a list of custom-element tags");
        return false;
    }
    EACH (name, *names) {
        struct slice tag = {};
        if (!json_is_text(name, &tag) || !native_is_module_tag(tag)) {
            *error =
                format("app.json `modules`: {} is not a lowercase custom-element name", json_print(*name));
            return false;
        }
        PUSH(out, tag);
    }
    return true;
}

// native.rs:81-83
bool native_hatch_words(const struct manifest *manifest, struct slice_list *out, struct slice *error) {
    struct slice_slice_list_option_pair_list table = {};
    if (!native_hatch_table(manifest, &table, error))
        return false;
    *out = (struct slice_list){};
    EACH (row, table)
        PUSH(out, row->first);
    return true;
}

// native.rs:107-124
bool native_hatch_rows(const struct manifest *manifest, struct slice_u16_pair_list *out,
                       struct slice *error) {
    struct slice_slice_list_option_pair_list table = {};
    if (!native_hatch_table(manifest, &table, error))
        return false;
    *out = (struct slice_u16_pair_list){};
    EACH (row, table) {
        uint16_t mask = 0;
        if (row->second.some) {
            EACH (p, row->second.value)
                mask |= plan_hatch_platform_bit(*p);
        } else {
            EACH (p, HATCH_PLATFORMS)
                mask |= plan_hatch_platform_bit(*p);
        }
        PUSH(out, {row->first, mask});
    }
    SORT(out, hatch_row_order);
    return true;
}

// native.rs:544-580
// `app.json` `hatches`: `["word", …]`, every platform the app builds, or `{"word": ["ios",
// "web"], …}`, each word with the platforms that handle it.
static bool native_hatch_table(const struct manifest *manifest, struct slice_slice_list_option_pair_list *out,
                               struct slice *error) {
    *out = (struct slice_slice_list_option_pair_list){};
    struct json *hatches = json_get(&manifest->json, TEXT("hatches"));
    struct slice_json_map *table = hatches ? json_is_object(hatches) : nullptr;
    if (!table) {
        struct slice_list words = {};
        if (!native_words(manifest, &NATIVE_WORDS_HATCHES, &words, error))
            return false;
        EACH (word, words)
            PUSH(out, {*word, {}});
        return true;
    }
    EACH (entry, *table) {
        if (!dataset_is_word(entry->key)) {
            *error = format("app.json `hatches`: \"{}\" is not a word: lowercase words of letters and digits "
                            "joined by `-`",
                            entry->key);
            return false;
        }
        struct json_list *listed = json_is_array(&entry->value);
        if (!listed) {
            *error = format("app.json `hatches`: `{}` names its platforms as a list, as [\"ios\", \"web\"]",
                            entry->key);
            return false;
        }
        struct slice_list platforms = {};
        EACH (p, *listed) {
            struct slice text = {};
            bool is_text = json_is_text(p, &text);
            if (is_text && slice_list_has(platforms, text)) {
                *error = format("app.json `hatches`: `{}` lists `{}` twice", entry->key, text);
                return false;
            }
            if (!is_text || !slice_list_has(HATCH_PLATFORMS, text)) {
                *error = format("app.json `hatches`: `{}` names {}, which is not a platform ({})", entry->key,
                                json_print(*p), slice_join(HATCH_PLATFORMS, TEXT(", ")));
                return false;
            }
            PUSH(&platforms, text);
        }
        PUSH(out, {entry->key, {true, platforms}});
    }
    return true;
}

// native.rs:609-611
struct slice native_words_written(const struct native_words *self, struct slice word) {
    return format("`{}{}{}`", self->written.first, word, self->written.second);
}

// native.rs:614-639
bool native_words(const struct manifest *manifest, const struct native_words *kind, struct slice_list *out,
                  struct slice *error) {
    *out = (struct slice_list){};
    struct json *value = json_get(&manifest->json, kind->key);
    if (!value)
        return true;
    struct json_list *words = json_is_array(value);
    if (!words) {
        *error = format("app.json `{}` is a list of words", kind->key);
        return false;
    }
    struct slice_set seen = {};
    EACH (word, *words) {
        struct slice text = {};
        bool is_text = json_is_text(word, &text);
        if (is_text && !slice_set_add(&seen, text)) {
            *error = format("app.json `{}`: `{}` is listed twice", kind->key, text);
            return false;
        }
        if (is_text && dataset_is_word(text) && !kind->reserved(text)) {
            PUSH(out, text);
            continue;
        }
        if (is_text && dataset_is_word(text)) {
            *error =
                format("app.json `{}`: `{}` is written by the web host on its own elements", kind->key, text);
            return false;
        }
        *error =
            format("app.json `{}`: {} is not a word: lowercase words of letters and digits joined by `-`",
                   kind->key, json_print(*word));
        return false;
    }
    return true;
}

// native.rs:645-676
bool native_check(const struct ast_file *file, const struct manifest *manifest,
                  struct slice_package_view_map packages, const struct sources_sources *sources,
                  struct compile_error_list *undeclared, struct package_view_list *out,
                  struct compile_error_list *error) {
    struct package_view_list views = {};
    struct compile_error_list errors = {};
    if (!native_check_modules(file, manifest, packages, &views, &errors))
        views = (struct package_view_list){};
    struct slice_syntax_span_pair_list data = dataset_data_words(file);
    struct compile_error_list data_errors = native_check_words(data, &NATIVE_WORDS_DATA, manifest);
    EACH (e, data_errors) {
        if (slice_equal(e->id, NATIVE_WORDS_DATA.refusal))
            PUSH(undeclared, sources_sources_resolve(sources, *e));
        else
            PUSH(&errors, *e);
    }
    struct slice_syntax_span_pair_list hatches = dataset_hatch_words(file);
    struct compile_error_list hatch_errors = native_check_words(hatches, &NATIVE_WORDS_HATCHES, manifest);
    EACH (e, hatch_errors)
        PUSH(&errors, *e);
    if (errors.count) {
        struct compile_error_list resolved = {};
        EACH (e, errors)
            PUSH(&resolved, sources_sources_resolve(sources, *e));
        *error = resolved;
        return false;
    }
    *out = views;
    return true;
}

// native.rs:678-725
static struct compile_error_list native_check_words(struct slice_syntax_span_pair_list used,
                                                    const struct native_words *kind,
                                                    const struct manifest *manifest) {
    struct compile_error_list out = {};
    if (!used.count)
        return out;
    struct slice_list declared = {};
    struct slice message = {};
    bool ok = slice_is(kind->key, "hatches") ? native_hatch_words(manifest, &declared, &message)
                                             : native_words(manifest, kind, &declared, &message);
    if (!ok) {
        PUSH(&out, native_refusal(TEXT("app-manifest"), message, (struct syntax_span){}));
        return out;
    }
    struct slice_set seen = {};
    EACH (u, used) {
        if (!dataset_is_word(u->first) || kind->reserved(u->first) || slice_list_has(declared, u->first))
            continue;
        if (!slice_set_add(&seen, u->first))
            continue;
        struct slice_option near = spelling_suggestion(u->first, declared);
        struct slice hint =
            near.some ? format("; did you mean {}?", native_words_written(kind, near.value)) : TEXT("");
        struct slice listed =
            declared.count ? format("the app's words are {}", slice_join(declared, TEXT(", ")))
                           : format("the app declares no {} words (app.json `{}`)", kind->noun, kind->key);
        PUSH(&out, native_refusal(
                       kind->refusal,
                       format("{} is not declared: {}{}", native_words_written(kind, u->first), listed, hint),
                       u->second));
    }
    return out;
}

// native.rs:729-796
// Each module tag `file` places against the app's roster and the views its packages serve
// (`crate::package_views`); the package views it places.
static bool native_check_modules(const struct ast_file *file, const struct manifest *manifest,
                                 struct slice_package_view_map packages, struct package_view_list *out,
                                 struct compile_error_list *error) {
    struct slice_syntax_span_pair_list used = native_module_tags(file);
    if (!used.count) {
        *out = (struct package_view_list){};
        return true;
    }
    struct slice_list roster = {};
    struct slice message = {};
    if (!native_roster(manifest, &roster, &message)) {
        *error = LIST_OF(struct compile_error_list,
                         native_refusal(TEXT("app-manifest"), message, (struct syntax_span){}));
        return false;
    }
    EACH (entry, packages) {
        if (!slice_list_has(roster, entry->value.tag))
            continue;
        struct syntax_span span = {};
        EACH (u, used) {
            if (slice_equal(u->first, entry->value.tag)) {
                span = u->second;
                break;
            }
        }
        *error = LIST_OF(
            struct compile_error_list,
            native_refusal(TEXT("bake-view-twice"),
                           format("`{}` is declared by app.json `modules` and by {}: a tag is one per "
                                  "document, so take it out of `modules` or depend on another package",
                                  entry->value.tag, entry->value.package),
                           span));
        return false;
    }
    struct slice_list known = {};
    EACH (r, roster)
        PUSH(&known, *r);
    EACH (entry, packages)
        PUSH(&known, entry->key);
    struct package_view_list placed = {};
    struct compile_error_list errors = {};
    EACH (u, used) {
        struct package_view *view = slice_package_view_map_get(packages, u->first);
        if (view) {
            bool had = false;
            EACH (p, placed)
                had |= package_view_equal(p, view);
            if (!had)
                PUSH(&placed, *view);
        }
        if (slice_list_has(known, u->first))
            continue;
        struct slice_option near = spelling_suggestion(u->first, known);
        struct slice hint = near.some ? format("; did you mean `{}`?", near.value) : TEXT("");
        struct slice listed =
            known.count
                ? format("the app's modules and its packages' views are {}", slice_join(known, TEXT(", ")))
                : TEXT("the app declares no native modules (app.json `modules`) and depends on no "
                       "package that serves a view");
        struct slice_option standard = package_views_standard_with(u->first);
        struct slice add = standard.some
                               ? format("; Exact's `@exact/{}` package serves it (declare it in `app.json` "
                                        "dependencies)",
                                        standard.value)
                               : TEXT("");
        PUSH(&errors, native_refusal(TEXT("bake-unknown-module"),
                                     format("`{}` is not a native module of this app: {}{}{}", u->first,
                                            listed, hint, add),
                                     u->second));
    }
    if (errors.count) {
        *error = errors;
        return false;
    }
    *out = placed;
    return true;
}
