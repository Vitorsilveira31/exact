// contract/syntax/src/inline/routes/visits.rs
#include "../../syntax.h"

static struct expr visits_build_zero_expr(const struct type_expr *ty, struct expr_ref_list overrides,
                                          const struct ast_file *file, struct syntax_span span,
                                          struct slice_set *visiting);

static struct expr visits_ident(struct slice name, struct syntax_span span) {
    return (struct expr){EXPR_IDENT, .ident = {name, span}};
}

static struct expr visits_str(struct slice text, struct syntax_span span) {
    return (struct expr){EXPR_STR, .str = {text, span}};
}

static struct expr visits_list(struct expr_list items, struct syntax_span span) {
    return (struct expr){EXPR_LIST, .list = {items, span}};
}

static struct expr visits_member(struct expr base, struct slice field, struct syntax_span span) {
    return (struct expr){EXPR_MEMBER, .member = {BOX(base), field, span}};
}

static struct expr visits_call(struct slice name, struct expr_list args, struct syntax_span span) {
    return (struct expr){EXPR_CALL, .call = {name, args, span}};
}

static struct expr visits_arrow(struct slice_list params, struct expr body, struct syntax_span span) {
    return (struct expr){EXPR_ARROW, .arrow = {params, BOX(body), span}};
}

static struct expr visits_binary(enum bin_op op, struct expr left, struct expr right,
                                 struct syntax_span span) {
    return (struct expr){EXPR_BINARY, .binary = {op, BOX(left), BOX(right), span}};
}

static struct expr visits_ternary(struct expr condition, struct expr yes, struct expr no,
                                  struct syntax_span span) {
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(condition), BOX(yes), BOX(no), span}};
}

static struct expr visits_match(struct expr subject, struct slice var, struct expr some, struct expr none,
                                struct syntax_span span) {
    return (struct expr){EXPR_MATCH, .match = {BOX(subject), var, BOX(some), BOX(none), span}};
}

static struct expr visits_typed(struct expr value, const struct type_expr *ty, struct syntax_span span) {
    return (struct expr){EXPR_TYPED, .typed = {BOX(value), type_expr_clone(ty), span}};
}

// The text before the first `#`, or the whole text.
static struct slice visits_before_hash(struct slice name) {
    uint32_t at = slice_find(name, TEXT("#"), 0);
    return at == NONE ? name : slice_to(name, at);
}

static struct syntax_error visits_refuse(const struct resource_decl *r, struct slice name, struct slice why) {
    return (struct syntax_error){
        TEXT("syntax-child-request-state"),
        format(
            "Route resource `{}` cannot read `{}` {}. Pass a route parameter or move the source to the root.",
            visits_before_hash(r->name), visits_before_hash(name), why),
        r->span,
    };
}

// The value of the named argument `name` among the overrides, or null.
static const struct expr *visits_override(struct expr_ref_list overrides, struct slice name) {
    EACH (arg, overrides)
        if ((*arg)->kind == EXPR_NAMED_ARG && slice_equal((*arg)->named_arg.name, name))
            return (*arg)->named_arg.value;
    return nullptr;
}

// visits.rs:7-89
struct size_size_bool_triple_list visits_visit_inputs(const struct ast_component *root,
                                                      struct inline_owner_list owners,
                                                      struct slice_inline_owner_slice_pair_map visits,
                                                      struct syntax_error_list *errors) {
    struct size_size_bool_triple_list inputs = {};
    if (!visits.count)
        return inputs;
    struct slice_size_map slots = {};
    for (uint32_t i = 0; i < root->states.count; i++)
        slice_size_map_put(&slots, root->states.at[i].name, i);
    struct slice_set settled = {};
    EACH (r, root->resources)
        slice_set_add(&settled, r->name);
    EACH (m, root->mutations)
        slice_set_add(&settled, m->name);
    EACH (d, root->derives)
        slice_set_add(&settled, d->name);
    for (uint32_t resource = 0; resource < root->resources.count; resource++) {
        const struct resource_decl *r = &root->resources.at[resource];
        struct inline_owner_slice_pair *found = slice_inline_owner_slice_pair_map_get(visits, r->name);
        if (!found)
            continue;
        const struct inline_owner *owner = &found->first;
        struct slice entry = found->second;
        struct slice_set reads = resource_decl_request_reads(r);
        struct slice_list pending_names = {};
        struct size_option_list pending_before = {};
        EACH (id, reads) {
            PUSH(&pending_names, *id);
            PUSH(&pending_before, ((struct size_option){}));
        }
        struct size_set required = {};
        bool refused = false;
        while (pending_names.count) {
            struct slice name = *POP(&pending_names);
            struct size_option before = *POP(&pending_before);
            const size_t *found_slot = slice_size_map_get(slots, name);
            if (!found_slot) {
                if (slice_inline_owner_slice_pair_map_has(visits, name)
                    || (before.some && slice_set_has(settled, name))) {
                    PUSH(errors, visits_refuse(r, name, TEXT("before its input state initializes")));
                    refused = true;
                    break;
                }
                if (slice_contains(name, TEXT("#")) && !slice_equal(name, entry)
                    && !slice_set_has(settled, name)) {
                    PUSH(errors, visits_refuse(r, name, TEXT("outside its visit")));
                    refused = true;
                    break;
                }
                continue;
            }
            size_t slot = *found_slot;
            if (owners.at[slot].kind == INLINE_OWNER_ROOT)
                continue;
            if (!inline_owner_equal(owners.at[slot], *owner) || owner->kind != INLINE_OWNER_ARM) {
                PUSH(errors, visits_refuse(r, name, TEXT("from another owner")));
                refused = true;
                break;
            }
            if (before.some && slot >= before.value) {
                PUSH(errors, visits_refuse(r, name, TEXT("before it initializes")));
                refused = true;
                break;
            }
            if (size_set_add(&required, slot)) {
                struct slice_set bound = {};
                struct slice_set init = {};
                routes_collect_expr_idents(&root->states.at[slot].expr, &bound, &init);
                EACH (id, init) {
                    PUSH(&pending_names, *id);
                    PUSH(&pending_before, ((struct size_option){true, slot}));
                }
            }
        }
        if (refused)
            continue;
        EACH (slot, required)
            PUSH(&inputs, ((struct size_size_bool_triple){
                              resource, *slot, !slice_set_has(reads, root->states.at[*slot].name)}));
    }
    return inputs;
}

// visits.rs:95-170
struct expr visits_route_visits_expr(const struct ast_file *file, const struct routes_decl *routes,
                                     struct slice route_name, struct syntax_span span) {
    bool tabbed = false;
    EACH (row, routes->rows) {
        if (row->tab) {
            tabbed = true;
            break;
        }
    }
    bool settled_guards = routes_has_settled_route_guards(file);
    struct expr all_entries;
    if (tabbed) {
        struct expr tabs = visits_member(visits_ident(routes->slot, span), TEXT("tabs"), span);
        struct expr stack = visits_member(visits_ident(TEXT("@rt"), span), TEXT("stack"), span);
        struct expr map_stacks =
            visits_call(TEXT("map"),
                        LIST_OF(struct expr_list, tabs, visits_arrow(TEXTS(TEXT("@rt")), stack, span)), span);
        all_entries = visits_call(TEXT("flat"), LIST_OF(struct expr_list, map_stacks), span);
    } else {
        all_entries =
            visits_call(TEXT("stack"), LIST_OF(struct expr_list, visits_ident(routes->slot, span)), span);
    }
    struct expr name_eq =
        visits_binary(BIN_OP_EQ, visits_member(visits_ident(TEXT("@re"), span), TEXT("name"), span),
                      visits_str(route_name, span), span);
    struct expr pred = name_eq;
    if (settled_guards)
        pred = visits_binary(BIN_OP_AND, routes_not_route_hold(span), name_eq, span);
    const struct route_decl *row = nullptr;
    EACH (candidate, routes->rows) {
        if (slice_equal(candidate->name, route_name)) {
            row = candidate;
            break;
        }
    }
    if (row) {
        struct expr_option asked = refused_not_refused(file, routes, row, TEXT("@re"));
        if (asked.some)
            pred = visits_binary(BIN_OP_AND, pred, asked.value, span);
    }
    return visits_call(TEXT("filter"),
                       LIST_OF(struct expr_list, all_entries, visits_arrow(TEXTS(TEXT("@re")), pred, span)),
                       span);
}

// visits.rs:174-232
struct expr visits_route_resource_lookup_expr(const struct expr *visits, struct slice lifted_name,
                                              struct expr visit_id_expr, struct expr fallback,
                                              struct syntax_span span) {
    struct expr at_item = visits_call(
        TEXT("at"),
        LIST_OF(struct expr_list, visits_ident(lifted_name, span), visits_ident(TEXT("@ri"), span)), span);
    struct expr some_list = visits_match(
        at_item, TEXT("@val"), visits_list(LIST_OF(struct expr_list, visits_ident(TEXT("@val"), span)), span),
        visits_list((struct expr_list){}, span), span);
    struct expr eq_id = visits_binary(
        BIN_OP_EQ, visits_member(visits_ident(TEXT("@rv"), span), TEXT("id"), span), visit_id_expr, span);
    struct expr ternary = visits_ternary(eq_id, some_list, visits_list((struct expr_list){}, span), span);
    struct expr mapped = visits_call(TEXT("map"),
                                     LIST_OF(struct expr_list, expr_clone(visits),
                                             visits_arrow(TEXTS(TEXT("@rv"), TEXT("@ri")), ternary, span)),
                                     span);
    struct expr flat = visits_call(TEXT("flat"), LIST_OF(struct expr_list, mapped), span);
    struct expr first = visits_call(TEXT("first"), LIST_OF(struct expr_list, flat), span);
    return visits_match(first, TEXT("@hit"), visits_ident(TEXT("@hit"), span), fallback, span);
}

// visits.rs:236-248
struct expr visits_zero_expr_for_type(const struct type_expr *ty, const struct placeholder *placeholder,
                                      const struct ast_file *file, struct syntax_span span) {
    struct expr_ref_list overrides = {};
    if (placeholder && slice_is(placeholder->source, "empty"))
        EACH (arg, placeholder->args)
            PUSH(&overrides, arg);
    struct slice_set visiting = {};
    return visits_build_zero_expr(ty, overrides, file, span, &visiting);
}

// visits.rs:250-321
static struct expr visits_build_zero_expr(const struct type_expr *ty, struct expr_ref_list overrides,
                                          const struct ast_file *file, struct syntax_span span,
                                          struct slice_set *visiting) {
    switch (ty->kind) {
    case TYPE_EXPR_NAMED: {
        struct slice name = ty->named.name;
        if (slice_is(name, "number"))
            return (struct expr){EXPR_NUMBER, .number = {0, span}};
        if (slice_is(name, "string"))
            return visits_str(TEXT(""), span);
        if (slice_is(name, "bool"))
            return (struct expr){EXPR_BOOL, .bool_ = {false, span}};
        const struct ast_shape_decl *shape = nullptr;
        EACH (candidate, file->shapes) {
            if (slice_equal(candidate->name, name)) {
                shape = candidate;
                break;
            }
        }
        if (shape) {
            if (!slice_set_add(visiting, name))
                return visits_ident(TEXT("?"), span);
            struct expr_list args = {};
            EACH (field, shape->fields) {
                const struct expr *override_value = visits_override(overrides, field->name);
                struct expr value =
                    override_value
                        ? expr_clone(override_value)
                        : visits_build_zero_expr(&field->ty, (struct expr_ref_list){}, file, span, visiting);
                PUSH(&args, ((struct expr){EXPR_NAMED_ARG, .named_arg = {field->name, BOX(value), span}}));
            }
            slice_set_remove(visiting, name);
            return visits_call(shape->name, args, span);
        }
        const struct ast_enum_decl *en = nullptr;
        EACH (candidate, file->enums) {
            if (slice_equal(candidate->name, name)) {
                en = candidate;
                break;
            }
        }
        if (en) {
            const struct variant_decl *first = FIRST(en->variants);
            if (!first)
                return visits_str(TEXT(""), span);
            struct expr_list vargs = {};
            EACH (f, first->fields)
                PUSH(&vargs, visits_build_zero_expr(&f->ty, (struct expr_ref_list){}, file, span, visiting));
            return (struct expr){EXPR_ENUM_VARIANT, .enum_variant = {en->name, first->name, vargs, span}};
        }
        return visits_str(TEXT(""), span);
    }
    case TYPE_EXPR_ENUM: {
        const struct slice *first = FIRST(ty->enum_.values);
        struct slice text = first ? *first : (struct slice){};
        return visits_typed(visits_str(text, span), ty, span);
    }
    case TYPE_EXPR_ID: {
        struct expr raw = ty->id.carrier == ID_CARRIER_NUMBER
                              ? (struct expr){EXPR_NUMBER, .number = {0, span}}
                              : visits_str(TEXT(""), span);
        return (struct expr){EXPR_PARSE_ID, .parse_id = {ty->id.entity, ty->id.carrier, BOX(raw), span}};
    }
    case TYPE_EXPR_OPTION:
        return visits_typed((struct expr){EXPR_NONE, .none = span}, ty, span);
    case TYPE_EXPR_LIST:
    case TYPE_EXPR_BOUNDED_LIST:
        return visits_typed(visits_list((struct expr_list){}, span), ty, span);
    case TYPE_EXPR_ACTION:
    case TYPE_EXPR_INFER:
        return (struct expr){EXPR_NONE, .none = span};
    }
    UNREACHABLE("unknown type expression");
}
