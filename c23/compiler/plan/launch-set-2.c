// plan/src/launch_set.rs
#include "plan.h"

enum : uint32_t { TERM_NODES = 256 };

static struct launch_set_slice launch_set_slice_derive_by(
    const struct plan *plan, struct launch_set_index (*lookup)(void *context, struct launch_set_reads *),
    void *context);

// launch_set.rs:108-111
struct slice launch_set_reads_source(struct launch_set_reads *self, const struct fetches_row *f) {
    self->visits.at[3] += 1;
    return plan_str(self->plan, self->plan->sources.at[f->source].name);
}

// launch_set.rs:119-122
struct slice_slice_pair_list launch_set_reads_header_parts(struct launch_set_reads *self,
                                                           const struct fetches_row *f) {
    self->visits.at[4] += f->headers.len;
    return plan_fetch_parts(self->plan, f->headers);
}

// launch_set.rs:126-129
struct str_id launch_set_reads_token(struct launch_set_reads *self, const struct theme_row *t) {
    self->visits.at[5] += 1;
    return t->name;
}

// Orders the declared sources by name, then by declaration index, as the Rust tuples do.
static int launch_set_source_order(const void *a, const void *b) {
    const struct slice_size_pair *x = a, *y = b;
    int by_name = slice_order(&x->first, &y->first);
    return by_name ? by_name : size_order(&x->second, &y->second);
}

// Two sources with the same name are one entry: the first declared is kept.
static int launch_set_source_name_order(const void *a, const void *b) {
    const struct slice_size_pair *x = a, *y = b;
    return slice_order(&x->first, &y->first);
}

// launch_set.rs:150-172
struct launch_set_index launch_set_index_new(struct launch_set_reads *reads) {
    const struct plan *plan = reads->plan;
    struct slice_size_pair_list sources = {};
    for (uint32_t i = 0; i < plan->fetches.count; i++) {
        struct slice_size_pair source = {launch_set_reads_source(reads, &plan->fetches.at[i]), i};
        PUSH(&sources, source);
    }
    SORT(&sources, launch_set_source_order);
    DEDUP(&sources, launch_set_source_name_order);
    struct str_id_list tokens = {};
    EACH (t, plan->theme)
        PUSH(&tokens, launch_set_reads_token(reads, t));
    SORT(&tokens, str_id_order);
    DEDUP(&tokens, str_id_order);
    return (struct launch_set_index){plan->fetches, sources, tokens};
}

// launch_set.rs:177-182
const struct fetches_row *launch_set_index_source(struct launch_set_index *self,
                                                  struct launch_set_reads *arg1, struct slice name) {
    (void)arg1;
    uint32_t low = 0, high = self->sources.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        int order = slice_order(&name, &self->sources.at[mid].first);
        if (order == 0)
            return &self->fetches.at[self->sources.at[mid].second];
        if (order < 0)
            high = mid;
        else
            low = mid + 1;
    }
    return nullptr;
}

// launch_set.rs:185-187
bool launch_set_index_token(struct launch_set_index *self, struct launch_set_reads *arg1, struct str_id s) {
    (void)arg1;
    uint32_t low = 0, high = self->tokens.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (self->tokens.at[mid].value == s.value)
            return true;
        if (self->tokens.at[mid].value < s.value)
            low = mid + 1;
        else
            high = mid;
    }
    return false;
}

// The lookup of `Index::new`, which takes no context.
static struct launch_set_index launch_set_index_derive_lookup([[maybe_unused]] void *context,
                                                              struct launch_set_reads *reads) {
    return launch_set_index_new(reads);
}

// launch_set.rs:202-204
struct launch_set_slice launch_set_slice_derive(const struct plan *plan) {
    return launch_set_slice_derive_by(plan, launch_set_index_derive_lookup, nullptr);
}

// Whether `s` is asked by another resource: the element after the first one not below `s` is `s`.
static bool launch_set_is_duplicate(struct str_id_list asked, struct str_id s) {
    if (!asked.count)
        return false;
    uint32_t low = 0, high = asked.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (asked.at[mid].value < s.value)
            low = mid + 1;
        else
            high = mid;
    }
    return low + 1 < asked.count && asked.at[low + 1].value == s.value;
}

// The gate as the row keeps it, or none when it was refused.
static struct launch_set_launch_option launch_set_gate_ok(struct launch_set_launch_slice_result gate) {
    return gate.ok ? (struct launch_set_launch_option){true, gate.value}
                   : (struct launch_set_launch_option){};
}

// launch_set.rs:264-317: the refusal of a resource's body, or empty when its body is admitted.
static struct slice launch_set_body_kind(const struct plan *plan, const struct fetches_row *f,
                                         struct launch_set_launch_list args, struct launch_body_slice *out) {
    if (!slice_is(plan_str(plan, f->method), "POST")) {
        *out = (struct launch_body_slice){};
        return (struct slice){};
    }
    if (slice_is(plan_str(plan, f->body), "graphql")) {
        struct slice doc = plan_str(plan, f->document);
        if (!launch_set_is_readonly_graphql_document(doc))
            return TEXT("not a read-only GraphQL query");
        *out = (struct launch_body_slice){.kind = LAUNCH_BODY_SLICE_GRAPHQL, .graphql = doc};
        return (struct slice){};
    }
    // `POST` with `body json`: admit ONLY verified query-only GraphQL JSON.
    struct slice_slice_pair_list names = plan_fetch_parts(plan, f->params);
    struct slice query_doc = {};
    bool has_query_doc = false;
    for (uint32_t i = 0; i < names.count && i < args.count; i++) {
        if (!slice_is(names.at[i].first, "query"))
            continue;
        const struct launch_set_launch *term = &args.at[i];
        if (term->kind == LAUNCH_SET_LAUNCH_LITERAL && term->literal.kind == PLAN_VALUE_STR) {
            query_doc = term->literal.str;
            has_query_doc = true;
        }
        break;
    }
    if (!has_query_doc || !launch_set_is_readonly_graphql_document(query_doc))
        return TEXT("not a GET");
    *out = (struct launch_body_slice){.kind = LAUNCH_BODY_SLICE_JSON};
    return (struct slice){};
}

// launch_set.rs:422-431
static bool launch_set_named(const struct launch_set_launch *a, struct slice *error) {
    if (a->kind == LAUNCH_SET_LAUNCH_IF) {
        if (!launch_set_kind(a).some) {
            *error = TEXT("a branch whose ways are of two kinds");
            return false;
        }
        TRY(launch_set_named(a->if_.yes, error));
        return launch_set_named(a->if_.no, error);
    }
    if (a->kind == LAUNCH_SET_LAUNCH_EQ || a->kind == LAUNCH_SET_LAUNCH_NOT) {
        *error = TEXT("an argument the launch URL does not name");
        return false;
    }
    if (a->kind == LAUNCH_SET_LAUNCH_RECORD) {
        EACH (field, a->record)
            TRY(launch_set_named(&field->second, error));
        return true;
    }
    if (a->kind == LAUNCH_SET_LAUNCH_OPT_SOME)
        return launch_set_named(a->opt_some, error);
    return true;
}

// launch_set.rs:397-437
bool launch_set_read(const struct resources_row *r, struct launch_set_launch_slice_result *gate,
                     struct slice_slice_pair_list headers, struct scratch *scratch,
                     struct launch_set_reads_mut_launch_set_index_mut_pair arg4,
                     struct launch_set_launch_launch_set_launch_list_pair *out, struct slice *error) {
    struct launch_set_reads *reads = arg4.first;
    EACH (h, headers) {
        if (slice_contains(h->second, TEXT("{secret:"))) {
            *error = TEXT("names a secret");
            return false;
        }
    }
    EACH (h, headers) {
        if (slice_contains(h->second, TEXT("{"))) {
            *error = TEXT("a templated header");
            return false;
        }
    }
    if (!gate->ok) {
        *error = gate->error;
        return false;
    }
    bool never = launch_set_launch_equal(
        &gate->value, &(struct launch_set_launch){.kind = LAUNCH_SET_LAUNCH_LITERAL,
                                                  .literal = {.kind = PLAN_VALUE_BOOL, .bool_ = false}});
    size_t text = 0;
    EACH (h, headers) {
        size_t len = h->first.length + h->second.length;
        text = text > SIZE_MAX - len ? SIZE_MAX : text + len;
    }
    uint32_t spent_text = text > UINT32_MAX ? UINT32_MAX : (uint32_t)text;
    TRY(launch_set_reads_spend(reads, (struct u32_x3){{0, 0, spent_text}}, error));
    struct launch_set_launch_list args = {};
    EACH (a, args_range_iter(r->args)) {
        struct launch_set_launch value = {};
        TRY(launch_set_decided(plan_arg(reads->plan, *a)->expr, scratch, arg4, &value, error));
        if (!args.count)
            array_reserve(&args, r->args.len < TERM_NODES ? r->args.len : TERM_NODES);
        PUSH(&args, value);
    }
    // An argument names a value, or chooses between two of one kind.
    if (never) {
        *error = TEXT("never asked at launch");
        return false;
    }
    EACH (a, args)
        TRY(launch_set_named(a, error));
    struct launch_set_launch_slice_result taken =
        REPLACE(gate, ((struct launch_set_launch_slice_result){.ok = false, .error = TEXT("read")}));
    if (!taken.ok) {
        *error = taken.error;
        return false;
    }
    *out = (struct launch_set_launch_launch_set_launch_list_pair){taken.value, args};
    return true;
}

// launch_set.rs:207-383
// The launch set of `plan`, finding sources and tokens through the lookup `lookup` makes.
static struct launch_set_slice launch_set_slice_derive_by(
    const struct plan *plan, struct launch_set_index (*lookup)(void *context, struct launch_set_reads *),
    void *context) {
    struct launch_row_slice_list rows = {};
    struct slice_slice_launch_set_launch_option_triple_list refused = {};
    struct slice_launch_set_launch_pair_list over = {};
    struct launch_set_reads reads = {.plan = plan, .code = plan->code};
    struct launch_set_index lookup_index = lookup(context, &reads);
    struct str_id_list asked = {};
    struct bool_list placeholder = {};
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        const struct resources_row *r = &plan->resources.at[i];
        if (plan->resources.count > 1)
            PUSH(&asked, r->source);
        if (r->placeholder.some) {
            if (!placeholder.count)
                for (uint32_t k = 0; k < plan->resources.count; k++)
                    PUSH(&placeholder, false);
            placeholder.at[r->placeholder.value] = true;
        }
    }
    SORT(&asked, str_id_order);
    struct scratch scratch = {};
    struct slice_slice_pair_list headers_buf = {};
    struct launch_set_reads_mut_launch_set_index_mut_pair pair = {&reads, &lookup_index};
    for (uint32_t idx = 0; idx < plan->resources.count; idx++) {
        const struct resources_row *r = &plan->resources.at[idx];
        bool is_placeholder = idx < placeholder.count && placeholder.at[idx];
        reads.visits.at[0] += 1;
        struct slice name = plan_str(plan, r->name);
        const struct fetches_row *fetch =
            launch_set_index_source(&lookup_index, &reads, plan_str(plan, r->source));
        // The gate is read first, so that a refusal keeps it, and charged to the
        // resource's allowance as its arguments and headers are. A resource with no `when`
        // is gated on `true`, a node of its row.
        reads.spent = (struct u32_x3){{0, r->gate.len == 0, 0}};
        reads.visits.at[2] = reads.visits.at[2] > UINT32_MAX - reads.spent.at[1]
                                 ? UINT32_MAX
                                 : reads.visits.at[2] + reads.spent.at[1];
        struct launch_set_launch_slice_result gate = {
            .ok = true,
            .value = {.kind = LAUNCH_SET_LAUNCH_LITERAL,
                      .literal = {.kind = PLAN_VALUE_BOOL, .bool_ = true}}};
        struct u32_list gate_args = args_range_iter(r->gate);
        uint32_t *gate_arg = FIRST(gate_args);
        if (gate_arg) {
            struct launch_set_launch value = {};
            struct slice decided_error = {};
            if (launch_set_decided(plan_arg(plan, *gate_arg)->expr, &scratch, pair, &value, &decided_error))
                gate = (struct launch_set_launch_slice_result){.ok = true, .value = value};
            else
                gate = (struct launch_set_launch_slice_result){.error = decided_error};
        }
        struct slice why = {};
        if (r->each.len || is_placeholder)
            why = TEXT("not a root resource");
        else if (r->initial.len > 0)
            why = TEXT("answered at build");
        else if (!fetch)
            why = TEXT("not a declared source");
        else if (slice_is(plan_str(plan, fetch->method), "GET") && plan_str(plan, fetch->body).length)
            why = TEXT("sends a body");
        else if (!slice_is(plan_str(plan, fetch->method), "GET")
                 && !(slice_is(plan_str(plan, fetch->method), "POST")
                      && (slice_is(plan_str(plan, fetch->body), "json")
                          || slice_is(plan_str(plan, fetch->body), "graphql"))))
            why = TEXT("not a GET");
        else if (launch_set_is_duplicate(asked, r->source))
            why = TEXT("another resource asks its source");
        else {
            headers_buf.count = 0;
            EXTEND(&headers_buf, launch_set_reads_header_parts(&reads, fetch));
            struct launch_set_launch_launch_set_launch_list_pair read_out = {};
            if (launch_set_read(r, &gate, headers_buf, &scratch, pair, &read_out, &why)) {
                struct launch_set_launch gate_value = read_out.first;
                struct launch_set_launch_list args = read_out.second;
                struct launch_body_slice body = {};
                struct slice body_refusal = launch_set_body_kind(plan, fetch, args, &body);
                if (body_refusal.length) {
                    PUSH(&refused, ((struct slice_slice_launch_set_launch_option_triple){
                                       name, body_refusal, {true, gate_value}}));
                    continue;
                }
                // The ninth row discards the set; none is built past it.
                if (rows.count == LAUNCH_ROWS || over.count) {
                    EACH (w, rows)
                        PUSH(&over, ((struct slice_launch_set_launch_pair){w->resource, w->gate}));
                    rows.count = 0;
                    PUSH(&over, ((struct slice_launch_set_launch_pair){name, gate_value}));
                    continue;
                }
                bool accept = false, content_type = false;
                EACH (h, headers_buf) {
                    accept = accept || slice_equal_ignore_case(h->first, TEXT("accept"));
                    content_type = content_type || slice_equal_ignore_case(h->first, TEXT("content-type"));
                }
                bool is_post = slice_is(plan_str(plan, fetch->method), "POST");
                struct slice_slice_pair_list headers = {};
                EXTEND(&headers, headers_buf);
                if (!accept)
                    PUSH(&headers, ((struct slice_slice_pair){TEXT("Accept"), TEXT("application/json")}));
                if (is_post && !content_type)
                    PUSH(&headers,
                         ((struct slice_slice_pair){TEXT("Content-Type"), TEXT("application/json")}));
                struct slice_slice_pair_list names = plan_fetch_parts(plan, fetch->params);
                struct slice_launch_set_launch_pair_list bound_args = {};
                for (uint32_t i = 0; i < names.count && i < args.count; i++)
                    PUSH(&bound_args, ((struct slice_launch_set_launch_pair){names.at[i].first, args.at[i]}));
                reads.visits.at[6] += 1;
                struct launch_row_slice row = {
                    .resource = name,
                    .source = plan_str(plan, r->source),
                    .method = plan_str(plan, fetch->method),
                    .url = plan_str(plan, fetch->url),
                    .origin = plan_str(plan, fetch->origin),
                    .headers = headers,
                    .body = body,
                    .gate = gate_value,
                    .args = bound_args,
                };
                PUSH(&rows, row);
                continue;
            }
        }
        PUSH(&refused,
             ((struct slice_slice_launch_set_launch_option_triple){name, why, launch_set_gate_ok(gate)}));
    }
    EACH (o, over)
        PUSH(&refused, ((struct slice_slice_launch_set_launch_option_triple){
                           o->first, TEXT("over the launch set's cap"), {true, o->second}}));
    return (struct launch_set_slice){.rows = rows, .refused = refused, .visits = reads.visits};
}
