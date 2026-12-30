// contract/lower/src/grouped/native.rs
#include "../lower.h"

// native.rs:11-28
void native_rows(struct ast_attr_list *sheet, bool margins) {
    if (!sheet->count)
        return;
    struct syntax_span span = sheet->at[0].span;
    // Its own inset, which knows a leading symbol, outside its box as a
    // native row's is, and its widest beside it; the rest is a button's.
    RETAIN(a, sheet, slice_in(a->name, "padding-left", "margin-left"));
    EACH (a, *sheet)
        a->name = TEXT("margin-left");
    struct ast_attr *inset = LAST(*sheet);
    if (inset && !margins) {
        struct ast_attr widest_row = ast_attr_clone(inset);
        widest_row.name = TEXT("max-width");
        widest_row.value = native_widest(&inset->value);
        PUSH(sheet, widest_row);
    }
    struct ast_attr_list row = native_row(span, true);
    struct ast_attr_list rest = SUBLIST(row, 2, row.count);
    EXTEND(sheet, grouped_split(rest).first);
}

// native.rs:32-44
bool native_margins_said(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_in(a->name, "margin", "margin-left", "margin-right", "margin-inline", "margin-inline-start",
                     "margin-inline-end"))
            return true;
    return false;
}

// A native button row's widest for its leading inset `inset`: the card less
// that inset (`grouped-button-max-width`), so a row its author makes as
// wide as the card stays in it.
// native.rs:49-68
struct expr native_widest(const struct expr *inset) {
    if (inset->kind == EXPR_TERNARY)
        return (struct expr){.kind = EXPR_TERNARY,
                             .ternary = {.condition = BOX(expr_clone(inset->ternary.condition)),
                                         .yes = BOX(native_widest(inset->ternary.yes)),
                                         .no = BOX(native_widest(inset->ternary.no)),
                                         .span = inset->ternary.span}};
    if (inset->kind == EXPR_STR) {
        // A destructive row's inset is its push button's padding on the
        // Mac (`grouped-button-padding-start`), and its widest that.
        struct slice name = TEXT("button-max-width");
        if (slice_equal(inset->str.text, metrics_grouped(TEXT("button-padding-start"))))
            name = TEXT("button-max-width-pushed");
        return (struct expr){.kind = EXPR_STR,
                             .str = {.text = metrics_grouped(name), .span = inset->str.span}};
    }
    return expr_clone(inset);
}

// A native button row's sheet (LLP 1069.011): the platform's control, at
// the row's inset, no wider than the card less its insets, and the height a
// row's button has. Where a platform's
// form shows a button at its own size (the Mac's, LLP 1115.002 D6), its
// margins and its place are metrics too, and are no row elsewhere.
// native.rs:75-93
struct ast_attr_list native_row(struct syntax_span span, bool margins) {
    // No wider than the card less its inset, so a native button its author
    // makes as wide as the row stays in the card (LLP 1084 D7); stretched
    // or at its own size, it is as wide as before. Where its author placed
    // it with a margin, the author's.
    struct ast_attr widest = margins ? grouped_s(TEXT("max-width"), TEXT("none"), span)
                                     : grouped_m(TEXT("max-width"), TEXT("button-max-width"), span);
    return LIST_OF(struct ast_attr_list, grouped_m(TEXT("margin-left"), TEXT("row-inset"), span), widest,
                   grouped_m(TEXT("min-height"), TEXT("button-min-height"), span),
                   grouped_m(TEXT("margin-top"), TEXT("button-margin-block"), span),
                   grouped_m(TEXT("margin-bottom"), TEXT("button-margin-block"), span),
                   grouped_m(TEXT("align-self"), TEXT("button-align"), span));
}
