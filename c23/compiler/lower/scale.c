// contract/lower/src/scale.rs
#include "lower.h"

static struct slice_slice_pair_list_option scale_by_column(enum measure_kind kind, struct slice v);

// scale.rs:12-14
void scale_declare(struct lower_cx *cx, struct slice_list names) {
    cx->scale_declared = names;
}

// scale.rs:21-38
struct slice_list_option scale_values(struct lower_cx *cx, struct slice text) {
    text = slice_trim(text);
    const struct scale_row *row = scale_row(text);
    if (!row)
        return (struct slice_list_option){};
    EACH (declared, cx->scale_declared)
        if (slice_equal(*declared, text))
            return (struct slice_list_option){};
    struct slice_list values = {};
    EACH (column, COLUMNS) {
        if (column->second == METRICS_COLUMN_TERMINAL)
            continue;
        struct slice v = scale_css(scale_cell(row, column->second).value);
        if (!slice_list_has(values, v))
            PUSH(&values, v);
    }
    return (struct slice_list_option){true, values};
}

// scale.rs:45-54
struct slice_f32_pair_list_option scale_columns(struct slice value) {
    value = slice_trim(value);
    if (!slice_contains(value, TEXT("(")) || !scale_named_in(value).count)
        return (struct slice_f32_pair_list_option){};
    struct slice_f32_pair_list out = {};
    EACH (column, COLUMNS) {
        struct f32_option px = scale_evaluate(value, column->second);
        if (!px.some)
            return (struct slice_f32_pair_list_option){};
        PUSH(&out, {column->first, px.value});
    }
    return (struct slice_f32_pair_list_option){true, out};
}

// scale.rs:64-73
struct slice_option scale_unfolded(struct slice value) {
    value = slice_trim(value);
    if (!slice_contains(value, TEXT("(")) || !scale_named_in(value).count)
        return (struct slice_option){};
    EACH (column, COLUMNS)
        if (!scale_evaluate(value, column->second).some)
            return (struct slice_option){true, column->first};
    return (struct slice_option){};
}

// The base names' values in one column, for `scale_fold_lengths`.
struct shadow_base {
    enum metrics_column column;
};

static struct slice_option shadow_base_css(void *context, struct slice name) {
    const struct shadow_base *base = context;
    struct scale_value_option value = scale_of(name, base->column);
    if (!value.some)
        return (struct slice_option){};
    return (struct slice_option){true, scale_css(value.value)};
}

// scale.rs:80-93
struct slice_slice_option_pair_list_option scale_shadow_columns(struct slice value) {
    value = slice_trim(value);
    if (!scale_named_in(value).count)
        return (struct slice_slice_option_pair_list_option){};
    struct slice_slice_option_pair_list out = {};
    EACH (column, COLUMNS) {
        struct shadow_base base = {column->second};
        PUSH(&out, {column->first, scale_fold_lengths(value, shadow_base_css, &base)});
    }
    return (struct slice_slice_option_pair_list_option){true, out};
}

// Whether a shadow's text is one the row's codec reads, with the codec's refusal when not.
static bool shadow_text_check(enum measure_kind kind, struct slice text, struct slice *why) {
    if (kind == MEASURE_KIND_BOX_SHADOW) {
        struct box_shadows out = {};
        return box_shadows_check(text, &out, why);
    }
    struct text_shadow out = {};
    return text_shadow_check(text, &out, why);
}

// scale.rs:101-125
struct slice_slice_pair_option scale_refusal(enum measure_kind kind, struct slice name, struct slice v) {
    if (kind == MEASURE_KIND_LENGTH) {
        struct slice_option column = scale_unfolded(v);
        if (!column.some)
            return (struct slice_slice_pair_option){};
        return (struct slice_slice_pair_option){
            true,
            {TEXT("forma-kind"), format("`{}` is `{}`, which doesn't fold to a length on {}: {}", name, v,
                                        column.value, SCALE_UNFOLDED)}};
    }
    if (kind != MEASURE_KIND_BOX_SHADOW && kind != MEASURE_KIND_TEXT_SHADOW)
        return (struct slice_slice_pair_option){};
    struct slice_slice_option_pair_list_option columns = scale_shadow_columns(v);
    if (!columns.some)
        return (struct slice_slice_pair_option){};
    EACH (column, columns.value) {
        if (!column->second.some)
            return (struct slice_slice_pair_option){
                true,
                {TEXT("forma-base-expression"), format("`{}` is `{}`, whose lengths don't fold on {}: {}",
                                                       name, v, column->first, SCALE_UNFOLDED)}};
        struct slice why = {};
        if (shadow_text_check(kind, column->second.value, &why))
            continue;
        return (struct slice_slice_pair_option){
            true,
            {TEXT("forma-base-expression"),
             format("`{}` is `{}`, the shadow `{}` on {}, which no host draws: {}", name, v,
                    column->second.value, column->first, why)}};
    }
    return (struct slice_slice_pair_option){};
}

// scale.rs:129-139
struct slice_f32_pair_list_option scale_ranged(struct slice value) {
    value = slice_trim(value);
    if (!scale_is_base(value))
        return scale_columns(value);
    struct slice calc = format("calc({})", value);
    struct slice_f32_pair_list out = {};
    EACH (column, COLUMNS) {
        struct f32_option px = scale_evaluate(calc, column->second);
        if (!px.some)
            return (struct slice_f32_pair_list_option){};
        PUSH(&out, {column->first, px.value});
    }
    return (struct slice_f32_pair_list_option){true, out};
}

// scale.rs:142-144
struct slice scale_px(float n) {
    return format("{}px", n);
}

// scale.rs:149-164
// Value `v` of a token of `kind` in each column it is over base names in, by the column's name: a
// length's px, a shadow's text with its lengths px (stage 12 B3). `None` for one over no base
// name.
static struct slice_slice_pair_list_option scale_by_column(enum measure_kind kind, struct slice v) {
    if (kind == MEASURE_KIND_BOX_SHADOW || kind == MEASURE_KIND_TEXT_SHADOW) {
        struct slice_slice_option_pair_list_option columns = scale_shadow_columns(v);
        if (!columns.some)
            return (struct slice_slice_pair_list_option){};
        struct slice_slice_pair_list out = {};
        EACH (column, columns.value)
            if (column->second.some)
                PUSH(&out, {column->first, column->second.value});
        return (struct slice_slice_pair_list_option){true, out};
    }
    struct slice_f32_pair_list_option columns = scale_columns(v);
    if (!columns.some)
        return (struct slice_slice_pair_list_option){};
    struct slice_slice_pair_list out = {};
    EACH (column, columns.value)
        PUSH(&out, {column->first, scale_px(column->second)});
    return (struct slice_slice_pair_list_option){true, out};
}

// Appends `v` unless the list has it already.
static void add_distinct(struct slice_list *out, struct slice v) {
    if (!slice_list_has(*out, v))
        PUSH(out, v);
}

// scale.rs:168-182
struct slice_list scale_expanded(enum measure_kind kind, struct slice_list values) {
    struct slice_list out = {};
    EACH (v, values) {
        struct slice_slice_pair_list_option columns = scale_by_column(kind, *v);
        if (!columns.some) {
            add_distinct(&out, *v);
            continue;
        }
        EACH (column, columns.value)
            add_distinct(&out, column->second);
    }
    return out;
}

// scale.rs:187-196
struct slice_option scale_place(enum measure_kind kind, struct slice_list values, struct slice px_text) {
    EACH (v, values) {
        struct slice_slice_pair_list_option columns = scale_by_column(kind, *v);
        if (!columns.some)
            continue;
        struct slice_list on = {};
        EACH (column, columns.value)
            if (slice_equal(column->second, px_text))
                PUSH(&on, column->first);
        if (on.count)
            return (struct slice_option){true,
                                         format("on {} (`{}`)", slice_join(on, TEXT(", ")), slice_trim(*v))};
    }
    return (struct slice_option){};
}

// scale.rs:201-209
struct slice_slice_pair_list scale_sizes(void) {
    struct slice_slice_pair_list out = {};
    struct slice_list names = scale_names();
    EACH (name, names) {
        struct scale_value_option value = scale_of(*name, METRICS_COLUMN_NEUTRAL);
        double px = (value.some && value.value.kind == SCALE_VALUE_PX) ? value.value.px : RADIUS_FULL;
        PUSH(&out, {*name, format("{}", px)});
    }
    return out;
}
