// kernel/style/src/style/metrics.rs
#include "../style.h"

// metrics.rs:43-49
struct slice metrics_grouped_label(double inset) {
    if (inset == 0.)
        return TEXT("-exact-grouped-row-inset");
    return format("-exact-grouped-row-inset+{}", inset);
}

// metrics.rs:61-66
struct metric_value sheet_metric_value(const struct sheet_metric *self, enum metrics_column column) {
    struct metric_value value = metrics_value(self->row, column);
    if (value.kind == METRIC_VALUE_NUMBER)
        value.number += self->inset;
    return value;
}

// metrics.rs:70-83
struct sheet_metric_option metrics_sheet(struct slice text) {
    struct slice name = text;
    double inset = 0.;
    struct slice rest;
    if (slice_strip_prefix(text, TEXT("-exact-grouped-row-inset+"), &rest)) {
        if (slice_equal(text, READABLE_ROW_INSET)) {
            name = TEXT("-exact-grouped-row-inset");
        } else {
            struct f64_option n = num_css_f64(rest);
            if (!n.some || !(n.value >= 0.))
                return (struct sheet_metric_option){};
            name = TEXT("-exact-grouped-row-inset");
            inset = n.value;
        }
    }
    const struct metric *row = metrics_named(name);
    if (!row)
        return (struct sheet_metric_option){};
    return (struct sheet_metric_option){true, {row, inset}};
}

// metrics.rs:86-86
thread_local uint8_t METRICS_COLUMN = 0;

// metrics.rs:106-116
enum metrics_column metrics_column(void) {
    uint8_t column = METRICS_COLUMN;
    switch (column) {
    case 1:
        return METRICS_COLUMN_IOS;
    case 2:
        return METRICS_COLUMN_MAC;
    case 3:
        return METRICS_COLUMN_NEUTRAL;
    case 4:
        return METRICS_COLUMN_MATERIAL;
    case 5:
        return METRICS_COLUMN_TERMINAL;
    }
    if (roles_column() == ROLES_COLUMN_NEUTRAL)
        return METRICS_COLUMN_NEUTRAL;
    return METRICS_COLUMN_WEB;
}

// metrics.rs:134-139
struct slice_option metrics_text(struct slice text) {
    const struct metric *row = metrics_named(text);
    if (!row)
        return (struct slice_option){};
    struct metric_value value = metrics_value(row, metrics_column());
    if (value.kind != METRIC_VALUE_TEXT)
        return (struct slice_option){};
    return (struct slice_option){true, value.text};
}

// metrics.rs:144-166
struct style_value_option_option metrics_of(enum generated_style_id id, const struct style_value *value) {
    if (value->kind != STYLE_VALUE_TEXT)
        return (struct style_value_option_option){};
    struct sheet_metric_option metric = metrics_sheet(value->text);
    if (!metric.some)
        return (struct style_value_option_option){};
    enum metrics_column column = metrics_column();
    struct metric_value written = sheet_metric_value(&metric.value, column);
    if (column == METRICS_COLUMN_MAC) {
        const struct metric *row = metric.value.row;
        struct slice_option role = {};
        if (slice_equal(row->name, TEXT("grouped-card-fill")))
            role = (struct slice_option){true, TEXT("-exact-secondary-grouped-background")};
        else if (slice_equal(row->name, TEXT("grouped-separator")))
            role = (struct slice_option){true, TEXT("-exact-separator")};
        if (role.some) {
            struct u8_option role_id = roles_role(role.value);
            if (role_id.some && roles_overridden(role_id.value).some)
                written = (struct metric_value){METRIC_VALUE_TEXT, .text = role.value};
        }
    }
    return (struct style_value_option_option){true, metrics_as_written(id, written)};
}

// metrics.rs:171-183
struct style_value_option metrics_as_written(enum generated_style_id id, struct metric_value value) {
    if (value.kind == METRIC_VALUE_NUMBER)
        return (struct style_value_option){true, {STYLE_VALUE_NUMBER, .number = value.number}};
    // A `length` row's, and no sheet names a `length` row.
    if (value.kind != METRIC_VALUE_TEXT)
        return (struct style_value_option){};
    if (slice_is(value.text, "unset"))
        return (struct style_value_option){};
    if (slice_is(value.text, "auto") && generated_style_id_codec(id) == STYLE_CODEC_DIMENSION)
        return (struct style_value_option){true, {STYLE_VALUE_AUTO}};
    struct slice body;
    double percent;
    if (slice_strip_suffix(value.text, TEXT("%"), &body) && slice_f64(body, &percent))
        return (struct style_value_option){true, {STYLE_VALUE_PERCENT, .percent = percent}};
    return (struct style_value_option){true, {STYLE_VALUE_TEXT, .text = value.text}};
}
