// exact-schema/out/schema.rs
#include "../schema.h"

// schema.rs:6139-6145
struct text_wrap_style_option text_wrap_style_from_wire(uint8_t value) {
    static const enum text_wrap_style WIRE[] = {TEXT_WRAP_STYLE_AUTO, TEXT_WRAP_STYLE_BALANCE};
    if (value >= sizeof WIRE / sizeof WIRE[0])
        return (struct text_wrap_style_option){};
    return (struct text_wrap_style_option){true, WIRE[value]};
}

// schema.rs:6149-6149
struct slice text_wrap_style_name(enum text_wrap_style self) {
    return generated_packed_name(TEXT_WRAP_STYLE_NAMES, TEXT_WRAP_STYLE_ENDS, self);
}

// schema.rs:6151-6153
struct text_wrap_style_option text_wrap_style_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TEXT_WRAP_STYLE_NAMES, TEXT_WRAP_STYLE_ENDS, name);
    if (!i.some)
        return (struct text_wrap_style_option){};
    return (struct text_wrap_style_option){true, TEXT_WRAP_STYLE_ALL.at[i.value]};
}

// schema.rs:6184-6184
struct slice timeline_axis_name(enum timeline_axis self) {
    return generated_packed_name(TIMELINE_AXIS_NAMES, TIMELINE_AXIS_ENDS, self);
}

// schema.rs:6186-6188
struct timeline_axis_option timeline_axis_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TIMELINE_AXIS_NAMES, TIMELINE_AXIS_ENDS, name);
    if (!i.some)
        return (struct timeline_axis_option){};
    return (struct timeline_axis_option){true, TIMELINE_AXIS_ALL.at[i.value]};
}

// schema.rs:6217-6217
struct slice tint_adjustment_name(enum tint_adjustment self) {
    return generated_packed_name(TINT_ADJUSTMENT_NAMES, TINT_ADJUSTMENT_ENDS, self);
}

// schema.rs:6219-6221
struct tint_adjustment_option tint_adjustment_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TINT_ADJUSTMENT_NAMES, TINT_ADJUSTMENT_ENDS, name);
    if (!i.some)
        return (struct tint_adjustment_option){};
    return (struct tint_adjustment_option){true, TINT_ADJUSTMENT_ALL.at[i.value]};
}

// schema.rs:6312-6312
struct slice generated_touch_action_name(enum generated_touch_action self) {
    return generated_packed_name(GENERATED_TOUCH_ACTION_NAMES, GENERATED_TOUCH_ACTION_ENDS, self);
}

// schema.rs:6314-6316
struct generated_touch_action_option generated_touch_action_from_name(struct slice name) {
    struct size_option i =
        generated_packed_find(GENERATED_TOUCH_ACTION_NAMES, GENERATED_TOUCH_ACTION_ENDS, name);
    if (!i.some)
        return (struct generated_touch_action_option){};
    return (struct generated_touch_action_option){true, GENERATED_TOUCH_ACTION_ALL.at[i.value]};
}

// schema.rs:6349-6349
struct slice transform_box_name(enum transform_box self) {
    return generated_packed_name(TRANSFORM_BOX_NAMES, TRANSFORM_BOX_ENDS, self);
}

// schema.rs:6351-6353
struct transform_box_option transform_box_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TRANSFORM_BOX_NAMES, TRANSFORM_BOX_ENDS, name);
    if (!i.some)
        return (struct transform_box_option){};
    return (struct transform_box_option){true, TRANSFORM_BOX_ALL.at[i.value]};
}

// schema.rs:6386-6386
struct slice user_select_name(enum user_select self) {
    return generated_packed_name(USER_SELECT_NAMES, USER_SELECT_ENDS, self);
}

// schema.rs:6388-6390
struct user_select_option user_select_from_name(struct slice name) {
    struct size_option i = generated_packed_find(USER_SELECT_NAMES, USER_SELECT_ENDS, name);
    if (!i.some)
        return (struct user_select_option){};
    return (struct user_select_option){true, METRIC_USER_SELECT_ALL.at[i.value]};
}

// schema.rs:6417-6417
struct slice vector_effect_name(enum vector_effect self) {
    return generated_packed_name(VECTOR_EFFECT_NAMES, VECTOR_EFFECT_ENDS, self);
}

// schema.rs:6419-6421
struct vector_effect_option vector_effect_from_name(struct slice name) {
    struct size_option i = generated_packed_find(VECTOR_EFFECT_NAMES, VECTOR_EFFECT_ENDS, name);
    if (!i.some)
        return (struct vector_effect_option){};
    return (struct vector_effect_option){true, VECTOR_EFFECT_ALL.at[i.value]};
}

// schema.rs:6452-6452
struct slice vertical_align_name(enum vertical_align self) {
    return generated_packed_name(VERTICAL_ALIGN_NAMES, VERTICAL_ALIGN_ENDS, self);
}

// schema.rs:6454-6456
struct vertical_align_option vertical_align_from_name(struct slice name) {
    struct size_option i = generated_packed_find(VERTICAL_ALIGN_NAMES, VERTICAL_ALIGN_ENDS, name);
    if (!i.some)
        return (struct vertical_align_option){};
    return (struct vertical_align_option){true, VERTICAL_ALIGN_ALL.at[i.value]};
}

// schema.rs:6485-6485
struct slice visibility_name(enum visibility self) {
    return generated_packed_name(VISIBILITY_NAMES, VISIBILITY_ENDS, self);
}

// schema.rs:6487-6489
struct visibility_option visibility_from_name(struct slice name) {
    struct size_option i = generated_packed_find(VISIBILITY_NAMES, VISIBILITY_ENDS, name);
    if (!i.some)
        return (struct visibility_option){};
    return (struct visibility_option){true, VISIBILITY_ALL.at[i.value]};
}

// schema.rs:6509-6518
struct white_space_option white_space_from_wire(uint8_t value) {
    static const enum white_space WIRE[] = {WHITE_SPACE_NORMAL, WHITE_SPACE_PRE_WRAP, WHITE_SPACE_NOWRAP,
                                            WHITE_SPACE_PRE_LINE, WHITE_SPACE_PRE};
    if (value >= sizeof WIRE / sizeof WIRE[0])
        return (struct white_space_option){};
    return (struct white_space_option){true, WIRE[value]};
}

// schema.rs:6522-6522
struct slice white_space_name(enum white_space self) {
    return generated_packed_name(WHITE_SPACE_NAMES, WHITE_SPACE_ENDS, self);
}

// schema.rs:6524-6526
struct white_space_option white_space_from_name(struct slice name) {
    struct size_option i = generated_packed_find(WHITE_SPACE_NAMES, WHITE_SPACE_ENDS, name);
    if (!i.some)
        return (struct white_space_option){};
    return (struct white_space_option){true, WHITE_SPACE_ALL.at[i.value]};
}

// schema.rs:6563-6563
struct slice wrap_flow_name(enum wrap_flow self) {
    return generated_packed_name(WRAP_FLOW_NAMES, WRAP_FLOW_ENDS, self);
}

// schema.rs:6565-6567
struct wrap_flow_option wrap_flow_from_name(struct slice name) {
    struct size_option i = generated_packed_find(WRAP_FLOW_NAMES, WRAP_FLOW_ENDS, name);
    if (!i.some)
        return (struct wrap_flow_option){};
    return (struct wrap_flow_option){true, WRAP_FLOW_ALL.at[i.value]};
}

// schema.rs:6584-6590
struct writing_mode_option writing_mode_from_wire(uint8_t value) {
    static const enum writing_mode WIRE[] = {WRITING_MODE_HORIZONTAL_TB, WRITING_MODE_VERTICAL_RL};
    if (value >= sizeof WIRE / sizeof WIRE[0])
        return (struct writing_mode_option){};
    return (struct writing_mode_option){true, WIRE[value]};
}

// schema.rs:6594-6594
struct slice writing_mode_name(enum writing_mode self) {
    return generated_packed_name(WRITING_MODE_NAMES, WRITING_MODE_ENDS, self);
}

// schema.rs:6596-6598
struct writing_mode_option writing_mode_from_name(struct slice name) {
    struct size_option i = generated_packed_find(WRITING_MODE_NAMES, WRITING_MODE_ENDS, name);
    if (!i.some)
        return (struct writing_mode_option){};
    return (struct writing_mode_option){true, WRITING_MODE_ALL.at[i.value]};
}

// schema.rs:6878-6878
uint32_t generated_style_id_bit(enum generated_style_id self) {
    return self;
}

// schema.rs:6880-7145
struct generated_style_id_option generated_style_id_from_bit(uint32_t bit) {
    if (bit >= GENERATED_STYLE_ID_ALL.count)
        return (struct generated_style_id_option){};
    return (struct generated_style_id_option){true, GENERATED_STYLE_ID_ALL.at[bit]};
}

// schema.rs:7149-7149
struct slice generated_style_id_name(enum generated_style_id self) {
    return generated_packed_name(GENERATED_STYLE_ID_NAMES, GENERATED_STYLE_ID_ENDS, self);
}

// schema.rs:7151-7153
struct generated_style_id_option generated_style_id_from_name(struct slice name) {
    struct size_option i = generated_packed_find(GENERATED_STYLE_ID_NAMES, GENERATED_STYLE_ID_ENDS, name);
    if (!i.some)
        return (struct generated_style_id_option){};
    return generated_style_id_from_bit(i.value);
}
