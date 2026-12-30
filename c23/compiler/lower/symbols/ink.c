// contract/lower/src/symbols/ink.rs
#include "../lower.h"

// The row that answers `name` with `currentcolor`, said as `said` was.
static struct ast_attr ink_attr(struct slice name, const struct ast_attr *said, bool written) {
    return (struct ast_attr){.name = name,
                             .value = {EXPR_STR, .str = {TEXT("currentcolor"), said->span}},
                             .span = said->span,
                             .written = written};
}

static bool ink_has(struct ast_attr_list rows, struct slice name) {
    EACH (a, rows)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// The last of `rows` named `name`.
static const struct ast_attr *ink_last(struct ast_attr_list rows, struct slice name) {
    EACH_BACK (a, rows)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// ink.rs:16-99
struct ast_attr_list ink_symbol_ink(struct slice tag, struct expr_list positional, struct ast_attr_list rows,
                                    bool face, bool guard) {
    if (!positional.count || !slice_is(tag, "image") || face)
        return (struct ast_attr_list){};
    const struct expr *source = &positional.at[0];
    // (Its author's still: said as the tint was, `currentcolor` in its place.)
    const struct ast_attr *base = nullptr;
    EACH_BACK (a, rows)
        if (a->written && slice_is(a->name, "-exact-tint-color")) {
            base = a;
            break;
        }
    if (!tint_symbol(source)) {
        // A source that may be either at run time (a state's, a choice of a symbol and a file, a
        // template that may yet spell `symbol:`): a symbol's tint, and each state's, answered when it
        // is one, a raster's kept. A literal file is a raster; with an app's own `startsWith` (`guard`
        // false) no answer is made, since the call would be the app's.
        bool raster = source->kind == EXPR_STR
                      || (source->kind == EXPR_TEMPLATE && source->template.parts.count
                          && source->template.parts.at[0].kind == TEMPLATE_PART_TEXT
                          && !slice_starts(TEXT("symbol:"), source->template.parts.at[0].text));
        if (raster || !guard)
            return (struct ast_attr_list){};
        struct ast_attr_list out = {};
        EACH (a, rows) {
            if (!a->written || !tint_tinted(a->name) || ink_has(out, a->name))
                continue;
            const struct ast_attr *tint = ink_last(rows, a->name);
            struct expr is_symbol = {
                EXPR_CALL, .call = {TEXT("startsWith"),
                                    LIST_OF(struct expr_list, expr_clone(source),
                                            (struct expr){EXPR_STR, .str = {TEXT("symbol:"), tint->span}}),
                                    tint->span}};
            struct ast_attr row = *tint;
            row.value = (struct expr){
                EXPR_TERNARY,
                .ternary = {BOX(is_symbol),
                            BOX((struct expr){EXPR_STR, .str = {TEXT("currentcolor"), tint->span}}),
                            BOX(expr_clone(&tint->value)), tint->span}};
            PUSH(&out, row);
        }
        return out;
    }
    struct ast_attr_list out = {};
    if (base)
        PUSH(&out, ink_attr(TEXT("-exact-tint-color"), base, base->written));
    else if (!ink_has(rows, TEXT("-exact-tint-color"))) {
        // A symbol whose `color` its author wrote, with no tint of anyone's: that colour.
        const struct ast_attr *color = ink_last(rows, TEXT("color"));
        if (color)
            PUSH(&out, ink_attr(TEXT("-exact-tint-color"), color, color->written));
    }
    // Each state's authored tint, answered the same.
    EACH (a, rows) {
        if (!a->written || slice_is(a->name, "-exact-tint-color") || !tint_tinted(a->name)
            || ink_has(out, a->name))
            continue;
        const struct ast_attr *said = ink_last(rows, a->name);
        PUSH(&out, ink_attr(a->name, said, said->written));
    }
    return out;
}
