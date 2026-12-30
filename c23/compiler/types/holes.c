// contract/types/src/holes.rs
#include "types.h"

static struct slice hole_info_format_message(const struct hole_info *self);
static bool holes_expr_has_recorded_hole(const struct expr *expr, const struct sink_sink *sink);

// holes.rs:35-54
// Format a canonical diagnostic message that preserves full structured details.
static struct slice hole_info_format_message(const struct hole_info *self) {
    struct slice scope_str = TEXT("(none)");
    if (self->in_scope.count) {
        struct slice_list parts = {};
        EACH (entry, self->in_scope)
            PUSH(&parts, format("{}: {}", entry->first, entry->second));
        scope_str = slice_join(parts, TEXT(", "));
    }
    struct slice cand_str = TEXT("(none)");
    if (self->candidates.count)
        cand_str = slice_join(self->candidates, TEXT(", "));
    return format("typed hole `?` ({}): expected `{}`; candidates: [{}]; in scope: {}", self->context,
                  self->expected, cand_str, scope_str);
}

// holes.rs:57-84
struct hole_info_option hole_info_from_message(struct slice msg) {
    struct slice rest, context, expected, cands_raw, scope_raw;
    if (!slice_strip_prefix(msg, TEXT("typed hole `?` ("), &rest))
        return (struct hole_info_option){};
    if (!slice_split_once(rest, TEXT("): expected `"), &context, &rest))
        return (struct hole_info_option){};
    if (!slice_split_once(rest, TEXT("`; candidates: ["), &expected, &rest))
        return (struct hole_info_option){};
    if (!slice_split_once(rest, TEXT("]; in scope: "), &cands_raw, &scope_raw))
        return (struct hole_info_option){};

    struct slice_list candidates = {};
    if (!slice_is(cands_raw, "(none)") && cands_raw.length)
        candidates = slice_split(cands_raw, TEXT(", "));

    struct slice_slice_pair_list in_scope = {};
    if (!slice_is(scope_raw, "(none)") && scope_raw.length) {
        EACH (entry, holes_split_top_level_commas(scope_raw)) {
            struct slice name, ty;
            if (slice_split_once(*entry, TEXT(": "), &name, &ty))
                PUSH(&in_scope, {name, ty});
        }
    }
    return (struct hole_info_option){true, {context, expected, in_scope, candidates}};
}

// holes.rs:114-134
struct slice expected_describe(const struct expected *self) {
    switch (self->kind) {
    case EXPECTED_ANY:
        return TEXT("any");
    case EXPECTED_TY:
        return types_ty_text(&self->ty);
    case EXPECTED_VIEW_NODE:
        return TEXT("node");
    case EXPECTED_STYLE_VALUE:
        return TEXT("style value");
    case EXPECTED_NUMERIC_OR_STRING:
        return TEXT("number | string");
    case EXPECTED_LIST_OF:
        return TEXT("T[]");
    case EXPECTED_OPTION_OF:
        return TEXT("option<T>");
    case EXPECTED_VIEW_EVENT:
        return format("action({})", slice_join(self->view_event, TEXT(", ")));
    case EXPECTED_ACTION_FOR: {
        struct slice_slice_pair_list params =
            payload_handler_parameters(self->action_for.event, self->action_for.control);
        if (!params.count)
            return TEXT("action()");
        struct slice_list tys = {};
        EACH (param, params)
            PUSH(&tys, param->second);
        return format("action({})", slice_join(tys, TEXT(", ")));
    }
    }
    UNREACHABLE("expected kind");
}

// holes.rs:136-141
const struct types_ty *expected_concrete_ty(const struct expected *self) {
    if (self->kind == EXPECTED_TY && self->ty.kind != TYPES_TY_UNKNOWN)
        return &self->ty;
    return nullptr;
}

// Resolves a written type for a hole's expectation; a type that does not resolve is `Ty::Unknown`
// to the caller, so the error is dropped.
static bool holes_resolve(const struct types *types, const struct type_expr *te, struct types_ty *out) {
    struct type_error error = {};
    return types_shapes_resolve(&types->shapes, te, out, &error);
}

// The `i`-th input of a component: its props, then its injects.
static const struct syntax_ast_param *holes_component_input(const struct ast_component *c, uint32_t i) {
    return i < c->props.count ? &c->props.at[i] : &c->injects.at[i - c->props.count];
}

// holes.rs:147-351
void holes_collect_and_report(const struct ast_file *file, const struct types *types,
                              const struct expanded *expanded, struct syntax_span_list holes,
                              struct sink_sink *sink) {
    struct syntax_span_set hole_set = {};
    EACH (sp, holes)
        syntax_span_set_add(&hole_set, *sp);
    if (!hole_set.count)
        return;

    struct hole_walker walker = {.file = file, .types = types, .holes = &sink->holes};
    struct expected any = {EXPECTED_ANY};

    // 1. Top-level `fn` bodies.
    EACH (f, file->fns) {
        struct types_scope scope = types_scope_default();
        struct types_ty_list param_tys = {};
        struct types_ty_list_types_ty_pair *sig =
            slice_types_ty_list_types_ty_pair_map_get(types->shapes.fns, f->name);
        if (sig)
            param_tys = sig->first;
        for (uint32_t i = 0; i < f->params.count; i++) {
            const struct syntax_ast_param *p = &f->params.at[i];
            struct types_ty ty = {TYPES_TY_UNKNOWN};
            struct types_ty resolved;
            if (i < param_tys.count)
                ty = param_tys.at[i];
            else if (p->ty.some && holes_resolve(types, &p->ty.value, &resolved))
                ty = resolved;
            scope = holes_scope_with(&scope, p->name, (struct ref){.kind = REF_PARAM, .param = i}, ty);
        }
        struct expected ret_exp = {EXPECTED_ANY};
        struct types_ty ret_ty;
        if (holes_resolve(types, &f->ret, &ret_ty))
            ret_exp = (struct expected){.kind = EXPECTED_TY, .ty = ret_ty};
        hole_walker_check_expr(&walker, &f->body, &ret_exp, format("fn {}", f->name), &scope, nullptr);
    }

    // 2. Prop and inject defaults.
    const struct v_next_syntax *vn = name_spans_vnext(&file->names);
    if (vn) {
        struct types_scope top = types_scope_default();
        EACH (pd, vn->prop_defaults) {
            struct slice_slice_pair key = pd->key;
            uint32_t ci = 0;
            while (ci < file->components.count && !slice_equal(file->components.at[ci].name, key.first))
                ci++;
            if (ci == file->components.count)
                continue;
            const struct ast_component *c = &file->components.at[ci];
            uint32_t inputs = c->props.count + c->injects.count;
            uint32_t pi = 0;
            while (pi < inputs && !slice_equal(holes_component_input(c, pi)->name, key.second))
                pi++;
            if (pi == inputs)
                continue;
            struct slice kind = pi < c->props.count ? TEXT("prop") : TEXT("inject");
            struct expected exp = {EXPECTED_ANY};
            if (ci < types->components.count && pi < types->components.at[ci].props.count
                && types->components.at[ci].props.at[pi].kind != TYPES_TY_UNKNOWN)
                exp = (struct expected){.kind = EXPECTED_TY, .ty = types->components.at[ci].props.at[pi]};
            hole_walker_check_expr(&walker, &pd->value, &exp,
                                   format("{} default {}.{}", kind, key.first, key.second), &top, nullptr);
        }
        // Top-level `assert` & `assert` scenarios.
        EACH (a, vn->asserts) {
            if (a->rhs.some)
                hole_walker_check_pair(&walker, &a->lhs, &a->rhs.value, TEXT("assert"), &top, nullptr);
            else
                hole_walker_check_expr(&walker, &a->lhs,
                                       &(struct expected){.kind = EXPECTED_TY, .ty = {TYPES_TY_BOOL}},
                                       TEXT("assert"), &top, nullptr);
        }
        EACH (sc, vn->assert_scenarios) {
            EACH (arg, sc->args) {
                struct expected exp = holes_lookup_prop_expected(file, types, sc->component, arg->name);
                hole_walker_check_expr(&walker, &arg->value, &exp,
                                       format("assert {}.{}", sc->component, arg->name), &top, nullptr);
            }
        }
        // Top-level `preview` bodies.
        EACH (p, vn->previews) {
            EACH (opt, p->options)
                hole_walker_check_expr(&walker, &opt->value, &any, format("preview option {}", opt->name),
                                       &top, nullptr);
            EACH (prov, p->provides)
                hole_walker_check_expr(&walker, &prov->expr, &any, format("preview provide {}", prov->name),
                                       &top, nullptr);
            hole_walker_check_nodes(&walker, p->body, &top, nullptr);
        }
    }

    // 3. Authored components FIRST (authored scopes win over expanded root via `or_insert`).
    for (uint32_t ci = 0; ci < file->components.count && ci < types->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        const struct component_types *ct = &types->components.at[ci];
        struct types_scope scope = types_component_scope(types, c, ct);
        hole_walker_check_component(&walker, c, ct, &scope);
    }

    // 4. Expanded root fallback (for any synthesized/lifted hole not already recorded).
    if (types->components.count) {
        const struct component_types *root_ct = &types->components.at[0];
        struct types_scope root_scope = types_component_scope(types, &expanded->root, root_ct);
        hole_walker_check_component(&walker, &expanded->root, root_ct, &root_scope);
    }

    // 5. Fallback for any remaining parsed hole span not reached by the AST walk.
    EACH (sp, hole_set) {
        if (!syntax_span_hole_info_map_has(sink->holes, *sp))
            syntax_span_hole_info_map_put(
                &sink->holes, *sp,
                (struct hole_info){.context = TEXT("expression"), .expected = TEXT("any")});
    }

    // 6. Suppress `type-cannot-infer` on states/derives/params whose initializer contains a hole,
    // and suppress cascading secondary errors directly on hole spans.
    struct syntax_span_set suppressed_decl_spans = {};
    EACH (c, file->components) {
        EACH (st, c->states)
            if (holes_expr_has_recorded_hole(&st->expr, sink)) {
                syntax_span_set_add(&suppressed_decl_spans, st->span);
                syntax_span_set_add(&suppressed_decl_spans, expr_span(&st->expr));
            }
        EACH (d, c->derives)
            if (holes_expr_has_recorded_hole(&d->expr, sink)) {
                syntax_span_set_add(&suppressed_decl_spans, d->span);
                syntax_span_set_add(&suppressed_decl_spans, expr_span(&d->expr));
            }
    }
    EACH (st, expanded->root.states)
        if (holes_expr_has_recorded_hole(&st->expr, sink)) {
            syntax_span_set_add(&suppressed_decl_spans, st->span);
            syntax_span_set_add(&suppressed_decl_spans, expr_span(&st->expr));
        }
    EACH (d, expanded->root.derives)
        if (holes_expr_has_recorded_hole(&d->expr, sink)) {
            syntax_span_set_add(&suppressed_decl_spans, d->span);
            syntax_span_set_add(&suppressed_decl_spans, expr_span(&d->expr));
        }

    RETAIN(
        e, &sink->errors,
        !(slice_is(e->id, "type-cannot-infer")
          && (syntax_span_set_has(suppressed_decl_spans, e->span) || syntax_span_set_has(hole_set, e->span)))
            && !(syntax_span_set_has(hole_set, e->span)
                 && slice_in(e->id, "type-cannot-infer", "type-condition", "type-template-part",
                             "type-operand", "type-prop", "type-provide", "type-mismatch",
                             "type-action-arg")));

    // 7. Emit one uncapped `type-hole` diagnostic per recorded hole in source order.
    EACH (e, sink->holes)
        sink_sink_push(sink, type_error_new(TEXT("type-hole"), hole_info_format_message(&e->value), e->key));
}

// holes.rs:353-356
static bool holes_expr_has_recorded_hole(const struct expr *expr, const struct sink_sink *sink) {
    EACH (sub, expr_walk(expr))
        if ((*sub)->kind == EXPR_HOLE && syntax_span_hole_info_map_has(sink->holes, (*sub)->hole))
            return true;
    return false;
}

// holes.rs:365-375
void hole_walker_record(struct hole_walker *self, struct syntax_span span, const struct expected *expected,
                        struct slice context, const struct types_scope *scope) {
    bool fresh;
    struct hole_info *info = syntax_span_hole_info_map_entry(self->holes, span, &fresh);
    if (!fresh)
        return;
    struct slice_slice_pair_list_slice_list_pair found = holes_collect_scope_and_candidates(scope, expected);
    *info = (struct hole_info){.context = context,
                               .expected = expected_describe(expected),
                               .in_scope = found.first,
                               .candidates = found.second};
}
