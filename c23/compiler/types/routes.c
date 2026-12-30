// contract/types/src/routes.rs
#include "types.h"

static bool routes_raw_byte(uint8_t byte);
static uint8_t routes_hex_digit(char digit);
static bool routes_fresh_mount_name(struct slice_set *seen, struct slice name, const struct route_decl *row,
                                    struct type_error *error);

// routes.rs:34-49
struct route_table routes_table(const struct routes_decl *routes) {
    struct route_table table = {};
    for (uint32_t i = 0; i < routes->rows.count; i++) {
        const struct route_decl *row = &routes->rows.at[i];
        struct route_route route = {
            .name = row->name,
            .pattern = row->pattern,
            .parent = row->parent,
            .tab = row->tab,
            .notfound = row->notfound,
        };
        PUSH(&table.routes, route);
    }
    return table;
}

// routes.rs:57-93
struct slice_option routes_escape_spelling(struct slice pattern) {
    struct builder spelled = {};
    struct slice_option said = {};
    for (uint32_t i = 0; i < pattern.length;) {
        bool is_escape = pattern.at[i] == '%' && i + 3 <= pattern.length
                         && is_ascii_hex((uint8_t)pattern.at[i + 1])
                         && is_ascii_hex((uint8_t)pattern.at[i + 2]);
        if (!is_escape) {
            put_byte(&spelled, pattern.at[i]);
            i++;
            continue;
        }
        struct slice escape = {pattern.at + i, 3};
        uint8_t byte = routes_hex_digit(pattern.at[i + 1]) * 16 + routes_hex_digit(pattern.at[i + 2]);
        if (routes_raw_byte(byte)) {
            if (!said.some)
                said = (struct slice_option){
                    true, format("`{}` escapes `{}`, which a URL carries as itself", escape, CHAR(byte))};
            put_byte(&spelled, (char)byte);
        } else {
            bool lower =
                is_ascii_lower((uint8_t)pattern.at[i + 1]) || is_ascii_lower((uint8_t)pattern.at[i + 2]);
            struct slice upper = slice_ascii_upper(escape);
            if (lower && !said.some)
                said = (struct slice_option){true, format("a browser writes `{}` as `{}`", escape, upper)};
            put(&spelled, upper);
        }
        i += 3;
    }
    if (!said.some)
        return (struct slice_option){};
    return (struct slice_option){
        true,
        format("{}; the router matches a path only as written, while a host serves both spellings alike: "
               "write `{}`",
               said.value, built(&spelled))};
}

// routes.rs:96-152
bool routes_check_table(const struct ast_file *file, const struct route_table *table,
                        struct type_error *error) {
    if (!file->routes.some)
        return true;
    const struct routes_decl *routes = &file->routes.value;
    uint32_t count = routes->rows.count < table->routes.count ? routes->rows.count : table->routes.count;
    for (uint32_t i = 0; i < count; i++) {
        const struct route_decl *row = &routes->rows.at[i];
        if (!row->mount.some)
            continue;
        const struct route_route *route = &table->routes.at[i];
        struct slice_set seen = {};
        struct slice_list captures = route_route_captures(route);
        for (uint32_t c = 0; c < captures.count; c++)
            if (!routes_fresh_mount_name(&seen, captures.at[c], row, error))
                return false;
        for (uint32_t q = 0; q < row->query_params.count; q++)
            if (!routes_fresh_mount_name(&seen, row->query_params.at[q].name, row, error))
                return false;
    }
    struct check_error check = {};
    if (!route_table_check(table, &check)) {
        struct slice id = TEXT("route-pattern");
        if (slice_in(check.code, "route-duplicate", "route-shadowed", "route-parent-param", "route-root"))
            id = check.code;
        const struct route_decl *row =
            check.route < routes->rows.count ? &routes->rows.at[check.route] : nullptr;
        struct slice_option pair = {};
        if (slice_is(id, "route-shadowed"))
            pair = reserved_conflict(file, table, table->routes.at[check.route].name);
        struct slice message = check.message;
        if (pair.some)
            message = pair.value;
        else if (row && row->mount.some)
            message = format("{}. Check the fragment mounted at {}", check.message,
                             syntax_span_text(row->mount.value));
        return sink_err(id, message, row ? row->span : routes->span, error);
    }
    // A route with `pages=` claims the pages of its list, which the pass with evaluated domains supplies.
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (vnext && !external_paths_is_empty(&vnext->external_paths)) {
        const struct external_paths *paths = &vnext->external_paths;
        for (uint32_t i = 0; i < count; i++) {
            const struct route_decl *row = &routes->rows.at[i];
            const struct route_route *route = &table->routes.at[i];
            bool pages = false;
            for (uint32_t f = 0; f < row->fields.count && !pages; f++)
                pages = slice_is(row->fields.at[f].name, "pages");
            if (!pages)
                continue;
            struct slice_option message =
                guards_external_conflict(paths, row->pattern, false, route->allowed_values, true);
            if (message.some)
                return sink_err(TEXT("route-pattern"), message.value, row->span, error);
        }
    }
    return true;
}

// Whether a byte is printable ASCII that a path carries as itself: not `%` or `/`, which an escape alone
// means, and not a character that `canonical` escapes.
static bool routes_raw_byte(uint8_t byte) {
    struct slice excluded = TEXT("%/\\:?#*(){}+\"<>^`|");
    char c = (char)byte;
    return byte >= 0x21 && byte <= 0x7e && slice_find(excluded, (struct slice){&c, 1}, 0) == NONE;
}

static uint8_t routes_hex_digit(char digit) {
    if (digit >= 'a')
        return digit - 'a' + 10;
    if (digit >= 'A')
        return digit - 'A' + 10;
    return digit - '0';
}

// Adds a capture or query name of a mounted row; a name the row already has is an error.
static bool routes_fresh_mount_name(struct slice_set *seen, struct slice name, const struct route_decl *row,
                                    struct type_error *error) {
    if (slice_set_add(seen, name))
        return true;
    return sink_err(TEXT("route-pattern"),
                    format("Rename `{}` in `{}` mounted at {} to avoid shadowing another parameter", name,
                           row->name, syntax_span_text(row->mount.value)),
                    row->span, error);
}
