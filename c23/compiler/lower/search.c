// contract/lower/src/search.rs
#include "lower.h"

// The first attribute called `name`, or null.
static const struct ast_attr *search_attr(struct ast_attr_list attrs, const char *name) {
    EACH (a, attrs)
        if (slice_is(a->name, name))
            return a;
    return nullptr;
}

// search.rs:7-23
bool search_check_placement(struct slice tag, bool in_header, struct ast_attr_list attrs,
                            struct lower_error *error) {
    const struct ast_attr *a = search_attr(attrs, "searchBarPlacement");
    if (!a)
        return true;
    if (in_header && search_is_search(tag, attrs))
        return true;
    return error_err(TEXT("lower-attr-tag"),
                     TEXT("use searchBarPlacement on an input type=\"search\" in a route’s header"), a->span,
                     error);
}

// search.rs:26-29
bool search_is_search(struct slice tag, struct ast_attr_list attrs) {
    if (!slice_is(tag, "input"))
        return false;
    EACH (a, attrs)
        if (slice_is(a->name, "type") && a->value.kind == EXPR_STR && slice_is(a->value.str.text, "search"))
            return true;
    return false;
}

// search.rs:31-63
bool search_check_results(struct slice tag, struct slice_option parent, struct ast_attr_list attrs,
                          struct lower_error *error) {
    const struct ast_attr *request = search_attr(attrs, "searchResultsPlacement");
    if (!request)
        return true;
    if (!parent.some || !slice_is(parent.value, "header") || !search_is_search(tag, attrs))
        return error_err(TEXT("lower-attr-tag"),
                         TEXT("use searchResultsPlacement on a header’s input type=\"search\""),
                         request->span, error);
    const struct ast_attr *controls = search_attr(attrs, "aria-controls");
    if (!controls || (controls->value.kind == EXPR_STR && slice_trim(controls->value.str.text).length == 0))
        return error_err(TEXT("lower-attr-tag"),
                         TEXT("searchResultsPlacement needs aria-controls naming the results container"),
                         request->span, error);
    if (!(request->value.kind == EXPR_STR && slice_is(request->value.str.text, "detail")))
        return error_err(TEXT("lower-attr-value"),
                         TEXT("use searchResultsPlacement=\"detail\" or omit it for local results"),
                         request->span, error);
    return true;
}

// search.rs:66-82
bool search_check_scopes(struct slice tag, bool in_header, struct ast_attr_list attrs,
                         struct lower_error *error) {
    const struct ast_attr *a = search_attr(attrs, "searchScopeActivation");
    if (!a)
        return true;
    bool literal = a->value.kind == EXPR_STR;
    bool placed = false;
    EACH (b, attrs)
        placed |= slice_is(b->name, "toolbarPlacement") && b->value.kind == EXPR_STR
                  && slice_is(b->value.str.text, "search");
    if (literal && slice_is(tag, "select") && in_header && placed)
        return true;
    return error_err(TEXT("lower-attr-tag"),
                     TEXT("use a literal searchScopeActivation on a select with toolbarPlacement=\"search\" "
                          "in a route’s header"),
                     a->span, error);
}
