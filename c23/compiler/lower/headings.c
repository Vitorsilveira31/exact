// contract/lower/src/headings.rs
#include "lower.h"

struct heading_style {
    struct slice name;
    struct slice_option weight;
};

// The style of a heading level: its platform text style, and the weight that the first levels keep.
static struct heading_style heading_style_of(double level) {
    struct slice name = TEXT("title2");
    if (level == 1.0)
        name = TEXT("title1");
    else if (level == 3.0)
        name = TEXT("title3");
    else if (level >= 4.0)
        name = TEXT("headline");
    struct slice_option weight = {};
    if (slice_is(name, "title1") || slice_is(name, "title2"))
        weight = (struct slice_option){true, TEXT("-exact-heading-title-weight")};
    else if (slice_is(name, "title3"))
        weight = (struct slice_option){true, TEXT("-exact-heading-small-title-weight")};
    return (struct heading_style){name, weight};
}

// What a literal leaf of the level becomes: `2` for the presence test, else its size or weight.
enum heading_leaf {
    HEADING_LEAF_LEVEL,
    HEADING_LEAF_SIZE,
    HEADING_LEAF_WEIGHT,
};

static struct expr heading_leaf_expr(double level, enum heading_leaf kind, struct syntax_span span) {
    switch (kind) {
    case HEADING_LEAF_LEVEL:
        return (struct expr){EXPR_NUMBER, .number = {2, span}};
    case HEADING_LEAF_SIZE:
        return (struct expr){EXPR_STR, .str = {format("-exact-{}", heading_style_of(level).name), span}};
    case HEADING_LEAF_WEIGHT: {
        struct slice_option weight = heading_style_of(level).weight;
        if (weight.some)
            return (struct expr){EXPR_STR, .str = {weight.value, span}};
        return (struct expr){EXPR_NONE, .none = span};
    }
    }
    UNREACHABLE("heading leaf");
}

// The level's literal leaves, each mapped by `kind`, in the shape of `e`; false when one is computed.
static bool heading_leaves(const struct expr *e, enum heading_leaf kind, struct syntax_span span,
                           struct expr *out) {
    switch (e->kind) {
    case EXPR_NUMBER:
        *out = heading_leaf_expr(e->number.value, kind, span);
        return true;
    case EXPR_STR: {
        double n = 0;
        if (!slice_f64(slice_trim(e->str.text), &n))
            return false;
        *out = heading_leaf_expr(n, kind, span);
        return true;
    }
    case EXPR_TERNARY: {
        struct expr yes = {}, no = {};
        if (!heading_leaves(e->ternary.yes, kind, span, &yes)
            || !heading_leaves(e->ternary.no, kind, span, &no))
            return false;
        *out = (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(e->ternary.condition)), BOX(yes),
                                                       BOX(no), e->ternary.span}};
        return true;
    }
    default:
        return false;
    }
}

// The absence test of a font: `true` when the font is `none`, `false` when it is set, else the test
// itself, in the shape of the font's `?:`, `match` and `let`, with the constant branches folded.
static struct expr heading_font_absent(const struct expr *font) {
    struct syntax_span span = expr_span(font);
    switch (font->kind) {
    case EXPR_NONE:
        return (struct expr){EXPR_BOOL, .bool_ = {true, span}};
    case EXPR_TERNARY: {
        struct expr yes = heading_font_absent(font->ternary.yes);
        struct expr no = heading_font_absent(font->ternary.no);
        if (yes.kind == EXPR_BOOL && no.kind == EXPR_BOOL && yes.bool_.value == no.bool_.value)
            return (struct expr){EXPR_BOOL, .bool_ = {yes.bool_.value, span}};
        return (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(font->ternary.condition)), BOX(yes),
                                                       BOX(no), font->ternary.span}};
    }
    case EXPR_MATCH: {
        struct expr some = heading_font_absent(font->match.some);
        struct expr none = heading_font_absent(font->match.none);
        if (some.kind == EXPR_BOOL && none.kind == EXPR_BOOL && some.bool_.value == none.bool_.value)
            return (struct expr){EXPR_BOOL, .bool_ = {some.bool_.value, span}};
        return (struct expr){EXPR_MATCH, .match = {BOX(expr_clone(font->match.subject)), font->match.var,
                                                   BOX(some), BOX(none), font->match.span}};
    }
    case EXPR_LET: {
        struct expr body = heading_font_absent(font->let.body);
        if (body.kind == EXPR_BOOL)
            return body;
        return (struct expr){
            EXPR_LET, .let = {font->let.name, BOX(expr_clone(font->let.value)), BOX(body), font->let.span}};
    }
    default:
        return (struct expr){EXPR_BOOL, .bool_ = {false, span}};
    }
}

// headings.rs:11-151
bool lower_lowerer_heading_style(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs,
                                 const struct types_scope *scope, uint16_t locals,
                                 struct bindings_row_list *bindings, struct lower_error *error) {
    bool heading = false;
    EACH (a, attrs)
        heading |=
            slice_is(a->name, "role") && a->value.kind == EXPR_STR && slice_is(a->value.str.text, "heading");
    if (!slice_is(tag, "text") || !heading)
        return true;
    const struct expr *level = nullptr;
    EACH (a, attrs) {
        if (slice_is(a->name, "aria-level")) {
            level = &a->value;
            break;
        }
    }
    if (!level) {
        // ARIA's default level, said: a host that reads the level (iOS's
        // header-shaped route takes only a heading with one) sees 2.
        struct expr two_value = {EXPR_NUMBER, .number = {2, {}}};
        struct plan_code code = {};
        TRY(lower_lowerer_expr_code(self, &two_value, scope, locals, &code, error));
        PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_ACCESSIBILITY_HEADING_LEVEL, code, IMPLIED));
    }
    struct syntax_span span = level ? expr_span(level) : (struct syntax_span){};
    struct expr two = {EXPR_NUMBER, .number = {2, span}};
    struct expr probe = {};
    if (!level || !heading_leaves(level, HEADING_LEAF_LEVEL, span, &probe))
        level = &two;
    struct expr size = {}, weight = {};
    if (!heading_leaves(level, HEADING_LEAF_SIZE, span, &size))
        UNREACHABLE("literal leaves");
    if (!heading_leaves(level, HEADING_LEAF_WEIGHT, span, &weight))
        UNREACHABLE("literal leaves");
    // Keep the absence test separate from the heading level: a font's
    // match or let binding must not capture names in that level.
    if (weight.kind != EXPR_NONE) {
        const struct ast_attr *font = nullptr;
        for (size_t i = attrs.count; i-- > 0;) {
            if (slice_is(attrs.at[i].name, "font")) {
                font = &attrs.at[i];
                break;
            }
        }
        if (font) {
            struct expr absent = heading_font_absent(&font->value);
            if (absent.kind != EXPR_BOOL) {
                struct expr none = {EXPR_NONE, .none = span};
                weight = (struct expr){EXPR_TERNARY, .ternary = {BOX(absent), BOX(weight), BOX(none), span}};
            } else if (!absent.bool_.value) {
                weight = (struct expr){EXPR_NONE, .none = span};
            }
        }
    }
    struct plan_code code = {};
    TRY(lower_lowerer_expr_code(self, &size, scope, locals, &code, error));
    PUSH(bindings, lower_style_row(GENERATED_STYLE_ID_FONT_SIZE, code, IMPLIED));
    // The style is the heading's as a `font` shorthand names one: its
    // weight and leading beat an inherited one (LLP 1115.000 D12.2).
    struct plan_value marked_value = {.kind = PLAN_VALUE_BOOL, .bool_ = true};
    struct plan_code marked = plan_builder_constant(&self->b, &marked_value);
    PUSH(bindings, lower_prop_row(GENERATED_PROP_ID_FONT_SHORTHAND, marked, IMPLIED));
    if (weight.kind != EXPR_NONE) {
        TRY(lower_lowerer_expr_code(self, &weight, scope, locals, &code, error));
        PUSH(bindings, lower_style_row(GENERATED_STYLE_ID_FONT_WEIGHT, code, IMPLIED));
    }
    return true;
}
