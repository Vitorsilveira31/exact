// forma/src/color_fn/dial.rs
#include "../forma.h"

struct item_list_option dial_one(const struct item *item, struct slice f);
struct formula_option dial_formula(double l, double a, struct f64_f64_f64_u8_tuple arg2, double k);

static bool dial_is_op(const struct item *item, uint32_t op) {
    return item->kind == ITEM_OP && item->op == op;
}

// f64::clamp(0.0, 1.0): a NaN stays NaN, as in Rust.
static double dial_clamp_unit(double x) {
    return x < 0.0 ? 0.0 : x > 1.0 ? 1.0 : x;
}

// dial.rs:9-15
struct fold_runtime_dial_option dial_named(const struct item *item, struct fold_names *names) {
    if (item->kind == ITEM_IDENT)
        return names->runtime(names->self, item->ident);
    if (item->kind == ITEM_FUNC) {
        EACH (arg, item->func.args)
            EACH (i, *arg) {
                struct fold_runtime_dial_option found = dial_named(i, names);
                if (found.some)
                    return found;
            }
    }
    return (struct fold_runtime_dial_option){};
}

// dial.rs:37-39
bool dial_form_is_dial(struct dial_form *self, const struct item *item) {
    if (item->kind != ITEM_IDENT)
        return false;
    struct fold_runtime_dial_option found = self->names->runtime(self->names->self, item->ident);
    return found.some && found.value.index == self->dial.index;
}

// dial.rs:41-43
bool dial_form_follows(struct dial_form *self, struct item_list items) {
    EACH (i, items)
        if (dial_named(i, self->names).some)
            return true;
    return false;
}

// dial.rs:46-55
bool dial_form_constant(struct dial_form *self, struct item_list items, struct f64_option *out,
                        struct fold_error *error) {
    *out = (struct f64_option){};
    if (dial_form_follows(self, items))
        return true;
    struct color_fn_num num = {};
    if (!color_fn_sum(items, &NO_CHANNELS, self->names, &num, error))
        return false;
    if (num.kind != COLOR_FN_NUM_N)
        return true;
    if (!color_fn_finite_components(LIST_OF(struct f64_list, num.n), error))
        return false;
    *out = (struct f64_option){true, num.n};
    return true;
}

// dial.rs:59-64
bool dial_form_term(struct dial_form *self, struct item_list items, struct f64_option *out,
                    struct fold_error *error) {
    *out = (struct f64_option){};
    EACH (i, items)
        if (dial_is_op(i, '+') || dial_is_op(i, '-'))
            return true;
    return dial_form_constant(self, items, out, error);
}

// dial.rs:67-76
bool dial_form_moved(struct dial_form *self, struct item_list items, struct f64_option *out,
                     struct fold_error *error) {
    *out = (struct f64_option){};
    if (items.count < 2 || (!dial_is_op(&items.at[1], '+') && !dial_is_op(&items.at[1], '-')))
        return true;
    if (!dial_form_is_dial(self, &items.at[0]))
        return true;
    struct f64_option by = {};
    if (!dial_form_term(self, SUBLIST(items, 2, items.count), &by, error))
        return false;
    if (!by.some)
        return true;
    double sign = dial_is_op(&items.at[1], '-') ? 0.0 - by.value : by.value;
    *out = (struct f64_option){true, sign};
    return true;
}

// dial.rs:79-84
bool dial_form_hue(struct dial_form *self, const struct item *item, struct f64_option *out,
                   struct fold_error *error) {
    if (item->kind == ITEM_FUNC && slice_is(item->func.name, "calc") && item->func.args.count == 1)
        return dial_form_moved(self, item->func.args.at[0], out, error);
    *out = dial_form_is_dial(self, item) ? (struct f64_option){true, 0.0} : (struct f64_option){};
    return true;
}

// dial.rs:88-126
bool dial_form_lobe(struct dial_form *self, const struct item *item, struct f64_f64_f64_u8_tuple_option *out,
                    struct fold_error *error) {
    *out = (struct f64_f64_f64_u8_tuple_option){};
    struct item_list_option calc_option = dial_one(item, TEXT("calc"));
    if (!calc_option.some)
        return true;
    struct item_list calc = calc_option.value;
    uint32_t plus = calc.count;
    for (uint32_t i = calc.count; i-- > 0;) {
        if (dial_is_op(&calc.at[i], '+')) {
            plus = i;
            break;
        }
    }
    if (plus == calc.count)
        return true;
    struct item_list tail = SUBLIST(calc, plus + 1, calc.count);
    if (tail.count < 2 || !dial_is_op(&tail.at[tail.count - 2], '*'))
        return true;
    struct item_list by = SUBLIST(tail, 0, tail.count - 2);
    const struct item *lobe = &tail.at[tail.count - 1];

    struct f64_option c0 = {};
    if (!dial_form_constant(self, SUBLIST(calc, 0, plus), &c0, error))
        return false;
    if (!c0.some)
        return true;
    struct f64_option c1 = {};
    if (!dial_form_term(self, by, &c1, error))
        return false;
    if (!c1.some)
        return true;

    const struct item *max = lobe;
    double n = 1.0;
    if (lobe->kind == ITEM_FUNC && slice_is(lobe->func.name, "pow")) {
        struct item_list_list args = lobe->func.args;
        if (args.count != 2 || args.at[0].count != 1)
            return true;
        max = &args.at[0].at[0];
        struct f64_option exponent = {};
        if (!dial_form_constant(self, args.at[1], &exponent, error))
            return false;
        if (!exponent.some)
            return true;
        n = exponent.value;
    }

    if (max->kind != ITEM_FUNC)
        return true;
    struct slice f = max->func.name;
    struct item_list_list max_args = max->func.args;
    if (max_args.count != 2)
        return true;
    struct item_list zero = max_args.at[0];
    struct item_list cos = max_args.at[1];
    if (cos.count != 1)
        return true;
    struct item_list_option cos_args = dial_one(&cos.at[0], TEXT("cos"));
    if (!cos_args.some)
        return true;
    struct item_list cos_items = cos_args.value;
    if (cos_items.count != 3 || !dial_is_op(&cos_items.at[1], '*') || cos_items.at[2].kind != ITEM_DIM
        || cos_items.at[2].dim.value != 1.0)
        return true;
    struct slice unit = cos_items.at[2].dim.unit;
    struct item_list_option from_option = dial_one(&cos_items.at[0], TEXT(""));
    if (!from_option.some)
        return true;
    struct item_list from = from_option.value;
    bool minus = from.count > 1 && dial_is_op(&from.at[1], '-');
    struct f64_option moved = {};
    if (!dial_form_moved(self, from, &moved, error))
        return false;
    if (!moved.some)
        return true;
    double peak = 0.0 - moved.value;
    bool whole = 1.0 <= n && n <= 8.0 && n - trunc(n) == 0.0;
    struct f64_option zero_value = {};
    if (!dial_form_constant(self, zero, &zero_value, error))
        return false;
    bool is_zero = zero_value.some && zero_value.value == 0.0;

    if (!(slice_is(f, "max") && is_zero && slice_is(unit, "deg") && minus && whole))
        return true;
    *out = (struct f64_f64_f64_u8_tuple_option){true, {c0.value, c1.value, peak, (uint8_t)n}};
    return true;
}

// dial.rs:129-151
bool dial_form_oklch(struct dial_form *self, struct item_list_list args, struct slice text,
                     struct formula_option *out, struct fold_error *error) {
    *out = (struct formula_option){};
    if (args.count != 1)
        return true;
    struct item_list_item_ref_pair channels = {};
    if (!color_fn_channels(args.at[0], text, &channels, error))
        return false;
    struct item_list main = channels.first;
    const struct item *alpha = channels.second;
    if (dial_form_follows(self, SUBLIST(main, 0, 1)) || (alpha && dial_named(alpha, self->names).some))
        return true;

    double l = 0.0;
    if (!color_fn_component(&main.at[0],
                            (struct color_fn_slot){.kind = COLOR_FN_SLOT_CHANNEL, .channel = 1.0},
                            &NO_CHANNELS, self->names, &l, error))
        return false;
    double a = 1.0;
    if (alpha
        && !color_fn_component(alpha, (struct color_fn_slot){.kind = COLOR_FN_SLOT_CHANNEL, .channel = 1.0},
                               &NO_CHANNELS, self->names, &a, error))
        return false;
    struct f64_option hue = {};
    if (!dial_form_hue(self, &main.at[2], &hue, error))
        return false;
    if (!hue.some)
        return true;

    struct f64_f64_f64_u8_tuple chroma = {};
    if (dial_named(&main.at[1], self->names).some) {
        struct f64_f64_f64_u8_tuple_option lobe = {};
        if (!dial_form_lobe(self, &main.at[1], &lobe, error))
            return false;
        if (!lobe.some)
            return true;
        chroma = lobe.value;
    } else {
        // As CSS reads a constant chroma, a negative one is 0.
        double c = 0.0;
        if (!color_fn_component(&main.at[1],
                                (struct color_fn_slot){.kind = COLOR_FN_SLOT_CHANNEL, .channel = 0.4},
                                &NO_CHANNELS, self->names, &c, error))
            return false;
        chroma = (struct f64_f64_f64_u8_tuple){fmax(c, 0.0), 0.0, 0.0, 1};
    }
    *out = dial_formula(l, a, chroma, hue.value);
    return true;
}

// dial.rs:155-160
struct item_list_option dial_one(const struct item *item, struct slice f) {
    if (item->kind == ITEM_FUNC && slice_equal(item->func.name, f) && item->func.args.count == 1)
        return (struct item_list_option){true, item->func.args.at[0]};
    return (struct item_list_option){};
}

// dial.rs:164-176
struct formula_option dial_formula(double l, double a, struct f64_f64_f64_u8_tuple arg2, double k) {
    double c0 = arg2.first;
    double c1 = arg2.second;
    double peak = arg2.third;
    uint8_t n = arg2.fourth;
    if (c1 == 0.0) {
        peak = 0.0;
        n = 1;
    }
    // CSS text has no -0, and adding 0 makes one 0.
    if (!(c0 >= 0.0 && c0 + c1 >= 0.0))
        return (struct formula_option){};
    return (struct formula_option){true,
                                   {
                                       .l = dial_clamp_unit(l) + 0.0,
                                       .a = dial_clamp_unit(a) + 0.0,
                                       .c0 = c0 + 0.0,
                                       .c1 = c1 + 0.0,
                                       .peak = peak + 0.0,
                                       .n = n,
                                       .hue = {.kind = HUE_OWN, .own = k + 0.0},
                                   }};
}

// dial.rs:179-195
bool color_fn_dial_oklch(struct fold_runtime_dial dial, struct item_list_list args, struct slice text,
                         struct fold_names *names, struct fold_folded *out, struct fold_error *error) {
    size_t index = dial.index;
    struct dial_form form = {dial, names};
    struct formula_option read = {};
    if (!dial_form_oklch(&form, args, text, &read, error))
        return false;
    if (read.some) {
        *out = (struct fold_folded){.kind = FOLD_FOLDED_ONE,
                                    .one = {.kind = HALF_DIAL, .dial = fold_follow_new(read.value, dial)}};
        return true;
    }
    *error = names->runtime_use(names->self, index, false);
    return false;
}
