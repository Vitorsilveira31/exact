// contract/syntax/src/media.rs
#include "syntax.h"

#define UNDER TEXT("@under")

static bool media_reads_viewport(const struct expr *condition);

// media.rs:9-13
static bool media_reads_viewport(const struct expr *condition) {
    if (condition->kind != EXPR_BINARY || condition->binary.left->kind != EXPR_MEMBER)
        return false;
    const struct expr *of = condition->binary.left->member.base;
    return of->kind == EXPR_IDENT && slice_equal(of->ident.name, EXACT_RM_RESOURCE);
}

// media.rs:16-24
bool media_unset(const struct expr *value) {
    switch (value->kind) {
    case EXPR_TERNARY:
        return media_unset(value->ternary.yes) || media_unset(value->ternary.no)
               || (media_reads_viewport(value->ternary.condition) && value->ternary.no->kind == EXPR_NONE);
    case EXPR_LET:
        return media_unset(value->let.body);
    default:
        return false;
    }
}

// media.rs:27-58
static void media_fill(struct expr *value, const struct expr *under) {
    switch (value->kind) {
    case EXPR_TERNARY:
        media_fill(value->ternary.yes, under);
        if (media_reads_viewport(value->ternary.condition) && value->ternary.no->kind == EXPR_NONE)
            *value->ternary.no = expr_clone(under);
        else
            media_fill(value->ternary.no, under);
        return;
    case EXPR_LET:
        media_fill(value->let.body, under);
        return;
    default:
        return;
    }
}

// media.rs:27-58
void media_over(struct expr *value, const struct expr *under) {
    if (!media_unset(value))
        return;
    bool literal = under->kind == EXPR_STR || under->kind == EXPR_NUMBER || under->kind == EXPR_NONE;
    if (literal || value->kind != EXPR_LET) {
        media_fill(value, under);
        return;
    }
    struct syntax_span span = expr_span(value);
    struct expr under_name = {EXPR_IDENT, .ident = {UNDER, span}};
    media_fill(value, &under_name);
    struct expr body = REPLACE(value, (struct expr){EXPR_NONE, .none = span});
    *value = (struct expr){
        EXPR_LET,
        .let = {.name = UNDER, .value = BOX(expr_clone(under)), .body = BOX(body), .span = span},
    };
}
