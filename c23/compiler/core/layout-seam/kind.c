// engine/core/src/layout_seam/kind.rs
#include "../core.h"

// kind.rs:5-7
struct i32_x2 kind_native_button_size(void) {
    return (struct i32_x2){{BUTTON_SIZE.at[0], BUTTON_SIZE.at[1]}};
}

// kind.rs:10-16
struct u32_option kind_measured_button_ordinal(uint32_t style) {
    if (style == 0)
        return (struct u32_option){true, 1};
    if (style >= 1 && style <= 12)
        return (struct u32_option){true, style};
    return (struct u32_option){};
}

// kind.rs:111-165
static const enum layout_kind LAYOUT_KIND_ALL_1[] = {
    LAYOUT_KIND_CONTAINER,
    LAYOUT_KIND_TEXT,
    LAYOUT_KIND_FIELD,
    LAYOUT_KIND_BUTTON,
    LAYOUT_KIND_ABSENT_TEXT,
    LAYOUT_KIND_TEXT_AREA,
    LAYOUT_KIND_SCROLL,
    LAYOUT_KIND_BUTTON_BOX,
    LAYOUT_KIND_PROGRESS,
    LAYOUT_KIND_PROGRESS_BAR,
    LAYOUT_KIND_METADATA,
    LAYOUT_KIND_LINK,
    LAYOUT_KIND_IMAGE,
    LAYOUT_KIND_DIALOG,
    LAYOUT_KIND_SVG,
    LAYOUT_KIND_TABLE,
    LAYOUT_KIND_TABLE_CAPTION,
    LAYOUT_KIND_TABLE_HEAD,
    LAYOUT_KIND_TABLE_BODY,
    LAYOUT_KIND_TABLE_FOOT,
    LAYOUT_KIND_TABLE_ROW,
    LAYOUT_KIND_TABLE_CELL,
    LAYOUT_KIND_POPOVER,
    LAYOUT_KIND_WEB_VIEW,
    LAYOUT_KIND_CANVAS,
    LAYOUT_KIND_VIDEO,
    LAYOUT_KIND_NATIVE_VIEW,
    LAYOUT_KIND_CHECKBOX,
    LAYOUT_KIND_SWITCH,
    LAYOUT_KIND_SELECT,
    LAYOUT_KIND_RANGE,
    LAYOUT_KIND_FILE,
    LAYOUT_KIND_DATE,
    LAYOUT_KIND_TIME,
    LAYOUT_KIND_DATE_TIME_LOCAL,
    LAYOUT_KIND_STEPPER,
    LAYOUT_KIND_COLOR,
};
const struct layout_kind_list LAYOUT_KIND_ALL = {(void *)LAYOUT_KIND_ALL_1, 37, 0};

// The control sizes of `named::CONTROL_SIZES`, in the order of the controls from `Checkbox` to `Color`. The
// values are the generated `CONTROL_SIZES` of engine/core/build.rs (the `fonts.rs` of its build output).
static const struct i32_x2 CONTROL_SIZES[10] = {
    {{832, 832}},    {{2432, 1408}}, {{2944, 2304}},  {{8256, 1024}}, {{22208, 1600}},
    {{10496, 2304}}, {{8435, 2304}}, {{15808, 2304}}, {{6016, 2048}}, {{2304, 2304}},
};

// kind.rs:111-165
struct i32_x2_option kind_form_control_size(enum layout_kind kind) {
    if (!layout_kind_is_form_control(kind))
        return (struct i32_x2_option){};
    return (struct i32_x2_option){true, CONTROL_SIZES[kind - LAYOUT_KIND_CHECKBOX]};
}

// kind.rs:111-165
bool layout_kind_accepts_child(enum layout_kind self, enum layout_kind child) {
    return !layout_kind_is_leaf(self) || layout_kind_holds_unlaid(self)
           || ((self == LAYOUT_KIND_TEXT || self == LAYOUT_KIND_ABSENT_TEXT)
               && (child == LAYOUT_KIND_TEXT || child == LAYOUT_KIND_ABSENT_TEXT
                   || child == LAYOUT_KIND_IMAGE));
}

// kind.rs:111-165
bool layout_kind_holds_unlaid(enum layout_kind self) {
    return self == LAYOUT_KIND_SELECT || self == LAYOUT_KIND_VIDEO;
}

// kind.rs:111-165
bool layout_kind_is_form_control(enum layout_kind self) {
    return self >= LAYOUT_KIND_CHECKBOX && self <= LAYOUT_KIND_COLOR;
}

// kind.rs:111-165
bool layout_kind_is_leaf(enum layout_kind self) {
    return layout_kind_is_text(self) || layout_kind_is_form_control(self) || self == LAYOUT_KIND_PROGRESS
           || self == LAYOUT_KIND_PROGRESS_BAR || self == LAYOUT_KIND_IMAGE || self == LAYOUT_KIND_WEB_VIEW
           || self == LAYOUT_KIND_VIDEO || self == LAYOUT_KIND_NATIVE_VIEW;
}

// kind.rs:111-165
bool layout_kind_is_table_part(enum layout_kind self) {
    return self >= LAYOUT_KIND_TABLE && self <= LAYOUT_KIND_TABLE_CELL;
}

// kind.rs:111-165
bool layout_kind_is_text(enum layout_kind self) {
    return self == LAYOUT_KIND_TEXT || self == LAYOUT_KIND_FIELD || self == LAYOUT_KIND_ABSENT_TEXT
           || self == LAYOUT_KIND_TEXT_AREA;
}

// kind.rs:111-165
bool layout_kind_is_top_layer(enum layout_kind self) {
    return self == LAYOUT_KIND_DIALOG || self == LAYOUT_KIND_POPOVER;
}

// kind.rs:111-165
struct layout_kind_option layout_kind_wire(uint32_t n) {
    if (n >= LAYOUT_KIND_ALL.count)
        return (struct layout_kind_option){};
    return (struct layout_kind_option){true, LAYOUT_KIND_ALL.at[n]};
}
