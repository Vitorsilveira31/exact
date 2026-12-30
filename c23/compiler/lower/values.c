// contract/lower/src/values.rs
#include "lower.h"

// values.rs:26-33
struct slice values_literal_text(const struct expr *e) {
    switch (e->kind) {
    case EXPR_NUMBER:
        return format("{}", e->number.value);
    case EXPR_STR:
        return format("\"{}\"", e->str.text);
    case EXPR_BOOL:
        return format("{}", e->bool_.value);
    default:
        return TEXT("…");
    }
}

// values.rs:36-48
struct slice_option values_constant_text(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return (struct slice_option){true, e->str.text};
    case EXPR_TEMPLATE: {
        struct builder b = {};
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                put(&b, part->text);
            else if (part->expr.kind == EXPR_STR)
                put(&b, part->expr.str.text);
            else
                return (struct slice_option){};
        }
        return (struct slice_option){true, built(&b)};
    }
    default:
        return (struct slice_option){};
    }
}

// values.rs:51-56
struct expr_option values_split_width(const struct expr *e) {
    if (e->kind != EXPR_NUMBER)
        return (struct expr_option){};
    return (struct expr_option){
        true, (struct expr){EXPR_STR, .str = {format("{}", e->number.value), e->number.span}}};
}

// values.rs:61-118
bool values_glass_group(const struct expr *e, struct expr *out, struct lower_error *error) {
    switch (e->kind) {
    case EXPR_STR:
        if (slice_is(e->str.text, "auto")) {
            *out = (struct expr){EXPR_NUMBER, .number = {-1.0, e->str.span}};
            return true;
        }
        return error_err(
            TEXT("lower-attr-value"),
            format("`glassGroup` takes a spacing in points or `\"auto\"`; given `\"{}\"`", e->str.text),
            e->str.span, error);
    case EXPR_TERNARY: {
        struct expr yes, no;
        if (!values_glass_group(e->ternary.yes, &yes, error))
            return false;
        if (!values_glass_group(e->ternary.no, &no, error))
            return false;
        *out = (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(e->ternary.condition)), BOX(yes),
                                                       BOX(no), e->ternary.span}};
        return true;
    }
    case EXPR_MATCH: {
        struct expr some, none;
        if (!values_glass_group(e->match.some, &some, error))
            return false;
        if (!values_glass_group(e->match.none, &none, error))
            return false;
        *out = (struct expr){EXPR_MATCH, .match = {BOX(expr_clone(e->match.subject)), e->match.var, BOX(some),
                                                   BOX(none), e->match.span}};
        return true;
    }
    // A shared derive's `let`: its value rewritten only when it is a
    // spacing as written (a condition it binds is not), its body always.
    case EXPR_LET: {
        struct expr value, body;
        if (lower_values_spacing_tree(e->let.value)) {
            if (!values_glass_group(e->let.value, &value, error))
                return false;
        } else {
            value = expr_clone(e->let.value);
        }
        if (!values_glass_group(e->let.body, &body, error))
            return false;
        *out = (struct expr){EXPR_LET, .let = {e->let.name, BOX(value), BOX(body), e->let.span}};
        return true;
    }
    default: {
        struct f64_option spacing = expr_numeric_literal(e);
        if (spacing.some && !(spacing.value >= 0.0 && spacing.value <= 10000.0))
            return error_err(
                TEXT("lower-attr-value"),
                format("`glassGroup` takes a spacing from 0 to 10000 points, or `\"auto\"`; given {}",
                       spacing.value),
                expr_span(e), error);
        *out = expr_clone(e);
        return true;
    }
    }
}

// values.rs:121-129
bool lower_values_spacing_tree(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return slice_is(e->str.text, "auto");
    case EXPR_TERNARY:
        return lower_values_spacing_tree(e->ternary.yes) && lower_values_spacing_tree(e->ternary.no);
    case EXPR_MATCH:
        return lower_values_spacing_tree(e->match.some) && lower_values_spacing_tree(e->match.none);
    case EXPR_LET:
        return lower_values_spacing_tree(e->let.body);
    default:
        return expr_numeric_literal(e).some;
    }
}

// values.rs:130-132
struct f64_option values_numeric_literal(const struct expr *e) {
    return expr_numeric_literal(e);
}

// values.rs:133-135
bool values_whole_i64(double n) {
    return isfinite(n) && n - trunc(n) == 0.0 && n >= (double)INT64_MIN && n < -(double)INT64_MIN;
}

// values.rs:137-161
struct slice_option values_named(const struct style_value_error *e, const struct style_value *v) {
    if (v->kind != STYLE_VALUE_TEXT)
        return (struct slice_option){};
    struct slice t = v->text;
    struct slice why = {};
    switch (e->kind) {
    case STYLE_VALUE_ERROR_BAD_TEXT_STROKE:
        return (struct slice_option){true, e->bad_text_stroke.reason};
    case STYLE_VALUE_ERROR_BAD_BOX_SHADOW: {
        struct box_shadows out = {};
        if (box_shadows_check(t, &out, &why))
            return (struct slice_option){};
        return (struct slice_option){true, why};
    }
    case STYLE_VALUE_ERROR_BAD_TEXT_SHADOW: {
        struct text_shadow out = {};
        if (text_shadow_check(t, &out, &why))
            return (struct slice_option){};
        return (struct slice_option){true, why};
    }
    case STYLE_VALUE_ERROR_BAD_FONT_FEATURES: {
        struct font_features out = {};
        if (font_features_check(t, &out, &why))
            return (struct slice_option){};
        return (struct slice_option){true, why};
    }
    case STYLE_VALUE_ERROR_BAD_CORNER_SHAPE: {
        struct corner_shape out = {};
        if (corner_shape_check(t, &out, &why))
            return (struct slice_option){};
        return (struct slice_option){true, why};
    }
    case STYLE_VALUE_ERROR_BAD_COLOR:
        return color_refusal(t);
    case STYLE_VALUE_ERROR_BAD_MASK_IMAGE: {
        struct background_image out = {};
        if (background_image_check_mask(t, &out, &why))
            return (struct slice_option){};
        return (struct slice_option){true, why};
    }
    default:
        return (struct slice_option){};
    }
}

// values.rs:163-210
struct slice values_describe(const struct style_value_error *e) {
    switch (e->kind) {
    case STYLE_VALUE_ERROR_WRONG_KIND:
        return format("expected {}", e->wrong_kind.expected);
    case STYLE_VALUE_ERROR_BAD_ENV:
        return env_refusal_reason(e->bad_env.refusal);
    case STYLE_VALUE_ERROR_BAD_COMPARISON:
        return e->bad_comparison.reason;
    case STYLE_VALUE_ERROR_UNKNOWN_ENUM_VALUE: {
        if (e->unknown_enum_value.style == GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES)
            return TEXT(
                "expected `normal`, `none`, or a space-separated list taking at most one of each pair: "
                "`common-ligatures` or `no-common-ligatures`, `discretionary-ligatures` or "
                "`no-discretionary-ligatures`, `historical-ligatures` or `no-historical-ligatures`, "
                "`contextual` or `no-contextual`");
        struct slice_list names = vocab_authored_names(e->unknown_enum_value.style);
        struct slice_list quoted = {};
        EACH (name, names)
            PUSH(&quoted, format("\"{}\"", *name));
        return format("expected one of {}", slice_join(quoted, TEXT(", ")));
    }
    case STYLE_VALUE_ERROR_AUTO_NOT_ADMITTED:
        return TEXT("`auto` is not admitted here");
    case STYLE_VALUE_ERROR_OUT_OF_RANGE:
        return TEXT("out of the row's range");
    case STYLE_VALUE_ERROR_BAD_COLOR:
        return TEXT(
            "a color is a CSS colour: hex, `rgb()`, `hsl()`, `hwb()`, a named colour, `transparent`, "
            "or one in its own space: `color(display-p3 1 0 0)`, `oklch()`, `oklab()`, `lab()`, `lch()` "
            "— `light-dark(a, b)` of two, a role (`\"-exact-secondary-label\"`, `\"CanvasText\"`), or "
            "`-exact-platform-color(ios <name>Color, …, <fallback>)` written whole as a string literal");
    case STYLE_VALUE_ERROR_BAD_SHAPE_OUTSIDE:
        return TEXT(
            "expected none, circle(), ellipse(), inset() with one round radius, or polygon() with at most "
            "64 vertices; lengths are points/px or percentages");
    case STYLE_VALUE_ERROR_BAD_CLIP_PATH:
        return TEXT(
            "expected none, a CSS basic shape (inset, circle, ellipse, polygon), a local url(#id), or "
            "path() with valid SVG path data");
    case STYLE_VALUE_ERROR_BAD_ASPECT_RATIO:
        return TEXT("expected auto, a ratio (`16 / 9`, or a number), or both (`auto 4 / 3`); numbers are "
                    "nonnegative");
    case STYLE_VALUE_ERROR_BAD_BACKGROUND_IMAGE:
        return TEXT("expected none, or up to four of linear-gradient(…), radial-gradient(…) and "
                    "conic-gradient(…)");
    case STYLE_VALUE_ERROR_BAD_MASK_IMAGE:
        return TEXT("expected none, or one linear-gradient(…), radial-gradient(…) or conic-gradient(…)");
    case STYLE_VALUE_ERROR_BAD_TEXT_SHADOW:
        return TEXT("expected none, or one shadow: <offset-x> <offset-y> [<blur>] and an optional colour");
    case STYLE_VALUE_ERROR_BAD_FONT_VARIATIONS:
        return TEXT("expected normal, or up to eight axes as `\"wght\" 650, \"wdth\" 90`: a quoted "
                    "four-character tag and a number");
    case STYLE_VALUE_ERROR_BAD_FONT_FEATURES:
        return TEXT(
            "expected normal, or up to sixteen OpenType features as `\"cv05\", \"tnum\" 1, \"liga\" off`: "
            "a quoted four-character tag and an optional non-negative integer, `on` or `off` "
            "(CSS Fonts 4 §6.12)");
    case STYLE_VALUE_ERROR_BAD_CORNER_SHAPE:
        return TEXT("expected one to four of round, squircle, square, bevel, scoop, notch, "
                    "superellipse(<number>) or -exact-continuous");
    case STYLE_VALUE_ERROR_BAD_DRAG_TIMELINE:
        return TEXT("expected none, or a `--name` and an optional axis (`x` or `y`)");
    case STYLE_VALUE_ERROR_BAD_ANIMATION_TIMELINE:
        return TEXT(
            "expected auto, a `--name`, `scroll([nearest | root | self] [block | inline | x | y])` or "
            "`view([axis] [inset])`");
    case STYLE_VALUE_ERROR_BAD_ANIMATION_RANGE:
        return TEXT(
            "expected normal, or one or two ends, each normal, a length or percentage, or a range name "
            "(cover, contain, entry, exit, entry-crossing, exit-crossing) with an optional length or "
            "percentage (`0px 300px`, `entry 20% cover 50%`)");
    case STYLE_VALUE_ERROR_BAD_POSITION_TRY_FALLBACKS:
        return TEXT(
            "expected none, or comma-separated attempts, each one to three of flip-block, flip-inline and "
            "flip-start, applied in order; flip-x, flip-y and named rules are not implemented");
    case STYLE_VALUE_ERROR_BAD_TIMELINE_SCOPE:
        return TEXT("expected none, all, or `--name`s separated by commas");
    case STYLE_VALUE_ERROR_BAD_TIMELINE_NAME:
        return TEXT("expected none or one `--name`");
    case STYLE_VALUE_ERROR_BAD_VIEW_TIMELINE_INSET:
        return TEXT("expected one or two of auto and a length or percentage, the start then the end");
    case STYLE_VALUE_ERROR_BAD_TRANSITION:
        return TEXT("unsupported transition property or invalid timing components; exact3 supports transform "
                    "components, opacity, paint and SVG properties, and admitted numeric height transitions; "
                    "general layout interpolation is not implemented");
    case STYLE_VALUE_ERROR_BAD_PAINT:
        return TEXT(
            "SVG paint is `none`, `currentcolor`, or a colour (hex, `rgb()`, `hsl()`, `hwb()`, a named "
            "colour, `light-dark()`); paint servers (`url(#…)`) are refused");
    case STYLE_VALUE_ERROR_BAD_DASH_ARRAY:
        return TEXT("`stroke-dasharray` is `none` or non-negative numbers separated by spaces or commas");
    case STYLE_VALUE_ERROR_BAD_TRANSFORM:
        return TEXT(
            "`transform` is `none` or transform functions: matrix, translate, translateX/Y, scale, "
            "scaleX/Y, rotate (with SVG's optional centre), skew, skewX/Y; lengths in user units or px, "
            "angles in deg, rad, grad or turn");
    case STYLE_VALUE_ERROR_BAD_MARKER:
        return TEXT("a marker or a mask is `none` or `url(#id)`, naming a `marker` or a `mask`");
    case STYLE_VALUE_ERROR_BAD_FILTER:
        return TEXT(
            "`filter` is `none`, or `url(#id)` naming a `filter` and the filter functions (blur, "
            "brightness, contrast, drop-shadow, grayscale, hue-rotate, invert, opacity, saturate, sepia), "
            "in order");
    case STYLE_VALUE_ERROR_BAD_PAINT_ORDER:
        return TEXT("`paint-order` is `normal`, or `fill`, `stroke` and `markers` in the order they paint");
    case STYLE_VALUE_ERROR_BAD_TRANSFORM_ORIGIN:
        return TEXT("`transform-origin` is one or two of left, center, right, top, bottom, a length or a "
                    "percentage");
    case STYLE_VALUE_ERROR_BAD_ANIMATION:
        return TEXT(
            "not a CSS `animation` shorthand: `<name> <duration> [<easing>] [<delay>] [<count>|infinite] "
            "[<direction>] [<fill-mode>] [<play-state>]`");
    case STYLE_VALUE_ERROR_UNSUPPORTED:
        return TEXT("this row has no dynamic form");
    case STYLE_VALUE_ERROR_BAD_GRID_TRACKS:
        return TEXT(
            "expected at most 10,000 CSS grid tracks the kernel can lay out: px, rem, %, fr, auto, "
            "min-content, max-content, calc()/min()/max()/clamp() over px, rem and %, fit-content(px or %), "
            "minmax(), repeat() (including auto-fill/auto-fit), and named lines; a length token "
            "(`var(--name)`, or its name) with one value in every app mode is its value; env() is not a "
            "track");
    case STYLE_VALUE_ERROR_BAD_GRID_PLACEMENT:
        return TEXT("expected `auto`, a nonzero or named line through 10,000, or `span N` through 10,000, "
                    "optionally followed by `/` and a second line");
    case STYLE_VALUE_ERROR_BAD_TEXT_STROKE:
        return e->bad_text_stroke.reason;
    case STYLE_VALUE_ERROR_BAD_SYMBOL_PALETTE:
        return TEXT("expected none, or one to three colours");
    case STYLE_VALUE_ERROR_BAD_ROTATE_AXIS:
        return TEXT("expected an angle, and optionally an axis: `x`, `y`, `z` or three numbers");
    case STYLE_VALUE_ERROR_BAD_BOX_SHADOW:
        return TEXT(
            "expected none, or shadows separated by commas: `inset? <x> <y> [<blur> [<spread>]] <colour>`");
    case STYLE_VALUE_ERROR_BAD_BACKDROP_FILTER:
        return e->bad_backdrop_filter.reason;
    }
    UNREACHABLE("values_describe: every StyleValueError is listed");
}

// values.rs:213-216
static bool rows_are(struct generated_style_id_list rows, const enum generated_style_id *family, uint32_t n) {
    if (rows.count != n)
        return false;
    for (uint32_t i = 0; i < n; i++)
        if (rows.at[i] != family[i])
            return false;
    return true;
}

// values.rs:213-216
bool values_four_sided(struct generated_style_id_list rows) {
    for (size_t i = 0; i < sizeof SIDES_FAMILIES.at / sizeof SIDES_FAMILIES.at[0]; i++)
        if (rows_are(rows, SIDES_FAMILIES.at[i].at, 4))
            return true;
    for (size_t i = 0; i < sizeof PAIRS.at / sizeof PAIRS.at[0]; i++)
        if (rows_are(rows, PAIRS.at[i].at, 2))
            return true;
    return false;
}

// values.rs:222-230
bool values_scheme_colours(struct generated_style_id_list rows) {
    for (uint32_t i = 0; i < rows.count; i++) {
        enum style_codec codec = generated_style_id_codec(rows.at[i]);
        if (codec == STYLE_CODEC_COLOR_VALUE || codec == STYLE_CODEC_KEYWORD_COLOR
            || codec == STYLE_CODEC_PAINT)
            return true;
    }
    return false;
}

// values.rs:238-249
static bool reads_scheme(const struct expr *e) {
    switch (e->kind) {
    case EXPR_MEMBER:
        if (slice_is(e->member.field, "prefersColorScheme"))
            return true;
        return reads_scheme(e->member.base);
    case EXPR_UNARY:
        return reads_scheme(e->unary.operand);
    case EXPR_SOME:
        return reads_scheme(e->some.value);
    case EXPR_BINARY:
        return reads_scheme(e->binary.left) || reads_scheme(e->binary.right);
    case EXPR_TERNARY:
        return reads_scheme(e->ternary.condition) || reads_scheme(e->ternary.yes)
               || reads_scheme(e->ternary.no);
    case EXPR_CALL:
        EACH (arg, e->call.args)
            if (reads_scheme(arg))
                return true;
        return false;
    default:
        return false;
    }
}

// values.rs:237-279
bool values_scheme_colour(const struct ast_attr *a, struct generated_style_id_list rows,
                          struct lower_error *error) {
    const struct expr *value = style_syntax_style_input(&a->value);
    if (value->kind != EXPR_TERNARY)
        return true;
    const struct expr *cond = value->ternary.condition;
    const struct expr *yes = value->ternary.yes;
    const struct expr *no = value->ternary.no;
    if (!values_scheme_colours(rows) || !reads_scheme(cond))
        return true;
    struct slice pair = {};
    if (yes->kind == EXPR_STR && no->kind == EXPR_STR) {
        bool compares_light = cond->kind == EXPR_BINARY && cond->binary.op == BIN_OP_EQ
                              && cond->binary.right->kind == EXPR_STR
                              && slice_is(cond->binary.right->str.text, "light");
        bool compares_dark = cond->kind == EXPR_BINARY && cond->binary.op == BIN_OP_NE
                             && cond->binary.right->kind == EXPR_STR
                             && slice_is(cond->binary.right->str.text, "dark");
        struct slice dark = yes->str.text, light = no->str.text;
        if (compares_light || compares_dark) {
            dark = no->str.text;
            light = yes->str.text;
        }
        pair = format("`{}=\"light-dark({}, {})\"`", a->name, light, dark);
    } else {
        pair = format("`{}=\"light-dark(<light>, <dark>)\"`", a->name);
    }
    return error_err(
        TEXT("lower-scheme-color"),
        format("`{}` is chosen by `prefersColorScheme`, which costs a recommit on every appearance "
               "change and ignores the app's `setScheme`; write {}, which the host resolves",
               a->name, pair),
        value->ternary.span, error);
}

// values.rs:281-291
bool values_builds_platform_color(const struct expr *e) {
    bool written = false;
    switch (e->kind) {
    case EXPR_STR:
        written = slice_contains(e->str.text, TEXT("-exact-platform-color("));
        break;
    case EXPR_TEMPLATE:
        EACH (part, e->template.parts)
            if (part->kind == TEMPLATE_PART_TEXT
                && slice_contains(part->text, TEXT("-exact-platform-color("))) {
                written = true;
                break;
            }
        break;
    default:
        break;
    }
    if (written)
        return true;
    struct expr_ref_list operands = expr_operands(e);
    EACH (operand, operands)
        if (values_builds_platform_color(*operand))
            return true;
    return false;
}

// values.rs:299-367
static bool anchor_name_chars(struct slice s) {
    for (uint32_t i = 0; i < s.length;) {
        uint32_t c = next_code_point(s, &i);
        if (!(is_alphanumeric(c) || c == '-' || c == '_' || c >= 0x80))
            return false;
    }
    return true;
}

// values.rs:299-367
static bool has_popover(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_is(a->name, "popover"))
            return true;
    return false;
}

// values.rs:299-367
bool anchors_record(struct anchors *self, struct ast_attr_list attrs, struct slice_option platform,
                    bool has_box, struct lower_error *error) {
    EACH (a, attrs) {
        struct slice key = a->name;
        bool anchor_key = slice_in(key, "anchor-name", "position-anchor");
        if (slice_in(key, "position-anchor", "position-area", "position-try-fallbacks")
            && !has_popover(attrs))
            return error_err(
                TEXT("lower-css-position-area"),
                format("`{}` belongs on a `popover` only. Add `popover=\"auto\"` or remove `{}`.", key, key),
                a->span, error);
        if (!anchor_key)
            continue;
        if (platform.some && !slice_in(platform.value, "web", "ios", "macos", "linux", "android"))
            return error_err(
                TEXT("lower-attr-tag"),
                format("`{}` works on the web, iOS, macOS, Linux and Android, not on {}. Remove "
                       "`anchor-name` and `position-anchor` to anchor the popover to its button.",
                       key, platform.value),
                a->span, error);
        if (slice_is(key, "position-anchor") && platform.some && slice_is(platform.value, "android")) {
            EACH (other, attrs) {
                struct slice why = {};
                if (slice_is(other->name, "position-area") && other->value.kind != EXPR_STR)
                    why = TEXT("Beside `position-anchor`, Android takes one literal `position-area`. Write "
                               "the value "
                               "itself.");
                else if (slice_is(other->name, "role") && other->value.kind == EXPR_STR
                         && slice_is(other->value.str.text, "alertdialog"))
                    why = TEXT("Android shows a `role=\"alertdialog\"` popover as a system alert in the "
                               "middle of the "
                               "screen. Remove `position-anchor`.");
                else
                    continue;
                return error_err(TEXT("lower-attr-value"), why, other->span, error);
            }
        }
        if (!has_box)
            return error_err(TEXT("lower-attr-tag"), format("Put `{}` on an element with a box.", key),
                             a->span, error);
        if (!(a->value.kind == EXPR_STR && slice_starts(a->value.str.text, TEXT("--"))
              && a->value.str.text.length > 2 && anchor_name_chars(a->value.str.text)))
            return error_err(TEXT("lower-attr-value"),
                             format("Use one literal dashed name for `{}`, such as `--field`.", key), a->span,
                             error);
        struct slice name = a->value.str.text;
        if (slice_is(key, "anchor-name"))
            slice_set_add(&self->names, name);
        else
            PUSH(&self->references, {name, a->span});
    }
    return true;
}

// values.rs:369-376
bool anchors_check(const struct anchors *self, struct lower_error *error) {
    EACH (reference, self->references)
        if (!slice_set_has(self->names, reference->first))
            return error_err(
                TEXT("lower-attr-value"),
                format("`position-anchor=\"{}\"` has no matching box. Add `anchor-name=\"{}\"` to the "
                       "field or omit `position-anchor` to use the button.",
                       reference->first, reference->first),
                reference->second, error);
    return true;
}

// values.rs:380-397
bool values_refused_keyword(enum generated_style_id row, struct slice name, struct slice v,
                            struct syntax_span span, struct lower_error *error) {
    struct slice id = TEXT("lower-attr-value");
    struct slice why = TEXT("no presenter builds it");
    switch (row) {
    case GENERATED_STYLE_ID_USER_SELECT:
        id = TEXT("lower-css-user-select");
        why = TEXT("it keeps a selection from leaving its element, and the native presenters' text selection "
                   "ownership has no such bound");
        break;
    case GENERATED_STYLE_ID_WRAP_FLOW:
        why = TEXT("CSS Exclusions defines it, and exact3 v1 builds `both` (an exclusion) and `auto` (none)");
        break;
    case GENERATED_STYLE_ID_CONTENT_VISIBILITY:
        why = TEXT("it removes content from find-in-page and the accessibility tree");
        break;
    default:
        break;
    }
    return error_err(id,
                     format("`{}=\"{}\"` is not implemented: {}. Write one of {}", name, v, why,
                            slice_join(vocab_authored_names(row), TEXT(", "))),
                     span, error);
}

// values.rs:401-416
bool values_check_paragraph_dirs(struct slice tag, struct ast_attr_list attrs, struct lower_error *error) {
    const struct ast_attr *a = nullptr;
    EACH (attr, attrs)
        if (slice_is(attr->name, "paragraphDirs")) {
            a = attr;
            break;
        }
    if (!a)
        return true;
    bool markdown = false;
    EACH (attr, attrs)
        if (slice_is(attr->name, "markup") && attr->value.kind == EXPR_STR
            && slice_is(attr->value.str.text, "markdown"))
            markdown = true;
    if (slice_is(tag, "textarea") && markdown)
        return true;
    return error_err(
        TEXT("lower-paragraph-dirs-field"),
        TEXT("`paragraphDirs` belongs on a `textarea` with `markup=\"markdown\"`: its words are the base "
             "directions of the Markdown editor's lines. A whole text or field takes one with "
             "`direction`"),
        a->span, error);
}
