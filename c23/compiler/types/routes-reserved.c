// contract/types/src/routes_reserved.rs
#include "types.h"

static struct slice_option reserved_pattern_shared_url(const struct reserved_pattern *self,
                                                       const struct reserved_pattern *other,
                                                       const struct ast_file *file);

static struct slice_list_option reserved_pages(const struct route_table *table, size_t i) {
    if (i >= table->routes.count)
        return (struct slice_list_option){};
    return table->routes.at[i].allowed_values;
}

static struct path_pattern route_path_pattern(const struct route_decl *row) {
    return (struct path_pattern){row->name, row->pattern};
}

static bool pattern_order_ok(struct path_pattern first, struct path_pattern second) {
    struct path_pattern_list pair = LIST_OF(struct path_pattern_list, first, second);
    bool shared = false;
    struct model_refusal refusal;
    return model_check_path_patterns(pair, &shared, &refusal);
}

static struct slice route_origin(const struct route_decl *row) {
    if (!row->mount.some)
        return row->name;
    return format("{} (declared at {} and mounted at {})", row->name, syntax_span_text(row->span),
                  syntax_span_text(row->mount.value));
}

static struct reserved_constant_option number_constant(double n) {
    return (struct reserved_constant_option){true, {RESERVED_CONSTANT_NUMBER, .number = n}};
}

static struct reserved_constant_option text_constant(struct slice text) {
    return (struct reserved_constant_option){true, {RESERVED_CONSTANT_TEXT, .text = text}};
}

// Whether a captured segment's value may be a route's value: the closed domain and the typed parameter both admit it.
static bool reservation_tests(struct slice pattern, const struct route_route *earlier,
                              struct expr_list values, struct size_slice_pair_list *tests,
                              struct builder *path) {
    struct slice_list wanted = model_parts(pattern);
    struct slice_list existing = model_parts(earlier->pattern);
    uint32_t next = 0;
    for (uint32_t k = 0; k < wanted.count; k++) {
        struct slice part = wanted.at[k], other = existing.at[k];
        put_byte(path, '/');
        bool capture = slice_starts(other, TEXT(":"));
        if (slice_starts(part, TEXT(":"))) {
            if (next >= values.count)
                return false;
            uint32_t i = next++;
            struct reserved_constant_option value = reserved_constant(&values.at[i]);
            if (value.some) {
                struct slice text = reserved_constant_text(value.value);
                if (!capture && !slice_equal(url_decode_url(other, false), text))
                    return false;
                put(path, url_encode_uri_component(text));
            } else if (capture) {
                put_byte(path, 'x');
            } else {
                put(path, other);
                PUSH(tests, {i, url_decode_url(other, false)});
            }
        } else if (capture || slice_equal(url_decode_url(part, false), url_decode_url(other, false))) {
            put(path, part);
        } else {
            return false;
        }
    }
    return true;
}

static bool check_path_calls(struct expr_ref_list calls, const struct route_table *table,
                             struct type_error *error) {
    struct size_slice_pair_list_list reservations = {};
    for (uint32_t i = 0; i < calls.count; i++) {
        const struct expr *call = calls.at[i];
        if (call->kind == EXPR_CALL
            && !reserved_reservations(table, call->call.args, call->call.span, &reservations, error))
            return false;
    }
    return true;
}

// routes_reserved.rs:13-19
struct reserved_pattern reserved_pattern_route(const struct route_decl *row, struct slice_list_option pages) {
    return (struct reserved_pattern){row->pattern, row->path_params, pages};
}

// routes_reserved.rs:21-27
struct reserved_pattern reserved_pattern_redirect(const struct route_redirect_decl *row) {
    return (struct reserved_pattern){row->from_pattern, row->typed_params, {}};
}

// routes_reserved.rs:29-40
bool reserved_pattern_admits(const struct reserved_pattern *self, struct slice segment, struct slice value,
                             const struct ast_file *file) {
    struct slice name;
    if (!slice_strip_prefix(segment, TEXT(":"), &name))
        return slice_equal(segment, value);
    if (self->pages.some) {
        bool listed = false;
        for (uint32_t i = 0; i < self->pages.value.count && !listed; i++)
            listed = slice_equal(self->pages.value.at[i], value);
        if (!listed)
            return false;
    }
    for (uint32_t i = 0; i < self->types.count; i++) {
        if (!slice_equal(self->types.at[i].name, name))
            continue;
        struct slice error;
        return pages_validate_typed_param(value, &self->types.at[i].kind, file, &error);
    }
    return true;
}

// routes_reserved.rs:42-44
struct slice_list reserved_pattern_parts(const struct reserved_pattern *self) {
    struct slice_list parts = slice_split(self->path, TEXT("/"));
    RETAIN(part, &parts, part->length > 0);
    return parts;
}

// routes_reserved.rs:46-52
bool reserved_pattern_overlaps(const struct reserved_pattern *self, const struct reserved_pattern *other) {
    struct slice_list a = reserved_pattern_parts(self), b = reserved_pattern_parts(other);
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++) {
        bool capture = slice_starts(a.at[i], TEXT(":")) || slice_starts(b.at[i], TEXT(":"));
        if (!capture && !slice_equal(a.at[i], b.at[i]))
            return false;
    }
    return true;
}

// routes_reserved.rs:54-65
static struct slice_option reserved_pattern_shared_url(const struct reserved_pattern *self,
                                                       const struct reserved_pattern *other,
                                                       const struct ast_file *file) {
    struct slice_option key_a = url_web_path_key(self->path, true);
    if (!key_a.some)
        return (struct slice_option){};
    struct slice_option key_b = url_web_path_key(other->path, true);
    if (!key_b.some)
        return (struct slice_option){};
    struct reserved_pattern a = *self;
    a.path = key_a.value;
    struct reserved_pattern b = *other;
    b.path = key_b.value;
    if (!reserved_pattern_overlaps(&a, &b))
        return (struct slice_option){};
    return reserved_pattern_example(&a, &b, file);
}

// routes_reserved.rs:69-76
struct slice_option reserved_pattern_redirect_overlap(const struct reserved_pattern *self,
                                                      const struct reserved_pattern *other,
                                                      const struct ast_file *file) {
    if (!reserved_pattern_overlaps(self, other))
        return (struct slice_option){};
    struct slice_option url = reserved_pattern_example(self, other, file);
    if (!url.some)
        return (struct slice_option){true, TEXT("have overlapping patterns")};
    return (struct slice_option){true, format("both match {}", url.value)};
}

// routes_reserved.rs:78-105
struct slice_option reserved_pattern_example(const struct reserved_pattern *self,
                                             const struct reserved_pattern *other,
                                             const struct ast_file *file) {
    struct builder path = {};
    struct slice_list a_parts = reserved_pattern_parts(self), b_parts = reserved_pattern_parts(other);
    for (uint32_t i = 0; i < a_parts.count && i < b_parts.count; i++) {
        struct slice a = a_parts.at[i], b = b_parts.at[i];
        struct slice_list candidates = {};
        if (!slice_starts(a, TEXT(":")))
            PUSH(&candidates, a);
        if (!slice_starts(b, TEXT(":")))
            PUSH(&candidates, b);
        EXTEND(&candidates, TEXTS(TEXT("x"), TEXT("0"), TEXT("true"), TEXT("false")));
        EACH (e, file->enums) {
            EACH (v, e->variants)
                PUSH(&candidates, v->name);
        }
        if (self->pages.some)
            EXTEND(&candidates, self->pages.value);
        if (other->pages.some)
            EXTEND(&candidates, other->pages.value);
        struct slice value;
        bool found = false;
        EACH (v, candidates) {
            if (reserved_pattern_admits(self, a, *v, file) && reserved_pattern_admits(other, b, *v, file)) {
                value = *v;
                found = true;
                break;
            }
        }
        if (!found)
            return (struct slice_option){};
        put_byte(&path, '/');
        if (slice_equal(value, a) || slice_equal(value, b))
            put(&path, value);
        else
            put(&path, url_encode_uri_component(value));
    }
    return (struct slice_option){true, url_canonical(built(&path))};
}

// routes_reserved.rs:110-171
struct slice_option reserved_conflict(const struct ast_file *file, const struct route_table *table,
                                      struct slice later) {
    if (!file->routes.some)
        return (struct slice_option){};
    const struct route_decl_list *rows = &file->routes.value.rows;
    bool typed = false;
    const struct route_decl *nonplain = nullptr;
    for (uint32_t i = 0; i < rows->count; i++) {
        const struct route_decl *r = &rows->at[i];
        for (uint32_t p = 0; p < r->path_params.count; p++)
            typed |= r->path_params.at[p].kind.kind != ROUTE_PARAM_KIND_AST_TEXT;
        if (!nonplain && !r->notfound && !model_plain_pattern(r->pattern))
            nonplain = r;
    }
    for (uint32_t i = 0; i < rows->count; i++) {
        const struct route_decl *row = &rows->at[i];
        if (row->notfound || !slice_equal(row->name, later))
            continue;
        for (uint32_t j = 0; j < i; j++) {
            const struct route_decl *first = &rows->at[j];
            if (first->notfound)
                continue;
            struct reserved_pattern a = reserved_pattern_route(first, reserved_pages(table, j));
            struct reserved_pattern b = reserved_pattern_route(row, reserved_pages(table, i));
            struct slice_option url = reserved_pattern_shared_url(&a, &b, file);
            if (!url.some)
                continue;
            struct path_pattern first_pattern = route_path_pattern(first);
            struct path_pattern row_pattern = route_path_pattern(row);
            bool ordered = pattern_order_ok(first_pattern, row_pattern);
            bool captures =
                slice_contains(first->pattern, TEXT("/:")) && slice_contains(row->pattern, TEXT("/:"));
            const struct route_decl *needs_plain = captures ? nonplain : nullptr;
            bool typed_here = captures && typed;
            bool open = !reserved_pages(table, i).some && !reserved_pages(table, j).some;
            if (open && !needs_plain && !typed_here && ordered)
                continue;
            struct slice fix;
            if (needs_plain)
                fix =
                    format("Overlapping capture routes need plain literal segments throughout the table. Use "
                           "only ASCII letters, digits, -, ., _ or ~ in {} or choose disjoint patterns.",
                           needs_plain->name);
            else if (open && typed_here && ordered)
                fix = TEXT("Two routes with parameters can share a URL only in a table without typed path "
                           "parameters. Choose disjoint patterns.");
            else if (open && pattern_order_ok(row_pattern, first_pattern))
                fix = format(
                    "Declare {} first. Of two routes that match one URL, the first in the table opens it.",
                    row->name);
            else
                fix = TEXT("Choose disjoint patterns.");
            return (struct slice_option){true, format("{} and {} both match {}. {}", route_origin(first),
                                                      route_origin(row), url.value, fix)};
        }
    }
    return (struct slice_option){};
}

// routes_reserved.rs:182-187
struct slice reserved_constant_text(struct reserved_constant self) {
    if (self.kind == RESERVED_CONSTANT_NUMBER)
        return js(self.number);
    return self.text;
}

// routes_reserved.rs:190-220
struct reserved_constant_option reserved_constant(const struct expr *value) {
    switch (value->kind) {
    case EXPR_NUMBER:
        return number_constant(value->number.value);
    case EXPR_STR:
        return text_constant(value->str.text);
    case EXPR_BOOL:
        return text_constant(value->bool_.value ? TEXT("true") : TEXT("false"));
    case EXPR_UNARY: {
        if (value->unary.op != UN_OP_NEG)
            return (struct reserved_constant_option){};
        struct reserved_constant_option operand = reserved_constant(value->unary.operand);
        if (!operand.some || operand.value.kind != RESERVED_CONSTANT_NUMBER)
            return (struct reserved_constant_option){};
        return number_constant(-operand.value.number);
    }
    case EXPR_BINARY: {
        if (value->binary.op != BIN_OP_ADD)
            return (struct reserved_constant_option){};
        struct reserved_constant_option a = reserved_constant(value->binary.left);
        if (!a.some)
            return (struct reserved_constant_option){};
        struct reserved_constant_option b = reserved_constant(value->binary.right);
        if (!b.some)
            return (struct reserved_constant_option){};
        if (a.value.kind == RESERVED_CONSTANT_NUMBER && b.value.kind == RESERVED_CONSTANT_NUMBER)
            return number_constant(a.value.number + b.value.number);
        if (a.value.kind == RESERVED_CONSTANT_TEXT && b.value.kind == RESERVED_CONSTANT_TEXT) {
            struct builder text = {};
            put(&text, a.value.text);
            put(&text, b.value.text);
            return text_constant(built(&text));
        }
        return (struct reserved_constant_option){};
    }
    case EXPR_TEMPLATE: {
        struct builder text = {};
        for (uint32_t i = 0; i < value->template.parts.count; i++) {
            const struct template_part *part = &value->template.parts.at[i];
            if (part->kind == TEMPLATE_PART_TEXT) {
                put(&text, part->text);
                continue;
            }
            struct reserved_constant_option e = reserved_constant(&part->expr);
            if (!e.some)
                return (struct reserved_constant_option){};
            put(&text, reserved_constant_text(e.value));
        }
        return text_constant(built(&text));
    }
    case EXPR_TERNARY: {
        struct bool_option choose = class_eval_const_bool(value->ternary.condition);
        if (!choose.some)
            return (struct reserved_constant_option){};
        return reserved_constant(choose.value ? value->ternary.yes : value->ternary.no);
    }
    case EXPR_TYPED:
        return reserved_constant(value->typed.value);
    default:
        return (struct reserved_constant_option){};
    }
}

// routes_reserved.rs:223-279
bool reserved_reservations(const struct route_table *table, struct expr_list args, struct syntax_span span,
                           struct size_slice_pair_list_list *out, struct type_error *error) {
    *out = (struct size_slice_pair_list_list){};
    if (!args.count || args.at[0].kind != EXPR_STR)
        return true;
    struct slice name = args.at[0].str.text;
    uint32_t index = 0;
    while (index < table->routes.count
           && (table->routes.at[index].notfound || !slice_equal(table->routes.at[index].name, name)))
        index++;
    if (index == table->routes.count)
        return true;
    struct slice pattern = table->routes.at[index].pattern;
    struct expr_list values = {args.at + 1, args.count - 1, args.count - 1};
    for (uint32_t e = 0; e < index; e++) {
        const struct route_route *earlier = &table->routes.at[e];
        if (earlier->notfound || model_parts(earlier->pattern).count != model_parts(pattern).count)
            continue;
        struct size_slice_pair_list tests = {};
        struct builder path = {};
        if (!reservation_tests(pattern, earlier, values, &tests, &path))
            continue;
        if (!tests.count)
            return sink_err(TEXT("route-unknown"),
                            format("path(\"{}\", ...) opens another destination. {} is reserved for {}. "
                                   "Choose a different path value.",
                                   name, built(&path), earlier->name),
                            span, error);
        PUSH(out, tests);
    }
    return true;
}

// routes_reserved.rs:283-309
struct syntax_span_slice_pair_option reserved_shared_urls(const struct ast_file *file, bool captures) {
    if (!file->routes.some)
        return (struct syntax_span_slice_pair_option){};
    struct route_decl_list rows = {};
    EACH (r, file->routes.value.rows) {
        if (!r->notfound && !ast_file_route_static_pages(file, r->name).some
            && (!captures || slice_contains(r->pattern, TEXT("/:"))))
            PUSH(&rows, *r);
    }
    // Types can only separate patterns that share a URL without them.
    struct path_pattern_list untyped = {};
    EACH (r, rows)
        PUSH(&untyped, route_path_pattern(r));
    bool shared = false;
    struct model_refusal refusal;
    if (model_check_path_patterns(untyped, &shared, &refusal) && !shared)
        return (struct syntax_span_slice_pair_option){};
    for (uint32_t i = 0; i < rows.count; i++) {
        struct reserved_pattern pattern = reserved_pattern_route(&rows.at[i], (struct slice_list_option){});
        for (uint32_t j = 0; j < i; j++) {
            struct reserved_pattern first = reserved_pattern_route(&rows.at[j], (struct slice_list_option){});
            struct slice_option url = reserved_pattern_shared_url(&first, &pattern, file);
            if (!url.some)
                continue;
            struct slice pair =
                format("{} and {} both match {}", rows.at[j].name, rows.at[i].name, url.value);
            return (struct syntax_span_slice_pair_option){true, {rows.at[i].span, pair}};
        }
    }
    return (struct syntax_span_slice_pair_option){};
}

// routes_reserved.rs:313-333
bool reserved_check_reserved_paths(const struct ast_file *file, const struct ast_component *root,
                                   struct type_error *error) {
    if (!file->routes.some)
        return true;
    EACH (f, file->fns) {
        if (slice_is(f->name, "path"))
            return true;
    }
    const struct routes_decl *routes = &file->routes.value;
    struct route_table table = routes_table(routes);
    if (!check_path_calls(routes_calls(file, TEXT("path")), &table, error))
        return false;
    if (!routes->fragments.count)
        return true;
    struct expr_ref_list bound = routes_component_expressions(LIST_OF(struct ast_component_ref_list, root));
    for (uint32_t i = 0; i < bound.count; i++) {
        const struct expr *call = bound.at[i];
        if (call->kind == EXPR_CALL && slice_is(call->call.name, "path")) {
            struct size_slice_pair_list_list reservations = {};
            if (!reserved_reservations(&table, call->call.args, call->call.span, &reservations, error))
                return false;
        }
    }
    return true;
}
