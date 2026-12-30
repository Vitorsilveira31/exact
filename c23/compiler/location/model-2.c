// location/src/model.rs
#include "location.h"

static bool model_check_static_paths(struct model_route_list rows, struct slice_static_pages_map pages,
                                     struct model_refusal *error);
static bool model_routes_check_row_params(const struct model_routes *self, const struct model_route *row,
                                          struct slice_model_parameter_map params, bool ancestor,
                                          bool reject_shadowed, bool *out, struct model_refusal *error);
static bool model_routes_validate_at(const struct model_routes *self, const struct model_location *v,
                                     size_t depth, size_t *count, struct model_place place,
                                     struct model_refusal *error);

static bool invalid_table_error(struct slice name, struct model_refusal *error) {
    *error = model_invalid_table(name);
    return false;
}

// The visit callbacks count the work of a debug build only; a release build visits nothing.
static void no_visit(void *) {}

// The literal text of each segment of a pattern.
static struct slice_list pattern_literals(struct slice pattern) {
    struct slice_list out = {};
    EACH (part, model_parts(pattern))
        PUSH(&out, model_literal(*part));
    return out;
}

static const struct location_model_param *find_param(struct location_model_param_list params,
                                                     struct slice name) {
    for (uint32_t i = 0; i < params.count; i++)
        if (slice_equal(params.at[i].name, name))
            return &params.at[i];
    return nullptr;
}

static bool places_contain(struct model_place_list places, struct model_place place) {
    for (uint32_t i = 0; i < places.count; i++)
        if (model_place_equal(places.at[i], place))
            return true;
    return false;
}

// Whether a segment `:name` of the pattern captures `name`.
static bool pattern_captures(struct slice pattern, struct slice name) {
    EACH (part, model_parts(pattern)) {
        struct slice capture;
        if (slice_strip_prefix(*part, TEXT(":"), &capture) && slice_equal(capture, name))
            return true;
    }
    return false;
}

static bool any_capture(struct slice_list parts) {
    for (uint32_t i = 0; i < parts.count; i++)
        if (slice_starts(parts.at[i], TEXT(":")))
            return true;
    return false;
}

// A capture name is a contract identifier: a letter, `_` or `$` first, then letters, digits, `_` or `$`.
static bool capture_name(struct slice name) {
    uint32_t first = slice_first(name);
    if (first == NONE || !(is_ascii_letter(first) || first == '_' || first == '$'))
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        uint8_t b = name.at[i];
        if (!(is_ascii_alphanumeric(b) || b == '_' || b == '$'))
            return false;
    }
    return true;
}

static bool contract_name(struct slice name) {
    EACH (part, slice_split(name, TEXT(".")))
        if (!model_contract_identifier(*part))
            return false;
    return true;
}

// A parameter list repeats a name, or has an empty one.
static bool params_repeat_or_empty(struct location_model_param_list params) {
    for (uint32_t j = 0; j < params.count; j++)
        if (!params.at[j].name.length || find_param(SUBLIST(params, 0, j), params.at[j].name))
            return true;
    return false;
}

// An enum parameter has values, none empty and none repeated. A name starting with `_` must be a capture.
static bool param_declaration_bad(const struct model_route *row, const struct location_model_param *p) {
    if (p->kind.kind == MODEL_KIND_ENUM) {
        struct slice_list values = p->kind.enum_;
        if (!values.count)
            return true;
        for (uint32_t i = 0; i < values.count; i++)
            if (!values.at[i].length || slice_list_has(SUBLIST(values, 0, i), values.at[i]))
                return true;
    }
    return slice_starts(p->name, TEXT("_")) && !pattern_captures(row->pattern, p->name);
}

static bool places_invalid(struct model_place_list places) {
    for (uint32_t i = 0; i < places.count; i++) {
        if (places_contain(SUBLIST(places, 0, i), places.at[i]))
            return true;
        if (places.at[i].kind == MODEL_PLACE_OUTLET && !model_identifier(places.at[i].outlet))
            return true;
    }
    return false;
}

static bool outlets_invalid(struct slice_list outlets) {
    for (uint32_t i = 0; i < outlets.count; i++)
        if (!model_identifier(outlets.at[i]) || slice_list_has(SUBLIST(outlets, 0, i), outlets.at[i]))
            return true;
    return false;
}

// A required parameter of an ancestor must be required, with the same kind, on the destination too.
static bool ancestor_param_unmet(const struct model_route *row, const struct location_model_param *p) {
    if (!p->required)
        return false;
    const struct location_model_param *q = find_param(row->params, p->name);
    return !(q && q->required && model_kind_equal(q->kind, p->kind));
}

static bool declared_outlet(struct slice_list outlets, struct slice name, struct slice *out) {
    EACH (declared, outlets)
        if (slice_equal(*declared, name)) {
            *out = *declared;
            return true;
        }
    return false;
}

// The fix a parameter value needs, or none when the value is exact and well formed.
static struct slice_option parameter_fix(const struct model_route *row, struct slice name,
                                         const struct model_parameter *value) {
    switch (value->kind) {
    case MODEL_PARAMETER_SAFE_UINT:
        if (value->safe_uint > SAFE_INT_MAX)
            return (struct slice_option){
                true, TEXT("use an exact binary64 unsigned integer (0..=9007199254740991)")};
        break;
    case MODEL_PARAMETER_SAFE_INT: {
        uint64_t magnitude = value->safe_int < 0 ? 0 - (uint64_t)value->safe_int : (uint64_t)value->safe_int;
        if (magnitude > SAFE_INT_MAX)
            return (struct slice_option){true, TEXT("use an exact binary64 signed integer "
                                                    "(-9007199254740991..=9007199254740991)")};
        break;
    }
    case MODEL_PARAMETER_TEXT:
        if (pattern_captures(row->pattern, name) && !model_valid_path_text(value->text))
            return (struct slice_option){true, TEXT("exclude ., .., separators and NUL from path segments")};
        break;
    default:
        break;
    }
    return (struct slice_option){};
}

// The rows of one table, read by index through the callbacks of the caller.
struct index_rows {
    size_t count;
    void *context;
    struct path_pattern (*pattern_of)(void *context, size_t i);
    bool (*open)(void *context, size_t i);
};

// Two patterns of one length overlap when every pair of their segments overlaps.
static bool segments_overlap(struct path_pattern a, struct slice_list xs, struct path_pattern b,
                             struct slice_list ys) {
    for (uint32_t k = 0; k < xs.count; k++)
        if (!model_segment_overlaps(a, xs.at[k], b, ys.at[k]))
            return false;
    return true;
}

// The first position where the captures of the two patterns differ decides: a literal comes first.
static bool literal_first(struct slice_list first, struct slice_list pattern) {
    for (uint32_t k = 0; k < first.count; k++) {
        bool captured = slice_starts(first.at[k], TEXT(":"));
        bool other = slice_starts(pattern.at[k], TEXT(":"));
        if (captured != other)
            return other;
    }
    return false;
}

// Every row is plain, and its text captures are the only captures (LLP 1172.011 §1).
static bool all_ordered(struct index_rows rows) {
    for (size_t i = 0; i < rows.count; i++) {
        struct path_pattern r = rows.pattern_of(rows.context, i);
        for (uint32_t k = 0; k < r.params.count; k++) {
            const struct location_model_param *p = &r.params.at[k];
            if (p->kind.kind != MODEL_KIND_TEXT && pattern_captures(r.pattern, p->name))
                return false;
        }
        if (!model_plain_pattern(r.pattern))
            return false;
    }
    return true;
}

// The Rust `index_patterns` over the rows of a table. The rows are read where the Rust reads them.
static bool index_patterns_core(struct index_rows rows, void (*accepted)(void *context, size_t, size_t),
                                void *accepted_context, bool *out, struct model_refusal *error) {
    int ordered = -1;
    struct model_shapes shapes = {};
    bool shared = false;
    for (size_t i = 0; i < rows.count; i++) {
        struct path_pattern row = rows.pattern_of(rows.context, i);
        if (!slice_starts(row.pattern, TEXT("/")))
            return invalid_table_error(row.name, error);
        struct slice_list pattern = model_parts(row.pattern);
        if (rows.open(rows.context, i) && model_overlaps(&shapes, pattern, no_visit, nullptr)) {
            for (size_t j = 0; j < i; j++) {
                if (!rows.open(rows.context, j))
                    continue;
                struct path_pattern earlier = rows.pattern_of(rows.context, j);
                struct slice_list first = model_parts(earlier.pattern);
                if (first.count != pattern.count || !segments_overlap(row, pattern, earlier, first))
                    continue;
                if (!literal_first(first, pattern))
                    return invalid_table_error(row.name, error);
                if (any_capture(first)) {
                    if (ordered < 0)
                        ordered = all_ordered(rows);
                    if (!ordered)
                        return invalid_table_error(row.name, error);
                }
                shared = true;
            }
            (void)model_insert(&shapes, pattern, model_shape_from_parts(pattern), no_visit, nullptr);
        }
        accepted(accepted_context, i, 0);
    }
    *out = shared;
    return true;
}

// The instantiation over `PathPattern` rows.
struct path_rows {
    struct path_pattern_list rows;
    struct path_pattern (*pattern_of)(void *context, const struct path_pattern *);
    void *pattern_context;
    bool (*open)(void *context, const struct path_pattern *);
    void *open_context;
};
static struct path_pattern path_rows_pattern(void *context, size_t i) {
    struct path_rows *s = context;
    return s->pattern_of(s->pattern_context, &s->rows.at[i]);
}
static bool path_rows_open(void *context, size_t i) {
    struct path_rows *s = context;
    return s->open(s->open_context, &s->rows.at[i]);
}

// The instantiation over the rows of a `Routes` table that are checked.
struct pair_rows {
    struct model_route_ref_slice_pair_list rows;
    struct path_pattern (*pattern_of)(void *context, struct model_route_ref_slice_pair);
    void *pattern_context;
    bool (*open)(void *context, struct model_route_ref_slice_pair);
    void *open_context;
};
static struct path_pattern pair_rows_pattern(void *context, size_t i) {
    struct pair_rows *s = context;
    return s->pattern_of(s->pattern_context, s->rows.at[i]);
}
static bool pair_rows_open(void *context, size_t i) {
    struct pair_rows *s = context;
    return s->open(s->open_context, s->rows.at[i]);
}

// The instantiation over `PathPattern` and slice pairs.
struct slice_pair_rows {
    struct path_pattern_slice_pair_list rows;
    struct path_pattern (*pattern_of)(void *context, const struct path_pattern_slice_pair *);
    void *pattern_context;
    bool (*open)(void *context, const struct path_pattern_slice_pair *);
    void *open_context;
};
static struct path_pattern slice_pair_rows_pattern(void *context, size_t i) {
    struct slice_pair_rows *s = context;
    return s->pattern_of(s->pattern_context, &s->rows.at[i]);
}
static bool slice_pair_rows_open(void *context, size_t i) {
    struct slice_pair_rows *s = context;
    return s->open(s->open_context, &s->rows.at[i]);
}

// The callbacks of `model_routes_checked`: the pattern and open test of a checked row, and the insert of an
// accepted row.
static struct path_pattern checked_pattern(void *, struct model_route_ref_slice_pair pair) {
    return (struct path_pattern){pair.first->name, pair.second, pair.first->params};
}
static bool checked_open(void *context, struct model_route_ref_slice_pair pair) {
    const struct slice_static_pages_map *pages = context;
    return !slice_static_pages_map_has(*pages, pair.first->name);
}
struct checked_accept {
    struct route_index *index;
    struct model_route_list rows;
};
static void checked_accepted(void *context, size_t i, size_t) {
    struct checked_accept *a = context;
    route_index_insert(a->index, a->rows.at[i].pattern, i);
}

// model.rs:649-680
static bool model_check_static_paths(struct model_route_list rows, struct slice_static_pages_map pages,
                                     struct model_refusal *error) {
    if (!pages.count)
        return true;
    struct slice_list_set claimed = {};
    EACH (row, rows) {
        struct slice_list path = pattern_literals(row->pattern);
        const struct static_pages *domain = slice_static_pages_map_get(pages, row->name);
        if (domain) {
            struct slice_list parts = model_parts(row->pattern);
            uint32_t captures = 0, pos = 0;
            for (uint32_t i = 0; i < parts.count; i++)
                if (slice_starts(parts.at[i], TEXT(":"))) {
                    pos = i;
                    captures++;
                }
            if (captures != 1)
                return invalid_table_error(row->name, error);
            EACH (slug, domain->value) {
                path.at[pos] = *slug;
                if (!slice_list_set_add(&claimed, slice_list_clone(path)))
                    return invalid_table_error(row->name, error);
            }
        } else if (!slice_contains(row->pattern, TEXT("/:")) && !slice_list_set_add(&claimed, path)) {
            return invalid_table_error(row->name, error);
        }
    }
    return true;
}

// model.rs:682-734
bool model_index_patterns_model_route_ref_slice_pair(
    struct model_route_ref_slice_pair_list rows,
    struct path_pattern (*pattern_of)(void *context, struct model_route_ref_slice_pair),
    void *pattern_of_context, bool (*open)(void *context, struct model_route_ref_slice_pair),
    void *open_context, void (*accepted)(void *context, size_t, size_t), void *accepted_context, bool *out,
    struct model_refusal *error) {
    struct pair_rows source = {rows, pattern_of, pattern_of_context, open, open_context};
    struct index_rows view = {rows.count, &source, pair_rows_pattern, pair_rows_open};
    return index_patterns_core(view, accepted, accepted_context, out, error);
}

// model.rs:682-734
bool model_index_patterns_path_pattern(struct path_pattern_list rows,
                                       struct path_pattern (*pattern_of)(void *context,
                                                                         const struct path_pattern *),
                                       void *pattern_of_context,
                                       bool (*open)(void *context, const struct path_pattern *),
                                       void *open_context, void (*accepted)(void *context, size_t, size_t),
                                       void *accepted_context, bool *out, struct model_refusal *error) {
    struct path_rows source = {rows, pattern_of, pattern_of_context, open, open_context};
    struct index_rows view = {rows.count, &source, path_rows_pattern, path_rows_open};
    return index_patterns_core(view, accepted, accepted_context, out, error);
}

// model.rs:682-734
bool model_index_patterns_path_pattern_slice_pair(
    struct path_pattern_slice_pair_list rows,
    struct path_pattern (*pattern_of)(void *context, const struct path_pattern_slice_pair *),
    void *pattern_of_context, bool (*open)(void *context, const struct path_pattern_slice_pair *),
    void *open_context, void (*accepted)(void *context, size_t, size_t), void *accepted_context, bool *out,
    struct model_refusal *error) {
    struct slice_pair_rows source = {rows, pattern_of, pattern_of_context, open, open_context};
    struct index_rows view = {rows.count, &source, slice_pair_rows_pattern, slice_pair_rows_open};
    return index_patterns_core(view, accepted, accepted_context, out, error);
}

// model.rs:737-739
struct slice_list model_parts(struct slice pattern) {
    if (slice_is(pattern, "/"))
        return (struct slice_list){};
    return slice_split(slice_from(pattern, 1), TEXT("/"));
}

// model.rs:741-743
bool model_routes_new(struct model_route_list rows, struct model_routes *out, struct model_refusal *error) {
    return model_routes_checked(rows, (struct route_index){}, out, error);
}

// model.rs:746-756
bool model_routes_with_static_pages(struct model_route_list rows, struct slice_static_pages_pair_list pages,
                                    struct model_routes *out, struct model_refusal *error) {
    struct route_index index = {};
    EACH (pair, pages)
        slice_static_pages_map_put(&index.pages, pair->first, pair->second);
    return model_routes_checked(rows, index, out, error);
}

// model.rs:758-760
const struct static_pages *model_routes_static_pages(const struct model_routes *self, struct slice name) {
    return slice_static_pages_map_get(self->index->pages, name);
}

// model.rs:784-895
bool model_routes_checked(struct model_route_list rows, struct route_index index, struct model_routes *out,
                          struct model_refusal *error) {
    for (size_t i = 0; i < rows.count; i++) {
        bool fresh;
        size_t *row_index = slice_size_map_entry(&index.names, rows.at[i].name, &fresh);
        if (fresh)
            *row_index = i;
    }
    struct model_routes table = {rows, BOX(index)};
    struct model_route_ref_slice_pair_list keys = {};
    for (size_t i = 0; i < rows.count; i++) {
        const struct model_route *row = &rows.at[i];
        const size_t *named = slice_size_map_get(table.index->names, row->name);
        if (!contract_name(row->name) || !named || *named != i || !slice_starts(row->pattern, TEXT("/")))
            return invalid_table_error(row->name, error);
        if (params_repeat_or_empty(row->params))
            return invalid_table_error(row->name, error);
        struct slice_list segments = model_parts(row->pattern);
        for (uint32_t seg = 0; seg < segments.count; seg++) {
            struct slice name;
            if (!slice_strip_prefix(segments.at[seg], TEXT(":"), &name))
                continue;
            const struct location_model_param *p = find_param(row->params, name);
            if (!capture_name(name) || slice_list_has(SUBLIST(segments, 0, seg), segments.at[seg]) || !p
                || !p->required)
                return invalid_table_error(row->name, error);
        }
        struct slice key;
        TRY(model_pattern_key(row->pattern, row->name, &key, error));
        PUSH(&keys, ((struct model_route_ref_slice_pair){row, key}));
        for (uint32_t j = 0; j < row->params.count; j++)
            if (param_declaration_bad(row, &row->params.at[j]))
                return invalid_table_error(row->name, error);
        if (!row->places.count || places_invalid(row->places) || outlets_invalid(row->outlets))
            return invalid_table_error(row->name, error);
        EACH (context, row->contexts) {
            const struct model_route *crow;
            TRY(model_routes_row(&table, *context, &crow, error));
            if (!places_contain(crow->places, (struct model_place){MODEL_PLACE_CONTEXT}))
                return invalid_table_error(row->name, error);
        }
        if (row->default_context.some) {
            struct model_destination ignored;
            struct model_refusal refusal;
            if (!slice_list_has(row->contexts, row->default_context.value)
                || !model_routes_destination(&table, row->default_context.value,
                                             (struct slice_model_parameter_map){}, &ignored, &refusal))
                return invalid_table_error(row->name, error);
        }
        const struct model_route *ancestor = row;
        size_t steps = 0;
        while (ancestor->parent.some) {
            steps++;
            TRY(model_routes_row(&table, ancestor->parent.value, &ancestor, error));
            if (steps >= rows.count
                || !places_contain(ancestor->places, (struct model_place){MODEL_PLACE_MAIN}))
                return invalid_table_error(row->name, error);
            for (uint32_t j = 0; j < ancestor->params.count; j++)
                if (ancestor_param_unmet(row, &ancestor->params.at[j]))
                    return invalid_table_error(row->name, error);
        }
    }
    struct route_index *built = table.index;
    PUSH(&built->patterns, (struct model_pattern_node){});
    struct slice_static_pages_map pages = TAKE(&built->pages);
    TRY(model_check_static_paths(rows, pages, error));
    struct checked_accept accept = {built, rows};
    bool shares = false;
    TRY(model_index_patterns_model_route_ref_slice_pair(keys, checked_pattern, nullptr, checked_open, &pages,
                                                        checked_accepted, &accept, &shares, error));
    built->shares_urls = shares;
    built->pages = pages;
    *out = table;
    return true;
}

// model.rs:897-908
const struct model_route *model_routes_path_row_slices(const struct model_routes *self,
                                                       struct slice_list parts) {
    struct size_option found = route_index_find(self->index, self->rows, parts, no_visit, nullptr);
    return found.some ? &self->rows.at[found.value] : nullptr;
}

// model.rs:924-926
struct model_route_list model_routes_rows(const struct model_routes *self) {
    return self->rows;
}

// model.rs:927-939
bool model_routes_row(const struct model_routes *self, struct slice name, const struct model_route **out,
                      struct model_refusal *error) {
    const size_t *i = slice_size_map_get(self->index->names, name);
    if (!i) {
        *error =
            model_refuse(REASON_UNKNOWN_ROUTE, name, TEXT("use a destination declared in the routes table"));
        return false;
    }
    *out = &self->rows.at[*i];
    return true;
}

// model.rs:940-950
bool model_routes_destination(const struct model_routes *self, struct slice route,
                              struct slice_model_parameter_map params, struct model_destination *out,
                              struct model_refusal *error) {
    const struct model_route *row;
    TRY(model_routes_row(self, route, &row, error));
    bool ignored;
    TRY(model_routes_check_row_params(self, row, params, false, true, &ignored, error));
    *out = (struct model_destination){route, params};
    return true;
}

// model.rs:952-1053
static bool model_routes_check_row_params(const struct model_routes *self, const struct model_route *row,
                                          struct slice_model_parameter_map params, bool ancestor,
                                          bool reject_shadowed, bool *out, struct model_refusal *error) {
    struct u8_x24 buf = {};
    EACH (entry, params) {
        const struct location_model_param *p = find_param(row->params, entry->key);
        if (!p) {
            if (ancestor)
                continue;
            *error = model_refuse(REASON_UNKNOWN_PARAMETER, entry->key,
                                  TEXT("declare the parameter on this destination"));
            return false;
        }
        if (!model_parameter_matches_kind(&entry->value, p->kind)) {
            if (ancestor)
                continue;
            *error = model_refuse(REASON_TYPE, entry->key, TEXT("supply the declared parameter type"));
            return false;
        }
        struct slice_option fix = parameter_fix(row, entry->key, &entry->value);
        if (fix.some) {
            *error = model_refuse(REASON_TYPE, entry->key, fix.value);
            return false;
        }
    }
    for (uint32_t i = 0; i < row->params.count; i++) {
        const struct location_model_param *p = &row->params.at[i];
        if (!p->required)
            continue;
        const struct model_parameter *v = slice_model_parameter_map_get(params, p->name);
        if (!v || (ancestor && !model_parameter_matches_kind(v, p->kind))) {
            *error = model_refuse(REASON_MISSING, p->name, TEXT("supply the required typed parameter"));
            return false;
        }
    }
    const struct static_pages *pages = model_routes_static_pages(self, row->name);
    if (pages) {
        EACH (segment, model_parts(row->pattern)) {
            struct slice capture;
            if (!slice_strip_prefix(*segment, TEXT(":"), &capture))
                continue;
            const struct model_parameter *v = slice_model_parameter_map_get(params, capture);
            if (!v || !static_pages_contains(pages, model_parameter_as_str(v, &buf))) {
                *error = model_refuse(REASON_UNKNOWN_ROUTE, row->name, TEXT("use a declared static page"));
                return false;
            }
        }
    }
    if (self->index->shares_urls && slice_contains(row->pattern, TEXT(":"))) {
        struct slice_list owned = {};
        EACH (part, model_parts(row->pattern)) {
            struct slice name;
            if (!slice_strip_prefix(*part, TEXT(":"), &name)) {
                PUSH(&owned, model_literal(*part));
                continue;
            }
            const struct model_parameter *v = slice_model_parameter_map_get(params, name);
            if (!v)
                UNREACHABLE("a path capture of a route is a required parameter");
            if (v->kind == MODEL_PARAMETER_TEXT)
                PUSH(&owned, v->text);
            else if (v->kind == MODEL_PARAMETER_ENUM)
                PUSH(&owned, v->enum_);
            else
                PUSH(&owned, slice_copy(model_parameter_as_str(v, &buf)));
        }
        const struct model_route *owner = model_routes_path_row_slices(self, owned);
        if (owner && !slice_equal(owner->name, row->name)) {
            if (reject_shadowed) {
                *error = model_refuse(REASON_UNKNOWN_ROUTE, row->name,
                                      TEXT("choose a path value that does not name a reserved literal"));
                return false;
            }
            *out = false;
            return true;
        }
    }
    *out = true;
    return true;
}

// model.rs:1091-1093
bool model_routes_validate(const struct model_routes *self, const struct model_location *value,
                           struct model_refusal *error) {
    size_t count = 0;
    return model_routes_validate_at(self, value, 0, &count, (struct model_place){MODEL_PLACE_MAIN}, error);
}

// model.rs:1094-1153
static bool model_routes_validate_at(const struct model_routes *self, const struct model_location *v,
                                     size_t depth, size_t *count, struct model_place place,
                                     struct model_refusal *error) {
    *count += 1 + (v->context.some ? 1 : 0);
    if (depth >= MODEL_MAX_DEPTH || *count > MODEL_MAX_NODES) {
        *error = model_refuse(REASON_LIMIT, TEXT("location tree"),
                              TEXT("reduce nesting below 8 levels and size to 64 destinations"));
        return false;
    }
    const struct model_route *row;
    TRY(model_routes_row(self, model_destination_route(&v->destination), &row, error));
    bool ignored;
    TRY(model_routes_check_row_params(self, row, v->destination.params, false, true, &ignored, error));
    struct slice_option parent = row->parent;
    while (parent.some) {
        const struct model_route *r;
        TRY(model_routes_row(self, parent.value, &r, error));
        TRY(model_routes_check_row_params(self, r, v->destination.params, true, false, &ignored, error));
        parent = r->parent;
    }
    if (!places_contain(row->places, place)) {
        *error =
            model_refuse(REASON_PLACEMENT, row->name, TEXT("use a declared placement for this destination"));
        return false;
    }
    if (v->context.some) {
        const struct model_destination *c = &v->context.value;
        struct slice croute = model_destination_route(c);
        const struct model_route *crow;
        TRY(model_routes_row(self, croute, &crow, error));
        TRY(model_routes_check_row_params(self, crow, c->params, false, true, &ignored, error));
        if (!slice_list_has(row->contexts, croute)
            || !places_contain(crow->places, (struct model_place){MODEL_PLACE_CONTEXT})) {
            *error =
                model_refuse(REASON_PLACEMENT, croute, TEXT("choose a context allowed by the destination"));
            return false;
        }
        if (row->default_context.some && slice_equal(croute, row->default_context.value)
            && !c->params.count) {
            *error = model_refuse(REASON_SYNTAX, croute, TEXT("omit the implied context"));
            return false;
        }
    }
    EACH (e, v->outlets) {
        struct slice declared;
        if (!declared_outlet(row->outlets, e->key, &declared)) {
            *error =
                model_refuse(REASON_PLACEMENT, e->key, TEXT("declare this outlet on its owning destination"));
            return false;
        }
        struct model_place outlet = {.kind = MODEL_PLACE_OUTLET, .outlet = declared};
        TRY(model_routes_validate_at(self, &e->value, depth + 1, count, outlet, error));
    }
    return true;
}
