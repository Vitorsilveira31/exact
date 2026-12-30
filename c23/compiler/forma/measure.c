// forma/src/measure.rs
#include "forma.h"

static struct slice measure_num_with(double n, struct slice unit);
static bool measure_dims(struct item_list items, bool (*named)(void *context, struct slice), void *context);

// measure.rs:43-55
struct slice measure_kind_name(enum measure_kind self) {
    switch (self) {
    case MEASURE_KIND_COLOR:
        return TEXT("color");
    case MEASURE_KIND_LENGTH:
        return TEXT("length");
    case MEASURE_KIND_NUMBER:
        return TEXT("number");
    case MEASURE_KIND_BOX_SHADOW:
        return TEXT("box-shadow");
    case MEASURE_KIND_TEXT_SHADOW:
        return TEXT("text-shadow");
    case MEASURE_KIND_DURATION:
        return TEXT("duration");
    case MEASURE_KIND_EASING:
        return TEXT("easing");
    case MEASURE_KIND_TYPE:
        return TEXT("type");
    case MEASURE_KIND_FAMILY:
        return TEXT("family");
    }
    UNREACHABLE("measure kind");
}

// measure.rs:58-71
struct measure_kind_option measure_kind_parse(struct slice name) {
    if (slice_is(name, "color"))
        return (struct measure_kind_option){true, MEASURE_KIND_COLOR};
    if (slice_is(name, "length"))
        return (struct measure_kind_option){true, MEASURE_KIND_LENGTH};
    if (slice_is(name, "number"))
        return (struct measure_kind_option){true, MEASURE_KIND_NUMBER};
    if (slice_is(name, "box-shadow"))
        return (struct measure_kind_option){true, MEASURE_KIND_BOX_SHADOW};
    if (slice_is(name, "text-shadow"))
        return (struct measure_kind_option){true, MEASURE_KIND_TEXT_SHADOW};
    if (slice_is(name, "duration"))
        return (struct measure_kind_option){true, MEASURE_KIND_DURATION};
    if (slice_is(name, "easing"))
        return (struct measure_kind_option){true, MEASURE_KIND_EASING};
    if (slice_is(name, "type"))
        return (struct measure_kind_option){true, MEASURE_KIND_TYPE};
    if (slice_is(name, "family"))
        return (struct measure_kind_option){true, MEASURE_KIND_FAMILY};
    return (struct measure_kind_option){};
}

// measure.rs:94-102
struct slice measure_length_css(const struct measure_length *self) {
    switch (self->kind) {
    case MEASURE_LENGTH_PX:
        return measure_num_with(self->px, TEXT("px"));
    case MEASURE_LENGTH_REM:
        return measure_num_with(self->rem, TEXT("rem"));
    case MEASURE_LENGTH_EM:
        return measure_num_with(self->em, TEXT("em"));
    case MEASURE_LENGTH_NAMED:
        return self->named;
    case MEASURE_LENGTH_BASE:
        return residual_css(&self->base);
    }
    UNREACHABLE("measure length");
}

// measure.rs:130-143
enum measure_kind forma_measure_value_kind(const struct forma_measure_value *self) {
    switch (self->kind) {
    case FORMA_MEASURE_VALUE_INHERITED:
        return self->inherited;
    case FORMA_MEASURE_VALUE_COLOR:
        return MEASURE_KIND_COLOR;
    case FORMA_MEASURE_VALUE_LENGTH:
        return MEASURE_KIND_LENGTH;
    case FORMA_MEASURE_VALUE_NUMBER:
        return MEASURE_KIND_NUMBER;
    case FORMA_MEASURE_VALUE_SHADOW:
        return self->shadow.text ? MEASURE_KIND_TEXT_SHADOW : MEASURE_KIND_BOX_SHADOW;
    case FORMA_MEASURE_VALUE_DURATION:
        return MEASURE_KIND_DURATION;
    case FORMA_MEASURE_VALUE_EASING:
        return MEASURE_KIND_EASING;
    case FORMA_MEASURE_VALUE_TYPE:
        return MEASURE_KIND_TYPE;
    case FORMA_MEASURE_VALUE_FAMILY:
        return MEASURE_KIND_FAMILY;
    }
    UNREACHABLE("measure value");
}

// measure.rs:146-158
struct slice forma_measure_value_css(const struct forma_measure_value *self) {
    switch (self->kind) {
    case FORMA_MEASURE_VALUE_INHERITED:
        return TEXT("inherit");
    case FORMA_MEASURE_VALUE_COLOR:
        return fold_folded_css(&self->color);
    case FORMA_MEASURE_VALUE_LENGTH:
        return measure_length_css(&self->length);
    case FORMA_MEASURE_VALUE_NUMBER:
        return measure_num(self->number);
    case FORMA_MEASURE_VALUE_SHADOW:
        return shadows_css(&self->shadow);
    case FORMA_MEASURE_VALUE_DURATION:
        return measure_num_with(self->duration, TEXT("ms"));
    case FORMA_MEASURE_VALUE_EASING:
        return self->easing;
    case FORMA_MEASURE_VALUE_TYPE:
        return typeface_type_css(&self->type);
    case FORMA_MEASURE_VALUE_FAMILY:
        return self->family;
    }
    UNREACHABLE("measure value");
}

// measure.rs:161-166
const struct fold_folded *forma_measure_value_color(const struct forma_measure_value *self) {
    return self->kind == FORMA_MEASURE_VALUE_COLOR ? &self->color : nullptr;
}

// measure.rs:171-176
struct slice measure_num(double n) {
    if (n == 0.0)
        return TEXT("0");
    return shortest_text((struct shortest){n});
}

// measure.rs:178-188
static struct slice measure_num_with(double n, struct slice unit) {
    struct builder out = {};
    if (n == 0.0)
        put_byte(&out, '0');
    else
        shortest_put(&out, (struct shortest){n});
    put(&out, unit);
    return built(&out);
}

// measure.rs:197-204
// Whether a dimension, a named length or a function over them is among `items`, at any depth.
static bool measure_dims(struct item_list items, bool (*named)(void *context, struct slice), void *context) {
    EACH (i, items) {
        switch (i->kind) {
        case ITEM_DIM:
            return true;
        case ITEM_IDENT:
            if (named(context, i->ident))
                return true;
            break;
        case ITEM_FUNC:
            EACH (a, i->func.args)
                if (measure_dims(*a, named, context))
                    return true;
            break;
        default:
            break;
        }
    }
    return false;
}

// measure.rs:194-218
struct measure_kind_option measure_inferred(struct item_list items,
                                            bool (*named)(void *context, struct slice), void *context) {
    if (items.count != 1)
        return (struct measure_kind_option){};
    const struct item *one = items.at;
    if (one->kind == ITEM_DIM && slice_in(one->dim.unit, "px", "rem", "em"))
        return (struct measure_kind_option){true, MEASURE_KIND_LENGTH};
    if (one->kind == ITEM_NUMBER)
        return (struct measure_kind_option){true, MEASURE_KIND_NUMBER};
    if (one->kind == ITEM_IDENT && named(context, one->ident))
        return (struct measure_kind_option){true, MEASURE_KIND_LENGTH};
    if (one->kind == ITEM_FUNC && slice_in(one->func.name, "calc", "min", "max", "clamp")) {
        bool dimension = false;
        EACH (a, one->func.args)
            dimension = dimension || measure_dims(*a, named, context);
        return (struct measure_kind_option){true, dimension ? MEASURE_KIND_LENGTH : MEASURE_KIND_NUMBER};
    }
    return (struct measure_kind_option){};
}

// measure.rs:221-301
bool measure_length(struct item_list items, struct fold_names *names,
                    bool (*named)(void *context, struct slice), void *context, struct measure_length *out,
                    struct fold_error *error) {
    if (items.count != 1)
        return fold_fail(TEXT("forma-kind"), TEXT("a length is one value"), error);
    const struct item *one = items.at;
    switch (one->kind) {
    case ITEM_DIM: {
        struct slice unit = one->dim.unit;
        if (slice_is(unit, "px")) {
            *out = (struct measure_length){.kind = MEASURE_LENGTH_PX, .px = one->dim.value};
            return true;
        }
        if (slice_is(unit, "rem")) {
            *out = (struct measure_length){.kind = MEASURE_LENGTH_REM, .rem = one->dim.value};
            return true;
        }
        if (slice_is(unit, "em")) {
            *out = (struct measure_length){.kind = MEASURE_LENGTH_EM, .em = one->dim.value};
            return true;
        }
        return fold_fail(TEXT("forma-kind"),
                         format("`{}{}`: a length is px, `rem`, `em` or a named length",
                                measure_num(one->dim.value), unit),
                         error);
    }
    case ITEM_NUMBER:
        if (one->number == 0.0) {
            *out = (struct measure_length){.kind = MEASURE_LENGTH_PX, .px = 0.0};
            return true;
        }
        return fold_fail(TEXT("forma-kind"),
                         format("`{}` is a number; a length says its unit (`{}px`)", measure_num(one->number),
                                measure_num(one->number)),
                         error);
    case ITEM_IDENT: {
        struct slice name = one->ident;
        if (named(context, name)) {
            *out = (struct measure_length){.kind = MEASURE_LENGTH_NAMED, .named = name};
            return true;
        }
        struct fold_named found = {};
        if (!names->named(names->self, name, &found, error))
            return false;
        switch (found.kind) {
        case FOLD_NAMED_LENGTH:
            *out = found.length;
            return true;
        case FOLD_NAMED_NUMBER:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a number, not a length", name), error);
        case FOLD_NAMED_SHADOW:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a shadow token, not a length", name), error);
        case FOLD_NAMED_DURATION:
        case FOLD_NAMED_EASING:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a motion token", name), error);
        case FOLD_NAMED_TYPE:
        case FOLD_NAMED_FAMILY:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a type token", name), error);
        case FOLD_NAMED_COLOR:
        case FOLD_NAMED_ROLE:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a colour, not a length", name), error);
        case FOLD_NAMED_UNKNOWN:
            return fold_fail(TEXT("forma-unknown-token"),
                             format("`{}` is no token, dial or named length", name), error);
        }
        UNREACHABLE("named kind");
    }
    case ITEM_FUNC: {
        if (slice_in(one->func.name, "calc", "min", "max", "clamp")) {
            struct measure_quantity q = {};
            if (!measure_func(one->func.name, one->func.args, one->func.text, names, &q, error))
                return false;
            switch (q.kind) {
            case MEASURE_QUANTITY_PX:
                *out = (struct measure_length){.kind = MEASURE_LENGTH_PX, .px = q.px};
                return true;
            case MEASURE_QUANTITY_BASE: {
                // `calc(space.md)` is the alias.
                struct slice_option bare = residual_bare(&q.base);
                if (bare.some)
                    *out = (struct measure_length){.kind = MEASURE_LENGTH_NAMED, .named = bare.value};
                else
                    *out = (struct measure_length){.kind = MEASURE_LENGTH_BASE, .base = q.base};
                return true;
            }
            case MEASURE_QUANTITY_NUMBER:
                return fold_fail(TEXT("forma-kind"),
                                 format("`{}` is a number; a length's function folds to px", one->func.text),
                                 error);
            }
            UNREACHABLE("quantity kind");
        }
        if (slice_is(one->func.name, "var"))
            return fold_fail(TEXT("forma-var"),
                             TEXT("a token is named bare (`space.row`), not through `var()`"), error);
        return fold_fail(TEXT("forma-kind"), format("`{}` is not a length", one->func.text), error);
    }
    case ITEM_PERCENT:
        return fold_fail(
            TEXT("forma-kind"),
            format("`{}%`: a length token is px, `rem`, `em` or a named length, not a percentage",
                   measure_num(one->percent)),
            error);
    default:
        return fold_fail(TEXT("forma-kind"), TEXT("not a length"), error);
    }
}

// measure.rs:304-353
bool measure_number(struct item_list items, struct fold_names *names, double *out, struct fold_error *error) {
    if (items.count != 1)
        return fold_fail(TEXT("forma-kind"), TEXT("a number is one value"), error);
    const struct item *one = items.at;
    switch (one->kind) {
    case ITEM_NUMBER:
        *out = one->number;
        return true;
    case ITEM_IDENT: {
        struct slice name = one->ident;
        struct fold_named found = {};
        if (!names->named(names->self, name, &found, error))
            return false;
        switch (found.kind) {
        case FOLD_NAMED_NUMBER:
            *out = found.number;
            return true;
        case FOLD_NAMED_LENGTH:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a length, not a number", name), error);
        case FOLD_NAMED_SHADOW:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a shadow token, not a number", name), error);
        case FOLD_NAMED_DURATION:
        case FOLD_NAMED_EASING:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a motion token", name), error);
        case FOLD_NAMED_TYPE:
        case FOLD_NAMED_FAMILY:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a type token", name), error);
        case FOLD_NAMED_COLOR:
        case FOLD_NAMED_ROLE:
            return fold_fail(TEXT("forma-kind"), format("`{}` is a colour, not a number", name), error);
        case FOLD_NAMED_UNKNOWN:
            return fold_fail(TEXT("forma-unknown-token"), format("`{}` is no token or dial", name), error);
        }
        UNREACHABLE("named kind");
    }
    case ITEM_FUNC: {
        if (slice_in(one->func.name, "calc", "min", "max", "clamp")) {
            struct measure_quantity q = {};
            if (!measure_func(one->func.name, one->func.args, one->func.text, names, &q, error))
                return false;
            if (q.kind == MEASURE_QUANTITY_NUMBER) {
                *out = q.number;
                return true;
            }
            return fold_fail(TEXT("forma-kind"), format("`{}` is a length, not a number", one->func.text),
                             error);
        }
        return fold_fail(TEXT("forma-kind"), TEXT("not a number"), error);
    }
    case ITEM_PERCENT:
        return fold_fail(TEXT("forma-kind"),
                         format("`{}%`: a number token is a number (`{}`)", measure_num(one->percent),
                                measure_num(one->percent / 100.0)),
                         error);
    case ITEM_DIM:
        return fold_fail(
            TEXT("forma-kind"),
            format("`{}{}` is a length, not a number", measure_num(one->dim.value), one->dim.unit), error);
    default:
        return fold_fail(TEXT("forma-kind"), TEXT("not a number"), error);
    }
}

// measure.rs:365-367
bool measure_quantity_length(const struct measure_quantity *self) {
    return self->kind != MEASURE_QUANTITY_NUMBER;
}

// measure.rs:370-376
struct residual_option measure_quantity_residual(struct measure_quantity self) {
    switch (self.kind) {
    case MEASURE_QUANTITY_PX:
        return (struct residual_option){true, residual_px(self.px)};
    case MEASURE_QUANTITY_BASE:
        return (struct residual_option){true, self.base};
    case MEASURE_QUANTITY_NUMBER:
        return (struct residual_option){};
    }
    UNREACHABLE("quantity kind");
}

// measure.rs:380-385
struct measure_quantity measure_based(struct residual r) {
    struct f64_option constant = residual_constant(&r);
    if (constant.some)
        return (struct measure_quantity){.kind = MEASURE_QUANTITY_PX, .px = constant.value};
    return (struct measure_quantity){.kind = MEASURE_QUANTITY_BASE, .base = r};
}
