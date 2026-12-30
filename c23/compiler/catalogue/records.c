// scene/images/generator/build.rs, native_build.rs, codegen_layout.rs and codegen_entry.rs
#include "catalogue.h"

static struct json_list rows(const struct json *row, struct slice key) {
    struct json value = json_member(row, key);
    return value.kind == JSON_ARRAY ? value.array : (struct json_list){};
}

static struct slice c_type(struct slice type) {
    if (slice_is(type, "u64"))
        return TEXT("uint64_t");
    if (slice_is(type, "i64"))
        return TEXT("int64_t");
    if (slice_is(type, "f32"))
        return TEXT("float");
    if (slice_is(type, "u32"))
        return TEXT("uint32_t");
    return format("ExactScene{}", type);
}

static bool defaulted(struct json_list defaults, struct slice name) {
    EACH (field, defaults)
        if (slice_equal(cat_name(json_at(field, 0)), name))
            return true;
    return false;
}

static void member(struct builder *header, struct builder *records, const struct catalogue_field *field,
                   struct slice optional, struct json_list defaults) {
    struct slice name = field->name, type = field->type;
    if (field->count == 1) {
        if (optional.length)
            put_format(header, "#ifndef EXACT_NO_{}\n", slice_ascii_upper(optional));
        put_format(header, "{} {};\n", c_type(type), name);
        if (optional.length)
            put(header, TEXT("#endif\n"));
    } else {
        put_format(header, "{} {}[{}];\n", c_type(type), name, field->count);
    }
    if (!records)
        return;
    if (optional.length)
        put(records, TEXT("#[serde(default, skip_serializing_if = \"is_zero\")]\n"));
    else if (defaulted(defaults, name))
        put(records, TEXT("#[serde(default)]\n"));
    if (field->count == 1)
        put_format(records, "pub {}: {},\n", name, type);
    else
        put_format(records, "pub {}: [{}; {}],\n", name, type, field->count);
}

static void record(struct catalogue *cat, const struct json *row, bool native, const struct json *additional) {
    struct slice name = cat_name(row);
    struct json_list fields[] = {
        rows(row, TEXT("fields")),
        native ? rows(row, TEXT("native_fields")) : (struct json_list){},
        additional ? additional->array : (struct json_list){},
    };
    struct json_list defaults = rows(row, TEXT("default_fields"));
    // The optional branch is for the C importer. Observation reads only the selected layout.
    struct builder *records = additional ? nullptr : &cat->records;
    if (records)
        put_format(records, "pub struct {} {{\n", name);
    put_format(&cat->header, "typedef struct ExactScene{} {{\n", name);
    for (unsigned i = 0; i < sizeof fields / sizeof *fields; ++i) {
        EACH (field, fields[i]) {
            const struct json *options = json_at(field, 2);
            struct slice optional = {};
            if (!i && options) {
                struct json key = json_member(options, TEXT("optional"));
                if (json_is_text(&key, &optional) && !slice_is(cat_name(json_at(field, 1)), "u32"))
                    panic(TEXT("An optional scene field must be u32"));
            }
            EACH (stored, cat_stored(field))
                member(&cat->header, records, stored, optional, defaults);
        }
    }
    put_format(&cat->header, "}} ExactScene{};\n", name);
    if (records)
        put(records, TEXT("}\n"));
}

static bool optional_record(struct catalogue *cat, const struct json *row) {
    static const struct {
        struct slice key, flag;
    } options[] = {
        {TEXT("geometry_fields"), TEXT("EXACT_GEOMETRY_OBSERVERS")},
        {TEXT("type_select_fields"), TEXT("EXACT_MAC_TYPE_SELECT")},
        {TEXT("layer_fields"), TEXT("EXACT_BACKGROUND_LAYERS")},
        {TEXT("popover_side_fields"), TEXT("EXACT_POPOVER_SIDE")},
        {TEXT("interest_fields"), TEXT("EXACT_INTEREST")},
    };
    for (unsigned i = 0; i < sizeof options / sizeof *options; ++i) {
        const struct json *fields = json_get(row, options[i].key);
        if (!fields || fields->kind != JSON_ARRAY)
            continue;
        put_format(&cat->header, "#ifdef {}\n", options[i].flag);
        record(cat, row, true, fields);
        if (slice_is(options[i].key, "geometry_fields")) {
            EACH (event, rows(&cat->table, TEXT("geometry_events"))) {
                struct slice name = slice_ascii_upper(cat_name(json_at(event, 0)));
                put_format(&cat->header, "#define EXACT_GEOMETRY_{} {}U\n", name, json_at(event, 1)->whole);
            }
        }
        put(&cat->header, TEXT("#else\n"));
        return true;
    }
    return false;
}

static void extensions(struct catalogue *cat, const struct json *row) {
    struct json shift = json_member(row, TEXT("accent_shift"));
    if (shift.kind == JSON_UNSIGNED)
        put_format(&cat->swift,
                   "extension ExactSceneBorderPattern {{\n"
                   "    var accentMask: UInt32 {{ styles >> {} }}\n"
                   "    var patterns: UInt32 {{ styles & ((1 << {}) - 1) }}\n"
                   "}}\n", shift.whole, shift.whole);
    struct json flags = json_member(row, TEXT("order_flags"));
    if (flags.kind != JSON_OBJECT)
        return;
    uint64_t guard = json_member(&flags, TEXT("backGuarded")).whole;
    uint64_t live = json_member(&flags, TEXT("presenterLive")).whole;
    put_format(&cat->swift,
               "extension ExactScene{} {{\n"
               "    var backGuarded: Bool {{ order & (1 << {}) != 0 }}\n"
               "    var presenterLive: Bool {{ modal_group != 0 && order & (1 << {}) != 0 }}\n"
               "    var paneHidden: Bool {{ modal_group == 0 && order & (1 << {}) != 0 }}\n"
               "    var stackOrder: UInt32 {{ order & ~((1 << {}) | (1 << {})) }}\n"
               "}}\n", cat_name(row), guard, live, live, guard, live);
    put_format(&cat->header,
               "#define EXACT_SCENE_ENTRY_BACK_GUARDED ((uint32_t)1 << {})\n"
               "#define EXACT_SCENE_ENTRY_PRESENTER_LIVE ((uint32_t)1 << {})\n", guard, live);
}

void cat_records(struct catalogue *cat) {
    struct json_list tables = rows(&cat->table, TEXT("tables"));
    bool native = false;
    EACH (row, tables) {
        struct json feature = json_member(row, TEXT("feature"));
        if (feature.kind == JSON_STRING && slice_is(feature.string, "native")) {
            native = true;
            break;
        }
    }
    struct json_list groups[] = {rows(&cat->table, TEXT("records")), tables};
    for (unsigned i = 0; i < sizeof groups / sizeof *groups; ++i) {
        EACH (row, groups[i]) {
            bool conditional = native && optional_record(cat, row);
            record(cat, row, native, nullptr);
            if (conditional)
                put(&cat->header, TEXT("#endif\n"));
            extensions(cat, row);
        }
    }
}
