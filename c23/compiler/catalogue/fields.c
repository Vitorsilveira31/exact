// scene/images/generator/build.rs
#include "catalogue.h"
#include <stdlib.h>

bool cat_feature(const char *name) {
    return getenv(slice_c(format("CARGO_CFG_EXACT_{}", name))) != nullptr;
}

struct slice cat_name(const struct json *value) {
    if (value && value->kind == JSON_OBJECT)
        value = json_get(value, TEXT("name"));
    if (!value || value->kind != JSON_STRING)
        UNREACHABLE("Expected a name in the scene catalogue");
    return value->string;
}

struct slice cat_camel(struct slice name) {
    struct builder out = {};
    bool start = true;
    for (uint32_t i = 0; i < name.length; i++) {
        char ch = name.at[i];
        if (ch == '-' || ch == '_') {
            start = true;
            continue;
        }
        put_byte(&out, start ? ascii_upper(ch) : ch);
        start = false;
    }
    return built(&out);
}

struct slice cat_swift_case(struct slice name) {
    return format("\x60{}\x60", slice_lower(slice_replace(name, TEXT("-"), TEXT(""))));
}

struct catalogue_fields cat_stored(const struct json *field) {
    struct catalogue_fields fields = {};
    struct slice name = cat_name(json_at(field, 0)), type = cat_name(json_at(field, 1));
    if (slice_in(type, "str", "list")) {
        PUSH(&fields, {format("{}_offset", name), TEXT("u32"), 1});
        PUSH(&fields, {format("{}_count", name), TEXT("u32"), 1});
    } else {
        const struct json *attrs = json_at(field, 2);
        uint64_t count = 1;
        if (attrs && json_get(attrs, TEXT("repeat"))
            && (!json_is_u64(json_get(attrs, TEXT("repeat")), &count) || count == 0 || count > 32))
            panic(format("Invalid repeat count in {}", name));
        PUSH(&fields, {name, type, (uint32_t)count});
    }
    return fields;
}

// Table and arena numbers remain stable when a sparse table is omitted.
struct catalogue_arrays cat_arrays(const struct json *table) {
    struct catalogue_arrays arrays = {};
    struct json reserved = json_member(table, TEXT("reserved_arrays"));
    uint32_t id = 0;
    for (unsigned sparse = 0; sparse < 2; sparse++) {
        EACH (row, json_member(table, TEXT("tables")).array) {
            if (json_member(row, TEXT("sparse_extension")).boolean != sparse)
                continue;
            struct slice name = cat_name(row);
            PUSH(&arrays, {cat_name(json_get(row, TEXT("rows"))), name,
                           format("ExactScene{}", name), id++, sparse});
        }
        if (sparse)
            id += (uint32_t)reserved.whole;
        EACH (arena, json_member(table, TEXT("arenas")).array) {
            if (json_member(arena, TEXT("sparse")).boolean != sparse)
                continue;
            PUSH(&arrays, {cat_name(arena), cat_name(json_get(arena, TEXT("rust"))),
                           cat_name(json_get(arena, TEXT("swift"))), id++, sparse});
        }
    }
    return arrays;
}
