// scene/images/generator/build.rs, native_build.rs and vector_build.rs
#include "catalogue.h"

static struct json_list *rows(struct json *table, const char *key) {
    struct json *value = json_get(table, slice_of(key));
    if (!value || value->kind != JSON_ARRAY)
        panic(format("Expected an array for scene table {}", key));
    return &value->array;
}

static struct slice text(const struct json *row, const char *key) {
    struct json field = json_member(row, slice_of(key));
    return field.kind == JSON_STRING ? field.string : TEXT("");
}

static uint32_t number(const struct json *table, struct slice key) {
    struct json field = json_member(table, key);
    if (field.kind != JSON_UNSIGNED || field.whole > UINT32_MAX)
        panic(format("Expected a 32-bit scene version for {}", key));
    return (uint32_t)field.whole;
}

static bool enabled(struct slice feature) {
    return cat_feature(slice_c(slice_ascii_upper(feature)));
}

static bool keep_field(const struct json *field) {
    const struct json *spec = json_at(field, 2);
    struct slice key = spec ? text(spec, "optional") : TEXT("");
    return !key.length || enabled(key);
}

// Moving an extension into the selected layout consumes it. Unselected extensions
// stay in the table so the C header can still emit its conditional layouts.
static bool select_fields(struct json *row, const char *key, const char *target, bool replace) {
    struct json *source = json_get(row, slice_of(key));
    if (!source || source->kind != JSON_ARRAY)
        return false;
    struct json fields = TAKE(source);
    if (replace)
        json_set(row, slice_of(target), fields);
    else
        EXTEND(rows(row, target), fields.array);
    json_set(row, TEXT("default_fields"), fields);
    return true;
}

static void select_layout(struct json *table) {
    bool popover = cat_feature("POPOVER_SIDE"), core = cat_feature("CORE_PRODUCT");
    bool keyboard = cat_feature("MAC_TYPE_SELECT"), layers = cat_feature("BACKGROUND_LAYERS");
    bool geometry = cat_feature("GEOMETRY_OBSERVERS"), interest = cat_feature("INTEREST");
    if (geometry) {
        struct json events = TAKE(json_get(table, TEXT("geometry_events")));
        EXTEND(rows(table, "native_events"), events.array);
    }
    EACH (row, *rows(table, "tables")) {
        if (popover)
            select_fields(row, "popover_side_fields", "native_fields", true);
        if (core)
            RETAIN(field, rows(row, "fields"), keep_field(field));
        if (keyboard)
            select_fields(row, "type_select_fields", "fields", false);
        if (layers)
            select_fields(row, "layer_fields", "fields", false);
        if (geometry)
            select_fields(row, "geometry_fields", "native_fields", false);
        if (interest && select_fields(row, "interest_fields", "native_fields", true)) {
            struct json range = TAKE(json_get(row, TEXT("interest_commands")));
            EACH (field, *rows(row, "fields")) {
                if (slice_is(json_at(field, 0)->string, "command"))
                    *json_at(field, 2) = range;
            }
        }
    }
    struct json_list native = {};
    EACH (entry, json_get(table, TEXT("native_style_groups"))->object)
        PUSH(&native, json_text(entry->key));
    json_set(json_get(table, TEXT("uikit_styles")), TEXT("native"), json_array(native));
}

static void omit(struct json *table, const char *key, const char *feature) {
    RETAIN(row, rows(table, key), !slice_is(text(row, "feature"), feature));
}

static void select_vectors(struct json *table, bool vectors, unsigned flavor) {
    if (!vectors) {
        omit(table, "tables", "vectors");
        return;
    }
    static const char *const versions[] = {
        "vector_version", "typography_vector_version", "native_vector_version", "admission_vector_version",
    };
    struct json version = json_member(table, slice_of(versions[flavor]));
    const char *keys[] = {"version", "core_version", "typography_version", "native_version", "admission_version"};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i) {
        struct json *current = json_get(table, slice_of(keys[i]));
        if (current && current->kind != JSON_NULL)
            *current = version;
    }
    EACH (row, *rows(table, "kinds")) {
        EACH (replacement, *rows(table, "vector_kinds")) {
            if (slice_equal(cat_name(row), cat_name(replacement))) {
                *row = *replacement;
                break;
            }
        }
    }
}

static void typography(struct json *table, const char *version) {
    json_set(table, TEXT("version"), json_member(table, slice_of(version)));
    EACH (row, *rows(table, "tables")) {
        struct json fields = json_member(row, TEXT("typography_fields"));
        if (fields.kind == JSON_ARRAY)
            EXTEND(rows(row, "fields"), fields.array);
    }
}

static void android_reader(struct json *table, bool native, bool admission, bool images) {
    if (!admission)
        omit(table, "tables", "admission");
    if (native) {
        struct slice key = admission ? TEXT("admission_version") : TEXT("native_version");
        json_set(table, TEXT("typography_version"), json_member(table, key));
    } else {
        const char *keys[] = {"tables", "records", "observations", "arenas"};
        for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i) {
            if (i < 2) {
                EACH (row, *rows(table, keys[i])) {
                    struct slice name = text(row, "standalone");
                    if (name.length && enabled(name))
                        json_set(row, TEXT("feature"), TAKE(json_get(row, TEXT("standalone"))));
                }
            }
            omit(table, keys[i], "native");
        }
        json_set(json_get(table, TEXT("uikit_styles")), TEXT("native"), JSON_LIST());
    }
    const char *options[] = {"sdui", "text_language", "scroll_clip", "hover_look", "scroll_zoom"};
    for (size_t i = 0; i < sizeof options / sizeof *options; ++i)
        if (!enabled(slice_of(options[i])))
            omit(table, "tables", options[i]);
    if (images || cat_feature("TYPOGRAPHY"))
        typography(table, "typography_version");
    else
        json_set(table, TEXT("version"), json_member(table, TEXT("core_version")));
    if (!images) {
        omit(table, "kinds", "images");
        omit(table, "tables", "images");
        omit(table, "records", "images");
        omit(table, "observations", "images");
    }
}

static bool keep_literal(const struct json *row) {
    if (!json_equal(json_member(row, TEXT("sparse_extension")), json_bool(true)))
        return true;
    struct slice name = text(row, "feature");
    return slice_in(name, "text_language", "scroll_clip", "hover_look", "scroll_zoom") && enabled(name);
}

static uint32_t schema(struct json *table) {
    uint32_t version = number(table, TEXT("version"));
    bool sparse = false;
    EACH (row, *rows(table, "tables")) {
        if (json_equal(json_member(row, TEXT("sparse_extension")), json_bool(true)))
            sparse = true;
        else if (sparse)
            panic(format("Non-sparse scene table {} follows a sparse extension", cat_name(row)));
        struct slice feature = text(row, "feature");
        if (slice_in(feature, "audio", "hatches", "shortcuts", "advisory", "markdown_labels",
                     "field_decorations", "access_sets"))
            version |= number(table, format("{}_version_bit", feature));
    }
    return version;
}

void cat_select(struct catalogue *cat, bool android, bool vectors) {
    cat->table = json_clone(cat->table);
    struct json *table = &cat->table;
    select_layout(table);
    if (android && cat_feature("HATCHES"))
        panic(TEXT("exact_hatches is UIKit-only and is not supported on Android"));
    if (!cat_feature("AUDIO"))
        omit(table, "tables", "audio");
    if (!cat_feature("HATCHES"))
        omit(table, "tables", "hatches");
    if (!cat_feature("FIELD_DECORATIONS")) {
        omit(table, "tables", "field_decorations");
        omit(table, "records", "field_decorations");
    }
    if (!cat_feature("ACCESS_SETS"))
        omit(table, "tables", "access_sets");
    EACH (row, *rows(table, "tables")) {
        struct json raises = json_member(row, TEXT("raises"));
        if (json_get(row, TEXT("raises_unless")) && !slice_is(text(&raises, "android"), "Nothing"))
            panic(format("{} must not raise the Android tier", cat_name(row)));
    }
    bool native = cat_feature("NATIVE"), admission = cat_feature("SCENE_ADMISSION");
    unsigned flavor = admission ? 3 : native ? 2 : cat_feature("TYPOGRAPHY") ? 1 : 0;
    // The dedicated vector headers omit Tier 2. A Tier 2 product with vectors
    // reads its ordinary admission headers from the runtime-selected catalogue.
    bool vector_headers = !android && vectors;
    select_vectors(table, vector_headers || cat_feature("VECTORS"), vector_headers ? 3 : flavor);
    if (vector_headers || !cat_feature("TIER2_TEXT"))
        omit(table, "tables", "tier2_text");
    if (android)
        android_reader(table, native, admission, cat_feature("CANVAS_IMAGES"));
    else
        typography(table, "admission_version");
    cat->version = schema(table);
    if (!android) {
        struct json_list *tables = rows(table, "tables");
        uint32_t before = tables->count;
        RETAIN(row, tables, keep_literal(row));
        json_set(table, TEXT("reserved_arrays"), json_u64(before - tables->count));
    }
}
