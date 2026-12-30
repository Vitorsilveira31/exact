// forma/src/color_fn.rs
#include "forma.h"

static enum space color_fn_space_of(enum mix_space mix);
static void color_fn_push_canonical(struct builder *out, struct slice head, struct slice_option sub,
                                    struct f64_x3 c, bool pct_ch, double a);

// The value of a typed number, whatever its type.
static double color_fn_value(struct color_fn_num n) {
    switch (n.kind) {
    case COLOR_FN_NUM_N:
        return n.n;
    case COLOR_FN_NUM_ANGLE:
        return n.angle;
    case COLOR_FN_NUM_PCT:
        return n.pct;
    }
    UNREACHABLE("color_fn_num kind");
}

// A typed number of kind `kind` with value `v`.
static struct color_fn_num color_fn_of(enum color_fn_num_kind kind, double v) {
    switch (kind) {
    case COLOR_FN_NUM_N:
        return (struct color_fn_num){COLOR_FN_NUM_N, .n = v};
    case COLOR_FN_NUM_ANGLE:
        return (struct color_fn_num){COLOR_FN_NUM_ANGLE, .angle = v};
    case COLOR_FN_NUM_PCT:
        return (struct color_fn_num){COLOR_FN_NUM_PCT, .pct = v};
    }
    UNREACHABLE("color_fn_num kind");
}

// Rust's f64::rem_euclid.
static double color_fn_rem_euclid(double a, double b) {
    double r = fmod(a, b);
    return r < 0.0 ? r + fabs(b) : r;
}

static struct color_fn_slot color_fn_channel(double v) {
    return (struct color_fn_slot){COLOR_FN_SLOT_CHANNEL, .channel = v};
}

static struct color_fn_slot color_fn_hue(void) {
    return (struct color_fn_slot){COLOR_FN_SLOT_HUE};
}

// `not()` of a colour that is not one.
static bool color_fn_not(struct slice text, struct fold_error *error) {
    return fold_fail(TEXT("forma-kind"), format("`{}` is not a colour", text), error);
}

// color_fn.rs:31-36
struct fold_error color_fn_syntax(struct slice message) {
    return (struct fold_error){TEXT("forma-syntax"), message};
}

// color_fn.rs:48-53
const struct channels NO_CHANNELS = {
    {{TEXT(""), TEXT(""), TEXT("")}},
    {},
    {},
    {},
};

// color_fn.rs:56-70
struct f64_fold_error_result_option channels_get(const struct channels *self, struct slice word) {
    struct f64_fold_error_result_option out = {};
    if (slice_equal_ignore_case(word, TEXT("alpha"))) {
        if (self->alpha.some) {
            out.some = true;
            out.value.ok = true;
            out.value.value = self->alpha.value;
        }
        return out;
    }
    for (uint32_t i = 0; i < 3; i++) {
        if (!self->names.at[i].length || !slice_equal_ignore_case(self->names.at[i], word))
            continue;
        out.some = true;
        if (self->missing.at[i]) {
            out.value.ok = false;
            out.value.error = color_fn_syntax(format("`{}` is missing (powerless) in an achromatic colour, "
                                                     "which is not folded yet; write its value",
                                                     word));
        } else {
            out.value.ok = true;
            out.value.value = self->values.at[i];
        }
        return out;
    }
    return out;
}

// color_fn.rs:73-75
bool color_fn_is_math(struct slice f) {
    return slice_in(f, "calc", "min", "max", "clamp", "");
}

// color_fn.rs:77-83
bool color_fn_finite_components(struct f64_list values, struct fold_error *error) {
    for (uint32_t i = 0; i < values.count; i++) {
        if (!isfinite(values.at[i])) {
            *error = color_fn_syntax(TEXT("a component that is not finite"));
            return false;
        }
    }
    return true;
}

// color_fn.rs:87-112
bool color_fn_component(const struct item *item, struct color_fn_slot slot, const struct channels *ch,
                        struct fold_names *names, double *out, struct fold_error *error) {
    struct color_fn_num value = {};
    TRY(color_fn_operand(item, ch, names, &value, error));
    if (value.kind == COLOR_FN_NUM_PCT && slot.kind == COLOR_FN_SLOT_CHANNEL)
        value = color_fn_of(COLOR_FN_NUM_N, value.pct / 100.0 * slot.channel);
    bool number = value.kind == COLOR_FN_NUM_N && slot.kind != COLOR_FN_SLOT_PERCENTAGE;
    bool angle = value.kind == COLOR_FN_NUM_ANGLE && slot.kind == COLOR_FN_SLOT_HUE;
    bool pct = value.kind == COLOR_FN_NUM_PCT && slot.kind == COLOR_FN_SLOT_PERCENTAGE;
    if (number || angle || pct) {
        double v = color_fn_value(value);
        TRY(color_fn_finite_components((struct f64_list){&v, 1, 1}, error));
        *out = v;
        return true;
    }
    if (value.kind == COLOR_FN_NUM_ANGLE) {
        *error = color_fn_syntax(TEXT("an angle where a colour takes a number"));
    } else if (value.kind == COLOR_FN_NUM_PCT) {
        *error = color_fn_syntax(TEXT("a percentage where a hue takes a number or an angle"));
    } else {
        *error = color_fn_syntax(TEXT("a number where `color-mix()` takes a percentage"));
    }
    return false;
}

// color_fn.rs:116-143
bool color_fn_operand(const struct item *item, const struct channels *ch, struct fold_names *names,
                      struct color_fn_num *out, struct fold_error *error) {
    if (item->kind == ITEM_NUMBER) {
        *out = color_fn_of(COLOR_FN_NUM_N, item->number);
        return true;
    }
    if (item->kind == ITEM_PERCENT) {
        *out = color_fn_of(COLOR_FN_NUM_PCT, item->percent);
        return true;
    }
    if (item->kind == ITEM_DIM) {
        double n = item->dim.value;
        struct slice unit = item->dim.unit;
        double angle;
        if (slice_is(unit, "deg")) {
            angle = n;
        } else if (slice_is(unit, "grad")) {
            angle = n * 0.9;
        } else if (slice_is(unit, "rad")) {
            angle = n * (180.0 / 3.14159265358979323846);
        } else if (slice_is(unit, "turn")) {
            angle = n * 360.0;
        } else {
            return fold_fail(TEXT("forma-syntax"), format("`{}{}`: a length in a colour", n, unit), error);
        }
        *out = color_fn_of(COLOR_FN_NUM_ANGLE, angle);
        return true;
    }
    if (item->kind == ITEM_IDENT) {
        struct slice w = item->ident;
        if (slice_equal_ignore_case(w, TEXT("none")))
            return fold_fail(TEXT("forma-syntax"),
                             TEXT("a missing component (`none`) is not folded yet; write its value"), error);
        struct f64_fold_error_result_option got = channels_get(ch, w);
        if (got.some) {
            if (!got.value.ok) {
                *error = got.value.error;
                return false;
            }
            *out = color_fn_of(COLOR_FN_NUM_N, got.value.value);
            return true;
        }
        struct fold_named named = {};
        TRY(names->named(names->self, w, &named, error));
        if (named.kind != FOLD_NAMED_NUMBER)
            return fold_fail(TEXT("forma-kind"), format("`{}` is not a number here", w), error);
        *out = color_fn_of(COLOR_FN_NUM_N, named.number);
        return true;
    }
    if (item->kind == ITEM_FUNC && color_fn_is_math(item->func.name))
        return color_fn_math(item->func.name, item->func.args, ch, names, out, error);
    *error = color_fn_syntax(TEXT("not a number"));
    return false;
}

// color_fn.rs:146-185
bool color_fn_math(struct slice f, struct item_list_list args, const struct channels *ch,
                   struct fold_names *names, struct color_fn_num *out, struct fold_error *error) {
    // Evaluate every operand before checking types and arity so its diagnostic wins.
    struct color_fn_num *each = allocate(args.count * sizeof *each);
    for (uint32_t i = 0; i < args.count; i++)
        TRY(color_fn_sum(args.at[i], ch, names, &each[i], error));
    for (uint32_t i = 1; i < args.count; i++) {
        if (each[i].kind != each[0].kind) {
            *error = color_fn_syntax(format("`{}()` over values of different types", f));
            return false;
        }
    }
    if (slice_in(f, "calc", "") && args.count == 1) {
        *out = each[0];
        return true;
    }
    if (slice_is(f, "min") && args.count >= 1) {
        double m = INFINITY;
        for (uint32_t i = 0; i < args.count; i++)
            m = fmin(m, color_fn_value(each[i]));
        *out = color_fn_of(each[0].kind, m);
        return true;
    }
    if (slice_is(f, "max") && args.count >= 1) {
        double m = -INFINITY;
        for (uint32_t i = 0; i < args.count; i++)
            m = fmax(m, color_fn_value(each[i]));
        *out = color_fn_of(each[0].kind, m);
        return true;
    }
    if (slice_is(f, "clamp") && args.count == 3) {
        double v = fmax(fmin(color_fn_value(each[1]), color_fn_value(each[2])), color_fn_value(each[0]));
        *out = color_fn_of(each[0].kind, v);
        return true;
    }
    return fold_fail(TEXT("forma-syntax"), format("`{}()` has the wrong number of arguments", f), error);
}

// Adds `t`, scaled by `sign`, to `total`, which is absent for the first term.
static bool color_fn_add(bool has_total, struct color_fn_num total, double sign, struct color_fn_num t,
                         struct color_fn_num *out, struct fold_error *error) {
    t = color_fn_scale(t, sign);
    if (!has_total) {
        *out = t;
        return true;
    }
    if (total.kind != t.kind) {
        *error = color_fn_syntax(TEXT("a sum of values of different types"));
        return false;
    }
    *out = color_fn_of(t.kind, color_fn_value(total) + color_fn_value(t));
    return true;
}

// color_fn.rs:190-235
bool color_fn_sum(struct item_list items, const struct channels *ch, struct fold_names *names,
                  struct color_fn_num *out, struct fold_error *error) {
    struct color_fn_num total = {}, term = {};
    bool has_total = false, has_term = false;
    double sign = 1.0;
    uint32_t pending = 0; // '*' or '/' waiting for its right operand; 0 for none
    for (uint32_t i = 0; i < items.count; i++) {
        const struct item *item = &items.at[i];
        if (item->kind == ITEM_OP && (item->op == '+' || item->op == '-') && !pending) {
            if (!has_term) {
                *error = color_fn_syntax(TEXT("an operator without an operand"));
                return false;
            }
            struct color_fn_num next = {};
            TRY(color_fn_add(has_total, total, sign, term, &next, error));
            total = next;
            has_total = true;
            has_term = false;
            sign = item->op == '-' ? -1.0 : 1.0;
        } else if (item->kind == ITEM_OP && item->op == '*' && has_term && !pending) {
            pending = '*';
        } else if (item->kind == ITEM_SLASH && has_term && !pending) {
            pending = '/';
        } else if (item->kind == ITEM_OP || item->kind == ITEM_SLASH) {
            *error = color_fn_syntax(TEXT("an operator without an operand"));
            return false;
        } else {
            struct color_fn_num v = {};
            TRY(color_fn_operand(item, ch, names, &v, error));
            uint32_t op = pending;
            pending = 0;
            if (!has_term && !op) {
                term = v;
            } else if (has_term && op == '*' && term.kind == COLOR_FN_NUM_N) {
                term = color_fn_scale(v, color_fn_value(term));
            } else if (has_term && op == '*' && v.kind == COLOR_FN_NUM_N) {
                term = color_fn_scale(term, color_fn_value(v));
            } else if (has_term && op == '/' && v.kind == COLOR_FN_NUM_N) {
                term = color_fn_scale(term, 1.0 / color_fn_value(v));
            } else if (has_term && op) {
                *error =
                    color_fn_syntax(TEXT("a product needs a number on one side, a quotient a number below"));
                return false;
            } else {
                *error = color_fn_syntax(TEXT("two operands without an operator"));
                return false;
            }
            has_term = true;
        }
    }
    if (pending || !has_term) {
        *error = color_fn_syntax(TEXT("an operator without an operand"));
        return false;
    }
    return color_fn_add(has_total, total, sign, term, out, error);
}

// color_fn.rs:237-243
struct color_fn_num color_fn_scale(struct color_fn_num n, double by) {
    return color_fn_of(n.kind, color_fn_value(n) * by);
}

// Builds a spec of one space: its three names and three slots.
static struct mix_space_slice_x3_color_fn_slot_x3_triple_option color_fn_spec_of(
    enum mix_space space, struct slice n0, struct slice n1, struct slice n2, struct color_fn_slot s0,
    struct color_fn_slot s1, struct color_fn_slot s2) {
    return (struct mix_space_slice_x3_color_fn_slot_x3_triple_option){
        true, {space, {{n0, n1, n2}}, {{s0, s1, s2}}}};
}

// color_fn.rs:247-263
struct mix_space_slice_x3_color_fn_slot_x3_triple_option color_fn_spec(struct slice name) {
    if (slice_in(name, "rgb", "rgba"))
        return color_fn_spec_of(MIX_SPACE_SRGB, TEXT("r"), TEXT("g"), TEXT("b"), color_fn_channel(255.0),
                                color_fn_channel(255.0), color_fn_channel(255.0));
    if (slice_in(name, "hsl", "hsla"))
        return color_fn_spec_of(MIX_SPACE_HSL, TEXT("h"), TEXT("s"), TEXT("l"), color_fn_hue(),
                                color_fn_channel(100.0), color_fn_channel(100.0));
    if (slice_is(name, "hwb"))
        return color_fn_spec_of(MIX_SPACE_HWB, TEXT("h"), TEXT("w"), TEXT("b"), color_fn_hue(),
                                color_fn_channel(100.0), color_fn_channel(100.0));
    if (slice_is(name, "lab"))
        return color_fn_spec_of(MIX_SPACE_LAB, TEXT("l"), TEXT("a"), TEXT("b"), color_fn_channel(100.0),
                                color_fn_channel(125.0), color_fn_channel(125.0));
    if (slice_is(name, "lch"))
        return color_fn_spec_of(MIX_SPACE_LCH, TEXT("l"), TEXT("c"), TEXT("h"), color_fn_channel(100.0),
                                color_fn_channel(150.0), color_fn_hue());
    if (slice_is(name, "oklab"))
        return color_fn_spec_of(MIX_SPACE_OKLAB, TEXT("l"), TEXT("a"), TEXT("b"), color_fn_channel(1.0),
                                color_fn_channel(0.4), color_fn_channel(0.4));
    if (slice_is(name, "oklch"))
        return color_fn_spec_of(MIX_SPACE_OKLCH, TEXT("l"), TEXT("c"), TEXT("h"), color_fn_channel(1.0),
                                color_fn_channel(0.4), color_fn_hue());
    return (struct mix_space_slice_x3_color_fn_slot_x3_triple_option){};
}

// color_fn.rs:266-278
struct mix_space_slice_x3_pair_option color_fn_color_space(struct slice id) {
    struct interpolation_size_pair_option parsed =
        interpolation_parse(LIST_OF(struct slice_list, TEXT("in"), id));
    if (!parsed.some)
        return (struct mix_space_slice_x3_pair_option){};
    enum mix_space space = parsed.value.first.space;
    switch (space) {
    case MIX_SPACE_HSL:
    case MIX_SPACE_HWB:
    case MIX_SPACE_LAB:
    case MIX_SPACE_LCH:
    case MIX_SPACE_OKLAB:
    case MIX_SPACE_OKLCH:
        return (struct mix_space_slice_x3_pair_option){};
    case MIX_SPACE_XYZ_D50:
    case MIX_SPACE_XYZ_D65:
        return (struct mix_space_slice_x3_pair_option){true, {space, {{TEXT("x"), TEXT("y"), TEXT("z")}}}};
    default:
        return (struct mix_space_slice_x3_pair_option){true, {space, {{TEXT("r"), TEXT("g"), TEXT("b")}}}};
    }
}

// color_fn.rs:281-297
// The result space of a mix or a relative colour (hsl and hwb are sRGB).
static enum space color_fn_space_of(enum mix_space mix) {
    switch (mix) {
    case MIX_SPACE_SRGB:
    case MIX_SPACE_HSL:
    case MIX_SPACE_HWB:
        return SPACE_SRGB;
    case MIX_SPACE_SRGB_LINEAR:
        return SPACE_SRGB_LINEAR;
    case MIX_SPACE_DISPLAY_P3:
        return SPACE_DISPLAY_P3;
    case MIX_SPACE_DISPLAY_P3_LINEAR:
        return SPACE_DISPLAY_P3_LINEAR;
    case MIX_SPACE_A98_RGB:
        return SPACE_A98_RGB;
    case MIX_SPACE_PROPHOTO_RGB:
        return SPACE_PROPHOTO_RGB;
    case MIX_SPACE_REC2020:
        return SPACE_REC2020;
    case MIX_SPACE_LAB:
        return SPACE_LAB;
    case MIX_SPACE_OKLAB:
        return SPACE_OKLAB;
    case MIX_SPACE_XYZ_D50:
        return SPACE_XYZ_D50;
    case MIX_SPACE_XYZ_D65:
        return SPACE_XYZ_D65;
    case MIX_SPACE_LCH:
        return SPACE_LCH;
    case MIX_SPACE_OKLCH:
        return SPACE_OKLCH;
    }
    UNREACHABLE("mix_space");
}

// color_fn.rs:300-305
struct f64_x3 color_fn_components(struct wide w, enum mix_space space) {
    if (color_fn_in_own_space(w, space))
        return w.c;
    return mix_space_from_linear_srgb(space, wide_linear_srgb(&w));
}

// color_fn.rs:309-311
bool color_fn_in_own_space(struct wide w, enum mix_space space) {
    return mix_space_own(space) == w.space;
}

// color_fn.rs:316-332
bool color_fn_wide_from(enum mix_space space, struct f64_x3 c, double alpha, struct half *out,
                        struct fold_error *error) {
    if (space == MIX_SPACE_HSL || space == MIX_SPACE_HWB) {
        // Even finite channels can overflow on the way back to sRGB.
        struct f64_x3 rgb = mix_space_from_linear_srgb(MIX_SPACE_SRGB, mix_space_to_linear_srgb(space, c));
        TRY(color_fn_finite_components((struct f64_list){rgb.at, 3, 3}, error));
        c = rgb;
    } else if (space == MIX_SPACE_LCH || space == MIX_SPACE_OKLCH) {
        c.at[2] = color_fn_rem_euclid(c.at[2], 360.0);
    }
    double clamped = alpha < 0.0 ? 0.0 : alpha > 1.0 ? 1.0 : alpha;
    *out = (struct half){HALF_WIDE, .wide = wide_new(color_fn_space_of(space), c, clamped)};
    return true;
}

// color_fn.rs:335-352
bool color_fn_channels(struct item_list items, struct slice text, struct item_list_item_ref_pair *out,
                       struct fold_error *error) {
    uint32_t slash = items.count;
    for (uint32_t i = 0; i < items.count; i++) {
        if (items.at[i].kind == ITEM_SLASH) {
            slash = i;
            break;
        }
    }
    struct item_list body = items;
    const struct item *alpha = nullptr;
    if (slash < items.count) {
        if (items.count - slash != 2) {
            *error = color_fn_syntax(format("`{}`: one alpha after `/`", text));
            return false;
        }
        body = SUBLIST(items, 0, slash);
        alpha = &items.at[slash + 1];
    }
    if (body.count != 3) {
        *error = color_fn_syntax(format("`{}`: three channels and an optional `/ alpha`", text));
        return false;
    }
    *out = (struct item_list_item_ref_pair){body, alpha};
    return true;
}

// color_fn.rs:354-382
static void color_fn_push_canonical(struct builder *out, struct slice head, struct slice_option sub,
                                    struct f64_x3 c, bool pct_ch, double a) {
    put(out, head);
    put_byte(out, '(');
    if (sub.some) {
        put(out, sub.value);
        put_byte(out, ' ');
    }
    js_push_js(c.at[0], out);
    put_byte(out, ' ');
    js_push_js(c.at[1], out);
    if (pct_ch)
        put_byte(out, '%');
    put_byte(out, ' ');
    js_push_js(c.at[2], out);
    if (pct_ch)
        put_byte(out, '%');
    put(out, TEXT(" / "));
    js_push_js(a, out);
    put_byte(out, ')');
}

// color_fn.rs:388-507
bool color_fn_absolute(struct slice name, struct item_list_list args, struct slice text,
                       struct fold_names *names, struct fold_folded *out, struct fold_error *error) {
    if (slice_is(name, "oklch")) {
        for (uint32_t i = 0; i < args.count; i++) {
            for (uint32_t j = 0; j < args.at[i].count; j++) {
                struct fold_runtime_dial_option dial = dial_named(&args.at[i].at[j], names);
                if (dial.some)
                    return color_fn_dial_oklch(dial.value, args, text, names, out, error);
            }
        }
    }
    enum mix_space space = MIX_SPACE_SRGB;
    struct color_fn_slot slots[3] = {};
    const struct item *main_items[3] = {};
    const struct item *alpha = nullptr;
    struct slice_option color_id = {};
    if (slice_is(name, "color")) {
        if (args.count != 1)
            return color_fn_not(text, error);
        struct item_list arg = args.at[0];
        if (!arg.count || arg.at[0].kind != ITEM_IDENT)
            return color_fn_not(text, error);
        struct slice id = arg.at[0].ident;
        struct item_list rest = SUBLIST(arg, 1, arg.count);
        if (color_fn_hdr_space(id).some) {
            struct item_list_item_ref_pair parts = {};
            TRY(color_fn_channels(rest, text, &parts, error));
            struct f64_x3 c = {};
            for (uint32_t i = 0; i < 3; i++)
                TRY(color_fn_component(&parts.first.at[i], color_fn_channel(1.0), &NO_CHANNELS, names,
                                       &c.at[i], error));
            double a = 1.0;
            if (parts.second)
                TRY(color_fn_component(parts.second, color_fn_channel(1.0), &NO_CHANNELS, names, &a, error));
            struct builder canonical = {};
            color_fn_push_canonical(&canonical, TEXT("color"), (struct slice_option){true, id}, c, false, a);
            struct color_parsed_option parsed = color_parse(built(&canonical));
            if (parsed.some && parsed.value.kind == COLOR_PARSED_WIDE) {
                *out = (struct fold_folded){FOLD_FOLDED_ONE, .one = {HALF_WIDE, .wide = parsed.value.wide}};
                return true;
            }
            return color_fn_not(text, error);
        }
        struct mix_space_slice_x3_pair_option cs = color_fn_color_space(id);
        if (!cs.some)
            return fold_fail(TEXT("forma-syntax"), format("`{}` is not a `color()` space", id), error);
        struct item_list_item_ref_pair parts = {};
        TRY(color_fn_channels(rest, text, &parts, error));
        space = cs.value.first;
        for (uint32_t i = 0; i < 3; i++) {
            slots[i] = color_fn_channel(1.0);
            main_items[i] = &parts.first.at[i];
        }
        alpha = parts.second;
        color_id = (struct slice_option){true, id};
    } else {
        struct mix_space_slice_x3_color_fn_slot_x3_triple_option sp = color_fn_spec(name);
        if (!sp.some) {
            *error = color_fn_syntax(format("`{}()`", name));
            return false;
        }
        space = sp.value.first;
        for (uint32_t i = 0; i < 3; i++)
            slots[i] = sp.value.third.at[i];
        if (args.count == 1) {
            struct item_list_item_ref_pair parts = {};
            TRY(color_fn_channels(args.at[0], text, &parts, error));
            for (uint32_t i = 0; i < 3; i++)
                main_items[i] = &parts.first.at[i];
            alpha = parts.second;
        } else if ((args.count == 3 || args.count == 4) && slice_in(name, "rgb", "rgba", "hsl", "hsla")) {
            // CSS's legacy comma syntax: rgb() and hsl() only, one item each.
            for (uint32_t i = 0; i < 3; i++) {
                if (args.at[i].count != 1)
                    return color_fn_not(text, error);
                main_items[i] = &args.at[i].at[0];
            }
            if (args.count == 4) {
                if (args.at[3].count != 1)
                    return color_fn_not(text, error);
                alpha = &args.at[3].at[0];
            }
            // Typed after calc(): rgb() all numbers or all percentages, hsl() percentages after its hue.
            bool pct[3] = {};
            for (uint32_t i = 0; i < 3; i++) {
                struct color_fn_num v = {};
                TRY(color_fn_operand(main_items[i], &NO_CHANNELS, names, &v, error));
                pct[i] = v.kind == COLOR_FN_NUM_PCT;
            }
            bool legal;
            if (slice_starts(name, TEXT("rgb")))
                legal = (!pct[0] && !pct[1] && !pct[2]) || (pct[0] && pct[1] && pct[2]);
            else
                legal = pct[1] && pct[2];
            if (!legal)
                return color_fn_not(text, error);
        } else {
            return color_fn_not(text, error);
        }
    }
    struct f64_x3 c = {};
    for (uint32_t i = 0; i < 3; i++)
        TRY(color_fn_component(main_items[i], slots[i], &NO_CHANNELS, names, &c.at[i], error));
    double a = 1.0;
    if (alpha)
        TRY(color_fn_component(alpha, color_fn_channel(1.0), &NO_CHANNELS, names, &a, error));
    // `hsl()` caps a percentage in the comma syntax and in Chrome's fast path (see `exact_color`). Any other form
    // is written with numbers, which it does not cap.
    bool capped = args.count > 1
                  || (main_items[1]->kind == ITEM_PERCENT && main_items[2]->kind == ITEM_PERCENT
                      && main_items[0]->kind != ITEM_FUNC
                      && !(alpha && (alpha->kind == ITEM_FUNC || alpha->kind == ITEM_PERCENT)));
    bool pct_ch = space == MIX_SPACE_HWB || (space == MIX_SPACE_HSL && capped);
    struct builder canonical = {};
    color_fn_push_canonical(&canonical, name, color_id, c, pct_ch, a);
    struct color_parsed_option parsed = color_parse(built(&canonical));
    // The unquantised colour as written, which a further fold starts from: `hsl()` and `hwb()` in their own components.
    if (parsed.some && parsed.value.kind == COLOR_PARSED_LEGACY) {
        *out = (struct fold_folded){
            FOLD_FOLDED_ONE,
            .one = {HALF_LEGACY, .legacy = {parsed.value.legacy.srgb, parsed.value.legacy.wide}}};
        return true;
    }
    if (parsed.some && parsed.value.kind == COLOR_PARSED_WIDE) {
        *out = (struct fold_folded){FOLD_FOLDED_ONE, .one = {HALF_WIDE, .wide = parsed.value.wide}};
        return true;
    }
    return color_fn_not(text, error);
}
