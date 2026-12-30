// modules/schema/src/local/release.rs and android/tool/src/native_views/protocol.rs
#include "apk-modules.h"
#include "apk-providers.h"
#include "../core-route/core-route.h"
#include "../location/reason.h"

bool apk_valid_scheme(struct slice scheme) {
    if (!scheme.length || !is_ascii_letter((unsigned char)scheme.at[0]))
        return false;
    for (uint32_t i = 1; i < scheme.length; ++i) {
        unsigned char c = scheme.at[i];
        if (!is_ascii_alphanumeric(c) && c != '+' && c != '.' && c != '-')
            return false;
    }
    return true;
}

static bool valid_template(struct slice url) {
    if (!slice_starts(url, TEXT("/")) || slice_starts(url, TEXT("//")) || slice_count(url, TEXT("%s")) != 1)
        return false;
    for (uint32_t i = 0; i < url.length;) {
        uint32_t c = next_code_point(url, &i);
        if (c == '#' || c == '\\' || c == 0x2028 || c == 0x2029 || is_control(c))
            return false;
    }
    return true;
}

bool apk_protocol_routes(const struct json *manifest, struct slice_slice_map *out, struct slice *error) {
    *out = (struct slice_slice_map){};
    const struct json *handlers = json_get(manifest, TEXT("protocol_handlers"));
    if (!handlers)
        return true;
    if (handlers->kind != JSON_ARRAY) {
        *error = TEXT("app.json protocol_handlers must be an array");
        return false;
    }
    struct slice_set seen = {};
    EACH (handler, handlers->array) {
        struct json name = json_member(handler, TEXT("protocol"));
        struct json url = json_member(handler, TEXT("url"));
        const struct json *archive = json_get(handler, TEXT("distribution_only"));
        struct slice scheme = name.kind == JSON_STRING ? slice_ascii_lower(name.string) : TEXT("");
        if (!apk_valid_scheme(scheme) || !slice_set_add(&seen, scheme) || url.kind != JSON_STRING
            || !valid_template(url.string) || (archive && archive->kind != JSON_BOOL)) {
            *error = format("app.json protocol_handlers[{}]: use a unique scheme and an absolute app path "
                            "with one %s", handler - handlers->array.at);
            return false;
        }
        if (!(archive && archive->boolean) && !slice_in(scheme, "http", "https"))
            slice_slice_map_put(out, scheme, url.string);
    }
    return true;
}

// contract/cli/src/native.rs. An app's fallback page cannot stand in for a protocol destination.
bool apk_validate_protocol(const struct plan *plan, struct slice_slice_map routes, bool *document,
                            struct slice *error) {
    bool fallback = false;
    EACH (route, plan->routes)
        fallback |= route->notfound;
    struct route_table table = {};
    if (fallback && routes.count)
        table = core_route_route_table(plan);
    EACH (pair, routes) {
        struct slice example = url_encode_uri_component(format("{}://example/item?x=1", pair->key));
        struct slice raw = slice_replace(pair->value, TEXT("%s"), example);
        struct model_refusal refusal;
        struct slice route, why;
        if (!core_route_canonical_url(plan, (struct slice_option){true, raw}, &route, &refusal))
            why = format("{}: {}", model_reason_name(refusal.reason), refusal.detail);
        else if (fallback && !route_table_matches_pattern(&table, route).some)
            why = TEXT("only the notfound route matches");
        else
            continue;
        *error = format("app.json protocol_handlers: {} cannot open {} ({}). Declare the destination "
                        "in routes and pass %s in a string query parameter.", pair->key, pair->value, why);
        return false;
    }
    *document = (routes.count || apk_push_used(plan)) && select_android_windows(plan);
    return true;
}
