// contract/lower/src/attrs.rs
#include "lower.h"

// The first attribute with the name, or null.
static const struct ast_attr *find_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

static bool has_attr(struct ast_attr_list attrs, struct slice name) {
    return find_attr(attrs, name) != nullptr;
}

static bool any_attr(struct ast_attr_list attrs, bool (*test)(const struct ast_attr *a)) {
    EACH (a, attrs)
        if (test(a))
            return true;
    return false;
}

// `role="tabpanel"`.
static bool is_tabpanel_role(const struct ast_attr *a) {
    return slice_equal(a->name, TEXT("role")) && a->value.kind == EXPR_STR
           && slice_is(a->value.str.text, "tabpanel");
}

static bool is_navigation_key(const struct ast_attr *a) {
    return slice_is(a->name, "navigationKey");
}

static bool is_navigation_back_or_safe_area(const struct ast_attr *a) {
    return slice_in(a->name, "navigationBack", "-exact-safe-area");
}

static bool is_layout_margins(const struct ast_attr *a) {
    return slice_is(a->name, "-exact-layout-margins");
}

static bool is_additional_safe_area_conflict(const struct ast_attr *a) {
    return slice_in(a->name, "navigationBack", "-exact-safe-area", "-exact-safe-area-padding")
           || is_tabpanel_role(a);
}

static bool is_safe_area_padding_conflict(const struct ast_attr *a) {
    return slice_in(a->name, "navigationKey", "navigationBack", "-exact-safe-area", "-exact-safe-area-ignore")
           || is_tabpanel_role(a);
}

// A route (a box with `navigationKey`) or a tab panel, whose host clears its chrome.
static bool is_content_owner(const struct ast_attr *a) {
    return is_navigation_key(a) || is_tabpanel_role(a);
}

static bool pan_refusal(struct slice id, const struct ast_attr *a, struct lower_error *error) {
    return error_err(
        id,
        format("`{}` needs a layout `pan` handler on the same element. Keep a gesture program on a separate "
               "element.",
               a->name),
        a->span, error);
}

// attrs.rs:1088-1170
bool attrs_check_owner_clearance(struct ast_attr_list expanded, struct lower_error *error) {
    const struct ast_attr *a = find_attr(expanded, TEXT("-exact-additional-safe-area"));
    if (a && any_attr(expanded, is_additional_safe_area_conflict))
        return error_err(TEXT("lower-attr-value"),
                         TEXT("Use additional safe area on a route or descendant without safe-area padding"),
                         a->span, error);
    a = find_attr(expanded, TEXT("-exact-safe-area-padding"));
    if (a && any_attr(expanded, is_safe_area_padding_conflict))
        return error_err(TEXT("lower-attr-value"),
                         TEXT("Reserve space on a descendant box and put the edge opt-out on its child"),
                         a->span, error);
    a = find_attr(expanded, TEXT("-exact-directional-layout-margins"));
    if (a && any_attr(expanded, is_layout_margins))
        return error_err(TEXT("lower-attr-value"),
                         TEXT("Choose either physical or directional layout margins on a view"), a->span,
                         error);
    a = find_attr(expanded, TEXT("-exact-safe-area-ignore"));
    if (a) {
        struct expr_bool_pair safe_area = {};
        TRY(values_safe_area_ignore(&a->value, &safe_area, error));
        if ((safe_area.second && any_attr(expanded, is_navigation_key))
            || any_attr(expanded, is_navigation_back_or_safe_area))
            return error_err(
                TEXT("lower-attr-value"),
                TEXT("Use one safe-area property on a route or descendant. Only descendants can align"),
                a->span, error);
    }
    // @ref LLP 1123 D4 — the opt-out is a content owner's: a route or a
    // tab panel, whose host clears its chrome. On any other box it would
    // turn nothing off.
    a = find_attr(expanded, TEXT("-exact-safe-area"));
    if (a && !any_attr(expanded, is_content_owner))
        return error_err(
            TEXT("lower-attr-value"),
            format("`{}` turns off a content owner's clearance of its chrome, so it goes on a route (a box "
                   "with `navigationKey`) or a `tabpanel`; elsewhere pad with "
                   "`var(--exact-safe-area-inset-*)`",
                   a->name),
            a->span, error);
    return true;
}

// attrs.rs:1172-1186
bool attrs_check_layout_pan(struct ast_attr_list attrs, struct lower_error *error) {
    if (has_attr(attrs, TEXT("pan")) && !has_attr(attrs, TEXT("gesture")))
        return true;
    const struct ast_attr *a = find_attr(attrs, TEXT("pancancel"));
    if (a)
        return pan_refusal(TEXT("lower-layout-pan-cancel"), a, error);
    a = find_attr(attrs, PAN_START);
    if (a)
        return pan_refusal(TEXT("lower-layout-pan-start"), a, error);
    return true;
}
