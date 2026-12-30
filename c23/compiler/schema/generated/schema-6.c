// exact-schema/out/schema.rs
#include "../schema.h"

// schema.rs:3088-3088
static enum align_content ALIGN_CONTENT_ALL_1[] = {ALIGN_CONTENT_FLEX_START,    ALIGN_CONTENT_FLEX_END,
                                                   ALIGN_CONTENT_CENTER,        ALIGN_CONTENT_STRETCH,
                                                   ALIGN_CONTENT_SPACE_BETWEEN, ALIGN_CONTENT_SPACE_AROUND,
                                                   ALIGN_CONTENT_SPACE_EVENLY,  ALIGN_CONTENT_NORMAL,
                                                   ALIGN_CONTENT_START,         ALIGN_CONTENT_END};
const struct align_content_list ALIGN_CONTENT_ALL = {ALIGN_CONTENT_ALL_1, 10, 0};

// schema.rs:3107-3107
static uint16_t ALIGN_CONTENT_ENDS_1[] = {10, 18, 24, 31, 44, 56, 68, 74, 79, 82};
const struct u16_list ALIGN_CONTENT_ENDS = {ALIGN_CONTENT_ENDS_1, 10, 0};

// schema.rs:3108-3108
struct slice align_content_name(enum align_content self) {
    return generated_packed_name(ALIGN_CONTENT_NAMES, ALIGN_CONTENT_ENDS, self);
}

// schema.rs:3110-3112
struct align_content_option align_content_from_name(struct slice name) {
    struct size_option i = generated_packed_find(ALIGN_CONTENT_NAMES, ALIGN_CONTENT_ENDS, name);
    if (!i.some)
        return (struct align_content_option){};
    return (struct align_content_option){true, ALIGN_CONTENT_ALL.at[i.value]};
}

// schema.rs:3135-3135
static enum align_items ALIGN_ITEMS_ALL_1[] = {
    ALIGN_ITEMS_FLEX_START, ALIGN_ITEMS_FLEX_END, ALIGN_ITEMS_CENTER, ALIGN_ITEMS_BASELINE,
    ALIGN_ITEMS_STRETCH,    ALIGN_ITEMS_NORMAL,   ALIGN_ITEMS_START,  ALIGN_ITEMS_END,
    ALIGN_ITEMS_SELF_START, ALIGN_ITEMS_SELF_END};
const struct align_items_list ALIGN_ITEMS_ALL = {ALIGN_ITEMS_ALL_1, 10, 0};

// schema.rs:3154-3154
static uint16_t ALIGN_ITEMS_ENDS_1[] = {10, 18, 24, 32, 39, 45, 50, 53, 63, 71};
const struct u16_list ALIGN_ITEMS_ENDS = {ALIGN_ITEMS_ENDS_1, 10, 0};

// schema.rs:3155-3155
struct slice align_items_name(enum align_items self) {
    return generated_packed_name(ALIGN_ITEMS_NAMES, ALIGN_ITEMS_ENDS, self);
}

// schema.rs:3157-3159
struct align_items_option align_items_from_name(struct slice name) {
    struct size_option i = generated_packed_find(ALIGN_ITEMS_NAMES, ALIGN_ITEMS_ENDS, name);
    if (!i.some)
        return (struct align_items_option){};
    return (struct align_items_option){true, ALIGN_ITEMS_ALL.at[i.value]};
}

// schema.rs:3182-3182
static enum align_self ALIGN_SELF_ALL_1[] = {ALIGN_SELF_AUTO,    ALIGN_SELF_FLEX_START, ALIGN_SELF_FLEX_END,
                                             ALIGN_SELF_CENTER,  ALIGN_SELF_BASELINE,   ALIGN_SELF_STRETCH,
                                             ALIGN_SELF_START,   ALIGN_SELF_END,        ALIGN_SELF_SELF_START,
                                             ALIGN_SELF_SELF_END};
const struct align_self_list ALIGN_SELF_ALL = {ALIGN_SELF_ALL_1, 10, 0};

// schema.rs:3201-3201
static uint16_t ALIGN_SELF_ENDS_1[] = {4, 14, 22, 28, 36, 43, 48, 51, 61, 69};
const struct u16_list ALIGN_SELF_ENDS = {ALIGN_SELF_ENDS_1, 10, 0};

// schema.rs:3202-3202
struct slice align_self_name(enum align_self self) {
    return generated_packed_name(ALIGN_SELF_NAMES, ALIGN_SELF_ENDS, self);
}

// schema.rs:3204-3206
struct align_self_option align_self_from_name(struct slice name) {
    struct size_option i = generated_packed_find(ALIGN_SELF_NAMES, ALIGN_SELF_ENDS, name);
    if (!i.some)
        return (struct align_self_option){};
    return (struct align_self_option){true, ALIGN_SELF_ALL.at[i.value]};
}

// schema.rs:3221-3221
static enum animation_trigger ANIMATION_TRIGGER_ALL_1[] = {ANIMATION_TRIGGER_VIEW, ANIMATION_TRIGGER_NONE};
const struct animation_trigger_list ANIMATION_TRIGGER_ALL = {ANIMATION_TRIGGER_ALL_1, 2, 0};

// schema.rs:3232-3232
static uint16_t ANIMATION_TRIGGER_ENDS_1[] = {4, 8};
const struct u16_list ANIMATION_TRIGGER_ENDS = {ANIMATION_TRIGGER_ENDS_1, 2, 0};

// schema.rs:3233-3233
struct slice animation_trigger_name(enum animation_trigger self) {
    return generated_packed_name(ANIMATION_TRIGGER_NAMES, ANIMATION_TRIGGER_ENDS, self);
}

// schema.rs:3235-3237
struct animation_trigger_option animation_trigger_from_name(struct slice name) {
    struct size_option i = generated_packed_find(ANIMATION_TRIGGER_NAMES, ANIMATION_TRIGGER_ENDS, name);
    if (!i.some)
        return (struct animation_trigger_option){};
    return (struct animation_trigger_option){true, ANIMATION_TRIGGER_ALL.at[i.value]};
}

// schema.rs:3253-3253
static enum appearance APPEARANCE_ALL_1[] = {APPEARANCE_AUTO, APPEARANCE_NONE, APPEARANCE_TEXTFIELD};
const struct appearance_list APPEARANCE_ALL = {APPEARANCE_ALL_1, 3, 0};

// schema.rs:3265-3265
static uint16_t APPEARANCE_ENDS_1[] = {4, 8, 17};
const struct u16_list APPEARANCE_ENDS = {APPEARANCE_ENDS_1, 3, 0};

// schema.rs:3266-3266
struct slice appearance_name(enum appearance self) {
    return generated_packed_name(APPEARANCE_NAMES, APPEARANCE_ENDS, self);
}

// schema.rs:3268-3270
struct appearance_option appearance_from_name(struct slice name) {
    struct size_option i = generated_packed_find(APPEARANCE_NAMES, APPEARANCE_ENDS, name);
    if (!i.some)
        return (struct appearance_option){};
    return (struct appearance_option){true, APPEARANCE_ALL.at[i.value]};
}

// schema.rs:3285-3285
static enum backface_visibility BACKFACE_VISIBILITY_ALL_1[] = {BACKFACE_VISIBILITY_VISIBLE,
                                                               BACKFACE_VISIBILITY_HIDDEN};
const struct backface_visibility_list BACKFACE_VISIBILITY_ALL = {BACKFACE_VISIBILITY_ALL_1, 2, 0};

// schema.rs:3296-3296
static uint16_t BACKFACE_VISIBILITY_ENDS_1[] = {7, 13};
const struct u16_list BACKFACE_VISIBILITY_ENDS = {BACKFACE_VISIBILITY_ENDS_1, 2, 0};

// schema.rs:3297-3297
struct slice backface_visibility_name(enum backface_visibility self) {
    return generated_packed_name(BACKFACE_VISIBILITY_NAMES, BACKFACE_VISIBILITY_ENDS, self);
}

// schema.rs:3299-3301
struct backface_visibility_option backface_visibility_from_name(struct slice name) {
    struct size_option i = generated_packed_find(BACKFACE_VISIBILITY_NAMES, BACKFACE_VISIBILITY_ENDS, name);
    if (!i.some)
        return (struct backface_visibility_option){};
    return (struct backface_visibility_option){true, BACKFACE_VISIBILITY_ALL.at[i.value]};
}

// schema.rs:3316-3316
static enum background_attachment BACKGROUND_ATTACHMENT_ALL_1[] = {BACKGROUND_ATTACHMENT_SCROLL,
                                                                   BACKGROUND_ATTACHMENT_FIXED};
const struct background_attachment_list BACKGROUND_ATTACHMENT_ALL = {BACKGROUND_ATTACHMENT_ALL_1, 2, 0};

// schema.rs:3327-3327
static uint16_t BACKGROUND_ATTACHMENT_ENDS_1[] = {6, 11};
const struct u16_list BACKGROUND_ATTACHMENT_ENDS = {BACKGROUND_ATTACHMENT_ENDS_1, 2, 0};

// schema.rs:3328-3328
struct slice background_attachment_name(enum background_attachment self) {
    return generated_packed_name(BACKGROUND_ATTACHMENT_NAMES, BACKGROUND_ATTACHMENT_ENDS, self);
}

// schema.rs:3330-3332
struct background_attachment_option background_attachment_from_name(struct slice name) {
    struct size_option i =
        generated_packed_find(BACKGROUND_ATTACHMENT_NAMES, BACKGROUND_ATTACHMENT_ENDS, name);
    if (!i.some)
        return (struct background_attachment_option){};
    return (struct background_attachment_option){true, BACKGROUND_ATTACHMENT_ALL.at[i.value]};
}

// schema.rs:3349-3349
static enum background_clip BACKGROUND_CLIP_ALL_1[] = {BACKGROUND_CLIP_BORDER_BOX,
                                                       BACKGROUND_CLIP_PADDING_BOX,
                                                       BACKGROUND_CLIP_CONTENT_BOX, BACKGROUND_CLIP_TEXT};
const struct background_clip_list BACKGROUND_CLIP_ALL = {BACKGROUND_CLIP_ALL_1, 4, 0};

// schema.rs:3362-3362
static uint16_t BACKGROUND_CLIP_ENDS_1[] = {10, 21, 32, 36};
const struct u16_list BACKGROUND_CLIP_ENDS = {BACKGROUND_CLIP_ENDS_1, 4, 0};

// schema.rs:3363-3363
struct slice background_clip_name(enum background_clip self) {
    return generated_packed_name(BACKGROUND_CLIP_NAMES, BACKGROUND_CLIP_ENDS, self);
}

// schema.rs:3365-3367
struct background_clip_option background_clip_from_name(struct slice name) {
    struct size_option i = generated_packed_find(BACKGROUND_CLIP_NAMES, BACKGROUND_CLIP_ENDS, name);
    if (!i.some)
        return (struct background_clip_option){};
    return (struct background_clip_option){true, BACKGROUND_CLIP_ALL.at[i.value]};
}

// schema.rs:3386-3386
static enum border_style BORDER_STYLE_ALL_1[] = {BORDER_STYLE_NONE,   BORDER_STYLE_HIDDEN,
                                                 BORDER_STYLE_SOLID,  BORDER_STYLE_INSET,
                                                 BORDER_STYLE_DOTTED, BORDER_STYLE_DASHED};
const struct border_style_list BORDER_STYLE_ALL = {BORDER_STYLE_ALL_1, 6, 0};

// schema.rs:3401-3401
static uint16_t BORDER_STYLE_ENDS_1[] = {4, 10, 15, 20, 26, 32};
const struct u16_list BORDER_STYLE_ENDS = {BORDER_STYLE_ENDS_1, 6, 0};

// schema.rs:3402-3402
struct slice border_style_name(enum border_style self) {
    return generated_packed_name(BORDER_STYLE_NAMES, BORDER_STYLE_ENDS, self);
}

// schema.rs:3404-3406
struct border_style_option border_style_from_name(struct slice name) {
    struct size_option i = generated_packed_find(BORDER_STYLE_NAMES, BORDER_STYLE_ENDS, name);
    if (!i.some)
        return (struct border_style_option){};
    return (struct border_style_option){true, BORDER_STYLE_ALL.at[i.value]};
}

// schema.rs:3421-3421
static enum box_sizing BOX_SIZING_ALL_1[] = {BOX_SIZING_CONTENT_BOX, BOX_SIZING_BORDER_BOX};
const struct box_sizing_list BOX_SIZING_ALL = {BOX_SIZING_ALL_1, 2, 0};

// schema.rs:3432-3432
static uint16_t BOX_SIZING_ENDS_1[] = {11, 21};
const struct u16_list BOX_SIZING_ENDS = {BOX_SIZING_ENDS_1, 2, 0};

// schema.rs:3433-3433
struct slice box_sizing_name(enum box_sizing self) {
    return generated_packed_name(BOX_SIZING_NAMES, BOX_SIZING_ENDS, self);
}

// schema.rs:3435-3437
struct box_sizing_option box_sizing_from_name(struct slice name) {
    struct size_option i = generated_packed_find(BOX_SIZING_NAMES, BOX_SIZING_ENDS, name);
    if (!i.some)
        return (struct box_sizing_option){};
    return (struct box_sizing_option){true, BOX_SIZING_ALL.at[i.value]};
}

// schema.rs:3454-3454
static enum break_between BREAK_BETWEEN_ALL_1[] = {BREAK_BETWEEN_AUTO, BREAK_BETWEEN_AVOID,
                                                   BREAK_BETWEEN_COLUMN, BREAK_BETWEEN_AVOID_COLUMN};
const struct break_between_list BREAK_BETWEEN_ALL = {BREAK_BETWEEN_ALL_1, 4, 0};

// schema.rs:3467-3467
static uint16_t BREAK_BETWEEN_ENDS_1[] = {4, 9, 15, 27};
const struct u16_list BREAK_BETWEEN_ENDS = {BREAK_BETWEEN_ENDS_1, 4, 0};

// schema.rs:3468-3468
struct slice break_between_name(enum break_between self) {
    return generated_packed_name(BREAK_BETWEEN_NAMES, BREAK_BETWEEN_ENDS, self);
}

// schema.rs:3470-3472
struct break_between_option break_between_from_name(struct slice name) {
    struct size_option i = generated_packed_find(BREAK_BETWEEN_NAMES, BREAK_BETWEEN_ENDS, name);
    if (!i.some)
        return (struct break_between_option){};
    return (struct break_between_option){true, BREAK_BETWEEN_ALL.at[i.value]};
}

// schema.rs:3488-3488
static enum break_inside BREAK_INSIDE_ALL_1[] = {BREAK_INSIDE_AUTO, BREAK_INSIDE_AVOID,
                                                 BREAK_INSIDE_AVOID_COLUMN};
const struct break_inside_list BREAK_INSIDE_ALL = {BREAK_INSIDE_ALL_1, 3, 0};

// schema.rs:3500-3500
static uint16_t BREAK_INSIDE_ENDS_1[] = {4, 9, 21};
const struct u16_list BREAK_INSIDE_ENDS = {BREAK_INSIDE_ENDS_1, 3, 0};

// schema.rs:3501-3501
struct slice break_inside_name(enum break_inside self) {
    return generated_packed_name(BREAK_INSIDE_NAMES, BREAK_INSIDE_ENDS, self);
}

// schema.rs:3503-3505
struct break_inside_option break_inside_from_name(struct slice name) {
    struct size_option i = generated_packed_find(BREAK_INSIDE_NAMES, BREAK_INSIDE_ENDS, name);
    if (!i.some)
        return (struct break_inside_option){};
    return (struct break_inside_option){true, BREAK_INSIDE_ALL.at[i.value]};
}

// schema.rs:3520-3520
static enum clip_rule CLIP_RULE_ALL_1[] = {CLIP_RULE_NONZERO, CLIP_RULE_EVENODD};
const struct clip_rule_list CLIP_RULE_ALL = {CLIP_RULE_ALL_1, 2, 0};

// schema.rs:3531-3531
static uint16_t CLIP_RULE_ENDS_1[] = {7, 14};
const struct u16_list CLIP_RULE_ENDS = {CLIP_RULE_ENDS_1, 2, 0};

// schema.rs:3532-3532
struct slice clip_rule_name(enum clip_rule self) {
    return generated_packed_name(CLIP_RULE_NAMES, CLIP_RULE_ENDS, self);
}

// schema.rs:3534-3536
struct clip_rule_option clip_rule_from_name(struct slice name) {
    struct size_option i = generated_packed_find(CLIP_RULE_NAMES, CLIP_RULE_ENDS, name);
    if (!i.some)
        return (struct clip_rule_option){};
    return (struct clip_rule_option){true, CLIP_RULE_ALL.at[i.value]};
}

// schema.rs:3552-3552
static enum color_interpolation_filters COLOR_INTERPOLATION_FILTERS_ALL_1[] = {
    COLOR_INTERPOLATION_FILTERS_AUTO, COLOR_INTERPOLATION_FILTERS_SRGB,
    COLOR_INTERPOLATION_FILTERS_LINEAR_RGB};
const struct color_interpolation_filters_list COLOR_INTERPOLATION_FILTERS_ALL = {
    COLOR_INTERPOLATION_FILTERS_ALL_1, 3, 0};

// schema.rs:3564-3564
static uint16_t COLOR_INTERPOLATION_FILTERS_ENDS_1[] = {4, 8, 17};
const struct u16_list COLOR_INTERPOLATION_FILTERS_ENDS = {COLOR_INTERPOLATION_FILTERS_ENDS_1, 3, 0};

// schema.rs:3565-3565
struct slice color_interpolation_filters_name(enum color_interpolation_filters self) {
    return generated_packed_name(COLOR_INTERPOLATION_FILTERS_NAMES, COLOR_INTERPOLATION_FILTERS_ENDS, self);
}

// schema.rs:3567-3569
struct color_interpolation_filters_option color_interpolation_filters_from_name(struct slice name) {
    struct size_option i =
        generated_packed_find(COLOR_INTERPOLATION_FILTERS_NAMES, COLOR_INTERPOLATION_FILTERS_ENDS, name);
    if (!i.some)
        return (struct color_interpolation_filters_option){};
    return (struct color_interpolation_filters_option){true, COLOR_INTERPOLATION_FILTERS_ALL.at[i.value]};
}

// schema.rs:3585-3585
static enum color_scheme COLOR_SCHEME_ALL_1[] = {COLOR_SCHEME_NORMAL, COLOR_SCHEME_LIGHT, COLOR_SCHEME_DARK};
const struct color_scheme_list COLOR_SCHEME_ALL = {COLOR_SCHEME_ALL_1, 3, 0};

// schema.rs:3597-3597
static uint16_t COLOR_SCHEME_ENDS_1[] = {6, 11, 15};
const struct u16_list COLOR_SCHEME_ENDS = {COLOR_SCHEME_ENDS_1, 3, 0};

// schema.rs:3598-3598
struct slice color_scheme_name(enum color_scheme self) {
    return generated_packed_name(COLOR_SCHEME_NAMES, COLOR_SCHEME_ENDS, self);
}

// schema.rs:3600-3602
struct color_scheme_option color_scheme_from_name(struct slice name) {
    struct size_option i = generated_packed_find(COLOR_SCHEME_NAMES, COLOR_SCHEME_ENDS, name);
    if (!i.some)
        return (struct color_scheme_option){};
    return (struct color_scheme_option){true, COLOR_SCHEME_ALL.at[i.value]};
}

// schema.rs:3617-3617
static enum column_fill COLUMN_FILL_ALL_1[] = {COLUMN_FILL_BALANCE, COLUMN_FILL_AUTO};
const struct column_fill_list COLUMN_FILL_ALL = {COLUMN_FILL_ALL_1, 2, 0};

// schema.rs:3628-3628
static uint16_t COLUMN_FILL_ENDS_1[] = {7, 11};
const struct u16_list COLUMN_FILL_ENDS = {COLUMN_FILL_ENDS_1, 2, 0};

// schema.rs:3629-3629
struct slice column_fill_name(enum column_fill self) {
    return generated_packed_name(COLUMN_FILL_NAMES, COLUMN_FILL_ENDS, self);
}

// schema.rs:3631-3633
struct column_fill_option column_fill_from_name(struct slice name) {
    struct size_option i = generated_packed_find(COLUMN_FILL_NAMES, COLUMN_FILL_ENDS, name);
    if (!i.some)
        return (struct column_fill_option){};
    return (struct column_fill_option){true, COLUMN_FILL_ALL.at[i.value]};
}

// schema.rs:3649-3649
static enum column_rule_style COLUMN_RULE_STYLE_ALL_1[] = {COLUMN_RULE_STYLE_NONE, COLUMN_RULE_STYLE_HIDDEN,
                                                           COLUMN_RULE_STYLE_SOLID};
const struct column_rule_style_list COLUMN_RULE_STYLE_ALL = {COLUMN_RULE_STYLE_ALL_1, 3, 0};

// schema.rs:3661-3661
static uint16_t COLUMN_RULE_STYLE_ENDS_1[] = {4, 10, 15};
const struct u16_list COLUMN_RULE_STYLE_ENDS = {COLUMN_RULE_STYLE_ENDS_1, 3, 0};

// schema.rs:3662-3662
struct slice column_rule_style_name(enum column_rule_style self) {
    return generated_packed_name(COLUMN_RULE_STYLE_NAMES, COLUMN_RULE_STYLE_ENDS, self);
}

// schema.rs:3664-3666
struct column_rule_style_option column_rule_style_from_name(struct slice name) {
    struct size_option i = generated_packed_find(COLUMN_RULE_STYLE_NAMES, COLUMN_RULE_STYLE_ENDS, name);
    if (!i.some)
        return (struct column_rule_style_option){};
    return (struct column_rule_style_option){true, COLUMN_RULE_STYLE_ALL.at[i.value]};
}

// schema.rs:3682-3682
static enum content_transition CONTENT_TRANSITION_ALL_1[] = {
    CONTENT_TRANSITION_NONE, CONTENT_TRANSITION_NUMERIC, CONTENT_TRANSITION_NUMERIC_COUNTDOWN};
const struct content_transition_list CONTENT_TRANSITION_ALL = {CONTENT_TRANSITION_ALL_1, 3, 0};

// schema.rs:3694-3694
static uint16_t CONTENT_TRANSITION_ENDS_1[] = {4, 11, 28};
const struct u16_list CONTENT_TRANSITION_ENDS = {CONTENT_TRANSITION_ENDS_1, 3, 0};

// schema.rs:3695-3695
struct slice content_transition_name(enum content_transition self) {
    return generated_packed_name(CONTENT_TRANSITION_NAMES, CONTENT_TRANSITION_ENDS, self);
}

// schema.rs:3697-3699
struct content_transition_option content_transition_from_name(struct slice name) {
    struct size_option i = generated_packed_find(CONTENT_TRANSITION_NAMES, CONTENT_TRANSITION_ENDS, name);
    if (!i.some)
        return (struct content_transition_option){};
    return (struct content_transition_option){true, CONTENT_TRANSITION_ALL.at[i.value]};
}

// schema.rs:3715-3715
static enum content_visibility CONTENT_VISIBILITY_ALL_1[] = {
    CONTENT_VISIBILITY_VISIBLE, CONTENT_VISIBILITY_AUTO, CONTENT_VISIBILITY_HIDDEN};
const struct content_visibility_list CONTENT_VISIBILITY_ALL = {CONTENT_VISIBILITY_ALL_1, 3, 0};

// schema.rs:3727-3727
static uint16_t CONTENT_VISIBILITY_ENDS_1[] = {7, 11, 17};
const struct u16_list CONTENT_VISIBILITY_ENDS = {CONTENT_VISIBILITY_ENDS_1, 3, 0};

// schema.rs:3728-3728
struct slice content_visibility_name(enum content_visibility self) {
    return generated_packed_name(CONTENT_VISIBILITY_NAMES, CONTENT_VISIBILITY_ENDS, self);
}

// schema.rs:3730-3732
struct content_visibility_option content_visibility_from_name(struct slice name) {
    struct size_option i = generated_packed_find(CONTENT_VISIBILITY_NAMES, CONTENT_VISIBILITY_ENDS, name);
    if (!i.some)
        return (struct content_visibility_option){};
    return (struct content_visibility_option){true, CONTENT_VISIBILITY_ALL.at[i.value]};
}

// schema.rs:3750-3750
static enum control_corner_style CONTROL_CORNER_STYLE_ALL_1[] = {
    CONTROL_CORNER_STYLE_DYNAMIC, CONTROL_CORNER_STYLE_SMALL, CONTROL_CORNER_STYLE_MEDIUM,
    CONTROL_CORNER_STYLE_LARGE, CONTROL_CORNER_STYLE_CAPSULE};
const struct control_corner_style_list CONTROL_CORNER_STYLE_ALL = {CONTROL_CORNER_STYLE_ALL_1, 5, 0};

// schema.rs:3764-3764
static uint16_t CONTROL_CORNER_STYLE_ENDS_1[] = {7, 12, 18, 23, 30};
const struct u16_list CONTROL_CORNER_STYLE_ENDS = {CONTROL_CORNER_STYLE_ENDS_1, 5, 0};

// schema.rs:3765-3765
struct slice control_corner_style_name(enum control_corner_style self) {
    return generated_packed_name(CONTROL_CORNER_STYLE_NAMES, CONTROL_CORNER_STYLE_ENDS, self);
}

// schema.rs:3767-3769
struct control_corner_style_option control_corner_style_from_name(struct slice name) {
    struct size_option i = generated_packed_find(CONTROL_CORNER_STYLE_NAMES, CONTROL_CORNER_STYLE_ENDS, name);
    if (!i.some)
        return (struct control_corner_style_option){};
    return (struct control_corner_style_option){true, CONTROL_CORNER_STYLE_ALL.at[i.value]};
}

// schema.rs:3786-3786
static enum control_size CONTROL_SIZE_ALL_1[] = {CONTROL_SIZE_MINI, CONTROL_SIZE_SMALL, CONTROL_SIZE_MEDIUM,
                                                 CONTROL_SIZE_LARGE};
const struct control_size_list CONTROL_SIZE_ALL = {CONTROL_SIZE_ALL_1, 4, 0};

// schema.rs:3799-3799
static uint16_t CONTROL_SIZE_ENDS_1[] = {4, 9, 15, 20};
const struct u16_list CONTROL_SIZE_ENDS = {CONTROL_SIZE_ENDS_1, 4, 0};

// schema.rs:3800-3800
struct slice control_size_name(enum control_size self) {
    return generated_packed_name(CONTROL_SIZE_NAMES, CONTROL_SIZE_ENDS, self);
}

// schema.rs:3802-3804
struct control_size_option control_size_from_name(struct slice name) {
    struct size_option i = generated_packed_find(CONTROL_SIZE_NAMES, CONTROL_SIZE_ENDS, name);
    if (!i.some)
        return (struct control_size_option){};
    return (struct control_size_option){true, CONTROL_SIZE_ALL.at[i.value]};
}

// schema.rs:3853-3853
static enum cursor CURSOR_ALL_1[] = {
    CURSOR_AUTO,        CURSOR_DEFAULT,       CURSOR_NONE,       CURSOR_CONTEXT_MENU, CURSOR_HELP,
    CURSOR_POINTER,     CURSOR_PROGRESS,      CURSOR_WAIT,       CURSOR_CELL,         CURSOR_CROSSHAIR,
    CURSOR_TEXT,        CURSOR_VERTICAL_TEXT, CURSOR_ALIAS,      CURSOR_COPY,         CURSOR_MOVE,
    CURSOR_NO_DROP,     CURSOR_NOT_ALLOWED,   CURSOR_GRAB,       CURSOR_GRABBING,     CURSOR_E_RESIZE,
    CURSOR_N_RESIZE,    CURSOR_NE_RESIZE,     CURSOR_NW_RESIZE,  CURSOR_S_RESIZE,     CURSOR_SE_RESIZE,
    CURSOR_SW_RESIZE,   CURSOR_W_RESIZE,      CURSOR_EW_RESIZE,  CURSOR_NS_RESIZE,    CURSOR_NESW_RESIZE,
    CURSOR_NWSE_RESIZE, CURSOR_COL_RESIZE,    CURSOR_ROW_RESIZE, CURSOR_ALL_SCROLL,   CURSOR_ZOOM_IN,
    CURSOR_ZOOM_OUT};
const struct cursor_list CURSOR_ALL = {CURSOR_ALL_1, 36, 0};

// schema.rs:3855-3895
struct cursor_option cursor_from_wire(uint8_t value) {
    static const enum cursor WIRE[] = {
        CURSOR_AUTO,        CURSOR_DEFAULT,       CURSOR_NONE,       CURSOR_CONTEXT_MENU, CURSOR_HELP,
        CURSOR_POINTER,     CURSOR_PROGRESS,      CURSOR_WAIT,       CURSOR_CELL,         CURSOR_CROSSHAIR,
        CURSOR_TEXT,        CURSOR_VERTICAL_TEXT, CURSOR_ALIAS,      CURSOR_COPY,         CURSOR_MOVE,
        CURSOR_NO_DROP,     CURSOR_NOT_ALLOWED,   CURSOR_GRAB,       CURSOR_GRABBING,     CURSOR_E_RESIZE,
        CURSOR_N_RESIZE,    CURSOR_NE_RESIZE,     CURSOR_NW_RESIZE,  CURSOR_S_RESIZE,     CURSOR_SE_RESIZE,
        CURSOR_SW_RESIZE,   CURSOR_W_RESIZE,      CURSOR_EW_RESIZE,  CURSOR_NS_RESIZE,    CURSOR_NESW_RESIZE,
        CURSOR_NWSE_RESIZE, CURSOR_COL_RESIZE,    CURSOR_ROW_RESIZE, CURSOR_ALL_SCROLL,   CURSOR_ZOOM_IN,
        CURSOR_ZOOM_OUT};
    if (value >= sizeof WIRE / sizeof WIRE[0])
        return (struct cursor_option){};
    return (struct cursor_option){true, WIRE[value]};
}

// schema.rs:3898-3898
static uint16_t CURSOR_ENDS_1[] = {4,   11,  15,  27,  31,  38,  46,  50,  54,  63,  67,  80,
                                   85,  89,  93,  100, 111, 115, 123, 131, 139, 148, 157, 165,
                                   174, 183, 191, 200, 209, 220, 231, 241, 251, 261, 268, 276};
const struct u16_list CURSOR_ENDS = {CURSOR_ENDS_1, 36, 0};

// schema.rs:3899-3899
struct slice cursor_name(enum cursor self) {
    return generated_packed_name(CURSOR_NAMES, CURSOR_ENDS, self);
}

// schema.rs:3901-3903
struct cursor_option cursor_from_name(struct slice name) {
    struct size_option i = generated_packed_find(CURSOR_NAMES, CURSOR_ENDS, name);
    if (!i.some)
        return (struct cursor_option){};
    return (struct cursor_option){true, CURSOR_ALL.at[i.value]};
}

// schema.rs:3918-3918
static enum generated_direction GENERATED_DIRECTION_ALL_1[] = {GENERATED_DIRECTION_LTR,
                                                               GENERATED_DIRECTION_RTL};
const struct generated_direction_list GENERATED_DIRECTION_ALL = {GENERATED_DIRECTION_ALL_1, 2, 0};

// schema.rs:3929-3929
static uint16_t GENERATED_DIRECTION_ENDS_1[] = {3, 6};
const struct u16_list GENERATED_DIRECTION_ENDS = {GENERATED_DIRECTION_ENDS_1, 2, 0};

// schema.rs:3930-3930
struct slice generated_direction_name(enum generated_direction self) {
    return generated_packed_name(GENERATED_DIRECTION_NAMES, GENERATED_DIRECTION_ENDS, self);
}

// schema.rs:3932-3934
struct generated_direction_option generated_direction_from_name(struct slice name) {
    struct size_option i = generated_packed_find(GENERATED_DIRECTION_NAMES, GENERATED_DIRECTION_ENDS, name);
    if (!i.some)
        return (struct generated_direction_option){};
    return (struct generated_direction_option){true, GENERATED_DIRECTION_ALL.at[i.value]};
}

// schema.rs:3951-3951
static enum display DISPLAY_ALL_1[] = {DISPLAY_BLOCK, DISPLAY_FLEX, DISPLAY_GRID, DISPLAY_NONE};
const struct display_list DISPLAY_ALL = {DISPLAY_ALL_1, 4, 0};

// schema.rs:3964-3964
static uint16_t DISPLAY_ENDS_1[] = {5, 9, 13, 17};
const struct u16_list DISPLAY_ENDS = {DISPLAY_ENDS_1, 4, 0};

// schema.rs:3965-3965
struct slice display_name(enum display self) {
    return generated_packed_name(DISPLAY_NAMES, DISPLAY_ENDS, self);
}

// schema.rs:3967-3969
struct display_option display_from_name(struct slice name) {
    struct size_option i = generated_packed_find(DISPLAY_NAMES, DISPLAY_ENDS, name);
    if (!i.some)
        return (struct display_option){};
    return (struct display_option){true, DISPLAY_ALL.at[i.value]};
}

// schema.rs:3991-3991
static enum dominant_baseline DOMINANT_BASELINE_ALL_1[] = {
    DOMINANT_BASELINE_AUTO,        DOMINANT_BASELINE_ALPHABETIC,  DOMINANT_BASELINE_MIDDLE,
    DOMINANT_BASELINE_CENTRAL,     DOMINANT_BASELINE_HANGING,     DOMINANT_BASELINE_TEXT_TOP,
    DOMINANT_BASELINE_TEXT_BOTTOM, DOMINANT_BASELINE_IDEOGRAPHIC, DOMINANT_BASELINE_MATHEMATICAL};
const struct dominant_baseline_list DOMINANT_BASELINE_ALL = {DOMINANT_BASELINE_ALL_1, 9, 0};

// schema.rs:4009-4009
static uint16_t DOMINANT_BASELINE_ENDS_1[] = {4, 14, 20, 27, 34, 42, 53, 64, 76};
const struct u16_list DOMINANT_BASELINE_ENDS = {DOMINANT_BASELINE_ENDS_1, 9, 0};

// schema.rs:4010-4010
struct slice dominant_baseline_name(enum dominant_baseline self) {
    return generated_packed_name(DOMINANT_BASELINE_NAMES, DOMINANT_BASELINE_ENDS, self);
}

// schema.rs:4012-4014
struct dominant_baseline_option dominant_baseline_from_name(struct slice name) {
    struct size_option i = generated_packed_find(DOMINANT_BASELINE_NAMES, DOMINANT_BASELINE_ENDS, name);
    if (!i.some)
        return (struct dominant_baseline_option){};
    return (struct dominant_baseline_option){true, DOMINANT_BASELINE_ALL.at[i.value]};
}

// schema.rs:4030-4030
static enum dynamic_range_limit DYNAMIC_RANGE_LIMIT_ALL_1[] = {
    DYNAMIC_RANGE_LIMIT_STANDARD, DYNAMIC_RANGE_LIMIT_CONSTRAINED, DYNAMIC_RANGE_LIMIT_NO_LIMIT};
const struct dynamic_range_limit_list DYNAMIC_RANGE_LIMIT_ALL = {DYNAMIC_RANGE_LIMIT_ALL_1, 3, 0};

// schema.rs:4042-4042
static uint16_t DYNAMIC_RANGE_LIMIT_ENDS_1[] = {8, 19, 27};
const struct u16_list DYNAMIC_RANGE_LIMIT_ENDS = {DYNAMIC_RANGE_LIMIT_ENDS_1, 3, 0};

// schema.rs:4043-4043
struct slice dynamic_range_limit_name(enum dynamic_range_limit self) {
    return generated_packed_name(DYNAMIC_RANGE_LIMIT_NAMES, DYNAMIC_RANGE_LIMIT_ENDS, self);
}

// schema.rs:4045-4047
struct dynamic_range_limit_option dynamic_range_limit_from_name(struct slice name) {
    struct size_option i = generated_packed_find(DYNAMIC_RANGE_LIMIT_NAMES, DYNAMIC_RANGE_LIMIT_ENDS, name);
    if (!i.some)
        return (struct dynamic_range_limit_option){};
    return (struct dynamic_range_limit_option){true, DYNAMIC_RANGE_LIMIT_ALL.at[i.value]};
}

// schema.rs:4062-4062
static enum field_sizing FIELD_SIZING_ALL_1[] = {FIELD_SIZING_FIXED, FIELD_SIZING_CONTENT};
const struct field_sizing_list FIELD_SIZING_ALL = {FIELD_SIZING_ALL_1, 2, 0};

// schema.rs:4073-4073
static uint16_t FIELD_SIZING_ENDS_1[] = {5, 12};
const struct u16_list FIELD_SIZING_ENDS = {FIELD_SIZING_ENDS_1, 2, 0};

// schema.rs:4074-4074
struct slice field_sizing_name(enum field_sizing self) {
    return generated_packed_name(FIELD_SIZING_NAMES, FIELD_SIZING_ENDS, self);
}

// schema.rs:4076-4078
struct field_sizing_option field_sizing_from_name(struct slice name) {
    struct size_option i = generated_packed_find(FIELD_SIZING_NAMES, FIELD_SIZING_ENDS, name);
    if (!i.some)
        return (struct field_sizing_option){};
    return (struct field_sizing_option){true, FIELD_SIZING_ALL.at[i.value]};
}

// schema.rs:4093-4093
static enum fill_rule FILL_RULE_ALL_1[] = {FILL_RULE_NONZERO, FILL_RULE_EVENODD};
const struct fill_rule_list FILL_RULE_ALL = {FILL_RULE_ALL_1, 2, 0};

// schema.rs:4104-4104
static uint16_t FILL_RULE_ENDS_1[] = {7, 14};
const struct u16_list FILL_RULE_ENDS = {FILL_RULE_ENDS_1, 2, 0};

// schema.rs:4105-4105
struct slice fill_rule_name(enum fill_rule self) {
    return generated_packed_name(FILL_RULE_NAMES, FILL_RULE_ENDS, self);
}

// schema.rs:4107-4109
struct fill_rule_option fill_rule_from_name(struct slice name) {
    struct size_option i = generated_packed_find(FILL_RULE_NAMES, FILL_RULE_ENDS, name);
    if (!i.some)
        return (struct fill_rule_option){};
    return (struct fill_rule_option){true, FILL_RULE_ALL.at[i.value]};
}

// schema.rs:4126-4126
static enum flex_direction FLEX_DIRECTION_ALL_1[] = {
    FLEX_DIRECTION_ROW, FLEX_DIRECTION_COLUMN, FLEX_DIRECTION_ROW_REVERSE, FLEX_DIRECTION_COLUMN_REVERSE};
const struct flex_direction_list FLEX_DIRECTION_ALL = {FLEX_DIRECTION_ALL_1, 4, 0};

// schema.rs:4139-4139
static uint16_t FLEX_DIRECTION_ENDS_1[] = {3, 9, 20, 34};
const struct u16_list FLEX_DIRECTION_ENDS = {FLEX_DIRECTION_ENDS_1, 4, 0};

// schema.rs:4140-4140
struct slice flex_direction_name(enum flex_direction self) {
    return generated_packed_name(FLEX_DIRECTION_NAMES, FLEX_DIRECTION_ENDS, self);
}

// schema.rs:4142-4144
struct flex_direction_option flex_direction_from_name(struct slice name) {
    struct size_option i = generated_packed_find(FLEX_DIRECTION_NAMES, FLEX_DIRECTION_ENDS, name);
    if (!i.some)
        return (struct flex_direction_option){};
    return (struct flex_direction_option){true, FLEX_DIRECTION_ALL.at[i.value]};
}

// schema.rs:4160-4160
static enum flex_wrap FLEX_WRAP_ALL_1[] = {FLEX_WRAP_NOWRAP, FLEX_WRAP_WRAP, FLEX_WRAP_WRAP_REVERSE};
const struct flex_wrap_list FLEX_WRAP_ALL = {FLEX_WRAP_ALL_1, 3, 0};

// schema.rs:4172-4172
static uint16_t FLEX_WRAP_ENDS_1[] = {6, 10, 22};
const struct u16_list FLEX_WRAP_ENDS = {FLEX_WRAP_ENDS_1, 3, 0};

// schema.rs:4173-4173
struct slice flex_wrap_name(enum flex_wrap self) {
    return generated_packed_name(FLEX_WRAP_NAMES, FLEX_WRAP_ENDS, self);
}

// schema.rs:4175-4177
struct flex_wrap_option flex_wrap_from_name(struct slice name) {
    struct size_option i = generated_packed_find(FLEX_WRAP_NAMES, FLEX_WRAP_ENDS, name);
    if (!i.some)
        return (struct flex_wrap_option){};
    return (struct flex_wrap_option){true, FLEX_WRAP_ALL.at[i.value]};
}

// schema.rs:4192-4192
static enum font_optical_sizing FONT_OPTICAL_SIZING_ALL_1[] = {FONT_OPTICAL_SIZING_AUTO,
                                                               FONT_OPTICAL_SIZING_NONE};
const struct font_optical_sizing_list FONT_OPTICAL_SIZING_ALL = {FONT_OPTICAL_SIZING_ALL_1, 2, 0};

// schema.rs:4203-4203
static uint16_t FONT_OPTICAL_SIZING_ENDS_1[] = {4, 8};
const struct u16_list FONT_OPTICAL_SIZING_ENDS = {FONT_OPTICAL_SIZING_ENDS_1, 2, 0};

// schema.rs:4204-4204
struct slice font_optical_sizing_name(enum font_optical_sizing self) {
    return generated_packed_name(FONT_OPTICAL_SIZING_NAMES, FONT_OPTICAL_SIZING_ENDS, self);
}

// schema.rs:4206-4208
struct font_optical_sizing_option font_optical_sizing_from_name(struct slice name) {
    struct size_option i = generated_packed_find(FONT_OPTICAL_SIZING_NAMES, FONT_OPTICAL_SIZING_ENDS, name);
    if (!i.some)
        return (struct font_optical_sizing_option){};
    return (struct font_optical_sizing_option){true, FONT_OPTICAL_SIZING_ALL.at[i.value]};
}

// schema.rs:4223-4223
static enum font_smoothing FONT_SMOOTHING_ALL_1[] = {FONT_SMOOTHING_AUTO, FONT_SMOOTHING_ANTIALIASED};
const struct font_smoothing_list FONT_SMOOTHING_ALL = {FONT_SMOOTHING_ALL_1, 2, 0};

// schema.rs:4234-4234
static uint16_t FONT_SMOOTHING_ENDS_1[] = {4, 15};
const struct u16_list FONT_SMOOTHING_ENDS = {FONT_SMOOTHING_ENDS_1, 2, 0};

// schema.rs:4235-4235
struct slice font_smoothing_name(enum font_smoothing self) {
    return generated_packed_name(FONT_SMOOTHING_NAMES, FONT_SMOOTHING_ENDS, self);
}

// schema.rs:4237-4239
struct font_smoothing_option font_smoothing_from_name(struct slice name) {
    struct size_option i = generated_packed_find(FONT_SMOOTHING_NAMES, FONT_SMOOTHING_ENDS, name);
    if (!i.some)
        return (struct font_smoothing_option){};
    return (struct font_smoothing_option){true, FONT_SMOOTHING_ALL.at[i.value]};
}

// schema.rs:4254-4254
static enum font_style FONT_STYLE_ALL_1[] = {FONT_STYLE_NORMAL, FONT_STYLE_ITALIC};
const struct font_style_list FONT_STYLE_ALL = {FONT_STYLE_ALL_1, 2, 0};

// schema.rs:4256-4262
struct font_style_option font_style_from_wire(uint8_t value) {
    static const enum font_style WIRE[] = {FONT_STYLE_NORMAL, FONT_STYLE_ITALIC};
    if (value >= sizeof WIRE / sizeof WIRE[0])
        return (struct font_style_option){};
    return (struct font_style_option){true, WIRE[value]};
}

// schema.rs:4265-4265
static uint16_t FONT_STYLE_ENDS_1[] = {6, 12};
const struct u16_list FONT_STYLE_ENDS = {FONT_STYLE_ENDS_1, 2, 0};

// schema.rs:4266-4266
struct slice font_style_name(enum font_style self) {
    return generated_packed_name(FONT_STYLE_NAMES, FONT_STYLE_ENDS, self);
}

// schema.rs:4268-4270
struct font_style_option font_style_from_name(struct slice name) {
    struct size_option i = generated_packed_find(FONT_STYLE_NAMES, FONT_STYLE_ENDS, name);
    if (!i.some)
        return (struct font_style_option){};
    return (struct font_style_option){true, FONT_STYLE_ALL.at[i.value]};
}

// schema.rs:4293-4293
static enum font_variant_ligatures FONT_VARIANT_LIGATURES_ALL_1[] = {
    FONT_VARIANT_LIGATURES_NORMAL,
    FONT_VARIANT_LIGATURES_NONE,
    FONT_VARIANT_LIGATURES_COMMON_LIGATURES,
    FONT_VARIANT_LIGATURES_NO_COMMON_LIGATURES,
    FONT_VARIANT_LIGATURES_DISCRETIONARY_LIGATURES,
    FONT_VARIANT_LIGATURES_NO_DISCRETIONARY_LIGATURES,
    FONT_VARIANT_LIGATURES_HISTORICAL_LIGATURES,
    FONT_VARIANT_LIGATURES_NO_HISTORICAL_LIGATURES,
    FONT_VARIANT_LIGATURES_CONTEXTUAL,
    FONT_VARIANT_LIGATURES_NO_CONTEXTUAL};
const struct font_variant_ligatures_list FONT_VARIANT_LIGATURES_ALL = {FONT_VARIANT_LIGATURES_ALL_1, 10, 0};

// schema.rs:4312-4312
static uint16_t FONT_VARIANT_LIGATURES_ENDS_1[] = {6, 10, 26, 45, 68, 94, 114, 137, 147, 160};
const struct u16_list FONT_VARIANT_LIGATURES_ENDS = {FONT_VARIANT_LIGATURES_ENDS_1, 10, 0};

// schema.rs:4313-4313
struct slice font_variant_ligatures_name(enum font_variant_ligatures self) {
    return generated_packed_name(FONT_VARIANT_LIGATURES_NAMES, FONT_VARIANT_LIGATURES_ENDS, self);
}

// schema.rs:4315-4317
struct font_variant_ligatures_option font_variant_ligatures_from_name(struct slice name) {
    struct size_option i =
        generated_packed_find(FONT_VARIANT_LIGATURES_NAMES, FONT_VARIANT_LIGATURES_ENDS, name);
    if (!i.some)
        return (struct font_variant_ligatures_option){};
    return (struct font_variant_ligatures_option){true, FONT_VARIANT_LIGATURES_ALL.at[i.value]};
}

// schema.rs:4321-4333
// This value's bits: 0 for the first, every `no-` value's for `none`
// (every value's where none is a `no-` one), else its own bit. Bits are numbered in vocabulary order, skipping the
// first value and `none`.
uint8_t font_variant_ligatures_keyword_bits(enum font_variant_ligatures self) {
    if (self == 0)
        return 0;
    uint32_t bit = 0;
    uint8_t no = 0, all = 0;
    for (uint32_t i = 1; i < FONT_VARIANT_LIGATURES_ALL.count; i++) {
        enum font_variant_ligatures v = FONT_VARIANT_LIGATURES_ALL.at[i];
        struct slice name = font_variant_ligatures_name(v);
        if (slice_is(name, "none"))
            continue;
        uint8_t own = (uint8_t)(1u << bit);
        bit++;
        if (v == self)
            return own;
        if (slice_starts(name, TEXT("no-")))
            no |= own;
        all |= own;
    }
    return no == 0 ? all : no;
}

static bool font_variant_ligatures_paired(enum font_variant_ligatures v, uint8_t bits) {
    struct slice stripped;
    if (!slice_strip_prefix(font_variant_ligatures_name(v), TEXT("no-"), &stripped))
        return false;
    struct font_variant_ligatures_option on = font_variant_ligatures_from_name(stripped);
    return on.some && (bits & font_variant_ligatures_keyword_bits(on.value)) != 0
           && (bits & font_variant_ligatures_keyword_bits(v)) != 0;
}

// schema.rs:4337-4350
// A space-separated keyword list as a row's bits: the first value and
// `none` stand alone; a repeat, a value with its `no-` form and an
// unknown word are `None`.
struct u8_option font_variant_ligatures_bits(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    uint8_t bits = 0;
    EACH (word, words) {
        struct font_variant_ligatures_option v = font_variant_ligatures_from_name(*word);
        if (!v.some)
            return (struct u8_option){};
        if ((v.value == 0 || slice_is(*word, "none")) && words.count > 1)
            return (struct u8_option){};
        uint8_t b = font_variant_ligatures_keyword_bits(v.value);
        if (bits & b)
            return (struct u8_option){};
        bits |= b;
    }
    if (words.count > 1) {
        for (uint32_t i = 0; i < FONT_VARIANT_LIGATURES_ALL.count; i++)
            if (font_variant_ligatures_paired(FONT_VARIANT_LIGATURES_ALL.at[i], bits))
                return (struct u8_option){};
    }
    return words.count > 0 ? (struct u8_option){true, bits} : (struct u8_option){};
}

// schema.rs:4373-4373
static enum font_variant_numeric FONT_VARIANT_NUMERIC_ALL_1[] = {FONT_VARIANT_NUMERIC_NORMAL,
                                                                 FONT_VARIANT_NUMERIC_TABULAR_NUMS};
const struct font_variant_numeric_list FONT_VARIANT_NUMERIC_ALL = {FONT_VARIANT_NUMERIC_ALL_1, 2, 0};

// schema.rs:4384-4384
static uint16_t FONT_VARIANT_NUMERIC_ENDS_1[] = {6, 18};
const struct u16_list FONT_VARIANT_NUMERIC_ENDS = {FONT_VARIANT_NUMERIC_ENDS_1, 2, 0};

// schema.rs:4385-4385
struct slice font_variant_numeric_name(enum font_variant_numeric self) {
    return generated_packed_name(FONT_VARIANT_NUMERIC_NAMES, FONT_VARIANT_NUMERIC_ENDS, self);
}

// schema.rs:4387-4389
struct font_variant_numeric_option font_variant_numeric_from_name(struct slice name) {
    struct size_option i = generated_packed_find(FONT_VARIANT_NUMERIC_NAMES, FONT_VARIANT_NUMERIC_ENDS, name);
    if (!i.some)
        return (struct font_variant_numeric_option){};
    return (struct font_variant_numeric_option){true, FONT_VARIANT_NUMERIC_ALL.at[i.value]};
}

// schema.rs:4393-4405
// This value's bits: 0 for the first, every `no-` value's for `none`
// (every value's where none is a `no-` one), else its own bit. Bits are numbered in vocabulary order, skipping the
// first value and `none`.
uint8_t font_variant_numeric_keyword_bits(enum font_variant_numeric self) {
    if (self == 0)
        return 0;
    uint32_t bit = 0;
    uint8_t no = 0, all = 0;
    for (uint32_t i = 1; i < FONT_VARIANT_NUMERIC_ALL.count; i++) {
        enum font_variant_numeric v = FONT_VARIANT_NUMERIC_ALL.at[i];
        struct slice name = font_variant_numeric_name(v);
        if (slice_is(name, "none"))
            continue;
        uint8_t own = (uint8_t)(1u << bit);
        bit++;
        if (v == self)
            return own;
        if (slice_starts(name, TEXT("no-")))
            no |= own;
        all |= own;
    }
    return no == 0 ? all : no;
}

static bool font_variant_numeric_paired(enum font_variant_numeric v, uint8_t bits) {
    struct slice stripped;
    if (!slice_strip_prefix(font_variant_numeric_name(v), TEXT("no-"), &stripped))
        return false;
    struct font_variant_numeric_option on = font_variant_numeric_from_name(stripped);
    return on.some && (bits & font_variant_numeric_keyword_bits(on.value)) != 0
           && (bits & font_variant_numeric_keyword_bits(v)) != 0;
}

// schema.rs:4409-4422
// A space-separated keyword list as a row's bits: the first value and
// `none` stand alone; a repeat, a value with its `no-` form and an
// unknown word are `None`.
struct u8_option font_variant_numeric_bits(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    uint8_t bits = 0;
    EACH (word, words) {
        struct font_variant_numeric_option v = font_variant_numeric_from_name(*word);
        if (!v.some)
            return (struct u8_option){};
        if ((v.value == 0 || slice_is(*word, "none")) && words.count > 1)
            return (struct u8_option){};
        uint8_t b = font_variant_numeric_keyword_bits(v.value);
        if (bits & b)
            return (struct u8_option){};
        bits |= b;
    }
    if (words.count > 1) {
        for (uint32_t i = 0; i < FONT_VARIANT_NUMERIC_ALL.count; i++)
            if (font_variant_numeric_paired(FONT_VARIANT_NUMERIC_ALL.at[i], bits))
                return (struct u8_option){};
    }
    return words.count > 0 ? (struct u8_option){true, bits} : (struct u8_option){};
}
