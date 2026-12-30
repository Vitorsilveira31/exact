// contract/lower/src/popover_surface.rs
#include "lower.h"

// popover_surface.rs:15-20
bool popover_surface_surface(struct slice name) {
    struct slice_slice_pair_option state = state_of(name);
    if (state.some)
        name = state.value.second;
    return (slice_starts(name, TEXT("background"))
            && !slice_in(name, "background-clip", "background-attachment"))
           || slice_is(name, "box-shadow")
           || (slice_starts(name, TEXT("border")) && !slice_ends(name, TEXT("radius")));
}

// popover_surface.rs:22-26
bool popover_surface_authored(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (a->written && !state_child_of(a->name).some && popover_surface_surface(a->name))
            return true;
    return false;
}

// A class's value as a bare attribute: each name is true unless the style it names is authored.
static struct expr popover_class_bare(const struct expr *expr, struct syntax_span span,
                                      struct ast_attr_list_option (*style)(void *context, struct slice),
                                      void *context) {
    switch (expr->kind) {
    case EXPR_IDENT: {
        struct ast_attr_list_option authored = style(context, expr->ident.name);
        return (struct expr){EXPR_BOOL,
                             .bool_ = {!(authored.some && popover_surface_authored(authored.value)), span}};
    }
    case EXPR_NONE:
        return (struct expr){EXPR_BOOL, .bool_ = {true, span}};
    case EXPR_TERNARY: {
        struct bool_option known = class_eval_const_bool(expr->ternary.condition);
        if (known.some)
            return popover_class_bare(known.value ? expr->ternary.yes : expr->ternary.no, span, style,
                                      context);
        struct expr yes = popover_class_bare(expr->ternary.yes, span, style, context);
        struct expr no = popover_class_bare(expr->ternary.no, span, style, context);
        if (yes.kind == EXPR_BOOL && no.kind == EXPR_BOOL && yes.bool_.value == no.bool_.value)
            return yes;
        return (struct expr){EXPR_TERNARY, .ternary = {expr->ternary.condition, BOX(yes), BOX(no), span}};
    }
    default:
        return (struct expr){EXPR_BOOL, .bool_ = {true, span}};
    }
}

// popover_surface.rs:32-72
struct ast_attr_option popover_surface_implied(struct ast_attr_list attrs, struct syntax_span span,
                                               struct ast_attr_list_option (*style)(void *context,
                                                                                    struct slice),
                                               void *context) {
    bool menu = false;
    EACH (a, attrs)
        if (slice_is(a->name, "role") && a->value.kind == EXPR_STR && slice_is(a->value.str.text, "menu"))
            menu = true;
    bool popover = false;
    EACH (a, attrs)
        if (slice_is(a->name, "popover"))
            popover = true;
    popover = popover && !menu;
    if (!popover || popover_surface_authored(attrs))
        return (struct ast_attr_option){};
    struct expr value = {EXPR_BOOL, .bool_ = {true, span}};
    EACH (a, attrs)
        if (slice_is(a->name, "class")) {
            value = popover_class_bare(&a->value, span, style, context);
            break;
        }
    if (value.kind == EXPR_BOOL && !value.bool_.value)
        return (struct ast_attr_option){};
    return (struct ast_attr_option){
        true, {.name = TEXT("defaultSurface"), .value = value, .span = span, .written = IMPLIED}};
}

// popover_surface.rs:77-86
bool popover_surface_check_authored(struct ast_attr_list attrs, struct lower_error *error) {
    EACH (a, attrs)
        if (slice_is(a->name, "defaultSurface") && a->written)
            return error_err(
                TEXT("lower-default-surface"),
                TEXT("`defaultSurface` is the compiler's: a `popover` whose author writes no background, "
                     "border or shadow gets the platform's surface. Write a surface of your own to replace "
                     "it"),
                a->span, error);
    return true;
}
