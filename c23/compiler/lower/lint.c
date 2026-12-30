// contract/lower/src/lint.rs
#include "lower.h"

#define VERTICAL TEXT("; leave it out: a list's rows stand below each other")
static const struct slice ARIA_1[] = {
    TEXT("aria-actions"),
    TEXT("aria-activedescendant"),
    TEXT("aria-atomic"),
    TEXT("aria-autocomplete"),
    TEXT("aria-braillelabel"),
    TEXT("aria-brailleroledescription"),
    TEXT("aria-busy"),
    TEXT("aria-checked"),
    TEXT("aria-colcount"),
    TEXT("aria-colindex"),
    TEXT("aria-colindextext"),
    TEXT("aria-colspan"),
    TEXT("aria-controls"),
    TEXT("aria-current"),
    TEXT("aria-describedby"),
    TEXT("aria-description"),
    TEXT("aria-details"),
    TEXT("aria-disabled"),
    TEXT("aria-dropeffect"),
    TEXT("aria-errormessage"),
    TEXT("aria-expanded"),
    TEXT("aria-flowto"),
    TEXT("aria-grabbed"),
    TEXT("aria-haspopup"),
    TEXT("aria-hidden"),
    TEXT("aria-invalid"),
    TEXT("aria-keyshortcuts"),
    TEXT("aria-label"),
    TEXT("aria-labelledby"),
    TEXT("aria-level"),
    TEXT("aria-live"),
    TEXT("aria-modal"),
    TEXT("aria-multiline"),
    TEXT("aria-multiselectable"),
    TEXT("aria-orientation"),
    TEXT("aria-owns"),
    TEXT("aria-placeholder"),
    TEXT("aria-posinset"),
    TEXT("aria-pressed"),
    TEXT("aria-readonly"),
    TEXT("aria-relevant"),
    TEXT("aria-required"),
    TEXT("aria-roledescription"),
    TEXT("aria-rowcount"),
    TEXT("aria-rowindex"),
    TEXT("aria-rowindextext"),
    TEXT("aria-rowspan"),
    TEXT("aria-selected"),
    TEXT("aria-setsize"),
    TEXT("aria-sort"),
    TEXT("aria-valuemax"),
    TEXT("aria-valuemin"),
    TEXT("aria-valuenow"),
    TEXT("aria-valuetext"),
};
const struct slice_list ARIA = {(void *)ARIA_1, 54, 0};

static struct slice_list lint_physical_edges(struct slice logical);

// lint.rs:10-21
struct lower_error lint_unknown_tag(struct slice tag, struct syntax_span span) {
    struct slice hint = TEXT("");
    struct slice_option spelled = tags_html_tag(tag);
    if (!spelled.some)
        spelled = svg_refused_tag(tag);
    if (spelled.some) {
        hint = format("; {}", spelled.value);
    } else {
        struct slice_option similar = spelling_similar_tag(tag);
        if (similar.some)
            hint = format("; did you mean `{}`?", similar.value);
    }
    return (struct lower_error){TEXT("lower-unknown-tag"), format("unknown tag `{}`{}", tag, hint), span};
}

static struct slice_option lint_some(struct slice text) {
    return (struct slice_option){true, text};
}

// lint.rs:27-33
struct slice_option lint_fragmentation(struct slice name) {
    if (slice_is(name, "column-span"))
        return lint_some(
            TEXT("is CSS Multi-column Layout's spanning element, which exact3 does not implement (only "
                 "`column-span: none` exists); end the column flow and put the spanning content after it"));
    if (slice_in(name, "page-break-before", "page-break-after", "page-break-inside"))
        return lint_some(
            TEXT("controls where content breaks across printed pages, and exact3 does not print; in a "
                 "multi-column flow `break-before`, `break-after` and `break-inside` take `column`, "
                 "`avoid-column` and `avoid`"));
    return (struct slice_option){};
}

// The side of a physical edge named in a logical property's hint.
static struct slice lint_side(struct slice base, const char *side) {
    return format("`{}-{}`", base, side);
}

// lint.rs:96-115
struct slice_option lint_logical(struct slice name) {
    if (slice_in(name, "inset-inline", "inset-block"))
        return lint_some(format("`{}-start` and `{}-end`", name, name));
    struct slice base = {};
    struct slice rest;
    if (slice_strip_prefix(name, TEXT("padding"), &rest))
        base = TEXT("padding");
    else if (slice_strip_prefix(name, TEXT("margin"), &rest))
        base = TEXT("margin");
    else
        return (struct slice_option){};
    if (slice_is(rest, "-y"))
        return lint_some(
            format("`{}-block` (or {} and {})", base, lint_side(base, "top"), lint_side(base, "bottom")));
    if (slice_is(rest, "-x"))
        return lint_some(
            format("`{}-inline` (or {} and {})", base, lint_side(base, "left"), lint_side(base, "right")));
    if (slice_is(rest, "-block-start"))
        return lint_some(lint_side(base, "top"));
    if (slice_is(rest, "-block-end"))
        return lint_some(lint_side(base, "bottom"));
    return (struct slice_option){};
}

static const struct slice EDGES_INSET_BLOCK_START[] = {TEXT("top"), TEXT("inset")};
static const struct slice EDGES_INSET_BLOCK_END[] = {TEXT("bottom"), TEXT("inset")};
static const struct slice EDGES_INSET_INLINE[] = {TEXT("left"), TEXT("right"), TEXT("inset")};
static const struct slice EDGES_PADDING_INLINE[] = {TEXT("padding"), TEXT("padding-left"),
                                                    TEXT("padding-right")};
static const struct slice EDGES_MARGIN_INLINE[] = {TEXT("margin"), TEXT("margin-left"), TEXT("margin-right")};
static const struct slice EDGES_PADDING_BLOCK[] = {TEXT("padding"), TEXT("padding-top"),
                                                   TEXT("padding-bottom")};
static const struct slice EDGES_MARGIN_BLOCK[] = {TEXT("margin"), TEXT("margin-top"), TEXT("margin-bottom")};

// lint.rs:117-132
static struct slice_list lint_physical_edges(struct slice logical) {
    if (slice_is(logical, "inset-block-start"))
        return LIST_AT(struct slice_list, EDGES_INSET_BLOCK_START);
    if (slice_is(logical, "inset-block-end"))
        return LIST_AT(struct slice_list, EDGES_INSET_BLOCK_END);
    if (slice_in(logical, "inset-inline-start", "inset-inline-end"))
        return LIST_AT(struct slice_list, EDGES_INSET_INLINE);
    if (slice_in(logical, "padding-inline", "padding-inline-start", "padding-inline-end"))
        return LIST_AT(struct slice_list, EDGES_PADDING_INLINE);
    if (slice_in(logical, "margin-inline", "margin-inline-start", "margin-inline-end"))
        return LIST_AT(struct slice_list, EDGES_MARGIN_INLINE);
    if (slice_is(logical, "padding-block"))
        return LIST_AT(struct slice_list, EDGES_PADDING_BLOCK);
    if (slice_is(logical, "margin-block"))
        return LIST_AT(struct slice_list, EDGES_MARGIN_BLOCK);
    return (struct slice_list){};
}

// lint.rs:135-156
struct lower_error_option lint_inset_conflict(struct ast_attr_list attrs) {
    EACH (logical, attrs) {
        if (!logical->written)
            continue;
        struct slice_list physical = lint_physical_edges(logical->name);
        if (!physical.count)
            continue;
        const struct ast_attr *found = nullptr;
        EACH (a, attrs)
            if (a->written && slice_list_has(physical, a->name)) {
                found = a;
                break;
            }
        if (found) {
            struct lower_error error = {
                TEXT("lower-attr-value"),
                format("`{}` and `{}` can set the same edge. Contract cannot order these declarations. Use "
                       "logical "
                       "properties on that axis, or physical edges.",
                       logical->name, found->name),
                logical->span,
            };
            return (struct lower_error_option){true, error};
        }
    }
    return (struct lower_error_option){};
}

// lint.rs:159-171
struct slice_option lint_react_native(struct slice name) {
    if (slice_is(name, "paddingHorizontal"))
        return lint_some(TEXT("; `paddingHorizontal` is `padding-left` and `padding-right` here, or "
                              "`padding=\"<vertical> <horizontal>\"`"));
    if (slice_is(name, "paddingVertical"))
        return lint_some(TEXT("; `paddingVertical` is `padding-top` and `padding-bottom` here, or "
                              "`padding=\"<vertical> <horizontal>\"`"));
    if (slice_is(name, "marginHorizontal"))
        return lint_some(TEXT("; `marginHorizontal` is `margin-left` and `margin-right` here, or "
                              "`margin=\"<vertical> <horizontal>\"`"));
    if (slice_is(name, "marginVertical"))
        return lint_some(TEXT("; `marginVertical` is `margin-top` and `margin-bottom` here, or "
                              "`margin=\"<vertical> <horizontal>\"`"));
    if (slice_in(name, "shadowColor", "shadowOpacity", "shadowRadius", "shadowOffset", "elevation"))
        return lint_some(
            TEXT("; shadow is one `box-shadow=\"<x>px <y>px <2 × shadowRadius>px <shadowColor at "
                 "shadowOpacity>\"` here"));
    if (slice_is(name, "selectable"))
        return lint_some(TEXT("; selectable text is `user-select=\"text\"` here"));
    return (struct slice_option){};
}

// A number token begins with a digit (`.5` is not one).
static bool lint_number_text(struct slice text) {
    if (!text.length || !is_ascii_digit((unsigned char)text.at[0]))
        return false;
    for (uint32_t i = 0; i < text.length; i++) {
        uint32_t c = (unsigned char)text.at[i];
        if (!is_ascii_digit(c) && c != '.')
            return false;
    }
    double number;
    return slice_f64(text, &number);
}

// lint.rs:185-247
struct slice lint_style_hint(const struct expr *value) {
    struct slice shared =
        TEXT("a look nodes share is a `style Name` block in the file, named with `class=Name`");
    if (value->kind != EXPR_STR)
        return format(
            "; a node's look is its attributes (`padding=8 color=\"-exact-secondary-label\"`), and {}",
            shared);
    struct slice text = value->str.text;
    // Each declaration: its name, and its value as a string literal's text or a bare number.
    LIST(decls_list, struct slice_slice_pair);
    struct decls_list decls = {};
    EACH (d, lint_declarations(text)) {
        struct slice before, after;
        if (!slice_split_once(*d, TEXT(":"), &before, &after))
            continue;
        struct slice name = slice_trim(before);
        if (!lint_attribute_name(name))
            continue;
        // The value's runs of whitespace as one space, and a `!important` dropped.
        struct slice css = slice_join(slice_split_whitespace(after), TEXT(" "));
        struct slice rest;
        if (slice_strip_suffix(css, TEXT("important"), &rest)) {
            rest = slice_trim_end(rest);
            if (slice_ends(rest, TEXT("!")))
                css = slice_trim_end(slice_to(rest, rest.length - 1));
        }
        struct attr_target_option target = tags_attr(name);
        uint16_t columns = 0;
        bool string_shorthand = target.some && target.value.kind == ATTR_TARGET_SHORTHAND
                                && !slice_in(name, "column-count", "column-rule-width")
                                && (!slice_is(name, "columns") || (slice_u16(css, &columns) && columns > 0));
        if (!string_shorthand && lint_number_text(css)) {
            struct slice_slice_pair pair = {name, css};
            PUSH(&decls, pair);
            continue;
        }
        // A string literal of the value: every other control character, a quote and a backslash escaped.
        struct builder escaped = {};
        for (uint32_t i = 0; i < css.length;) {
            uint32_t c = next_code_point(css, &i);
            if (c == '\\' || c == '"') {
                put_byte(&escaped, '\\');
                put_code_point(&escaped, c);
            } else if (is_control(c)) {
                put_format(&escaped, "\\u{{{:x}}}", c);
            } else {
                put_code_point(&escaped, c);
            }
        }
        struct slice_slice_pair pair = {name, format("\"{}\"", built(&escaped))};
        PUSH(&decls, pair);
    }
    bool distinct = true;
    for (uint32_t i = 0; i < decls.count; i++)
        for (uint32_t j = i + 1; j < decls.count; j++)
            distinct = distinct && !lint_overlap(decls.at[i].first, decls.at[j].first);
    struct slice word = slice_trim(text);
    if (decls.count && distinct) {
        struct slice_list attrs = {};
        EACH (d, decls)
            PUSH(&attrs, format("{}={}", d->first, d->second));
        return format("; write the declarations as attributes, `{}`: a node's look is its attributes, and {}",
                      slice_join(attrs, TEXT(" ")), shared);
    }
    if (!slice_contains(text, TEXT(":")) && lint_attribute_name(word) && !names_is_reserved(word))
        return format("; write `class={}`: {}, and a node's own look is its attributes", word, shared);
    return format("; {}, and a node's own look is its attributes", shared);
}

// Whether `long` extends `short` at a hyphen (`flex` and `flex-grow`).
static bool lint_prefix(struct slice short_, struct slice long_) {
    return long_.length > short_.length && slice_starts(long_, short_) && long_.at[short_.length] == '-';
}

// Whether `long` is a longhand that the family `short` covers beside it.
static bool lint_family(struct slice short_, struct slice long_) {
    if (slice_is(short_, "font"))
        return slice_is(long_, "line-height");
    if (slice_is(short_, "inset"))
        return slice_in(long_, "top", "right", "bottom", "left");
    if (slice_is(short_, "gap"))
        return slice_in(long_, "row-gap", "column-gap");
    if (slice_is(short_, "columns"))
        return slice_in(long_, "column-width", "column-count");
    if (slice_is(short_, "flex-flow"))
        return slice_in(long_, "flex-direction", "flex-wrap");
    if (slice_is(short_, "place-items"))
        return slice_in(long_, "align-items", "justify-items");
    if (slice_is(short_, "place-content"))
        return slice_in(long_, "align-content", "justify-content");
    if (slice_is(short_, "place-self"))
        return slice_in(long_, "align-self", "justify-self");
    if (slice_is(short_, "grid-area"))
        return slice_starts(long_, TEXT("grid-row")) || slice_starts(long_, TEXT("grid-column"));
    if (slice_is(short_, "border-radius"))
        return slice_starts(long_, TEXT("border-")) && slice_ends(long_, TEXT("-radius"));
    return false;
}

// The style rows that a name's attribute sets.
static struct generated_style_id_list lint_rows(struct slice name) {
    static const enum generated_style_id FLEX[] = {
        GENERATED_STYLE_ID_FLEX_GROW,
        GENERATED_STYLE_ID_FLEX_SHRINK,
        GENERATED_STYLE_ID_FLEX_BASIS,
    };
    struct attr_target_option target = tags_attr(name);
    if (!target.some)
        return (struct generated_style_id_list){};
    switch (target.value.kind) {
    case ATTR_TARGET_STYLES:
        return target.value.styles;
    case ATTR_TARGET_SHORTHAND:
        return shorthands_rows(name);
    case ATTR_TARGET_FLEX:
        return LIST_AT(struct generated_style_id_list, FLEX);
    default:
        return (struct generated_style_id_list){};
    }
}

static bool lint_row_in(struct generated_style_id_list rows, enum generated_style_id id) {
    EACH (row, rows)
        if (*row == id)
            return true;
    return false;
}

// lint.rs:255-294
bool lint_overlap(struct slice a, struct slice b) {
    if (slice_equal(a, b) || lint_prefix(a, b) || lint_prefix(b, a) || lint_family(a, b) || lint_family(b, a)
        || slice_list_has(lint_physical_edges(a), b) || slice_list_has(lint_physical_edges(b), a))
        return true;
    // Animation longhands set independent components of their shared row.
    bool animation_parts = slice_list_has(LONGHANDS, a) && slice_list_has(LONGHANDS, b);
    struct generated_style_id_list rows_b = lint_rows(b);
    EACH (row, lint_rows(a))
        if (lint_row_in(rows_b, *row) && (*row != GENERATED_STYLE_ID_ANIMATION || !animation_parts))
            return true;
    return false;
}

// lint.rs:298-323
struct slice_list lint_declarations(struct slice text) {
    struct slice_list out = {};
    uint32_t from = 0, depth = 0, quote = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (quote) {
            if (c == quote)
                quote = 0;
            else if (c == '\\')
                next_code_point(text, &i);
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '(') {
            depth++;
        } else if (c == ')') {
            if (depth)
                depth--;
        } else if (c == ';' && depth == 0) {
            PUSH(&out, slice_range(text, from, at));
            from = i;
        }
    }
    PUSH(&out, slice_range(text, from, text.length));
    struct slice_list result = {};
    EACH (d, out) {
        struct slice trimmed = slice_trim(*d);
        if (trimmed.length)
            PUSH(&result, trimmed);
    }
    return result;
}

// lint.rs:329-346
bool lint_attribute_name(struct slice name) {
    // One leading hyphen is allowed.
    struct slice body = slice_starts(name, TEXT("-")) ? slice_from(name, 1) : name;
    if (!body.length || !(is_ascii_letter((unsigned char)body.at[0]) || body.at[0] == '_'))
        return false;
    for (uint32_t i = 1; i < body.length; i++) {
        uint32_t c = (unsigned char)body.at[i];
        bool hyphen_before_letter =
            c == '-' && i + 1 < body.length && is_ascii_letter((unsigned char)body.at[i + 1]);
        if (!hyphen_before_letter && !is_ascii_alphanumeric(c) && c != '_')
            return false;
    }
    return true;
}

// lint.rs:348-359
struct slice lint_active_migration_hint(struct slice name, struct slice target) {
    struct slice property = target;
    while (slice_starts(property, TEXT(":active ")))
        property = slice_from(property, (uint32_t)(sizeof ":active " - 1));
    struct slice migration = TEXT("");
    if (slice_in(name, "-exact-press-background-color", "-exact-press-color", "-exact-press-scale"))
        migration = TEXT("; `contract migrate <file.contract>` moves this attribute");
    return format("; write `{}` in a `:active` block{}", property, migration);
}

// lint.rs:361-363
struct lower_error lint_unknown_attr(struct slice tag, const struct ast_attr *a) {
    return lint_attr_refusal(tag, a, tags_renamed(a->name));
}

// lint.rs:366-380
struct slice_option lint_list_hint(const struct ast_attr *a) {
    const struct expr *value = &a->value;
    if (slice_is(a->name, "estimatedItemHeight"))
        return lint_some(TEXT("; write `estimated-item-height`"));
    if (slice_is(a->name, "estimatedItemWidth"))
        return lint_some(TEXT(
            "; write `estimated-item-width`, which goes with `display=\"flex\" flex-direction=\"row\"`"));
    if (slice_is(a->name, "initialItemCount"))
        return lint_some(TEXT("; write `initial-item-count`"));
    if (slice_is(a->name, "orientation") && value->kind == EXPR_STR && slice_is(value->str.text, "vertical"))
        return lint_some(VERTICAL);
    if (slice_is(a->name, "horizontal") && value->kind == EXPR_BOOL && !value->bool_.value)
        return lint_some(VERTICAL);
    if (slice_in(a->name, "orientation", "horizontal"))
        return lint_some(
            TEXT("; a list whose rows stand side by side has `display=\"flex\" flex-direction=\"row\"`"));
    return (struct slice_option){};
}
