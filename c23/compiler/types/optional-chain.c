// contract/types/src/optional_chain.rs
#include "types.h"

// optional_chain.rs:16-53
struct expr *types_shapes_expand_optional_chain(const struct types_shapes *self, const struct expr *value) {
    if (!expr_in_optional_chain(value))
        return nullptr;
    // The member reads of the chain, outermost first.
    LIST(members, const struct expr *);
    struct members members = {};
    const struct expr *base = value;
    for (; base->kind == EXPR_MEMBER; base = base->member.base)
        PUSH(&members, base);
    bool any = false;
    EACH (member, members) {
        bool *optional = syntax_span_bool_map_get(*self->optional_reads, (*member)->member.span);
        if (!optional)
            return nullptr;
        any |= *optional;
    }
    if (!any)
        return nullptr;

    LIST(subjects, struct expr *);
    struct subjects subjects = {};
    struct expr *read = BOX(expr_clone(base));
    while (members.count) {
        const struct expr *member = *POP(&members);
        bool optional = *syntax_span_bool_map_get(*self->optional_reads, member->member.span);
        read = BOX((struct expr){EXPR_MEMBER, .member = {read, member->member.field, member->member.span}});
        if (optional && members.count) {
            PUSH(&subjects, read);
            read = BOX((struct expr){EXPR_IDENT, .ident = {EXPR_OPT_BINDER, member->member.span}});
        } else if (!optional && !members.count) {
            read = BOX((struct expr){EXPR_SOME, .some = {read, member->member.span}});
        }
    }
    while (subjects.count) {
        struct expr *subject = *POP(&subjects);
        struct syntax_span span = expr_span(subject);
        struct expr *none = BOX((struct expr){EXPR_NONE, .none = span});
        read = BOX((struct expr){EXPR_MATCH, .match = {subject, EXPR_OPT_BINDER, read, none, span}});
    }
    return read;
}

// optional_chain.rs:57-64
bool optional_chain_some(const struct expr *value, const struct types_scope *scope,
                         const struct types_shapes *shapes, struct types_ty *out, struct type_error *error) {
    struct types_ty t = {};
    TRY(inference_infer(value, scope, shapes, &t, error));
    if (t.kind == TYPES_TY_OPTION && expr_in_optional_chain(value)) {
        *out = t;
        return true;
    }
    TRY(held_value(&t, value, TEXT("`some(…)`"), error));
    *out = (struct types_ty){TYPES_TY_OPTION, .option = BOX(t)};
    return true;
}

// optional_chain.rs:67-69
bool optional_chain_is_option(const struct expr *value, const struct types_scope *scope,
                              const struct types_shapes *shapes) {
    if (!expr_in_optional_chain(value))
        return false;
    struct types_ty t = {};
    struct type_error ignored = {};
    return inference_infer(value, scope, shapes, &t, &ignored) && t.kind == TYPES_TY_OPTION;
}

// optional_chain.rs:72-111
bool optional_chain_field(const struct types_ty *of, struct slice field, struct syntax_span span,
                          const struct types_scope *scope, const struct types_shapes *shapes,
                          struct types_ty *out, struct type_error *error) {
    const struct types_ty *held = of;
    bool optional = of->kind == TYPES_TY_OPTION;
    if (optional)
        held = of->option;
    if (held->kind != TYPES_TY_RECORD)
        return sink_err_for_type(held, TEXT("type-not-a-record"),
                                 format("`?.` reads a record's field, and `{}` has none{}",
                                        types_ty_text(held), idioms_optional_call_fix(field)),
                                 span, error);
    struct size_types_ty_ref_pair_option found = types_shapes_field(shapes, held->record, field);
    if (!found.some) {
        *error = types_shapes_unknown_field(shapes, held->record, field, span, scope);
        return false;
    }
    const struct types_ty *ty = found.value.second;
    bool declared = ty->kind == TYPES_TY_OPTION;
    bool fresh = false;
    bool *read = syntax_span_bool_map_entry(shapes->optional_reads, span, &fresh);
    if (fresh)
        *read = declared;
    if (*read != declared)
        return sink_err(
            TEXT("type-argument"),
            format("`?.{}` reads an optional field in one use and a required field in another. Pass the "
                   "field to the fragment as an option.",
                   field),
            span, error);
    if (optional && !declared)
        *out = (struct types_ty){TYPES_TY_OPTION, .option = BOX(types_ty_clone(ty))};
    else
        *out = types_ty_clone(ty);
    return true;
}
