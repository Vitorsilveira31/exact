// contract/lower/src/resource_args.rs
#include "lower.h"

static const struct slice PURE_1[] = {
    TEXT("length"),
    TEXT("isEmpty"),
    TEXT("toString"),
    TEXT("floor"),
    TEXT("max"),
    TEXT("min"),
    TEXT("stack"),
    TEXT("top"),
    TEXT("depth"),
    TEXT("params"),
    TEXT("searchParam"),
    TEXT("encodeURIComponent"),
    TEXT("encodeRouteSegment"),
    TEXT("includes"),
    TEXT("trim"),
    TEXT("first"),
    TEXT("map"),
    TEXT("filter"),
    TEXT("join"),
    TEXT("at"),
    TEXT("startsWith"),
    TEXT("endsWith"),
    TEXT("slice"),
    TEXT("replaceAll"),
    TEXT("escapeHtml"),
    TEXT("toLowerCase"),
    TEXT("concat"),
    TEXT("indexOf"),
    TEXT("split"),
    TEXT("parseNumber"),
    TEXT("ceil"),
    TEXT("round"),
    TEXT("calendarDiff"),
    TEXT("calendarAdd"),
    TEXT("utcOffsetAt"),
    TEXT("timestampAt"),
    TEXT("toFixed"),
    TEXT("formatDecimal"),
    TEXT("sin"),
    TEXT("cos"),
    TEXT("sqrt"),
    TEXT("cbrt"),
    TEXT("atan2"),
    TEXT("exp"),
    TEXT("log"),
    TEXT("pow"),
    TEXT("sum"),
    TEXT("sortBy"),
    TEXT("toUpperCase"),
    TEXT("range"),
    TEXT("flat"),
    TEXT("fragment"),
    TEXT("firstGraphemes"),
    TEXT("canonicalLocale"),
    TEXT("normalize"),
    TEXT("foldAccents"),
    TEXT("graphemes"),
    TEXT("isIdeographic"),
};
static const struct slice_list PURE = {(void *)PURE_1, 58, 0};

static bool lower_lowerer_keep_identity(struct lower_lowerer *self, const struct ast_component *root,
                                        const struct types_scope *scope, const struct resource_decl *r,
                                        bool has_account_partition, struct lower_error *error);
static struct slice_option lower_lowerer_resolve_literal_query_param(struct lower_lowerer *self,
                                                                     const struct fetches_row *fetch,
                                                                     const struct resource_decl *r);

static bool refuse_at(struct slice id, struct slice message, struct syntax_span span,
                      struct lower_error *error) {
    *error = (struct lower_error){id, message, span};
    return false;
}

// The refusal of a kept request names the resource by its name before the `#` of its lifting.
static bool keep_refuse(struct slice id, struct slice why, const struct resource_decl *r,
                        struct lower_error *error) {
    struct slice before = {}, after = {};
    struct slice name = slice_split_once(r->name, TEXT("#"), &before, &after) ? before : r->name;
    return refuse_at(id, format("`{}` cannot say `keep`: {}", name, why), r->span, error);
}

static bool keep_identity_refuse(struct slice why, const struct resource_decl *r, struct lower_error *error) {
    return keep_refuse(
        TEXT("lower-resource-keep-identity"),
        format("{}. A kept answer is shown at the next launch only for the request that launch sends, "
               "which it computes before any answer lands",
               why),
        r, error);
}

// resource_args.rs:11-133
bool lower_lowerer_resource_args(struct lower_lowerer *self, const struct ast_component *root,
                                 const struct types_scope *scope, struct owned_row_list owned,
                                 bool has_account_partition, struct lower_error *error) {
    for (uint32_t i = 0; i < root->resources.count; i++) {
        const struct resource_decl *r = &root->resources.at[i];
        if (!lower_lowerer_read_visible_keys(self, r, &self->types->components.at[0].resources.at[i], error))
            return false;
        if (r->keep) {
            bool declared = plan_fetch_named(plan_builder_plan(&self->b), r->source) != nullptr;
            if (!(slice_is(r->source, "exactSurface") || declared) || r->transient)
                return refuse_at(
                    TEXT("lower-resource-keep"),
                    TEXT("`keep` is only for an exactSurface reader or a resource of a source declared in "
                         "Contract, and cannot combine with `transient`"),
                    r->span, error);
            if (declared && !lower_lowerer_keep_identity(self, root, scope, r, has_account_partition, error))
                return false;
            plan_builder_set_resource_keep(&self->b, self->resources.at[i]);
        }
        struct types_scope inner = types_scope_clone(scope);
        if (r->each.some) {
            const struct resource_each *each = &r->each.value;
            if (sources_runner_owned_source(r->source))
                return refuse_at(
                    TEXT("lower-resource-for-source"),
                    format("`{}` is the runner's, one answer for the app: a resource over a list asks a "
                           "data source for each element",
                           r->source),
                    r->span, error);
            struct plan_code list = {};
            if (!lower_lowerer_expr_code(self, &each->list, scope, 0, &list, error))
                return false;
            struct types_ty probed = {};
            struct slice_syntax_span_pair probe_error = {};
            struct types_ty item = {.kind = TYPES_TY_UNKNOWN};
            if (types_scope_probe(scope, &each->list, &self->types->shapes, &probed, &probe_error)) {
                if (probed.kind == TYPES_TY_LIST)
                    item = *probed.list;
                else if (probed.kind == TYPES_TY_BOUNDED_LIST)
                    item = *probed.bounded_list.item;
            }
            struct slice_ref_types_ty_triple binding = {each->item, {REF_PARAM, .param = 0}, item};
            struct slice_ref_types_ty_triple_list frame = {};
            PUSH(&frame, binding);
            types_scope_push(&inner, frame);
            struct expr element = {EXPR_IDENT, .ident = {each->item, each->span}};
            const struct expr *key_expr = each->key.some ? &each->key.value : &element;
            struct plan_code key = {};
            if (!lower_lowerer_expr_code(self, key_expr, &inner, 0, &key, error))
                return false;
            plan_builder_set_resource_each(&self->b, self->resources.at[i], list, key);
        }
        struct types_ty cursor = {};
        if (r->pages.some) {
            const struct resource_pages *pages = &r->pages.value;
            if (sources_host_owned_source(r->source))
                return refuse_at(
                    TEXT("lower-pages-source"),
                    format("`{}` reports a host fact. Use a source that accepts a cursor.", r->source),
                    pages->span, error);
            struct type_error cursor_error = {};
            if (!types_shapes_page_cursor(&self->types->shapes, pages, &cursor, &cursor_error))
                return refuse_at(cursor_error.id, cursor_error.message, cursor_error.span, error);
            inner = types_scope_page_args(scope, pages, &cursor);
        }
        const struct types_ty_list *declared_params =
            slice_types_ty_list_map_get(self->source_params, r->source);
        struct plan_code_list args = {};
        for (uint32_t ai = 0; ai < r->args.count; ai++) {
            const struct expr *a = &r->args.at[ai];
            struct asm_ asm_ = asm__new();
            uint16_t locals = 0;
            const struct expr *value = a;
            if (a->kind == EXPR_NAMED_ARG && slice_is(r->source, "exactGeometry"))
                value = a->named_arg.value;
            struct types_ty have = {};
            if (!expr_compile(self, &asm_, value, &inner, &locals, &have, error))
                return false;
            if (declared_params && ai < declared_params->count)
                tagged_enums_coerce_id(&asm_, &have, &declared_params->at[ai]);
            PUSH(&args, plan_builder_code(&self->b, asm_));
        }
        struct args_range range = plan_builder_args(&self->b, args);
        plan_builder_set_resource_args(&self->b, self->resources.at[i], range);
        // @ref LLP 1161.002 D1 — read in the root's scope, as the arguments are.
        if (r->gate.some) {
            const struct types_scope *gate_scope = r->pages.some ? scope : &inner;
            struct plan_code code = {};
            if (!lower_lowerer_expr_code(self, &r->gate.value, gate_scope, 0, &code, error))
                return false;
            // @ref LLP 1161.002 D2 — a closed gate drops an answer, so the next question never
            // reads it. A host's own reading, such as the time, stays, and so does each
            // element's answer of a list. Pages reset by themselves.
            bool stays = r->each.some || r->pages.some || sources_runner_owned_source(r->source)
                         || sources_host_owned_source(r->source);
            // @ref LLP 1191 S4b — and what mounts its owning instance.
            const struct owned_row *shown = nullptr;
            EACH (o, owned) {
                if (slice_equal(o->name, r->name)) {
                    shown = o;
                    break;
                }
            }
            if (!stays) {
                plan_builder_set_resource_mount(&self->b, self->resources.at[i], code, code);
            } else if (shown && shown->shown.some) {
                struct plan_code mounts = {};
                if (!lower_lowerer_expr_code(self, &shown->shown.value, gate_scope, 0, &mounts, error))
                    return false;
                plan_builder_set_resource_mount(&self->b, self->resources.at[i], code, mounts);
            } else {
                plan_builder_set_resource_gate(&self->b, self->resources.at[i], code);
            }
        }
        if (r->pages.some
            && !lower_lowerer_lower_pages(self, self->resources.at[i], r->name, &r->pages.value, &cursor,
                                          scope, error))
            return false;
        // @ref LLP 1027.005 D6 — declare first, install the full argument
        // list, then count its context tail. No `with` keeps the default 0.
        if (r->identity.some) {
            size_t context = r->args.count - r->identity.value;
            if (context > UINT16_MAX)
                return refuse_at(TEXT("lower-resource-context"),
                                 TEXT("a resource supports at most 65535 request context values"), r->span,
                                 error);
            plan_builder_set_resource_context(&self->b, self->resources.at[i], (uint16_t)context);
        }
    }
    return true;
}

// resource_args.rs:142-213
// A declared source's `keep` (LLP 1162.000 D2, LLP 1172.009 step 3). A request that names a
// secret is admitted only when the app declares an account partition (`partition account
// keep-sealed`), which keys kept answers per signed-in account; it is not over a list; and
// everything the launch feeds the request (its arguments, each `with` parameter, its gate) is a
// literal, the router, or a derive or pure function of those (plus `exactAccount()` in the gate
// of an account-partitioned app), so the next launch computes the same request before any network
// answer lands.
static bool lower_lowerer_keep_identity(struct lower_lowerer *self, const struct ast_component *root,
                                        const struct types_scope *scope, const struct resource_decl *r,
                                        bool has_account_partition, struct lower_error *error) {
    const struct slice *secret = slice_slice_map_get(self->source_secrets, r->source);
    if (secret && !has_account_partition)
        return keep_refuse(
            TEXT("lower-resource-keep-secret"),
            format("its request names the secret `{}`. This slice keeps only answers any launch of "
                   "this app may see; an answer fetched with a secret needs account keying. Remove "
                   "`keep`",
                   *secret),
            r, error);
    const struct plan *plan = plan_builder_plan(&self->b);
    const struct fetches_row *fetch = plan_fetch_named(plan, r->source);
    if (fetch) {
        struct slice method = plan_str(plan, fetch->method);
        struct slice body_kind = plan_str(plan, fetch->body);
        bool read_only = slice_is(method, "GET");
        if (!read_only && slice_is(method, "POST")) {
            if (slice_is(body_kind, "graphql")) {
                read_only = launch_set_is_readonly_graphql_document(plan_str(plan, fetch->document));
            } else if (slice_is(body_kind, "json")) {
                struct slice_option query = lower_lowerer_resolve_literal_query_param(self, fetch, r);
                read_only = query.some && launch_set_is_readonly_graphql_document(query.value);
            }
        }
        if (!read_only)
            return keep_refuse(
                TEXT("lower-resource-keep-method"),
                format("its source `{}` uses `{}` without a read-only GraphQL query document; `keep` "
                       "is only for read-only requests (`GET` or query-only GraphQL `POST`). Remove "
                       "`keep`",
                       r->source, method),
                r, error);
    }
    if (r->each.some)
        return keep_identity_refuse(
            TEXT("it asks once for each element of a list, which the launch knows only once "
                 "the list answers"),
            r, error);
    struct launch_walk walk = {};
    walk.root = root;
    walk.scope = scope;
    walk.router = plan->router;
    walk.slots = self->slots;
    walk.fns = self->fns;
    walk.shapes = &self->types->shapes;
    for (uint32_t i = 0; i < root->derives.count; i++)
        PUSH(&walk.seen, false);
    struct slice walk_error = {};
    for (uint32_t i = 0; i < r->args.count; i++) {
        if (!launch_walk_expr(&walk, &r->args.at[i], &walk_error))
            return keep_identity_refuse(walk_error, r, error);
    }
    if (r->gate.some) {
        walk.allow_account_resource = has_account_partition;
        if (!launch_walk_expr(&walk, &r->gate.value, &walk_error))
            return keep_identity_refuse(walk_error, r, error);
    }
    return true;
}

// resource_args.rs:217-239
// Resolves a literal string `query` parameter on a `POST` `body json` source (including zero-arg
// pure helper functions like `homeDocument()`), matching `LaunchSet::derive`.
static struct slice_option lower_lowerer_resolve_literal_query_param(struct lower_lowerer *self,
                                                                     const struct fetches_row *fetch,
                                                                     const struct resource_decl *r) {
    struct slice_slice_pair_list parts = plan_fetch_parts(plan_builder_plan(&self->b), fetch->params);
    uint32_t query_idx = 0;
    while (query_idx < parts.count && !slice_equal(parts.at[query_idx].first, TEXT("query")))
        query_idx++;
    if (query_idx == parts.count || query_idx >= r->args.count)
        return (struct slice_option){};
    const struct expr *expr = &r->args.at[query_idx];
    for (int depth = 0; depth < 8; depth++) {
        switch (expr->kind) {
        case EXPR_STR:
            return (struct slice_option){true, expr->str.text};
        case EXPR_TYPED:
            expr = expr->typed.value;
            break;
        case EXPR_NAMED_ARG:
            expr = expr->named_arg.value;
            break;
        case EXPR_CALL: {
            const struct fn_decl_ref_expr_ref_pair *fn =
                slice_fn_decl_ref_expr_ref_pair_map_get(self->fns, expr->call.name);
            if (expr->call.args.count || !fn)
                return (struct slice_option){};
            expr = fn->second;
            break;
        }
        default:
            return (struct slice_option){};
        }
    }
    return (struct slice_option){};
}

// resource_args.rs:324-329
static bool launch_walk_all(struct launch_walk *self, struct expr_list items, struct slice *error) {
    EACH (item, items) {
        if (!launch_walk_expr(self, item, error))
            return false;
    }
    return true;
}

bool launch_walk_within(struct launch_walk *self, struct slice_list names, const struct expr *body,
                        struct slice *error) {
    EXTEND(&self->bound, names);
    bool walked = launch_walk_expr(self, body, error);
    self->bound.count -= names.count;
    return walked;
}

// resource_args.rs:331-426
bool launch_walk_expr(struct launch_walk *self, const struct expr *expr, struct slice *error) {
    switch (expr->kind) {
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
        return true;
    case EXPR_TEMPLATE:
        EACH (part, expr->template.parts) {
            if (part->kind == TEMPLATE_PART_EXPR && !launch_walk_expr(self, &part->expr, error))
                return false;
        }
        return true;
    case EXPR_LIST:
        return launch_walk_all(self, expr->list.items, error);
    case EXPR_ENUM_VARIANT:
        return launch_walk_all(self, expr->enum_variant.args, error);
    case EXPR_RECORD_UPDATE:
        return launch_walk_expr(self, expr->record_update.base, error)
               && launch_walk_all(self, expr->record_update.fields, error);
    case EXPR_SOME:
        return launch_walk_expr(self, expr->some.value, error);
    case EXPR_MEMBER:
        return launch_walk_expr(self, expr->member.base, error);
    case EXPR_NAMED_ARG:
        return launch_walk_expr(self, expr->named_arg.value, error);
    case EXPR_UNARY:
        return launch_walk_expr(self, expr->unary.operand, error);
    case EXPR_PARSE_ID:
        return launch_walk_expr(self, expr->parse_id.expr, error);
    case EXPR_TYPED:
        return launch_walk_expr(self, expr->typed.value, error);
    case EXPR_BINARY:
        return launch_walk_expr(self, expr->binary.left, error)
               && launch_walk_expr(self, expr->binary.right, error);
    case EXPR_TERNARY:
        return launch_walk_expr(self, expr->ternary.condition, error)
               && launch_walk_expr(self, expr->ternary.yes, error)
               && launch_walk_expr(self, expr->ternary.no, error);
    case EXPR_MATCH:
        return launch_walk_expr(self, expr->match.subject, error)
               && launch_walk_within(self, LIST_OF(struct slice_list, expr->match.var), expr->match.some,
                                     error)
               && launch_walk_expr(self, expr->match.none, error);
    case EXPR_ENUM_MATCH:
        if (!launch_walk_expr(self, expr->enum_match.subject, error))
            return false;
        if (expr->enum_match.outcome && expr->enum_match.outcome->gate
            && !launch_walk_expr(self, expr->enum_match.outcome->gate, error))
            return false;
        EACH (arm, expr->enum_match.arms) {
            struct slice_list names = arm->pattern.kind == MATCH_PATTERN_VARIANT
                                          ? arm->pattern.variant.bindings
                                          : (struct slice_list){};
            if (!launch_walk_within(self, names, &arm->body, error))
                return false;
        }
        return true;
    case EXPR_OUTCOME_IS:
        return launch_walk_expr(self, expr->outcome_is.subject, error);
    case EXPR_ARROW:
        return launch_walk_within(self, expr->arrow.params, expr->arrow.body, error);
    case EXPR_LET:
        return launch_walk_expr(self, expr->let.value, error)
               && launch_walk_within(self, LIST_OF(struct slice_list, expr->let.name), expr->let.body, error);
    case EXPR_CALL: {
        const struct slice name = expr->call.name;
        const struct fn_decl_ref_expr_ref_pair *fn = slice_fn_decl_ref_expr_ref_pair_map_get(self->fns, name);
        if (fn) {
            if (self->fn_depth >= 8) {
                *error = format("its request calls `{}()` past the pure helper expansion limit", name);
                return false;
            }
            if (!launch_walk_all(self, expr->call.args, error))
                return false;
            struct slice_list params = {};
            EACH (p, fn->first->params)
                PUSH(&params, p->name);
            self->fn_depth++;
            bool walked = launch_walk_within(self, params, fn->second, error);
            self->fn_depth--;
            return walked;
        }
        if (slice_list_has(PURE, name) || records_is_record_call(name, self->shapes))
            return launch_walk_all(self, expr->call.args, error);
        *error =
            format("its request reads `{}()`, which is not a pure function of literals and the router", name);
        return false;
    }
    case EXPR_IDENT: {
        const struct slice name = expr->ident.name;
        if (slice_list_has(self->bound, name))
            return true;
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(self->scope, name);
        if (found.some) {
            struct ref target = found.value.first;
            switch (target.kind) {
            case REF_DERIVE:
                if (self->seen.at[target.derive])
                    return true;
                self->seen.at[target.derive] = true;
                return launch_walk_expr(self, &self->root->derives.at[target.derive].expr, error);
            case REF_SLOT:
                if (self->router.some && self->router.value == self->slots.at[target.slot])
                    return true;
                *error = format("its request reads the state `{}`, which is not the router", name);
                return false;
            case REF_RESOURCE:
                if (self->allow_account_resource && target.resource < self->root->resources.count
                    && slice_is(self->root->resources.at[target.resource].source, "exactAccount"))
                    return true;
                *error = format("its request reads `{}`, another answer", name);
                return false;
            case REF_MUTATION:
                *error = format("its request reads `{}`, another answer", name);
                return false;
            default:
                break;
            }
        }
        *error = format("its request reads `{}`, which is not a literal, the router or a derive of them",
                        vnext_data_name(name));
        return false;
    }
    }
    UNREACHABLE("launch_walk_expr: unknown expression kind");
}
