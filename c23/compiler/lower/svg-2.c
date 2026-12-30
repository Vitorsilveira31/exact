// contract/lower/src/svg.rs
#include "lower.h"

static bool lower_lowerer_check_animation_names(struct lower_lowerer *self, struct slice tag,
                                                const struct expr *value, struct lower_error *error);
static bool lower_lowerer_check_timeline_rows(struct lower_lowerer *self, const struct expr *value,
                                              struct lower_error *error);

static void lower_keyframe_error(struct lower_error_list *errors, struct slice id, struct slice message,
                                 struct syntax_span span) {
    PUSH(errors, ((struct lower_error){id, message, span}));
}

static bool lower_property_list_has(struct property_property_list list, enum property_property p) {
    EACH (x, list)
        if (*x == p)
            return true;
    return false;
}

// A name's property is known when it is one a keyframe may animate: any but `height`.
static bool lower_keyframe_name_known(struct slice name) {
    struct property_property_option p = property_property_from_author_name(name);
    return p.some && p.value != PROPERTY_PROPERTY_HEIGHT;
}

static bool lower_keyframe_name_colour(struct slice name) {
    struct property_property_option p = property_property_from_author_name(name);
    return p.some && (property_property_is_color(p.value) || p.value == PROPERTY_PROPERTY_BOX_SHADOW);
}

static bool lower_keyframe_names_known(struct slice_list names) {
    EACH (name, names)
        if (!lower_keyframe_name_known(*name))
            return false;
    return true;
}

static bool lower_keyframe_names_colour(struct slice_list names) {
    EACH (name, names)
        if (lower_keyframe_name_colour(*name))
            return true;
    return false;
}

// A literal: a string, or a number that the attribute reads as its text.
static bool lower_literal(const struct expr *e) {
    return e->kind == EXPR_STR || e->kind == EXPR_NUMBER;
}

static struct slice lower_literal_text(const struct expr *e) {
    if (e->kind == EXPR_STR)
        return e->str.text;
    if (e->kind == EXPR_NUMBER) {
        struct builder b = {};
        shortest_put(&b, (struct shortest){e->number.value});
        return built(&b);
    }
    return (struct slice){};
}

// A list's items: its commas outside parentheses, so an easing function (`cubic-bezier(0.2, 0, 0, 1)`) is one.
static struct slice_list lower_animation_items(struct slice text) {
    struct slice_list out = {};
    uint32_t depth = 0, start = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        if (c == '(')
            depth++;
        else if (c == ')')
            depth = depth ? depth - 1 : 0;
        else if (c == ',' && depth == 0) {
            PUSH(&out, slice_trim(slice_range(text, start, i)));
            start = i + 1;
        }
    }
    PUSH(&out, slice_trim(slice_range(text, start, text.length)));
    return out;
}

static const struct ast_attr *lower_longhand_named(struct ast_attr_ref_list longs, struct slice name) {
    EACH (a, longs)
        if (slice_equal((*a)->name, name))
            return *a;
    return nullptr;
}

// The one `animation` ternary whose else arm is `none`, which the composed value keeps around.
struct lower_ternary_rm {
    bool some;
    const struct expr *cond, *yes;
    struct syntax_span span;
};

// Every `keyframes` declaration to a plan row of CSS text, validated by
// the evaluator that will sample it.
// svg.rs:358-521
struct lower_error_list lower_lowerer_declare_keyframes(struct lower_lowerer *self,
                                                        const struct ast_file *file) {
    struct lower_error_list errors = {};
    // A keyframe takes any colour a row does (`values.rs` links them for rows).
    css_link_wide();
    EACH (decl, file->keyframes) {
        bool fresh = false;
        struct property_property_list *properties =
            slice_property_property_list_map_entry(&self->keyframes, decl->name, &fresh);
        if (!fresh) {
            lower_keyframe_error(&errors, TEXT("lower-keyframes-duplicate"),
                                 format("`keyframes {}` is declared twice", decl->name), decl->span);
            continue;
        }
        // Keep the name if lowering fails so uses don't report it as undeclared.
        bool ok = true;
        struct syntax_span_option pair = {};
        struct slice_syntax_span_pair_list lists = {};
        struct builder css = {};
        EACH (frame, decl->frames) {
            for (uint32_t k = 0; k < frame->selectors.count; k++) {
                if (k)
                    put_byte(&css, ',');
                shortest_put(&css, (struct shortest){frame->selectors.at[k]});
                put_byte(&css, '%');
            }
            put_byte(&css, '{');
            EACH (a, frame->attrs) {
                // `border-color` is its four sides' (LLP 1062 D9).
                struct slice_list names =
                    slice_is(a->name, "border-color") ? STATES_SIDES : LIST_OF(struct slice_list, a->name);
                bool known = slice_in(a->name, "animation-timing-function", "transform")
                             || lower_keyframe_names_known(names);
                if (!known) {
                    ok = false;
                    struct slice_option renamed = tags_renamed(a->name);
                    if (renamed.some)
                        lower_keyframe_error(&errors, TEXT("lower-keyframe-property"),
                                             format("`{}` is spelled `{}`", a->name, renamed.value), a->span);
                    else
                        lower_keyframe_error(
                            &errors, TEXT("lower-keyframe-property"),
                            format("`{}` cannot animate: keyframes take opacity, translate, scale, "
                                   "rotate, transform, stroke-dashoffset, "
                                   "r, cx, cy, x, y, rx, ry, color, background-color, border-color "
                                   "and its sides, -exact-tint-color, "
                                   "box-shadow, fill, stroke, font-weight, font-stretch, "
                                   "font-variation-settings and animation-timing-function",
                                   a->name),
                            a->span);
                    continue;
                }
                // A literal, or a palette function of literal arguments folded to one (LLP 1062 D9).
                struct slice_option folded = keyframes_constant(&a->value, file->fns);
                if (!folded.some) {
                    ok = false;
                    lower_keyframe_error(
                        &errors, TEXT("lower-keyframes"),
                        format("`{}` in `keyframes {}` is a number or a string known when the app "
                               "compiles: written, or returned by a function of literal arguments",
                               a->name, decl->name),
                        a->span);
                    continue;
                }
                struct slice value = folded.value;
                // @ref LLP 1121 D3 — a motion token the fold returned.
                struct slice_option motion = motion_folded(a->name, value, theme_motion_tokens(&self->cx));
                if (motion.some)
                    value = motion.value;
                // @ref LLP 1081 D2 — a keyframe value is checked as an attribute's is: an old spelling, and a bare
                // role in a colour, are refused with their new names.
                struct generated_style_id_list rows = {};
                struct attr_target_option target = tags_attr(a->name);
                if (target.some && target.value.kind == ATTR_TARGET_STYLES)
                    rows = target.value.styles;
                bool colour = lower_keyframe_names_colour(names);
                if (slice_is(a->name, "scale") && keyframes_is_scale_pair(value) && !pair.some)
                    pair = (struct syntax_span_option){true, a->span};
                // A design token is the colour it stands for (LLP 1121 D3).
                if (colour) {
                    struct slice resolved = {}, why = {};
                    if (!keyframes_tokens(value, self->theme, &resolved, &why)) {
                        ok = false;
                        lower_keyframe_error(
                            &errors, TEXT("lower-keyframes"),
                            format("`{}=\"{}\"` in `keyframes {}`: {}; animate an opacity layer of "
                                   "each colour instead",
                                   a->name, value, decl->name, why),
                            a->span);
                        continue;
                    }
                    value = resolved;
                }
                struct slice_slice_option_pair boxed = box_transform_keyframe(a->name, value);
                value = boxed.first;
                struct slice_option hint = boxed.second;
                if (!hint.some)
                    hint = keyframes_separator(value);
                if (!hint.some) {
                    struct slice_slice_pair_option renamed = style_names_renamed_token(value, rows);
                    if (renamed.some)
                        hint = (struct slice_option){
                            true, format("`{}` is spelled `{}`", renamed.value.first, renamed.value.second)};
                }
                if (!hint.some && colour) {
                    struct role_edit_option edit = edits_role_hint(value, true);
                    if (edit.some)
                        hint = (struct slice_option){true, role_edit_clause(&edit.value)};
                }
                if (hint.some) {
                    ok = false;
                    lower_keyframe_error(
                        &errors, TEXT("lower-keyframes"),
                        format("`{}=\"{}\"` in `keyframes {}`: {}", a->name, value, decl->name, hint.value),
                        a->span);
                    continue;
                }
                if (slice_is(a->name, "transform"))
                    PUSH(&lists, ((struct slice_syntax_span_pair){value, a->span}));
                EACH (name, names)
                    put_format(&css, "{}:{};", *name, value);
            }
            put_byte(&css, '}');
        }
        if (!ok)
            continue;
        struct keyframes rule = {};
        struct parse_error perr = {};
        if (!keyframes_parse(built(&css), &rule, &perr)) {
            lower_keyframe_error(&errors, TEXT("lower-keyframes"),
                                 format("`keyframes {}`: {}", decl->name, parse_error_text(&perr)),
                                 decl->span);
            continue;
        }
        if (self->sites && keyframes_has_scale_pair(&rule) && !self->sites->scale_pair.some)
            self->sites->scale_pair = (struct syntax_span_option){true, pair.some ? pair.value : decl->span};
        plan_builder_keyframes(&self->b, decl->name, keyframes_css(&rule));
        *properties = keyframes_properties(&rule);
        lower_lowerer_note_keyframes(self, decl->name, lists);
    }
    return errors;
}

struct lower_svg_attr_check {
    struct lower_lowerer *self;
    struct slice tag;
    struct ast_attr_list attrs;
};

static bool lower_lowerer_check_svg_attr(void *context, const struct ast_attr *a, struct lower_error *error) {
    struct lower_svg_attr_check *c = context;
    if (slice_in(a->name, "animation", "-exact-exit-animation")
        && !lower_lowerer_check_animation_names(c->self, c->tag, &a->value, error))
        return false;
    if (slice_is(a->name, "animation") && svg_timeline_bound(c->attrs)
        && !lower_lowerer_check_timeline_rows(c->self, &a->value, error))
        return false;
    if (slice_is(a->name, "-exact-exit-animation") && !svg_exit_ends(&a->value, error))
        return false;
    return true;
}

// SVG attribute placement and animation names, after the content check.
// svg.rs:524-543
bool lower_lowerer_check_svg(struct lower_lowerer *self, struct slice tag, struct slice_option parent_tag,
                             struct ast_attr_list attrs, struct lower_error *error) {
    bool in_svg = svg_in_svg(self->svg_depth > 0, parent_tag);
    struct lower_svg_attr_check context = {self, tag, attrs};
    return svg_check_svg_attrs_with(tag, in_svg, attrs, lower_lowerer_check_svg_attr, &context, error);
}

struct lower_animation_name_check {
    struct lower_lowerer *self;
    struct slice tag;
};

static bool lower_lowerer_check_animation_literal(void *context, struct slice text, struct syntax_span span,
                                                  struct lower_error *error) {
    struct lower_animation_name_check *c = context;
    struct animations list = {};
    struct parse_error perr = {};
    if (!animations_parse(text, &list, &perr))
        return true; // the row's own check names the grammar
    EACH (a, list.value) {
        struct property_property_list *properties =
            slice_property_property_list_map_get(c->self->keyframes, a->name);
        if (!properties)
            return error_err(
                TEXT("lower-animation-name"),
                format("`animation` names `{}`, and no `keyframes {}` is declared", a->name, a->name), span,
                error);
        // An SVG element's transform animates as CSS says (LLP 1055.000 D5); `r` is a circle's alone.
        if (lower_property_list_has(*properties, PROPERTY_PROPERTY_R) && !slice_is(c->tag, "circle")
            && svg_is_element(c->tag))
            return error_err(TEXT("lower-animation-target"),
                             format("`keyframes {}` animates `r`, which only a `circle` has", a->name), span,
                             error);
    }
    return true;
}

// svg.rs:545-577
static bool lower_lowerer_check_animation_names(struct lower_lowerer *self, struct slice tag,
                                                const struct expr *value, struct lower_error *error) {
    struct lower_animation_name_check context = {self, tag};
    return lengths_each_literal(value, lower_lowerer_check_animation_literal, &context, error);
}

// Whether a timeline drives a property: opacity and the transform rows, or a paint row.
static bool lower_timeline_drives(enum property_property p) {
    switch (p) {
    case PROPERTY_PROPERTY_OPACITY:
    case PROPERTY_PROPERTY_TRANSLATE:
    case PROPERTY_PROPERTY_SCALE:
    case PROPERTY_PROPERTY_ROTATE:
        return true;
    default:
        return lower_property_list_has(PROPERTY_PROPERTY_PAINT, p);
    }
}

static bool lower_lowerer_check_timeline_literal(void *context, struct slice text, struct syntax_span span,
                                                 struct lower_error *error) {
    struct lower_lowerer *self = context;
    struct animations list = {};
    struct parse_error perr = {};
    if (!animations_parse(text, &list, &perr))
        return true;
    EACH (a, list.value) {
        if (isinf(a->iterations))
            return error_err(
                TEXT("lower-timeline-endless"),
                format("`{}` repeats forever, and this `animation` follows an `animation-timeline`: a "
                       "timeline spans an animation's whole length, so it must end",
                       a->name),
                span, error);
        struct property_property_list *properties =
            slice_property_property_list_map_get(self->keyframes, a->name);
        bool found = false;
        enum property_property unpainted = PROPERTY_PROPERTY_TRANSLATE;
        if (properties)
            EACH (p, *properties)
                if (!lower_timeline_drives(*p)) {
                    found = true;
                    unpainted = *p;
                    break;
                }
        if (found)
            return error_err(
                TEXT("lower-timeline-row"),
                format("`keyframes {}` animates `{}`, and this `animation` follows an "
                       "`animation-timeline`: a timeline drives paint rows only (opacity, translate, "
                       "scale, rotate, the colours, box-shadow), never layout or geometry",
                       a->name, property_property_name(unpainted)),
                span, error);
    }
    return true;
}

// svg.rs:586-627
static bool lower_lowerer_check_timeline_rows(struct lower_lowerer *self, const struct expr *value,
                                              struct lower_error *error) {
    return lengths_each_literal(value, lower_lowerer_check_timeline_literal, self, error);
}

// `animation` and its longhands as one `animation` attribute (LLP 1055
// D5), or `None` when no longhand is set. A longhand overrides the
// shorthand's part whatever the order (a Contract rule; CSS goes by
// declaration order). Literal lists follow CSS: the names set the count
// and other lists repeat to it. A computed part makes one animation.
// svg.rs:634-768
bool lower_lowerer_compose_animation(struct lower_lowerer *self, struct ast_attr_list attrs,
                                     struct ast_attr_list_option *out, struct lower_error *error) {
    (void)self;
    struct ast_attr_ref_list longs = {};
    EACH (a, attrs)
        if (slice_list_has(LONGHANDS, a->name))
            PUSH(&longs, a);
    if (!longs.count) {
        *out = (struct ast_attr_list_option){};
        return true;
    }
    const struct ast_attr *first = longs.at[0];
    const struct ast_attr *shorthand = nullptr;
    EACH (a, attrs)
        if (slice_is(a->name, "animation")) {
            shorthand = a;
            break;
        }
    struct animation_list base = {};
    struct lower_ternary_rm rm = {};
    if (shorthand && lower_literal(&shorthand->value)) {
        struct animations parsed = {};
        struct parse_error perr = {};
        if (!animations_parse_for_longhands(lower_literal_text(&shorthand->value), &parsed, &perr))
            return error_err(TEXT("lower-animation-longhand"),
                             format("`animation`: {}", parse_error_text(&perr)), shorthand->span, error);
        base = parsed.value;
    } else if (shorthand) {
        const struct expr *value = &shorthand->value;
        if (value->kind == EXPR_TERNARY && value->ternary.no->kind == EXPR_NONE) {
            rm = (struct lower_ternary_rm){true, value->ternary.condition, value->ternary.yes,
                                           value->ternary.span};
        } else {
            return error_err(
                TEXT("lower-animation-longhand"),
                TEXT("a computed `animation` cannot be combined with longhands: write every part as a "
                     "longhand"),
                shorthand->span, error);
        }
    }
    bool all_literal = true;
    for (uint32_t k = 0; k < longs.count; k++)
        if (!lower_literal(&longs.at[k]->value))
            all_literal = false;
    struct expr value = {};
    if ((!shorthand || lower_literal(&shorthand->value) || rm.some) && all_literal) {
        struct animation_list list = base;
        const struct ast_attr *names = nullptr;
        EACH (a, longs)
            if (slice_is((*a)->name, "animation-name")) {
                names = *a;
                break;
            }
        if (names) {
            struct slice_list items = lower_animation_items(lower_literal_text(&names->value));
            struct animation_list next = {};
            for (uint32_t i = 0; i < items.count; i++) {
                struct animation entry =
                    base.count ? animation_clone(&base.at[i % base.count]) : animation_default();
                entry.name = items.at[i];
                PUSH(&next, entry);
            }
            list = next;
        }
        for (uint32_t k = 0; k < longs.count; k++) {
            const struct ast_attr *a = longs.at[k];
            if (slice_is(a->name, "animation-name"))
                continue;
            struct slice_list items = lower_animation_items(lower_literal_text(&a->value));
            for (uint32_t i = 0; i < list.count; i++) {
                struct parse_error perr = {};
                if (!animation_set_longhand(&list.at[i], a->name, items.at[i % items.count], &perr))
                    return error_err(TEXT("lower-animation-longhand"),
                                     format("`{}`: {}", a->name, parse_error_text(&perr)), a->span, error);
            }
        }
        RETAIN(a, &list, !slice_is(a->name, "none"));
        value = (struct expr){EXPR_STR, .str = {animations_css(&(struct animations){list}), first->span}};
    } else {
        // One animation, its parts in shorthand order; a literal list cannot be combined with a computed part.
        if (shorthand && base.count > 1)
            return error_err(
                TEXT("lower-animation-longhand"),
                TEXT("`animation` is a list, and another part is computed: a computed animation is one "
                     "animation"),
                shorthand->span, error);
        struct animation defaults = base.count ? base.at[0] : animation_default();
        struct template_part_list parts = {};
        for (uint32_t i = 0; i < LONGHANDS.count; i++) {
            if (i > 0) {
                struct template_part space = {TEMPLATE_PART_TEXT, .text = TEXT(" ")};
                PUSH(&parts, space);
            }
            const struct ast_attr *a = lower_longhand_named(longs, LONGHANDS.at[i]);
            struct template_part part = {};
            if (!a) {
                part = (struct template_part){TEMPLATE_PART_TEXT, .text = svg_default_part(&defaults, i)};
            } else if (lower_literal(&a->value)
                       && lower_animation_items(lower_literal_text(&a->value)).count > 1) {
                return error_err(
                    TEXT("lower-animation-longhand"),
                    format("`{}` is a list, and another part is computed: a computed animation is one "
                           "animation",
                           a->name),
                    a->span, error);
            } else if (lower_literal(&a->value)) {
                part = (struct template_part){TEMPLATE_PART_TEXT, .text = lower_literal_text(&a->value)};
            } else {
                // A class choice's arm that does not set the longhand is `none` (class.rs): it is the longhand's
                // initial value here, as the shorthand writes it, not text to format.
                part = (struct template_part){
                    TEMPLATE_PART_EXPR, .expr = svg_unset_as(&a->value, svg_default_part(&defaults, i))};
            }
            PUSH(&parts, part);
        }
        value = (struct expr){EXPR_TEMPLATE, .template = {parts, first->span}};
    }
    if (rm.some)
        value = (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(rm.cond)), BOX(expr_clone(rm.yes)),
                                                        BOX(value), rm.span}};
    struct ast_attr_list out_list = {};
    EACH (a, attrs)
        if (!slice_is(a->name, "animation") && !slice_list_has(LONGHANDS, a->name))
            PUSH(&out_list, ast_attr_clone(a));
    bool written = shorthand && shorthand->written;
    for (uint32_t k = 0; k < longs.count; k++)
        written |= longs.at[k]->written;
    PUSH(&out_list, ((struct ast_attr){TEXT("animation"), value, first->span, written}));
    *out = (struct ast_attr_list_option){true, out_list};
    return true;
}
