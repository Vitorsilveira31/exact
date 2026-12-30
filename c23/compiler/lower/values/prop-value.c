// contract/lower/src/values/prop_value.rs
#include "../lower.h"

static bool prop_value_target_literal(struct slice s);

// prop_value.rs:6-21
struct slice_slice_list_pair_option prop_value_aria_words(enum generated_prop_id prop) {
    switch (prop) {
    case GENERATED_PROP_ID_ACCESSIBILITY_PRESSED:
        return (struct slice_slice_list_pair_option){
            true,
            {TEXT("aria-pressed"), LIST_OF(struct slice_list, TEXT("true"), TEXT("false"), TEXT("mixed"))}};
    case GENERATED_PROP_ID_ACCESSIBILITY_INVALID:
        return (struct slice_slice_list_pair_option){
            true,
            {TEXT("aria-invalid"),
             LIST_OF(struct slice_list, TEXT("true"), TEXT("false"), TEXT("grammar"), TEXT("spelling"))}};
    case GENERATED_PROP_ID_ACCESSIBILITY_HAS_POPUP:
        return (struct slice_slice_list_pair_option){
            true,
            {TEXT("aria-haspopup"), LIST_OF(struct slice_list, TEXT("true"), TEXT("false"), TEXT("menu"),
                                            TEXT("listbox"), TEXT("tree"), TEXT("grid"), TEXT("dialog"))}};
    case GENERATED_PROP_ID_ACCESSIBILITY_CURRENT:
        return (struct slice_slice_list_pair_option){
            true,
            {TEXT("aria-current"), LIST_OF(struct slice_list, TEXT("true"), TEXT("false"), TEXT("page"),
                                           TEXT("step"), TEXT("location"), TEXT("date"), TEXT("time"))}};
    case GENERATED_PROP_ID_ACCESSIBILITY_SORT:
        return (struct slice_slice_list_pair_option){
            true,
            {TEXT("aria-sort"),
             LIST_OF(struct slice_list, TEXT("ascending"), TEXT("descending"), TEXT("none"), TEXT("other"))}};
    default:
        return (struct slice_slice_list_pair_option){};
    }
}

// prop_value.rs:22-24
bool prop_value_aria_takes_bool(struct slice_list words) {
    return words.count >= 2 && slice_is(words.at[0], "true") && slice_is(words.at[1], "false");
}

// prop_value.rs:28-34
struct expr_option prop_value_aria_bool_literal(const struct expr *value) {
    if (value->kind == EXPR_SOME) {
        struct expr_option inner = prop_value_aria_bool_literal(value->some.value);
        if (!inner.some)
            return (struct expr_option){};
        return (struct expr_option){true, {EXPR_SOME, .some = {BOX(inner.value), value->some.span}}};
    }
    if (value->kind == EXPR_STR && (slice_is(value->str.text, "true") || slice_is(value->str.text, "false")))
        return (struct expr_option){
            true, {EXPR_BOOL, .bool_ = {slice_is(value->str.text, "true"), value->str.span}}};
    return (struct expr_option){};
}

// prop_value.rs:36-42
struct slice_slice_pair_option prop_value_bool_words(enum generated_prop_id prop) {
    switch (prop) {
    case GENERATED_PROP_ID_SPELLCHECK:
    case GENERATED_PROP_ID_WRITING_SUGGESTIONS:
        return (struct slice_slice_pair_option){true, {TEXT("true"), TEXT("false")}};
    case GENERATED_PROP_ID_AUTOCORRECT:
        return (struct slice_slice_pair_option){true, {TEXT("on"), TEXT("off")}};
    default:
        return (struct slice_slice_pair_option){};
    }
}

// prop_value.rs:46-54
// Whether a literal `target` is HTML's (empty, or `_blank`, `_self`, `_parent`, `_top`, matched
// ASCII case-insensitively) or a name an author may give a window: not starting with `_`, and not
// `window-<n>`.
static bool prop_value_target_literal(struct slice s) {
    struct slice rest;
    if (slice_strip_prefix(s, TEXT("_"), &rest))
        return slice_equal_ignore_case(rest, TEXT("blank")) || slice_equal_ignore_case(rest, TEXT("self"))
               || slice_equal_ignore_case(rest, TEXT("parent")) || slice_equal_ignore_case(rest, TEXT("top"));
    if (!slice_strip_prefix(s, TEXT("window-"), &rest) || rest.length == 0)
        return true;
    for (uint32_t i = 0; i < rest.length; i++) {
        if (!is_ascii_digit(rest.at[i]))
            return true;
    }
    return false;
}

// prop_value.rs:57-305
bool prop_value_check_prop_value(struct lower_cx *cx, struct slice name, const struct expr *value,
                                 struct syntax_span span, enum generated_prop_id prop,
                                 const struct types_ty *ty, struct lower_error *error) {
    struct prop_syntax syntax = prop_syntax(name, prop);
    if (syntax.kind == PROP_SYNTAX_MEDIA)
        TRY(media_check(syntax.media, name, value, span, error));
    if (prop == GENERATED_PROP_ID_SAFE_AREA_EXTEND
        && !(value->kind == EXPR_STR
             && generated_direction_image_edges(GENERATED_DIRECTION_LTR, value->str.text).some))
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("`-exact-safe-area-extend` takes a literal list of distinct edges (top, end, bottom, start) "
                 "or none"),
            span, error);
    if (syntax.kind == PROP_SYNTAX_IMAGE_HINT)
        TRY(images_check_value(prop, syntax.image_hint, value, span, error));
    if (syntax.kind == PROP_SYNTAX_ROLE)
        TRY(roles_check(value, error));
    const struct types_ty *widget = nullptr;
    TRY(roles_widget_value(prop, value, ty, &widget, error));
    enum prop_ty want = valued_prop_ty(prop);
    if (prop == GENERATED_PROP_ID_POPOVER && widget->kind == TYPES_TY_OPTION
        && (widget->option->kind == TYPES_TY_STRING || widget->option->kind == TYPES_TY_ENUM
            || widget->option->kind == TYPES_TY_UNKNOWN))
        return true;
    if (syntax.kind == PROP_SYNTAX_TARGET && value->kind == EXPR_STR
        && !prop_value_target_literal(value->str.text))
        return error_err(
            TEXT("lower-attr-value"),
            format("`target` accepts {}; given \"{}\"", vocab_accepts(prop).value, value->str.text), span,
            error);
    if (syntax.kind == PROP_SYNTAX_STATUS_BAR_STYLE && value->kind == EXPR_STR
        && !slice_in(value->str.text, "light-content", "dark-content", "auto"))
        return error_err(TEXT("lower-attr-value"),
                         TEXT("`status-bar-style` takes \"light-content\" (light text, for a dark surface), "
                              "\"dark-content\" or \"auto\""),
                         span, error);
    // @ref LLP 1075.003 §9.11 — a sheet's resting heights: UIKit's two named
    // detents, CSS's `fit-content`, a positive point height, or a percentage
    // of the sheet's maximum (§9.13).
    if (syntax.kind == PROP_SYNTAX_DETENT && value->kind == EXPR_STR) {
        struct detents_error detent_error;
        if (!detents_validate(value->str.text, &detent_error)) {
            switch (detent_error.kind) {
            case DETENTS_ERROR_WORD:
                return error_err(TEXT("lower-attr-value"),
                                 format("`navigationDetent` accepts {}; given \"{}\"",
                                        vocab_accepts(prop).value, detent_error.word),
                                 span, error);
            case DETENTS_ERROR_FIT:
                return error_err(TEXT("lower-attr-value"),
                                 format("`navigationDetent` accepts {}: a content height can pass any other "
                                        "detent, and UIKit's go "
                                        "from shortest to tallest; given \"{}\"",
                                        vocab_accepts(prop).value, value->str.text),
                                 span, error);
            case DETENTS_ERROR_ORDER:
                return error_err(TEXT("lower-attr-value"),
                                 format("`navigationDetent`'s heights go from shortest to tallest on every "
                                        "screen, as UIKit takes "
                                        "them; a point height and a share of the screen (`medium`, half, or "
                                        "a percentage) cross on "
                                        "some screen, so use one kind, each taller than the one before, with "
                                        "`large` last; given "
                                        "\"{}\" in \"{}\"",
                                        detent_error.order, value->str.text),
                                 span, error);
            }
            UNREACHABLE("detents_validate kinds");
        }
    }
    // @ref LLP 1045 D11 — HTML's `dir` words, one per source line; a literal,
    // which never sends new words, says one for every line. The literal's
    // place is the error's: through a component's prop, the caller's.
    if (syntax.kind == PROP_SYNTAX_PARAGRAPH_DIRS) {
        struct slice_option text = values_constant_text(value);
        if (text.some) {
            struct syntax_span value_span = expr_span(value);
            struct slice_list words = slice_split_ascii_whitespace(text.value);
            EACH (word, words) {
                if (!slice_in(*word, "ltr", "rtl", "auto"))
                    return error_err(
                        TEXT("lower-attr-value"),
                        format("`paragraphDirs` accepts {}; given \"{}\"", vocab_accepts(prop).value, *word),
                        value_span, error);
            }
            if (words.count > 1)
                return error_err(TEXT("lower-paragraph-dirs-literal"),
                                 format("a literal `paragraphDirs` says one word, which every line takes: it "
                                        "never sends new words, "
                                        "so a list written here drifts from its lines with the first edit; "
                                        "bind a list the app "
                                        "derives from the value, `paragraphDirs=dirs`, one word per source "
                                        "line; given \"{}\"",
                                        text.value),
                                 value_span, error);
        }
    }
    // @ref LLP 1116.004 D1.2, LLP 1116.006 D2 — a stack's split on a wide window: off, or the list column's
    // width; or, on a box in the root route, the detail pane's placeholder.
    if (syntax.kind == PROP_SYNTAX_SPLIT_WIDTH && value->kind == EXPR_STR
        && slice_is(value->str.text, "split"))
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("`navigationSplit=\"split\"` needs the keyed pane of a root route in a `stack` loop under a "
                 "navigation `main` with `navigationBack`. Declare `split` on the parent route to use a "
                 "different view structure."),
            span, error);
    if (syntax.kind == PROP_SYNTAX_SPLIT_WIDTH && value->kind == EXPR_STR
        && !slice_in(value->str.text, "none", "collapsed", "placeholder")) {
        double width = 0;
        if (!(slice_f64(value->str.text, &width) && isfinite(width) && width > 0))
            return error_err(
                TEXT("lower-attr-value"),
                TEXT("`navigationSplit` takes \"none\" (the stack pushes on a wide window too) or the list "
                     "column's width, a positive number, on the root route; \"collapsed\" on a pane of a "
                     "split route, to hide its column; or \"placeholder\" on a box in it, which the detail "
                     "pane shows while nothing is selected"),
                span, error);
    }
    // A prop that takes one of a few words, and what its refusal says.
    if (syntax.kind == PROP_SYNTAX_WORDS && value->kind == EXPR_STR
        && !slice_list_has(syntax.words.first, value->str.text))
        return error_err(TEXT("lower-attr-value"), syntax.words.second, span, error);
    if (prop == GENERATED_PROP_ID_TRANSFER_EFFECT && syntax.kind == PROP_SYNTAX_WORDS) {
        struct slice_syntax_span_pair_list words = {};
        values_string_leaves(value, &words);
        EACH (word, words) {
            if (!slice_list_has(syntax.words.first, word->first))
                return error_err(TEXT("lower-attr-value"), syntax.words.second, word->second, error);
        }
    }
    // @ref LLP 1053.000 D4 — a material is a name in the schema's table, or
    // `none`, no material; each string a computed value can take is one.
    if (syntax.kind == PROP_SYNTAX_MATERIAL) {
        struct slice_syntax_span_pair_list leaves = {};
        values_string_leaves(value, &leaves);
        EACH (leaf, leaves) {
            if (!slice_is(leaf->first, "none") && !generated_material(leaf->first).some)
                return error_err(TEXT("lower-attr-value"),
                                 format("`backgroundMaterial=\"{}\"` is not a material; materials: {}, or "
                                        "`none` for no material",
                                        leaf->first, slice_join(MATERIALS, TEXT(", "))),
                                 value->kind == EXPR_STR ? span : leaf->second, error);
        }
    }
    if (prop == GENERATED_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT) {
        struct slice_syntax_span_pair_list leaves = {};
        values_string_leaves(value, &leaves);
        EACH (leaf, leaves) {
            if (!activation_point_parse(leaf->first).some)
                return error_err(TEXT("lower-attr-value"),
                                 format("`{}=\"{}\"` is not a point. Write a distance from the left edge and "
                                        "one from the top edge, "
                                        "such as \"80% 50%\".",
                                        name, leaf->first),
                                 value->kind == EXPR_STR ? span : leaf->second, error);
        }
    }
    if (prop == GENERATED_PROP_ID_IMAGE_SOURCE)
        TRY(symbols_check(cx, value, span, error));
    if (syntax.kind == PROP_SYNTAX_INTEGER) {
        struct f64_option number = values_numeric_literal(value);
        if (number.some && !values_whole_i64(number.value))
            return error_err(
                TEXT("lower-attr-value"),
                format("`{}` takes a whole number in the signed 64-bit range; given {}", name, number.value),
                span, error);
    }
    // ARIA's word-valued states (`aria-pressed`'s `mixed`), or a bool.
    if (syntax.kind == PROP_SYNTAX_ARIA_WORDS) {
        struct slice attr = syntax.aria_words.first;
        struct slice_list words = syntax.aria_words.second;
        bool takes_bool = prop_value_aria_takes_bool(words);
        if (value->kind == EXPR_STR && !slice_list_has(words, value->str.text)) {
            struct builder rest = {};
            for (uint32_t i = 0; i + 1 < words.count; i++) {
                if (i)
                    put(&rest, TEXT(", "));
                put_format(&rest, "\"{}\"", words.at[i]);
            }
            return error_err(TEXT("lower-attr-value"),
                             format("`{}` takes {}{} or \"{}\"", attr, takes_bool ? "a bool or " : "",
                                    built(&rest), words.at[words.count - 1]),
                             span, error);
        }
        if (takes_bool && widget->kind == TYPES_TY_BOOL)
            return true;
    }
    if (prop_value_bool_words(prop).some && widget->kind == TYPES_TY_BOOL)
        return true;
    bool ok = widget->kind == TYPES_TY_UNKNOWN
              || (want == PROP_TY_STR && (widget->kind == TYPES_TY_STRING || widget->kind == TYPES_TY_ENUM))
              || (want == PROP_TY_BOOL && widget->kind == TYPES_TY_BOOL)
              || ((want == PROP_TY_INT || want == PROP_TY_FLOAT) && widget->kind == TYPES_TY_NUMBER)
              || ((prop == GENERATED_PROP_ID_TEXT || prop == GENERATED_PROP_ID_NAVIGATION_KEY)
                  && widget->kind == TYPES_TY_NUMBER);
    if (!ok && prop == GENERATED_PROP_ID_DATETIME)
        return error_err(TEXT("lower-time-instant"), INSTANT_REFUSAL, span, error);
    if (!ok) {
        const char *takes = want == PROP_TY_STR    ? "a string"
                            : want == PROP_TY_BOOL ? "a bool"
                            : want == PROP_TY_INT  ? "a whole number"
                                                   : "a number";
        const char *hint = "";
        if (want == PROP_TY_STR && widget->kind == TYPES_TY_ID)
            hint = ". Use `formatId(...)` to display the ID";
        else if (want == PROP_TY_STR && (widget->kind == TYPES_TY_NUMBER || widget->kind == TYPES_TY_BOOL))
            hint = ": interpolate it in a template, `${…}`, or write `x.toString()`";
        return error_err(
            TEXT("lower-attr-type"),
            format("`{}` takes {}; this expression is `{}`{}", name, takes, types_ty_text(widget), hint),
            span, error);
    }
    return true;
}
