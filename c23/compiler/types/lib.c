// contract/types/src/lib.rs
#include "types.h"

static bool types_geometry_threshold(const struct expr *arg, size_t index, struct types_ty *out,
                                     struct type_error *error);

// Whether a name is generated (`count#2`, `x@1`). Both marks are ASCII, so bytes suffice.
static bool types_generated(struct slice name) {
    for (uint32_t i = 0; i < name.length; i++)
        if (name.at[i] == '#' || name.at[i] == '@')
            return true;
    return false;
}

static bool types_has_name(struct slice_ref_types_ty_triple_list names, struct slice name) {
    EACH (n, names)
        if (slice_equal(n->first, name))
            return true;
    return false;
}

// lib.rs:150-152
void types_ty_put(struct builder *b, const struct types_ty *self) {
    ids_fmt_ty(self, b);
}

// lib.rs:157-159
bool types_ty_contains_enum(const struct types_ty *self) {
    return enums_contains(self);
}

// lib.rs:161-163
bool types_ty_is_string(const struct types_ty *self) {
    return self->kind == TYPES_TY_STRING || self->kind == TYPES_TY_ENUM;
}

// lib.rs:165-172
bool types_ty_is_complete(const struct types_ty *self) {
    switch (self->kind) {
    case TYPES_TY_UNKNOWN:
        return false;
    case TYPES_TY_OPTION:
        return types_ty_is_complete(self->option);
    case TYPES_TY_LIST:
        return types_ty_is_complete(self->list);
    case TYPES_TY_BOUNDED_LIST:
        return types_ty_is_complete(self->bounded_list.item);
    case TYPES_TY_ACTION:
        if (!self->action.some)
            return true;
        EACH (p, self->action.value)
            if (!types_ty_is_complete(p))
                return false;
        return true;
    default:
        return true;
    }
}

// lib.rs:174-176
struct types_ty_option types_ty_unify(const struct types_ty *self, const struct types_ty *other) {
    return ids_unify_ty(self, other);
}

// lib.rs:178-180
bool types_ty_matches_roster(const struct types_ty *self, struct slice spec) {
    return ids_matches_roster_ty(self, spec);
}

// lib.rs:182-184
struct types_ty types_ty_from_roster(struct slice spec) {
    return ids_from_roster_ty(spec);
}

// lib.rs:290-292
bool types_shapes_reads_router(const struct types_shapes *self, struct slice component) {
    return slice_set_has(self->route_components, component) || slice_set_has(self->route_empties, component);
}

// lib.rs:296-304
bool types_shapes_site_independent(const struct types_shapes *self, const struct expr *expr) {
    struct expr_ref_list parts = expr_walk(expr);
    for (uint32_t i = 0; i < parts.count; i++) {
        const struct expr *part = parts.at[i];
        switch (part->kind) {
        case EXPR_NUMBER:
        case EXPR_BOOL:
        case EXPR_UNARY:
        case EXPR_TERNARY:
            break;
        case EXPR_STR:
            if (syntax_span_types_ty_map_has(self->defaulted_inputs, part->str.span))
                return false;
            break;
        case EXPR_IDENT:
            if (self->collections)
                return false;
            break;
        case EXPR_BINARY:
            if (part->binary.op == BIN_OP_EQ || part->binary.op == BIN_OP_NE)
                return false;
            break;
        default:
            return false;
        }
    }
    return true;
}

// lib.rs:307-309
bool types_shapes_tracks_list_maxima(const struct types_shapes *self) {
    return self->track_list_maxima;
}

// lib.rs:313-317
bool types_shapes_resolve(const struct types_shapes *self, const struct type_expr *t, struct types_ty *out,
                          struct type_error *error) {
    struct types_ty ty;
    TRY(types_shapes_resolve_unbounded(self, t, &ty, error));
    TRY(types_shapes_bounded(self, &ty, type_expr_span(t), error));
    *out = ty;
    return true;
}

// lib.rs:320-326
struct size_types_ty_ref_pair_option types_shapes_field(const struct types_shapes *self, struct slice shape,
                                                        struct slice name) {
    struct size_option field = selection_pointer_field(shape, name);
    if (field.some)
        self->reads_pointer->at[field.value] = true;
    selection_read_clock(self, shape, name);
    return records_field(self, shape, name);
}

// lib.rs:378-381
struct types_scope types_scope_for_probe(struct types_scope self) {
    self.probing = true;
    return self;
}

// lib.rs:384-394
bool types_scope_probe(const struct types_scope *self, const struct expr *expr,
                       const struct types_shapes *shapes, struct types_ty *out,
                       struct slice_syntax_span_pair *error) {
    struct types_scope probe;
    const struct types_scope *scope = self;
    if (!self->probing && expr->kind != EXPR_NUMBER && expr->kind != EXPR_STR && expr->kind != EXPR_BOOL) {
        probe = types_scope_for_probe(types_scope_clone(self));
        scope = &probe;
    }
    struct type_error refusal;
    if (inference_infer(expr, scope, shapes, out, &refusal))
        return true;
    *error = (struct slice_syntax_span_pair){refusal.id, refusal.span};
    return false;
}

// lib.rs:397-399
struct slice types_scope_component(const struct types_scope *self) {
    return self->component;
}

// lib.rs:403-405
void types_scope_push_write_id(struct types_scope *self, struct syntax_span site, uint32_t local) {
    PUSH(&self->write_ids, {site, local});
}

// lib.rs:408-413
struct u32_option types_scope_write_id(const struct types_scope *self, struct syntax_span site) {
    EACH_BACK (w, self->write_ids)
        if (syntax_span_equal(w->first, site))
            return (struct u32_option){true, w->second};
    return (struct u32_option){};
}

// lib.rs:417-419
void types_scope_enter_action(struct types_scope *self) {
    self->action = true;
}

// lib.rs:422-424
void types_scope_leave_action(struct types_scope *self) {
    self->action = false;
}

// lib.rs:427-429
bool types_scope_in_action(const struct types_scope *self) {
    return self->action;
}

// lib.rs:432-434
void types_scope_push(struct types_scope *self, struct slice_ref_types_ty_triple_list names) {
    struct frame_frame *frame = BOX(frame_frame_new(names, false));
    PUSH(&self->frames, frame);
}

// lib.rs:437-440
void types_scope_push_region(struct types_scope *self, struct slice_ref_types_ty_triple_option name) {
    struct slice_ref_types_ty_triple_list names = {};
    if (name.some)
        PUSH(&names, name.value);
    struct frame_frame *frame = BOX(frame_frame_new(names, true));
    PUSH(&self->frames, frame);
}

// lib.rs:443-447
void types_scope_push_each(struct types_scope *self, struct slice item, struct slice_option index,
                           struct types_ty ty) {
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {item, {REF_ITEM, .item = 0}, ty});
    if (index.some)
        PUSH(&names, {index.value, {REF_INDEX, .index = 0}, {TYPES_TY_NUMBER}});
    struct frame_frame *frame = BOX(frame_frame_new(names, true));
    PUSH(&self->frames, frame);
}

// lib.rs:452-461
struct slice_option types_scope_suggest(const struct types_scope *self, struct slice name) {
    struct slice_list names = {};
    EACH (f, self->frames)
        EACH (n, (*f)->names)
            if (n->third.kind != TYPES_TY_ACTION && !types_generated(n->first))
                PUSH(&names, n->first);
    return spelling_suggestion(name, names);
}

// lib.rs:465-467
void types_scope_push_name_at(struct types_scope *self, size_t at, struct slice_ref_types_ty_triple entry) {
    struct frame_frame *frame = BOX(frame_frame_clone(self->frames.at[at]));
    frame_frame_push_name(frame, entry);
    self->frames.at[at] = frame;
}

// lib.rs:470-472
void types_scope_pop(struct types_scope *self) {
    POP(&self->frames);
}

// lib.rs:475-477
uint32_t types_scope_region_depth(const struct types_scope *self) {
    uint32_t depth = 0;
    EACH (f, self->frames)
        if ((*f)->region)
            depth++;
    return depth;
}

// lib.rs:481-499
struct ref_types_ty_ref_pair_option types_scope_lookup(const struct types_scope *self, struct slice name) {
    uint32_t depth = 0;
    EACH_BACK (f, self->frames) {
        const struct frame_frame *frame = *f;
        struct size_option i = frame_frame_find(*f, name);
        if (i.some) {
            const struct slice_ref_types_ty_triple *entry = &frame->names.at[i.value];
            struct ref r = entry->second;
            switch (r.kind) {
            case REF_ITEM:
                r.item = depth;
                break;
            case REF_INDEX:
                r.index = depth;
                break;
            case REF_BOUND:
                r.bound = depth;
                break;
            default:
                break;
            }
            return (struct ref_types_ty_ref_pair_option){true, {r, &entry->third}};
        }
        if (frame->region)
            depth++;
    }
    return (struct ref_types_ty_ref_pair_option){};
}

// lib.rs:530-585
bool types_record_source(struct component_types *ct, struct slice source, struct types_ty_list params,
                         struct types_ty result, struct syntax_span span, struct type_error *error) {
    if (slice_is(source, "exactAccount") || sources_runner_owned_source(source)) {
        bool fresh;
        struct types_ty_list_types_ty_pair *entry =
            slice_types_ty_list_types_ty_pair_map_entry(&ct->sources, source, &fresh);
        if (fresh)
            *entry = (struct types_ty_list_types_ty_pair){params, result};
        return true;
    }
    struct types_ty_list_types_ty_pair *have = slice_types_ty_list_types_ty_pair_map_get(ct->sources, source);
    if (!have) {
        slice_types_ty_list_types_ty_pair_map_put(&ct->sources, source,
                                                  (struct types_ty_list_types_ty_pair){params, result});
        return true;
    }
    struct types_ty_list have_params = have->first;
    struct types_ty have_result = have->second;
    if (have_params.count != params.count)
        return sink_err(TEXT("type-source-signature"),
                        format("`{}` takes {} arguments here and {} elsewhere: one source, one signature",
                               source, params.count, have_params.count),
                        span, error);
    struct types_ty_list unified = {};
    for (uint32_t i = 0; i < params.count; i++) {
        struct types_ty_option u = ids_unify_ty(&have_params.at[i], &params.at[i]);
        if (!u.some)
            return sink_err(
                TEXT("type-source-signature"),
                format("`{}` takes `{}` as argument {} here and `{}` elsewhere: one source, one signature",
                       source, types_ty_text(&params.at[i]), i, types_ty_text(&have_params.at[i])),
                span, error);
        PUSH(&unified, u.value);
    }
    struct types_ty_option u = ids_unify_ty(&have_result, &result);
    if (!u.some)
        return sink_err(TEXT("type-source-signature"),
                        format("`{}` answers `{}` here and `{}` elsewhere: one source, one signature", source,
                               types_ty_text(&result), types_ty_text(&have_result)),
                        span, error);
    slice_types_ty_list_types_ty_pair_map_put(&ct->sources, source,
                                              (struct types_ty_list_types_ty_pair){unified, u.value});
    return true;
}

// lib.rs:609-684
struct types_scope types_component_scope(const struct types *self, const struct ast_component *c,
                                         const struct component_types *ct) {
    struct slice_ref_types_ty_triple_list names = {};
    for (uint32_t i = 0; i < c->props.count; i++)
        PUSH(&names, {c->props.at[i].name, {REF_PROP, .prop = i}, types_ty_clone(&ct->props.at[i])});
    for (uint32_t j = 0; j < c->injects.count; j++) {
        uint32_t i = c->props.count + j;
        PUSH(&names, {c->injects.at[j].name, {REF_PROP, .prop = i}, types_ty_clone(&ct->props.at[i])});
    }
    for (uint32_t i = 0; i < c->states.count; i++)
        PUSH(&names, {c->states.at[i].name, {REF_SLOT, .slot = i}, types_ty_clone(&ct->slots.at[i])});
    for (uint32_t i = 0; i < c->derives.count; i++)
        PUSH(&names, {c->derives.at[i].name, {REF_DERIVE, .derive = i}, types_ty_clone(&ct->derives.at[i])});
    for (uint32_t i = 0; i < c->resources.count; i++)
        PUSH(&names,
             {c->resources.at[i].name, {REF_RESOURCE, .resource = i}, types_ty_clone(&ct->resources.at[i])});
    for (uint32_t i = 0; i < c->mutations.count; i++)
        PUSH(&names, {c->mutations.at[i].name,
                      {REF_MUTATION, .mutation = i},
                      {TYPES_TY_OPTION, .option = BOX(types_ty_clone(&ct->mutations.at[i]))}});
    if (self->shapes.media_viewport && !types_has_name(names, EXACT_RM_RESOURCE)) {
        // Children type-check before inlining. Only the root owns the answer.
        const struct u32_slice_pair *media = self->shapes.media_viewport;
        bool root = self->components.count && slice_equal(self->components.at[0].name, c->name);
        PUSH(&names, {EXACT_RM_RESOURCE,
                      {REF_RESOURCE, .resource = root ? media->first : UINT32_MAX},
                      {TYPES_TY_RECORD, .record = media->second}});
    }
    if (types_shapes_reads_router(&self->shapes, c->name) && self->shapes.route_slot.some) {
        struct slice slot = self->shapes.route_slot.value;
        if (!types_has_name(names, slot))
            PUSH(&names, {slot, {REF_SLOT, .slot = UINT32_MAX}, {TYPES_TY_RECORD, .record = TEXT("Router")}});
    }
    for (uint32_t i = 0; i < c->actions.count; i++)
        PUSH(&names, {c->actions.at[i].name,
                      {REF_ACTION, .action = i},
                      {TYPES_TY_ACTION, .action = {true, types_ty_list_clone(ct->actions.at[i])}}});
    struct types_scope scope = types_scope_default();
    scope.component = c->name;
    scope.action_captures = calls_captures(c);
    scope.paginated = pages_indices(c);
    scope.send_keys = ct->send_keys;
    types_scope_push(&scope, names);
    return scope;
}

// lib.rs:690-712
// `exactGeometry("words", threshold=0.5)`: the share of a row that has to show before
// `scroll.visibleKeys` holds its key. Hosts read it from the plan before the first frame, so it
// is a literal.
static bool types_geometry_threshold(const struct expr *arg, size_t index, struct types_ty *out,
                                     struct type_error *error) {
    bool literal = false;
    double share = 0;
    if (arg->kind == EXPR_NAMED_ARG && index == 1 && slice_is(arg->named_arg.name, "threshold")) {
        if (arg->named_arg.value->kind == EXPR_NUMBER) {
            literal = true;
            share = arg->named_arg.value->number.value;
        }
    } else {
        return sink_err(
            TEXT("type-geometry-argument"),
            TEXT("after the element's id, `exactGeometry` takes one more argument, by its name: "
                 "`threshold=0.5`, the share of a row that has to show before `scroll.visibleKeys` "
                 "holds its key"),
            expr_span(arg), error);
    }
    if (literal && share >= 0.0 && share <= 1.0) {
        *out = (struct types_ty){TYPES_TY_NUMBER};
        return true;
    }
    return sink_err(
        TEXT("type-geometry-threshold"),
        TEXT("`threshold` is a number from 0 to 1 written in place, such as `threshold=0.5` for half "
             "of a row. Without it, any part of a row counts"),
        expr_span(arg), error);
}

// lib.rs:728-735
// Whether an argument is a literal `[]`, `none`, or `some(…)` of one, with nothing to type it.
static bool types_untyped_literal(const struct expr *e) {
    switch (e->kind) {
    case EXPR_NONE:
        return true;
    case EXPR_LIST:
        EACH (item, e->list.items)
            if (!types_untyped_literal(item))
                return false;
        return true;
    case EXPR_SOME:
        return types_untyped_literal(e->some.value);
    default:
        return false;
    }
}

// lib.rs:721-762
bool types_source_argument(const struct expr *arg, size_t index, struct slice source,
                           const struct types_scope *scope, const struct types_shapes *shapes,
                           struct types_ty *out, struct type_error *error) {
    if (slice_is(source, "exactGeometry") && index > 0)
        return types_geometry_threshold(arg, index, out, error);
    if (arg->kind == EXPR_NAMED_ARG && !slice_types_ty_option_list_map_has(shapes->declared_sources, source))
        return sink_err(
            TEXT("type-named-argument"),
            format("`{}` is not a name of this file, and only a module's operation takes named arguments "
                   "here. If a module of the app declares `{}`, add it to the names of that module's `use` "
                   "line, as in `use {} from \"local/name\"`. A function of the app's own code takes its "
                   "arguments in order, without names",
                   source, source, source),
            arg->named_arg.span, error);
    struct types_ty t;
    TRY(inference_infer(arg, scope, shapes, &t, error));
    struct types_ty_option declared = declared_argument(arg, index, source, &t, scope, shapes);
    if (declared.some) {
        *out = declared.value;
        return true;
    }
    if (types_ty_is_complete(&t) || !types_untyped_literal(arg)) {
        *out = t;
        return true;
    }
    return sink_err(
        TEXT("type-cannot-infer"),
        format("cannot infer what `{}` passes to `{}`: nothing here says its type; pass a typed value (a "
               "state, `some(x)`, a list from a source or `map`/`filter`)",
               types_ty_text(&t), source),
        expr_span(arg), error);
}
