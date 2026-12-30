// color/src/dial.rs
#include "color.h"

#define PROPERTY TEXT("var(--exact-dial-")

// dial.rs:43-51
struct wide formula_at(const struct formula *self, double v) {
    double c = self->c0;
    if (self->c1 != 0.0) {
        double lobe = fmax(cos((v - self->peak) * (3.14159265358979323846 / 180.0)), 0.0);
        double power = 1.0;
        for (uint8_t i = 0; i < self->n; i++)
            power *= lobe;
        c += self->c1 * power;
    }
    double k = self->hue.own;
    return wide_new(SPACE_OKLCH, (struct f64_x3){{self->l, c, color_wrap(v + k, 360.0)}}, self->a);
}

// dial.rs:55-81
struct slice formula_css(const struct formula *self, struct slice dial) {
    struct slice value = format("{}{})", PROPERTY, dial);
    struct builder out = {};
    put(&out, TEXT("oklch("));
    put(&out, js(self->l));
    put_byte(&out, ' ');
    if (self->c1 == 0.0) {
        put(&out, js(self->c0));
    } else {
        struct slice lobe = format("max(0, cos(({} - {}) * 1deg))", value, js(self->peak));
        if (self->n != 1)
            lobe = format("pow({}, {})", lobe, self->n);
        put(&out, format("calc({} + {} * {})", js(self->c0), js(self->c1), lobe));
    }
    put_byte(&out, ' ');
    double k = self->hue.own;
    if (k == 0.0)
        put(&out, value);
    else if (k < 0.0)
        put(&out, format("calc({} - {})", value, js(-k)));
    else
        put(&out, format("calc({} + {})", value, js(k)));
    if (self->a < 1.0) {
        put(&out, TEXT(" / "));
        put(&out, js(self->a));
    }
    put_byte(&out, ')');
    return built(&out);
}

// dial.rs:85-90
struct formula_slice_pair_option formula_parse(struct slice text) {
    struct slice rest = text;
    struct formula_slice_pair_option parsed = color_dial_oklch(&rest);
    if (!parsed.some)
        return (struct formula_slice_pair_option){};
    struct formula formula = parsed.value.first;
    struct slice dial = parsed.value.second;
    // Whatever the reading above passed over makes the text another's.
    if (formula_bounded(&formula) && dial_is_name(dial) && slice_equal(formula_css(&formula, dial), text))
        return parsed;
    return (struct formula_slice_pair_option){};
}

// dial.rs:92-99
bool formula_bounded(const struct formula *self) {
    return self->l >= 0.0 && self->l <= 1.0 && self->a >= 0.0 && self->a <= 1.0 && self->c0 >= 0.0
           && self->c0 + self->c1 >= 0.0 && self->n >= 1 && self->n <= 8;
}

// dial.rs:103-105
bool dial_follows(struct slice text) {
    return slice_contains(text, PROPERTY);
}

// The context of `dial_resolved`: the caller's dial reader.
struct resolved_at {
    struct f64_option (*at)(void *context, struct slice);
    void *context;
};

// dial.rs:110-112
static struct slice_option dial_resolved_side(void *context, size_t index, struct formula formula,
                                              struct slice dial) {
    (void)index;
    struct resolved_at *reader = context;
    struct f64_option v = reader->at(reader->context, dial);
    if (!v.some)
        return (struct slice_option){};
    struct wide colour = formula_at(&formula, v.value);
    return (struct slice_option){true, wide_css(&colour)};
}

// dial.rs:110-112
struct slice_option dial_resolved(struct slice text, struct f64_option (*at)(void *context, struct slice),
                                  void *context) {
    struct resolved_at reader = {at, context};
    return dial_replaced(text, dial_resolved_side, &reader);
}

// dial.rs:124-126, 138-140: a side's text for one half of a pair, or the half's own text.
static struct slice dial_half(struct slice text, size_t index,
                              struct slice_option (*side)(void *context, size_t, struct formula,
                                                          struct slice),
                              void *context) {
    struct slice trimmed = slice_trim(text);
    struct formula_slice_pair_option parsed = formula_parse(trimmed);
    if (parsed.some) {
        struct slice_option out = side(context, index, parsed.value.first, parsed.value.second);
        if (out.some)
            return out.value;
    }
    return trimmed;
}

// dial.rs:116-143
struct slice_option dial_replaced(struct slice text,
                                  struct slice_option (*side)(void *context, size_t, struct formula,
                                                              struct slice),
                                  void *context) {
    if (!dial_follows(text))
        return (struct slice_option){};
    struct slice inner = {}, pair = {};
    if (!(slice_strip_prefix(text, TEXT("light-dark("), &inner)
          && slice_strip_suffix(inner, TEXT(")"), &pair))) {
        struct formula_slice_pair_option parsed = formula_parse(text);
        if (!parsed.some)
            return (struct slice_option){};
        return side(context, 0, parsed.value.first, parsed.value.second);
    }
    int32_t depth = 0;
    uint32_t comma = NONE;
    for (uint32_t i = 0; i < pair.length;) {
        uint32_t at = i, c = next_code_point(pair, &i);
        depth += (c == '(') - (c == ')');
        if (c == ',' && depth == 0) {
            comma = at;
            break;
        }
    }
    if (comma == NONE)
        return (struct slice_option){};
    struct slice light = dial_half(slice_to(pair, comma), 0, side, context);
    struct slice dark = dial_half(slice_from(pair, comma + 1), 1, side, context);
    return (struct slice_option){true, format("light-dark({}, {})", light, dark)};
}

// dial.rs:145-150
bool dial_is_name(struct slice dial) {
    if (!dial.length)
        return false;
    uint8_t first = dial.at[0];
    if (!(is_ascii_letter(first) || first == '_'))
        return false;
    for (uint32_t i = 0; i < dial.length; i++) {
        uint8_t c = dial.at[i];
        if (!(is_ascii_alphanumeric(c) || c == '_' || c == '-'))
            return false;
    }
    return true;
}

// dial.rs:152-155
bool dial_eat(struct slice *rest, struct slice token) {
    return slice_strip_prefix(*rest, token, rest);
}

// dial.rs:157-161
struct f64_option dial_number(struct slice *rest) {
    uint32_t end = 0;
    while (end < rest->length && rest->at[end] != ' ' && rest->at[end] != ')')
        end++;
    if (end == rest->length)
        return (struct f64_option){};
    struct slice word = slice_to(*rest, end);
    *rest = slice_from(*rest, end);
    return num_css_f64(word);
}

// The number that `dial_number` reads, or false.
static bool take_number(struct slice *rest, double *out) {
    struct f64_option n = dial_number(rest);
    *out = n.value;
    return n.some;
}

// `x as u8` for a double: saturating, NaN as 0, fractions dropped.
static uint8_t saturating_u8(double x) {
    if (!(x > 0.0))
        return 0;
    if (x >= 255.0)
        return 255;
    return (uint8_t)x;
}

// dial.rs:163-168
struct slice_option dial(struct slice *rest) {
    if (!dial_eat(rest, PROPERTY))
        return (struct slice_option){};
    struct slice name = {}, tail = {};
    if (!slice_split_once(*rest, TEXT(")"), &name, &tail))
        return (struct slice_option){};
    *rest = tail;
    return (struct slice_option){true, name};
}

// dial.rs:171-231
struct formula_slice_pair_option color_dial_oklch(struct slice *rest) {
    struct formula_slice_pair_option none = {};
    double l = 0.0, c0 = 0.0, c1 = 0.0, peak = 0.0, k = 0.0, a = 1.0;
    uint8_t n = 1;
    if (!dial_eat(rest, TEXT("oklch(")))
        return none;
    if (!take_number(rest, &l))
        return none;
    if (!dial_eat(rest, TEXT(" ")))
        return none;
    if (dial_eat(rest, TEXT("calc("))) {
        if (!take_number(rest, &c0))
            return none;
        if (!dial_eat(rest, TEXT(" + ")))
            return none;
        if (!take_number(rest, &c1))
            return none;
        if (!dial_eat(rest, TEXT(" * ")))
            return none;
        bool power = dial_eat(rest, TEXT("pow("));
        if (!dial_eat(rest, TEXT("max(0, cos((")))
            return none;
        if (!dial(rest).some)
            return none;
        if (!dial_eat(rest, TEXT(" - ")))
            return none;
        if (!take_number(rest, &peak))
            return none;
        if (!dial_eat(rest, TEXT(") * 1deg))")))
            return none;
        if (power) {
            if (!dial_eat(rest, TEXT(", ")))
                return none;
            // A power that is no such number prints otherwise, so is refused.
            double power_value = 0.0;
            if (!take_number(rest, &power_value))
                return none;
            n = saturating_u8(power_value);
            if (!dial_eat(rest, TEXT(")")))
                return none;
        }
        if (!dial_eat(rest, TEXT(")")))
            return none;
    } else {
        if (!take_number(rest, &c0))
            return none;
    }
    if (!dial_eat(rest, TEXT(" ")))
        return none;
    struct slice name = {};
    if (dial_eat(rest, TEXT("calc("))) {
        struct slice_option named = dial(rest);
        if (!named.some)
            return none;
        name = named.value;
        double sign = 1.0;
        if (dial_eat(rest, TEXT(" - ")))
            sign = -1.0;
        else if (!dial_eat(rest, TEXT(" + ")))
            return none;
        double magnitude = 0.0;
        if (!take_number(rest, &magnitude))
            return none;
        k = sign * magnitude;
        if (!dial_eat(rest, TEXT(")")))
            return none;
    } else {
        struct slice_option named = dial(rest);
        if (!named.some)
            return none;
        name = named.value;
    }
    if (dial_eat(rest, TEXT(" / "))) {
        if (!take_number(rest, &a))
            return none;
    }
    if (!dial_eat(rest, TEXT(")")))
        return none;
    struct formula formula = {
        .l = l,
        .a = a,
        .c0 = c0,
        .c1 = c1,
        .peak = peak,
        .n = n,
        .hue = {.kind = HUE_OWN, .own = k},
    };
    return (struct formula_slice_pair_option){true, {formula, name}};
}
