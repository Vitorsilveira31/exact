// contract/types/src/holes.rs
#include "types.h"

static struct expected hole_walker_attr_expected(const struct hole_walker *self, struct slice tag,
                                                 struct slice attr);

// holes.rs:621-764
void hole_walker_check_nodes(struct hole_walker *self, struct ast_node_list nodes,
                             const struct types_scope *scope, const struct ast_component *comp) {
    EACH (n, nodes) {
        switch (n->kind) {
        case AST_NODE_HOLE:
            hole_walker_record(self, n->hole, &(struct expected){.kind = EXPECTED_VIEW_NODE},
                               TEXT("view node"), scope);
            break;
        case AST_NODE_ELEMENT: {
            EACH (p, n->element.positional) {
                hole_walker_check_expr(
                    self, p, &(struct expected){.kind = EXPECTED_TY, .ty = {.kind = TYPES_TY_STRING}},
                    format("{} content", n->element.tag), scope, comp);
            }
            EACH (a, n->element.attrs) {
                struct expected exp = hole_walker_attr_expected(self, n->element.tag, a->name);
                hole_walker_check_expr(self, &a->value, &exp, format("{}.{}", n->element.tag, a->name), scope,
                                       comp);
            }
            hole_walker_check_nodes(self, n->element.children, scope, comp);
            break;
        }
        case AST_NODE_USE: {
            EACH (a, n->use.args) {
                struct expected exp =
                    holes_lookup_prop_expected(self->file, self->types, n->use.name, a->name);
                hole_walker_check_expr(self, &a->value, &exp, format("{}.{}", n->use.name, a->name), scope,
                                       comp);
            }
            hole_walker_check_nodes(self, n->use.children, scope, comp);
            break;
        }
        case AST_NODE_WHEN:
            hole_walker_check_expr(self, &n->when.cond,
                                   &(struct expected){.kind = EXPECTED_TY, .ty = {.kind = TYPES_TY_BOOL}},
                                   TEXT("when condition"), scope, comp);
            hole_walker_check_nodes(self, n->when.then, scope, comp);
            hole_walker_check_nodes(self, n->when.otherwise, scope, comp);
            break;
        case AST_NODE_EACH: {
            hole_walker_check_expr(self, &n->each.list, &(struct expected){.kind = EXPECTED_LIST_OF},
                                   TEXT("for list"), scope, comp);
            struct types_ty list_ty;
            struct type_error ignored = {};
            struct types_ty elem_ty = {.kind = TYPES_TY_UNKNOWN};
            if (inference_infer(&n->each.list, scope, &self->types->shapes, &list_ty, &ignored)) {
                if (list_ty.kind == TYPES_TY_LIST)
                    elem_ty = *list_ty.list;
                else if (list_ty.kind == TYPES_TY_BOUNDED_LIST)
                    elem_ty = *list_ty.bounded_list.item;
            }
            struct types_scope inner =
                holes_scope_with(scope, n->each.var, (struct ref){.kind = REF_ITEM, .item = 0}, elem_ty);
            if (n->each.index.some)
                inner =
                    holes_scope_with(&inner, n->each.index.value, (struct ref){.kind = REF_INDEX, .index = 0},
                                     (struct types_ty){.kind = TYPES_TY_NUMBER});
            hole_walker_check_expr(self, &n->each.key, &(struct expected){.kind = EXPECTED_NUMERIC_OR_STRING},
                                   TEXT("for key"), &inner, comp);
            hole_walker_check_nodes(self, n->each.body, &inner, comp);
            break;
        }
        case AST_NODE_MATCH: {
            hole_walker_check_expr(self, &n->match.subject, &(struct expected){.kind = EXPECTED_OPTION_OF},
                                   TEXT("match subject"), scope, comp);
            struct types_ty subject_ty;
            struct type_error ignored = {};
            struct types_ty inner_ty = {.kind = TYPES_TY_UNKNOWN};
            if (inference_infer(&n->match.subject, scope, &self->types->shapes, &subject_ty, &ignored)
                && subject_ty.kind == TYPES_TY_OPTION)
                inner_ty = *subject_ty.option;
            struct types_scope some_scope = holes_scope_with(
                scope, n->match.some.first, (struct ref){.kind = REF_BOUND, .bound = 0}, inner_ty);
            hole_walker_check_nodes(self, n->match.some.second, &some_scope, comp);
            hole_walker_check_nodes(self, n->match.none, scope, comp);
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            hole_walker_check_expr(self, &n->match_arms.subject, &(struct expected){.kind = EXPECTED_ANY},
                                   TEXT("match subject"), scope, comp);
            struct types_ty subj_ty;
            struct type_error ignored = {};
            bool has_subj_ty =
                inference_infer(&n->match_arms.subject, scope, &self->types->shapes, &subj_ty, &ignored);
            EACH (arm, n->match_arms.arms) {
                struct types_scope arm_scope = hole_walker_bind_match_arm_scope(
                    self, scope, has_subj_ty ? &subj_ty : nullptr, n->match_arms.outcome, &arm->pattern);
                hole_walker_check_nodes(self, arm->body, &arm_scope, comp);
            }
            break;
        }
        case AST_NODE_LET: {
            hole_walker_check_expr(self, &n->let.value, &(struct expected){.kind = EXPECTED_ANY},
                                   format("let {}", n->let.name), scope, comp);
            struct types_ty ty = {.kind = TYPES_TY_UNKNOWN};
            struct types_ty inferred;
            struct type_error ignored = {};
            if (inference_infer(&n->let.value, scope, &self->types->shapes, &inferred, &ignored))
                ty = inferred;
            struct types_scope inner =
                holes_scope_with(scope, n->let.name, (struct ref){.kind = REF_LOCAL, .local = 0}, ty);
            hole_walker_check_nodes(self, n->let.body, &inner, comp);
            break;
        }
        case AST_NODE_WITH_STYLE:
            EACH (a, n->with_style.attrs) {
                hole_walker_check_expr(self, &a->value, &(struct expected){.kind = EXPECTED_STYLE_VALUE},
                                       format("with style {}", a->name), scope, comp);
            }
            hole_walker_check_nodes(self, n->with_style.body, scope, comp);
            break;
        case AST_NODE_SECTION:
            EACH (a, n->section.attrs) {
                hole_walker_check_expr(self, &a->value, &(struct expected){.kind = EXPECTED_ANY},
                                       format("section {}", a->name), scope, comp);
            }
            if (n->section.when.some)
                hole_walker_check_expr(self, &n->section.when.value,
                                       &(struct expected){.kind = EXPECTED_TY, .ty = {.kind = TYPES_TY_BOOL}},
                                       TEXT("section when"), scope, comp);
            hole_walker_check_nodes(self, n->section.body, scope, comp);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// holes.rs:766-816
static struct expected hole_walker_attr_expected(const struct hole_walker *self, struct slice tag,
                                                 struct slice attr) {
    struct slice_list_option view_event = types_shapes_view_event(&self->types->shapes, tag, attr);
    if (view_event.some)
        return (struct expected){.kind = EXPECTED_VIEW_EVENT, .view_event = view_event.value};
    if (slice_list_has(PAYLOAD_HANDLERS, attr) && !slice_is(attr, "resize"))
        return (struct expected){.kind = EXPECTED_ACTION_FOR,
                                 .action_for = {.event = attr, .control = {true, tag}}};
    if (slice_is(attr, "style") || (self->types->shapes.style_attr && self->types->shapes.style_attr(attr)))
        return (struct expected){.kind = EXPECTED_STYLE_VALUE};
    if (slice_in(attr, "disabled", "checked", "selected", "open", "hidden", "virtualized", "a11y-merge",
                 "aria-hidden", "aria-selected", "aria-expanded", "aria-pressed", "aria-disabled",
                 "aria-current", "loop", "muted", "autoplay", "controls"))
        return (struct expected){.kind = EXPECTED_TY, .ty = {.kind = TYPES_TY_BOOL}};
    if (slice_in(attr, "min", "max", "step", "-exact-neutral-value", "tabindex", "columns", "rows",
                 "line-clamp")
        || (slice_is(attr, "value") && slice_in(tag, "meter", "progress")))
        return (struct expected){.kind = EXPECTED_TY, .ty = {.kind = TYPES_TY_NUMBER}};
    return (struct expected){.kind = EXPECTED_TY, .ty = {.kind = TYPES_TY_STRING}};
}

// holes.rs:818-857
struct types_scope hole_walker_bind_match_arm_scope(const struct hole_walker *self,
                                                    const struct types_scope *scope,
                                                    const struct types_ty *subj_ty,
                                                    const struct outcome_subject *outcome,
                                                    const struct match_pattern *pattern) {
    if (pattern->kind != MATCH_PATTERN_VARIANT)
        return types_scope_clone(scope);
    struct slice variant = pattern->variant.variant;
    struct slice_list bindings = pattern->variant.bindings;
    if (outcome) {
        struct types_scope next = types_scope_clone(scope);
        if (bindings.count && !slice_is(bindings.at[0], "_")) {
            struct types_ty ty = {.kind = TYPES_TY_UNKNOWN};
            if (slice_is(variant, "Ok") && subj_ty)
                ty = types_ty_clone(subj_ty);
            else if (slice_is(variant, "Failed"))
                ty = (struct types_ty){.kind = TYPES_TY_RECORD, .record = TEXT("Failure")};
            next = holes_scope_with(&next, bindings.at[0], (struct ref){.kind = REF_BOUND, .bound = 0}, ty);
        }
        return next;
    }
    if (subj_ty && subj_ty->kind == TYPES_TY_TAGGED_ENUM) {
        const struct slice_slice_types_ty_pair_list_pair_list *variants =
            slice_slice_slice_types_ty_pair_list_pair_list_map_get(self->types->shapes.tagged_enums,
                                                                   subj_ty->tagged_enum);
        if (variants) {
            const struct slice_slice_types_ty_pair_list_pair *found = nullptr;
            EACH (v, *variants) {
                if (slice_equal(v->first, variant)) {
                    found = v;
                    break;
                }
            }
            if (found) {
                struct types_scope next = types_scope_clone(scope);
                for (uint32_t i = 0; i < bindings.count && i < found->second.count; i++) {
                    if (!slice_is(bindings.at[i], "_"))
                        next = holes_scope_with(&next, bindings.at[i],
                                                (struct ref){.kind = REF_BOUND, .bound = 0},
                                                types_ty_clone(&found->second.at[i].second));
                }
                return next;
            }
        }
    }
    return types_scope_clone(scope);
}

// holes.rs:859-884
void hole_walker_check_action_or_cmd_args(struct hole_walker *self, struct slice name, struct expr_list args,
                                          const struct types_scope *scope, const struct ast_component *comp) {
    struct types_ty_list_option action_params = {};
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, name);
    if (found.some && found.value.second->kind == TYPES_TY_ACTION && found.value.second->action.some) {
        action_params = found.value.second->action;
    } else if (comp) {
        uint32_t ci = 0, ai = 0;
        while (ci < self->file->components.count
               && !slice_equal(self->file->components.at[ci].name, comp->name))
            ci++;
        while (ai < comp->actions.count && !slice_equal(comp->actions.at[ai].name, name))
            ai++;
        if (ci < self->file->components.count && ai < comp->actions.count
            && ci < self->types->components.count && ai < self->types->components.at[ci].actions.count) {
            action_params.some = true;
            action_params.value = self->types->components.at[ci].actions.at[ai];
        }
    }
    for (uint32_t i = 0; i < args.count; i++) {
        struct expected exp = {.kind = EXPECTED_ANY};
        if (action_params.some && i < action_params.value.count
            && action_params.value.at[i].kind != TYPES_TY_UNKNOWN)
            exp = (struct expected){.kind = EXPECTED_TY, .ty = types_ty_clone(&action_params.value.at[i])};
        hole_walker_check_expr(self, &args.at[i], &exp, format("{} arg", name), scope, comp);
    }
}

// holes.rs:887-899
struct expected holes_lookup_prop_expected(const struct ast_file *file, const struct types *types,
                                           struct slice comp_name, struct slice prop_name) {
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        if (!slice_equal(c->name, comp_name))
            continue;
        uint32_t pi = 0;
        while (pi < c->props.count && !slice_equal(c->props.at[pi].name, prop_name))
            pi++;
        if (pi == c->props.count || ci >= types->components.count
            || pi >= types->components.at[ci].props.count)
            break;
        const struct types_ty *ty = &types->components.at[ci].props.at[pi];
        if (ty->kind != TYPES_TY_UNKNOWN)
            return (struct expected){.kind = EXPECTED_TY, .ty = types_ty_clone(ty)};
        break;
    }
    return (struct expected){.kind = EXPECTED_ANY};
}

// holes.rs:901-905
struct types_scope holes_scope_with(const struct types_scope *scope, struct slice name, struct ref r,
                                    struct types_ty ty) {
    struct types_scope next = types_scope_clone(scope);
    struct slice_ref_types_ty_triple binding = {name, r, ty};
    types_scope_push(&next, LIST_OF(struct slice_ref_types_ty_triple_list, binding));
    return next;
}

// holes.rs:907-977
struct slice_slice_pair_list_slice_list_pair holes_collect_scope_and_candidates(
    const struct types_scope *scope, const struct expected *expected) {
    // Walk innermost to outermost so inner binders (`for`/`match`/`let`) shadow outer names.
    struct slice_set seen = {};
    struct slice_ref_types_ty_triple_list entries = {};
    EACH_BACK (frame, scope->frames) {
        EACH (entry, (*frame)->names) {
            if (slice_contains(entry->first, TEXT("#")) || slice_contains(entry->first, TEXT("@"))
                || slice_starts(entry->first, TEXT("__")))
                continue;
            if (slice_set_add(&seen, entry->first)) {
                struct slice_ref_types_ty_triple kept = {entry->first, entry->second,
                                                         types_ty_clone(&entry->third)};
                PUSH(&entries, kept);
            }
        }
    }

    struct slice_slice_pair_list in_scope = {};
    EACH (e, entries) {
        struct slice_slice_pair pair = {e->first, types_ty_text(&e->third)};
        PUSH(&in_scope, pair);
    }

    struct slice_list candidates = {};
    EACH (e, entries) {
        const struct types_ty *ty = &e->third;
        bool is_action_ref = e->second.kind == REF_ACTION || e->second.kind == REF_PROP;
        bool matches = false;
        switch (expected->kind) {
        case EXPECTED_ANY:
            matches = ty->kind != TYPES_TY_UNKNOWN && ty->kind != TYPES_TY_ACTION;
            break;
        case EXPECTED_VIEW_NODE:
            matches = false;
            break;
        case EXPECTED_VIEW_EVENT: {
            struct mismatch ignored = {};
            matches =
                is_action_ref && ty->kind == TYPES_TY_ACTION
                && (!ty->action.some
                    || native_view_check_handler(ty->action.value, expected->view_event, true, &ignored));
            break;
        }
        case EXPECTED_ACTION_FOR:
            matches = is_action_ref && ty->kind == TYPES_TY_ACTION
                      && (!ty->action.some
                          || payload_handler_accepts(expected->action_for.event, 0, ty->action.value));
            break;
        case EXPECTED_TY:
            if (expected->ty.kind == TYPES_TY_ACTION) {
                const struct types_ty_list_option *want = &expected->ty.action;
                matches = is_action_ref && ty->kind == TYPES_TY_ACTION;
                if (matches && want->some && ty->action.some) {
                    matches = want->value.count == ty->action.value.count;
                    for (uint32_t i = 0; matches && i < want->value.count; i++)
                        matches = types_ty_unify(&want->value.at[i], &ty->action.value.at[i]).some;
                }
            } else {
                matches = ty->kind != TYPES_TY_UNKNOWN && ty->kind != TYPES_TY_ACTION
                          && types_ty_unify(ty, &expected->ty).some;
            }
            break;
        case EXPECTED_NUMERIC_OR_STRING:
            matches = ty->kind == TYPES_TY_NUMBER || ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_ENUM;
            break;
        case EXPECTED_LIST_OF:
            matches = ty->kind == TYPES_TY_LIST || ty->kind == TYPES_TY_BOUNDED_LIST;
            break;
        case EXPECTED_OPTION_OF:
            matches = ty->kind == TYPES_TY_OPTION;
            break;
        case EXPECTED_STYLE_VALUE:
            matches = ty->kind == TYPES_TY_STRING || ty->kind == TYPES_TY_NUMBER || ty->kind == TYPES_TY_ENUM;
            break;
        }
        if (matches)
            PUSH(&candidates, e->first);
    }

    return (struct slice_slice_pair_list_slice_list_pair){in_scope, candidates};
}

// holes.rs:979-1004
struct slice_list holes_split_top_level_commas(struct slice s) {
    struct slice_list out = {};
    uint32_t depth = 0, start = 0;
    bool in_str = false;
    for (uint32_t i = 0; i < s.length; i++) {
        char c = s.at[i];
        if (c == '"')
            in_str = !in_str;
        else if (!in_str && (c == '<' || c == '(' || c == '['))
            depth++;
        else if (!in_str && (c == '>' || c == ')' || c == ']'))
            depth = depth ? depth - 1 : 0;
        else if (!in_str && depth == 0 && c == ',') {
            PUSH(&out, slice_trim(slice_range(s, start, i)));
            start = i + 1;
        }
    }
    struct slice tail = slice_trim(slice_from(s, start));
    if (tail.length)
        PUSH(&out, tail);
    return out;
}
