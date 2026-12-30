// contract/lower/src/tags/valued.rs
#include "../lower.h"

static struct value_admission_option valued_value_admission(struct slice name);

// The appearance row that a list style's `none` writes.
static const enum generated_style_id VALUED_APPEARANCE[] = {GENERATED_STYLE_ID_APPEARANCE};

// valued.rs:18-25
enum prop_ty valued_prop_ty(enum generated_prop_id prop) {
    switch (generated_prop_id_kind(prop)) {
    case PROP_KIND_STR:
        return PROP_TY_STR;
    case PROP_KIND_BOOL:
        return PROP_TY_BOOL;
    case PROP_KIND_INT:
        return PROP_TY_INT;
    case PROP_KIND_FLOAT:
        return PROP_TY_FLOAT;
    }
    UNREACHABLE("prop kind");
}

// valued.rs:27-42
struct generated_prop_id_option valued_insets(struct slice name) {
    if (slice_is(name, "-exact-respects-system-minimum-layout-margins"))
        return (struct generated_prop_id_option){true,
                                                 GENERATED_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS};
    if (slice_is(name, "-exact-layout-margins"))
        return (struct generated_prop_id_option){true, GENERATED_PROP_ID_LAYOUT_MARGINS};
    if (slice_is(name, "-exact-directional-layout-margins"))
        return (struct generated_prop_id_option){true, GENERATED_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS};
    if (slice_is(name, "-exact-preserves-superview-layout-margins"))
        return (struct generated_prop_id_option){true, GENERATED_PROP_ID_PRESERVES_SUPERVIEW_LAYOUT_MARGINS};
    if (slice_is(name, "-exact-insets-layout-margins-from-safe-area"))
        return (struct generated_prop_id_option){true,
                                                 GENERATED_PROP_ID_INSETS_LAYOUT_MARGINS_FROM_SAFE_AREA};
    if (slice_is(name, "-exact-scroll-inset-adjustment"))
        return (struct generated_prop_id_option){true, GENERATED_PROP_ID_SCROLL_INSET_ADJUSTMENT};
    if (slice_is(name, "-exact-scroll-indicator-adjustment"))
        return (struct generated_prop_id_option){true, GENERATED_PROP_ID_SCROLL_INDICATOR_ADJUSTMENT};
    if (slice_is(name, "-exact-scroll-content-inset"))
        return (struct generated_prop_id_option){true, GENERATED_PROP_ID_SCROLL_CONTENT_INSET};
    if (slice_is(name, "-exact-scroll-vertical-indicator-insets"))
        return (struct generated_prop_id_option){true, GENERATED_PROP_ID_SCROLL_VERTICAL_INDICATOR_INSETS};
    if (slice_is(name, "-exact-scroll-horizontal-indicator-insets"))
        return (struct generated_prop_id_option){true, GENERATED_PROP_ID_SCROLL_HORIZONTAL_INDICATOR_INSETS};
    return (struct generated_prop_id_option){};
}

// valued.rs:51-59
static struct value_admission_option valued_value_admission(struct slice name) {
    if (slice_is(name, "outline"))
        return (struct value_admission_option){true, VALUE_ADMISSION_OUTLINE};
    if (slice_is(name, "resize"))
        return (struct value_admission_option){true, VALUE_ADMISSION_RESIZE};
    if (slice_in(name, "list-style", "list-style-type"))
        return (struct value_admission_option){true, VALUE_ADMISSION_LIST_MARKER};
    if (slice_is(name, "listStyle"))
        return (struct value_admission_option){true, VALUE_ADMISSION_LIST_STYLE};
    return (struct value_admission_option){};
}

// valued.rs:61-63
bool valued_requires_authored_value(struct slice name) {
    return valued_value_admission(name).some;
}

// Whether a shorthand's value writes a row other than `none`.
static bool valued_writes_outline(const struct expr *value) {
    struct slice_syntax_span_pair_list_option leaves = shorthands_literals(value);
    if (!leaves.some)
        return false;
    EACH (leaf, leaves.value)
        if (!slice_equal_ignore_case(slice_trim(leaf->first), TEXT("none")))
            return true;
    return false;
}

// valued.rs:66-96
struct attr_target_option valued_attr_valued(struct slice name, const struct expr *value) {
    value = style_syntax_style_binding(value);
    struct value_admission_option admission = valued_value_admission(name);
    if (admission.some && admission.value == VALUE_ADMISSION_OUTLINE && valued_writes_outline(value))
        return (struct attr_target_option){true, {.kind = ATTR_TARGET_SHORTHAND}};
    if (admission.some && admission.value == VALUE_ADMISSION_RESIZE
        && (value->kind == EXPR_IDENT || value->kind == EXPR_CALL))
        return (struct attr_target_option){true, {.kind = ATTR_TARGET_HANDLER, .handler = TEXT("resize")}};
    // Lists suppress markers by default. This reset has no style rows to write.
    if (admission.some && admission.value == VALUE_ADMISSION_LIST_MARKER && value->kind == EXPR_STR
        && slice_equal_ignore_case(slice_trim(value->str.text), TEXT("none")))
        return (struct attr_target_option){true, {.kind = ATTR_TARGET_STYLES}};
    // A list of rows of its author's own drawing (`grouped::style`, `cells::rows`) takes
    // none of the platform's list look: CSS's `appearance: none` on its box.
    if (admission.some && admission.value == VALUE_ADMISSION_LIST_STYLE && value->kind == EXPR_STR
        && slice_is(value->str.text, "none"))
        return (struct attr_target_option){
            true,
            {.kind = ATTR_TARGET_STYLES, .styles = {(enum generated_style_id *)VALUED_APPEARANCE, 1, 0}},
        };
    return tags_attr(name);
}

// valued.rs:100-107
struct generated_style_id_list valued_rows(const struct ast_attr *a) {
    struct attr_target_option target = valued_attr_valued(a->name, &a->value);
    if (!target.some)
        return (struct generated_style_id_list){};
    switch (target.value.kind) {
    case ATTR_TARGET_STYLES:
        return generated_style_id_list_clone(target.value.styles);
    case ATTR_TARGET_SHORTHAND:
        return generated_style_id_list_clone(shorthands_rows(a->name));
    case ATTR_TARGET_FLEX:
        return LIST_OF(struct generated_style_id_list, GENERATED_STYLE_ID_FLEX_GROW,
                       GENERATED_STYLE_ID_FLEX_SHRINK, GENERATED_STYLE_ID_FLEX_BASIS);
    default:
        return (struct generated_style_id_list){};
    }
}
