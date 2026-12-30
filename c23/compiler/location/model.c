// location/src/model.rs
#include "reason.h"

static struct slice model_fmt_int(bool neg, uint64_t u, struct u8_x24 *buf);
static bool model_row_path_captures_match(const struct model_route *row, struct slice_list segments);
static bool model_literal_matches_kind(struct slice lit, struct model_kind kind);

struct slice model_reason_name(enum reason reason) {
    switch (reason) {
    case REASON_TABLE:
        return TEXT("Table");
    case REASON_SYNTAX:
        return TEXT("Syntax");
    case REASON_ESCAPE:
        return TEXT("Escape");
    case REASON_UTF8:
        return TEXT("Utf8");
    case REASON_UNKNOWN_ROUTE:
        return TEXT("UnknownRoute");
    case REASON_UNKNOWN_PARAMETER:
        return TEXT("UnknownParameter");
    case REASON_DUPLICATE:
        return TEXT("Duplicate");
    case REASON_MISSING:
        return TEXT("Missing");
    case REASON_TYPE:
        return TEXT("Type");
    case REASON_PLACEMENT:
        return TEXT("Placement");
    case REASON_LIMIT:
        return TEXT("Limit");
    }
    UNREACHABLE("reason");
}

// model.rs:39-45
struct model_refusal model_refuse(enum reason reason, struct slice detail, struct slice fix) {
    return (struct model_refusal){reason, detail, fix};
}

// model.rs:47-49
void model_refusal_put(struct builder *b, const struct model_refusal *self) {
    put_format(b, "{}: {}; fix: {}", model_reason_name(self->reason), self->detail, self->fix);
}

// model.rs:72-82
bool model_parameter_matches_kind(const struct model_parameter *self, struct model_kind kind) {
    switch (self->kind) {
    case MODEL_PARAMETER_TEXT:
        return kind.kind == MODEL_KIND_TEXT;
    case MODEL_PARAMETER_UINT:
        return kind.kind == MODEL_KIND_UINT;
    case MODEL_PARAMETER_SAFE_UINT:
        return kind.kind == MODEL_KIND_SAFE_UINT;
    case MODEL_PARAMETER_SAFE_INT:
        return kind.kind == MODEL_KIND_SAFE_INT;
    case MODEL_PARAMETER_BOOL:
        return kind.kind == MODEL_KIND_BOOL;
    case MODEL_PARAMETER_ENUM:
        return kind.kind == MODEL_KIND_ENUM && slice_list_has(kind.enum_, self->enum_);
    }
    UNREACHABLE("parameter kind");
}

// model.rs:83-91
struct slice model_parameter_as_str(const struct model_parameter *self, struct u8_x24 *buf) {
    int64_t n = 0;
    switch (self->kind) {
    case MODEL_PARAMETER_TEXT:
        return self->text;
    case MODEL_PARAMETER_ENUM:
        return self->enum_;
    case MODEL_PARAMETER_BOOL:
        return self->bool_ ? TEXT("true") : TEXT("false");
    case MODEL_PARAMETER_UINT:
        return model_fmt_int(false, self->uint, buf);
    case MODEL_PARAMETER_SAFE_UINT:
        return model_fmt_int(false, self->safe_uint, buf);
    case MODEL_PARAMETER_SAFE_INT:
        n = self->safe_int;
        return model_fmt_int(n < 0, n < 0 ? -(uint64_t)n : (uint64_t)n, buf);
    }
    UNREACHABLE("parameter kind");
}

// model.rs:94-107
static struct slice model_fmt_int(bool neg, uint64_t u, struct u8_x24 *buf) {
    uint32_t i = 24;
    do {
        buf->at[--i] = (uint8_t)('0' + u % 10);
        u /= 10;
    } while (u != 0);
    if (neg)
        buf->at[--i] = '-';
    return (struct slice){(const char *)(buf->at + i), 24 - i};
}

// model.rs:145-147
struct slice model_destination_route(const struct model_destination *self) {
    return self->route;
}

// model.rs:170-172
struct slice_option model_location_fragment(const struct model_location *self) {
    return self->fragment;
}

// model.rs:174-179
struct model_location model_location_with_fragment(struct model_location self, struct slice_option fragment) {
    self.fragment = (struct slice_option){};
    if (fragment.some) {
        struct slice encoded = url_encode_fragment(fragment.value);
        if (encoded.length)
            self.fragment = (struct slice_option){true, encoded};
    }
    return self;
}

// model.rs:216-219
struct static_pages static_pages_new(struct slice_list values) {
    SORT(&values, slice_order);
    return (struct static_pages){values};
}

// model.rs:221-223
bool static_pages_contains(const struct static_pages *self, struct slice segment) {
    return sorted_find(self->value.at, self->value.count, sizeof *self->value.at, &segment, slice_order)
           != NONE;
}

// model.rs:225-229
bool static_pages_accepts(const struct static_pages *self, struct slice pattern, struct slice_list segments) {
    struct slice_list parts = model_parts(pattern);
    for (uint32_t i = 0; i < parts.count && i < segments.count; i++) {
        if (slice_starts(parts.at[i], TEXT(":")) && !static_pages_contains(self, segments.at[i]))
            return false;
    }
    return true;
}

// model.rs:231-233
bool static_pages_is_empty(const struct static_pages *self) {
    return self->value.count == 0;
}

// model.rs:258-269
struct model_shape model_shape_from_parts(struct slice_list parts) {
    if (parts.count <= 64) {
        uint64_t mask = 0;
        for (uint32_t i = 0; i < parts.count; i++)
            mask |= (uint64_t)(!slice_starts(parts.at[i], TEXT(":"))) << i;
        return (struct model_shape){.kind = MODEL_SHAPE_INLINE, .inline_ = mask};
    }
    struct bool_list heap = {};
    for (uint32_t i = 0; i < parts.count; i++)
        PUSH(&heap, !slice_starts(parts.at[i], TEXT(":")));
    return (struct model_shape){.kind = MODEL_SHAPE_HEAP, .heap = heap};
}

// model.rs:270-275
bool model_shape_get(const struct model_shape *self, size_t at) {
    if (self->kind == MODEL_SHAPE_INLINE)
        return ((self->inline_ >> at) & 1) != 0;
    return self->heap.at[at];
}

// model.rs:276-284
struct model_shape model_shape_intersect(const struct model_shape *self, const struct model_shape *other) {
    if (self->kind == MODEL_SHAPE_INLINE && other->kind == MODEL_SHAPE_INLINE)
        return (struct model_shape){.kind = MODEL_SHAPE_INLINE, .inline_ = self->inline_ & other->inline_};
    if (self->kind == MODEL_SHAPE_HEAP && other->kind == MODEL_SHAPE_HEAP) {
        struct bool_list bits = {};
        for (uint32_t i = 0; i < self->heap.count && i < other->heap.count; i++)
            PUSH(&bits, self->heap.at[i] && other->heap.at[i]);
        return (struct model_shape){.kind = MODEL_SHAPE_HEAP, .heap = bits};
    }
    UNREACHABLE("shapes of equal length share representation");
}

// model.rs:304-310
struct slice_list model_project(struct slice_list parts, const struct model_shape *shared) {
    struct slice_list out = {};
    for (uint32_t i = 0; i < parts.count; i++) {
        if (model_shape_get(shared, i))
            PUSH(&out, parts.at[i]);
    }
    return out;
}

static size_t model_candidate_count(const struct model_shapes *shapes, size_t length, size_t at,
                                    struct slice part) {
    struct model_shape_list *captured =
        size_size_pair_model_shape_list_map_get(shapes->captures, (struct size_size_pair){length, at});
    struct model_shape_set *literals = size_size_slice_triple_model_shape_set_map_get(
        shapes->literals, (struct size_size_slice_triple){length, at, part});
    return (captured ? captured->count : 0) + (literals ? literals->count : 0);
}

static bool model_has_group_of_length(const struct model_shapes *shapes, size_t length) {
    struct size_model_shape_pair from = {length, {.kind = MODEL_SHAPE_INLINE, .inline_ = 0}};
    uint32_t at = sorted_place(shapes->groups.at, shapes->groups.count, sizeof *shapes->groups.at, &from,
                               size_model_shape_pair_order);
    return at < shapes->groups.count && shapes->groups.at[at].key.first == length;
}

// model.rs:318-369
bool model_overlaps(struct model_shapes *shapes, struct slice_list parts, void (*visit)(void *context),
                    void *context) {
    size_t length = parts.count;
    struct model_shape shape = model_shape_from_parts(parts);
    bool found = false;
    size_t at = 0, count = 0;
    for (size_t i = 0; i < length; i++) {
        if (!model_shape_get(&shape, i))
            continue;
        visit(context);
        size_t candidates = model_candidate_count(shapes, length, i, parts.at[i]);
        if (!found || candidates < count) {
            found = true;
            at = i;
            count = candidates;
        }
    }
    if (!found) {
        // A pattern of captures overlaps every pattern of its length.
        visit(context);
        if (model_has_group_of_length(shapes, length))
            return true;
        return model_insert(shapes, parts, shape, visit, context);
    }
    if (count == 0)
        return model_insert(shapes, parts, shape, visit, context);
    struct model_shape_ref_list walked = model_candidates(shapes, length, at, parts.at[at], visit, context);
    for (uint32_t w = 0; w < walked.count; w++) {
        const struct model_shape *other = walked.at[w];
        struct model_shape shared = model_shape_intersect(&shape, other);
        struct size_model_shape_pair key = {length, *other};
        struct shape_group *group = size_model_shape_pair_shape_group_map_get(shapes->groups, key);
        bool fresh = false;
        struct slice_list_set *keys =
            model_shape_slice_list_set_map_entry(&group->projections, shared, &fresh);
        if (fresh) {
            EACH (row, group->rows) {
                visit(context);
                slice_list_set_add(keys, model_project(*row, &shared));
            }
        }
        if (slice_list_set_has(*keys, model_project(parts, &shared)))
            return true;
    }
    return model_insert(shapes, parts, shape, visit, context);
}

// model.rs:373-385
struct model_shape_ref_list model_candidates(const struct model_shapes *shapes, size_t length, size_t at,
                                             struct slice part, void (*visit)(void *context), void *context) {
    struct model_shape_ref_list out = {};
    struct model_shape_list *captured =
        size_size_pair_model_shape_list_map_get(shapes->captures, (struct size_size_pair){length, at});
    struct model_shape_set *literals = size_size_slice_triple_model_shape_set_map_get(
        shapes->literals, (struct size_size_slice_triple){length, at, part});
    if (captured) {
        EACH (shape, *captured) {
            visit(context);
            PUSH(&out, shape);
        }
    }
    if (literals) {
        EACH (shape, *literals) {
            visit(context);
            PUSH(&out, shape);
        }
    }
    return out;
}

// model.rs:387-417
bool model_insert(struct model_shapes *shapes, struct slice_list parts, struct model_shape shape,
                  void (*visit)(void *context), void *context) {
    size_t length = parts.count;
    for (size_t at = 0; at < length; at++) {
        if (!model_shape_get(&shape, at))
            continue;
        struct model_shape_set *literals = size_size_slice_triple_model_shape_set_map_entry(
            &shapes->literals, (struct size_size_slice_triple){length, at, parts.at[at]}, nullptr);
        model_shape_set_add(literals, model_shape_clone(&shape));
    }
    struct shape_group *group = size_model_shape_pair_shape_group_map_entry(
        &shapes->groups, (struct size_model_shape_pair){length, model_shape_clone(&shape)}, nullptr);
    if (!group->rows.count) {
        for (size_t at = 0; at < length; at++) {
            if (model_shape_get(&shape, at))
                continue;
            struct model_shape_list *captured = size_size_pair_model_shape_list_map_entry(
                &shapes->captures, (struct size_size_pair){length, at}, nullptr);
            PUSH(captured, model_shape_clone(&shape));
        }
    }
    EACH (projection, group->projections) {
        visit(context);
        slice_list_set_add(&projection->value, model_project(parts, &projection->key));
    }
    PUSH(&group->rows, COPY(parts));
    return false;
}

// model.rs:428-443
void route_index_insert(struct route_index *self, struct slice pattern, size_t row) {
    size_t node = 0;
    struct slice_list parts = model_parts(pattern);
    for (uint32_t i = 0; i < parts.count; i++) {
        struct slice part = parts.at[i];
        size_t next = self->patterns.count;
        struct model_pattern_node *from = &self->patterns.at[node];
        if (slice_starts(part, TEXT(":"))) {
            if (!from->capture.some)
                from->capture = (struct size_option){true, next};
            node = from->capture.value;
        } else {
            bool fresh = false;
            size_t *child = slice_size_map_entry(&from->literals, model_literal(part), &fresh);
            if (fresh)
                *child = next;
            node = *child;
        }
        if (node == next)
            PUSH(&self->patterns, (struct model_pattern_node){});
    }
    PUSH(&self->patterns.at[node].rows, row);
}

static bool model_has_invalid_capture(struct slice pattern, struct slice_list segments) {
    struct slice_list parts = model_parts(pattern);
    for (uint32_t i = 0; i < parts.count && i < segments.count; i++) {
        if (slice_starts(parts.at[i], TEXT(":")) && !model_valid_path_text(segments.at[i]))
            return true;
    }
    return false;
}

// model.rs:445-495
struct size_option route_index_find(const struct route_index *self, struct model_route_list rows,
                                    struct slice_list parts, void (*visit)(void *context), void *context) {
    struct size_size_pair_list pending = {};
    PUSH(&pending, (struct size_size_pair){0, 0});
    struct size_option matched = {}, fallback = {};
    while (pending.count) {
        struct size_size_pair top = *POP(&pending);
        visit(context);
        const struct model_pattern_node *node = &self->patterns.at[top.first];
        if (top.second >= parts.count) {
            for (uint32_t r = 0; r < node->rows.count; r++) {
                size_t idx = node->rows.at[r];
                const struct model_route *row = &rows.at[idx];
                const struct static_pages *pages = slice_static_pages_map_get(self->pages, row->name);
                if (pages && !static_pages_accepts(pages, row->pattern, parts)) {
                    // A malformed capture still gets its ordinary decoding diagnostic.
                    if (model_has_invalid_capture(row->pattern, parts) && !fallback.some)
                        fallback = (struct size_option){true, idx};
                    continue;
                }
                if (model_row_path_captures_match(row, parts)) {
                    if (!self->pages.count)
                        return (struct size_option){true, idx};
                    if (!matched.some || idx < matched.value)
                        matched = (struct size_option){true, idx};
                } else if (!fallback.some) {
                    fallback = (struct size_option){true, idx};
                }
            }
            continue;
        }
        struct slice part = parts.at[top.second];
        if (part.length) {
            if (node->capture.some)
                PUSH(&pending, ((struct size_size_pair){node->capture.value, top.second + 1}));
            const size_t *child = slice_size_map_get(node->literals, part);
            if (child)
                PUSH(&pending, ((struct size_size_pair){*child, top.second + 1}));
        }
    }
    return matched.some ? matched : fallback;
}

// model.rs:498-500
bool model_valid_path_text(struct slice value) {
    if (slice_in(value, "", ".", ".."))
        return false;
    for (uint32_t i = 0; i < value.length; i++) {
        char c = value.at[i];
        if (c == '/' || c == '\\' || c == '\0')
            return false;
    }
    return true;
}

static const struct location_model_param *model_param(struct location_model_param_list params,
                                                      struct slice name) {
    EACH (param, params) {
        if (slice_equal(param->name, name))
            return param;
    }
    return nullptr;
}

// model.rs:502-515
static bool model_row_path_captures_match(const struct model_route *row, struct slice_list segments) {
    struct slice_list row_parts = model_parts(row->pattern);
    for (uint32_t i = 0; i < row_parts.count && i < segments.count; i++) {
        struct slice name = {};
        if (!slice_strip_prefix(row_parts.at[i], TEXT(":"), &name))
            continue;
        const struct location_model_param *param = model_param(row->params, name);
        if (!param)
            return false;
        struct slice segment = segments.at[i];
        if (param->kind.kind == MODEL_KIND_TEXT) {
            if (!model_valid_path_text(segment))
                return false;
        } else {
            struct model_parameter_option value = {};
            struct slice error = {};
            if (!codec_parse_kind_borrowed(param->kind, segment, &value, &error))
                return false;
        }
    }
    return true;
}

// model.rs:516-520
bool model_identifier(struct slice s) {
    if (!s.length)
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t b = s.at[i];
        if (!(is_ascii_lower(b) || is_ascii_digit(b) || b == '-'))
            return false;
    }
    return true;
}

// model.rs:521-528
bool model_contract_identifier(struct slice s) {
    if (!s.length)
        return false;
    uint8_t first = s.at[0];
    if (!(is_ascii_letter(first) || first == '_'))
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t b = s.at[i];
        bool dash_before_letter = b == '-' && i + 1 < s.length && is_ascii_letter((uint8_t)s.at[i + 1]);
        if (!(is_ascii_alphanumeric(b) || b == '_' || dash_before_letter))
            return false;
    }
    return true;
}

static bool model_digits(struct slice s) {
    if (!s.length)
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        if (!is_ascii_digit((uint8_t)s.at[i]))
            return false;
    }
    return true;
}

// model.rs:529-544
static bool model_literal_matches_kind(struct slice lit, struct model_kind kind) {
    switch (kind.kind) {
    case MODEL_KIND_TEXT:
        return true;
    case MODEL_KIND_SAFE_INT: {
        struct slice unsigned_digits = lit;
        slice_strip_prefix(lit, TEXT("-"), &unsigned_digits);
        int64_t n = 0;
        return model_digits(unsigned_digits) && slice_i64(lit, &n)
               && (n < 0 ? -(uint64_t)n : (uint64_t)n) <= SAFE_INT_MAX;
    }
    case MODEL_KIND_UINT: {
        uint64_t n = 0;
        return model_digits(lit) && slice_u64(lit, &n);
    }
    case MODEL_KIND_SAFE_UINT: {
        uint64_t n = 0;
        return model_digits(lit) && slice_u64(lit, &n) && n <= SAFE_INT_MAX;
    }
    case MODEL_KIND_BOOL:
        return slice_in(lit, "true", "false");
    case MODEL_KIND_ENUM:
        return slice_list_has(kind.enum_, lit);
    }
    UNREACHABLE("literal kind");
}

static struct path_pattern model_identity_pattern(void *context, const struct path_pattern *row) {
    (void)context;
    return *row;
}

static bool model_accept_all(void *context, const struct path_pattern *row) {
    (void)context;
    (void)row;
    return true;
}

static struct path_pattern model_pair_pattern(void *context, const struct path_pattern_slice_pair *pair) {
    (void)context;
    struct path_pattern row = pair->first;
    row.pattern = pair->second;
    return row;
}

static bool model_pair_accept(void *context, const struct path_pattern_slice_pair *pair) {
    (void)context;
    (void)pair;
    return true;
}

static void model_no_accepted(void *context, size_t first, size_t second) {
    (void)context;
    (void)first;
    (void)second;
}

static void model_no_visit(void *context) {
    (void)context;
}

// model.rs:557-574
bool model_check_path_patterns(struct path_pattern_list rows, bool *out, struct model_refusal *error) {
    bool has_percent = false;
    EACH (row, rows) {
        if (slice_contains(row->pattern, TEXT("%")))
            has_percent = true;
    }
    if (!has_percent)
        return model_index_patterns_path_pattern(rows, model_identity_pattern, nullptr, model_accept_all,
                                                 nullptr, model_no_accepted, nullptr, out, error);
    struct path_pattern_slice_pair_list keys = {};
    EACH (row, rows) {
        struct slice key = {};
        if (!model_pattern_key(row->pattern, row->name, &key, error))
            return false;
        PUSH(&keys, ((struct path_pattern_slice_pair){*row, key}));
    }
    return model_index_patterns_path_pattern_slice_pair(keys, model_pair_pattern, nullptr, model_pair_accept,
                                                        nullptr, model_no_accepted, nullptr, out, error);
}

// model.rs:578-584
struct slice model_literal(struct slice part) {
    if (slice_contains(part, TEXT("%")))
        return url_decode_url(part, false);
    return part;
}

// model.rs:587-592
bool model_plain_literal(struct slice part) {
    if (slice_in(part, "", ".", ".."))
        return false;
    for (uint32_t i = 0; i < part.length; i++) {
        uint8_t b = part.at[i];
        if (!is_ascii_alphanumeric(b) && b != '-' && b != '.' && b != '_' && b != '~')
            return false;
    }
    return true;
}

// model.rs:595-597
bool model_plain_pattern(struct slice path) {
    if (!slice_starts(path, TEXT("/")))
        return false;
    struct slice_list parts = model_parts(path);
    EACH (part, parts) {
        if (!slice_starts(*part, TEXT(":")) && !model_plain_literal(*part))
            return false;
    }
    return true;
}

// model.rs:600-605
bool model_overlapping_captures(struct slice_list patterns) {
    struct model_shapes shapes = {};
    EACH (p, patterns) {
        if (!slice_starts(*p, TEXT("/")) || !slice_contains(*p, TEXT("/:")))
            continue;
        if (model_overlaps(&shapes, model_parts(*p), model_no_visit, nullptr))
            return true;
    }
    return false;
}

// model.rs:607-628
bool model_segment_overlaps(struct path_pattern a, struct slice sx, struct path_pattern b, struct slice sy) {
    struct slice name_x = {}, name_y = {};
    bool capture_x = slice_strip_prefix(sx, TEXT(":"), &name_x);
    bool capture_y = slice_strip_prefix(sy, TEXT(":"), &name_y);
    if (!capture_x && !capture_y)
        return slice_equal(sx, sy);
    if (capture_x && !capture_y) {
        const struct location_model_param *param = model_param(a.params, name_x);
        return !param || model_literal_matches_kind(model_literal(sy), param->kind);
    }
    if (!capture_x) {
        const struct location_model_param *param = model_param(b.params, name_y);
        return !param || model_literal_matches_kind(model_literal(sx), param->kind);
    }
    const struct location_model_param *px = model_param(a.params, name_x);
    const struct location_model_param *py = model_param(b.params, name_y);
    if (px && py && px->kind.kind == MODEL_KIND_ENUM && py->kind.kind == MODEL_KIND_ENUM) {
        EACH (variant, px->kind.enum_) {
            if (slice_list_has(py->kind.enum_, *variant))
                return true;
        }
        return false;
    }
    return true;
}

// model.rs:630-636
struct model_refusal model_invalid_table(struct slice name) {
    return model_refuse(REASON_TABLE, name,
                        TEXT("declare unique, disjoint routes with valid typed parents and placements"));
}

// model.rs:639-647
bool model_pattern_key(struct slice pattern, struct slice name, struct slice *out,
                       struct model_refusal *error) {
    struct slice_option key = url_web_path_key(pattern, true);
    if (!key.some) {
        *error = model_refuse(REASON_TABLE, name,
                              TEXT("use nonempty path segments with valid UTF-8 escapes and no escaped "
                                   "separator, NUL, . or .."));
        return false;
    }
    *out = key.value;
    return true;
}
