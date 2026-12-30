// forma/src/shadow.rs
#include "forma.h"

static const struct slice RELATIVE = TEXT("the kernel takes only px in a shadow; use px values");

static bool never_named(void *context, struct slice name) {
    (void)context;
    (void)name;
    return false;
}

static bool shadow_fits(double n, struct shadow_length_option *out, struct fold_error *error) {
    // The kernel holds a length as an f32: one past it is no length.
    if (fabs(n) <= (double)FLT_MAX) {
        *out = (struct shadow_length_option){true, {SHADOW_LENGTH_PX, .px = n}};
        return true;
    }
    return fold_fail(TEXT("forma-kind"), format("`{}px` is past the lengths a shadow holds", measure_num(n)),
                     error);
}

static bool shadow_based(struct shadow_length_option *out, struct residual r) {
    *out = (struct shadow_length_option){true, {SHADOW_LENGTH_BASE, .base = r}};
    return true;
}

// shadow.rs:42-47
struct slice shadow_length_css(const struct shadow_length *self) {
    if (self->kind == SHADOW_LENGTH_PX)
        return format("{}px", measure_num(self->px));
    return residual_css(&self->base);
}

// shadow.rs:70-90
struct slice shadows_css(const struct shadows *self) {
    if (!self->list.count)
        return TEXT("none");
    struct builder b = {};
    EACH (s, self->list) {
        if (s != self->list.at)
            put(&b, TEXT(", "));
        if (s->inset)
            put(&b, TEXT("inset "));
        EACH (l, s->lengths) {
            put(&b, shadow_length_css(l));
            put_byte(&b, ' ');
        }
        if (s->color.some)
            put(&b, fold_folded_css(&s->color.value));
        else
            put(&b, TEXT("currentcolor"));
    }
    return built(&b);
}

// shadow.rs:93-107
struct slice_list shadows_bases(const struct shadows *self) {
    struct slice_list out = {};
    EACH (s, self->list)
        EACH (l, s->lengths) {
            if (l->kind != SHADOW_LENGTH_BASE)
                continue;
            struct slice_list bases = residual_bases(&l->base);
            EACH (b, bases)
                if (!slice_list_has(out, *b))
                    PUSH(&out, *b);
        }
    return out;
}

// shadow.rs:126-141
struct slice_list shadow_split(struct slice text) {
    struct slice_list out = {};
    uint32_t depth = 0, start = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        if (c == '(')
            depth++;
        else if (c == ')')
            depth = depth > 0 ? depth - 1 : 0;
        else if (c == ',' && depth == 0) {
            PUSH(&out, slice_trim(slice_range(text, start, i)));
            start = i + 1;
        }
    }
    PUSH(&out, slice_trim(slice_from(text, start)));
    return out;
}

// A function over a dimension or a length's name, at any depth: one over plain numbers is a number's.
static bool shadow_measures(struct item_list_list args, bool (*length)(void *context, struct slice),
                            void *length_context, bool (*named)(void *context, struct slice),
                            void *named_context) {
    EACH (group, args)
        EACH (item, *group) {
            if (item->kind == ITEM_DIM)
                return true;
            if (item->kind == ITEM_IDENT
                && (named(named_context, item->ident) || length(length_context, item->ident)))
                return true;
            if (item->kind == ITEM_FUNC
                && shadow_measures(item->func.args, length, length_context, named, named_context))
                return true;
        }
    return false;
}

// shadow.rs:149-190
bool shadow_looks(struct slice text, bool (*length)(void *context, struct slice), void *length_context,
                  bool (*named)(void *context, struct slice), void *named_context) {
    struct slice_list parts = shadow_split(text);
    if (parts.count > 1)
        return true;
    struct item_list items = {};
    struct slice refusal = {};
    if (!css_parse(parts.at[0], &items, &refusal))
        return false;
    uint32_t lengths = 0;
    EACH (item, items) {
        bool counted = false;
        if (item->kind == ITEM_DIM)
            counted = true;
        else if (item->kind == ITEM_NUMBER)
            counted = item->number == 0.0;
        else if (item->kind == ITEM_IDENT)
            counted = length(length_context, item->ident);
        else if (item->kind == ITEM_FUNC)
            counted = slice_in(item->func.name, "calc", "min", "max", "clamp")
                      && shadow_measures(item->func.args, length, length_context, named, named_context);
        if (counted)
            lengths++;
    }
    if (lengths >= 2)
        return true;
    EACH (item, items)
        if (item->kind == ITEM_IDENT && slice_equal_ignore_case(item->ident, TEXT("inset")))
            return true;
    return false;
}

// shadow.rs:194-226
bool shadow_fold(struct slice value, bool text, struct fold_names *names, struct shadows *out,
                 struct fold_error *error) {
    // A whole value naming a shadow token of its kind is an alias of it.
    struct item_list whole = {};
    struct slice refusal = {};
    if (css_parse(value, &whole, &refusal) && whole.count == 1 && whole.at[0].kind == ITEM_IDENT) {
        struct slice name = whole.at[0].ident;
        struct fold_named named = {};
        if (!names->named(names->self, name, &named, error))
            return false;
        if (named.kind == FOLD_NAMED_SHADOW) {
            if (named.shadow.text != text)
                return fold_fail(TEXT("forma-kind"), format("`{}` is the other row's shadow", name), error);
            *out = shadows_clone(&named.shadow);
            return true;
        }
    }
    if (slice_is_ignore_case(slice_trim(value), "none")) {
        *out = (struct shadows){text, {}};
        return true;
    }
    struct slice_list parts = shadow_split(value);
    if (text && parts.count > 1)
        return fold_fail(TEXT("forma-kind"), TEXT("a text shadow is one shadow, not a list"), error);
    if (parts.count > 8)
        return fold_fail(TEXT("forma-kind"), TEXT("at most 8 shadows in one box-shadow"), error);
    struct shadow_shadow_list list = {};
    EACH (part, parts) {
        struct item_list items = {};
        struct slice message = {};
        if (!css_parse(*part, &items, &message)) {
            error->id = css_refusal_id(*part, message);
            error->message = message;
            return false;
        }
        struct shadow_shadow shadow = {};
        if (!shadow_one(items, text, names, &shadow, error))
            return false;
        PUSH(&list, shadow);
    }
    *out = (struct shadows){text, list};
    return true;
}

// shadow.rs:228-311
bool shadow_one(struct item_list items, bool text, struct fold_names *names, struct shadow_shadow *out,
                struct fold_error *error) {
    struct shadow_length_list lengths = {};
    struct fold_folded_option color = {};
    bool colored = false, inset = false, closed = false;
    EACH (item, items) {
        if (item->kind == ITEM_IDENT && slice_equal_ignore_case(item->ident, TEXT("inset"))) {
            if (text)
                return fold_fail(TEXT("forma-kind"), TEXT("a text shadow is never `inset`"), error);
            if (inset)
                return fold_fail(TEXT("forma-kind"), TEXT("`inset` once per shadow"), error);
            inset = true;
            closed = lengths.count > 0;
            continue;
        }
        struct shadow_length_option length = {};
        if (!shadow_length(item, names, &length, error))
            return false;
        if (length.some) {
            if (closed)
                return fold_fail(
                    TEXT("forma-kind"),
                    TEXT("the lengths are written together: <offset-x> <offset-y> [<blur> [<spread>]]"),
                    error);
            PUSH(&lengths, length.value);
            continue;
        }
        if (colored)
            return fold_fail(TEXT("forma-kind"), TEXT("one colour, and lengths in px (unitless zero)"),
                             error);
        closed = lengths.count > 0;
        colored = true;
        color = (struct fold_folded_option){};
        if (!(text && item->kind == ITEM_IDENT
              && slice_equal_ignore_case(item->ident, TEXT("currentcolor")))) {
            struct fold_folded folded = {};
            if (!fold_color_item(item, names, &folded, error))
                return false;
            color = (struct fold_folded_option){true, folded};
        }
    }
    uint32_t count = lengths.count;
    if (count == 4 && text)
        return fold_fail(TEXT("forma-kind"),
                         TEXT("a text shadow has no spread: <offset-x> <offset-y> [<blur>]"), error);
    if (count < 2 || count > 4)
        return fold_fail(TEXT("forma-kind"),
                         text ? TEXT("two or three lengths: <offset-x> <offset-y> [<blur>]")
                              : TEXT("two to four lengths: <offset-x> <offset-y> [<blur> [<spread>]]"),
                         error);
    // A blur over base names is checked in each column, by the build (stage 12 B3).
    if (count > 2 && lengths.at[2].kind == SHADOW_LENGTH_PX && lengths.at[2].px < 0.0)
        return fold_fail(TEXT("forma-kind"), TEXT("a blur radius is never negative"), error);
    if (!colored && !text)
        return fold_fail(TEXT("forma-kind"),
                         TEXT("write the colour: CSS's default, currentcolor, is not one a box shadow holds"),
                         error);
    *out = (struct shadow_shadow){inset, lengths, color};
    return true;
}

// The length of a bare name, or of a token: a base name the design leaves unset, a px token or a token over base names.
static bool shadow_ident_length(struct slice name, struct fold_names *names, struct shadow_length_option *out,
                                struct fold_error *error) {
    if (names->base(names->self, name))
        return shadow_based(out, residual_base(name));
    struct fold_named named = {};
    if (!names->named(names->self, name, &named, error))
        return false;
    if (named.kind == FOLD_NAMED_NUMBER)
        return fold_fail(TEXT("forma-kind"), format("`{}` is a number, not a shadow's length", name), error);
    if (named.kind != FOLD_NAMED_LENGTH)
        // A colour by elimination: the colour fold reads it.
        return true;
    struct measure_length *measured = &named.length;
    switch (measured->kind) {
    case MEASURE_LENGTH_PX:
        return shadow_fits(measured->px, out, error);
    case MEASURE_LENGTH_NAMED:
        // A token aliasing a base name the design leaves unset is inlined, as a length's `calc()` inlines it.
        if (names->base(names->self, measured->named))
            return shadow_based(out, residual_base(measured->named));
        break;
    case MEASURE_LENGTH_BASE: {
        // Its base names are read here too, whatever folding leaves.
        struct slice_list bases = residual_bases(&measured->base);
        EACH (b, bases)
            names->base(names->self, *b);
        return shadow_based(out, measured->base);
    }
    default:
        break;
    }
    return fold_fail(TEXT("forma-kind"), format("`{}` in a shadow: {}", name, RELATIVE), error);
}

// A length's function, folded by the length's own code: px, or over base names.
static bool shadow_function_length(const struct item *item, struct fold_names *names,
                                   struct shadow_length_option *out, struct fold_error *error) {
    struct item_list one = {(struct item *)item, 1, 0};
    struct measure_length measured = {};
    if (!measure_length(one, names, never_named, nullptr, &measured, error))
        return false;
    switch (measured.kind) {
    case MEASURE_LENGTH_PX:
        return shadow_fits(measured.px, out, error);
    case MEASURE_LENGTH_NAMED:
        return shadow_based(out, residual_base(measured.named));
    case MEASURE_LENGTH_BASE:
        return shadow_based(out, measured.base);
    default:
        return fold_fail(TEXT("forma-kind"),
                         format("`{}` in a shadow: {}", measure_length_css(&measured), RELATIVE), error);
    }
}

// shadow.rs:319-398
bool shadow_length(const struct item *item, struct fold_names *names, struct shadow_length_option *out,
                   struct fold_error *error) {
    *out = (struct shadow_length_option){};
    switch (item->kind) {
    case ITEM_DIM:
        if (slice_is(item->dim.unit, "px"))
            return shadow_fits(item->dim.value, out, error);
        if (slice_in(item->dim.unit, "rem", "em"))
            return fold_fail(TEXT("forma-kind"), format("a shadow's length: {}", RELATIVE), error);
        return fold_fail(
            TEXT("forma-kind"),
            format("`{}{}`: a shadow's length is px", measure_num(item->dim.value), item->dim.unit), error);
    case ITEM_NUMBER:
        if (item->number == 0.0) {
            *out = (struct shadow_length_option){true, {SHADOW_LENGTH_PX, .px = 0.0}};
            return true;
        }
        return fold_fail(
            TEXT("forma-kind"),
            format("`{}`: a shadow's length says px (unitless only zero)", measure_num(item->number)), error);
    case ITEM_IDENT:
        return shadow_ident_length(item->ident, names, out, error);
    case ITEM_FUNC:
        if (slice_in(item->func.name, "calc", "min", "max", "clamp"))
            return shadow_function_length(item, names, out, error);
        return true;
    default:
        return true;
    }
}
