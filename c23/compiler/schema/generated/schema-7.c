// exact-schema/out/schema.rs
#include "../schema.h"

// schema.rs:4463-4463
struct slice grid_auto_flow_name(enum grid_auto_flow self) {
    return generated_packed_name(GRID_AUTO_FLOW_NAMES, GRID_AUTO_FLOW_ENDS, self);
}

// schema.rs:4500-4500
struct slice hover_effect_name(enum hover_effect self) {
    return generated_packed_name(HOVER_EFFECT_NAMES, HOVER_EFFECT_ENDS, self);
}

// schema.rs:4502-4504
struct hover_effect_option hover_effect_from_name(struct slice name) {
    struct size_option i = generated_packed_find(HOVER_EFFECT_NAMES, HOVER_EFFECT_ENDS, name);
    if (!i.some)
        return (struct hover_effect_option){};
    return (struct hover_effect_option){true, HOVER_EFFECT_ALL.at[i.value]};
}

// schema.rs:4522-4529
struct hyphens_option hyphens_from_wire(uint8_t value) {
    switch (value) {
    case 0:
        return (struct hyphens_option){true, HYPHENS_NONE};
    case 1:
        return (struct hyphens_option){true, HYPHENS_MANUAL};
    case 2:
        return (struct hyphens_option){true, HYPHENS_AUTO};
    default:
        return (struct hyphens_option){};
    }
}

// schema.rs:4533-4533
struct slice hyphens_name(enum hyphens self) {
    return generated_packed_name(HYPHENS_NAMES, HYPHENS_ENDS, self);
}

// schema.rs:4535-4537
struct hyphens_option hyphens_from_name(struct slice name) {
    struct size_option i = generated_packed_find(HYPHENS_NAMES, HYPHENS_ENDS, name);
    if (!i.some)
        return (struct hyphens_option){};
    return (struct hyphens_option){true, HYPHENS_ALL.at[i.value]};
}

// schema.rs:4566-4566
struct slice image_rendering_name(enum image_rendering self) {
    return generated_packed_name(IMAGE_RENDERING_NAMES, IMAGE_RENDERING_ENDS, self);
}

// schema.rs:4568-4570
struct image_rendering_option image_rendering_from_name(struct slice name) {
    struct size_option i = generated_packed_find(IMAGE_RENDERING_NAMES, IMAGE_RENDERING_ENDS, name);
    if (!i.some)
        return (struct image_rendering_option){};
    return (struct image_rendering_option){true, IMAGE_RENDERING_ALL.at[i.value]};
}

// schema.rs:4597-4597
struct slice interpolate_size_name(enum interpolate_size self) {
    return generated_packed_name(INTERPOLATE_SIZE_NAMES, INTERPOLATE_SIZE_ENDS, self);
}

// schema.rs:4599-4601
struct interpolate_size_option interpolate_size_from_name(struct slice name) {
    struct size_option i = generated_packed_find(INTERPOLATE_SIZE_NAMES, INTERPOLATE_SIZE_ENDS, name);
    if (!i.some)
        return (struct interpolate_size_option){};
    return (struct interpolate_size_option){true, INTERPOLATE_SIZE_ALL.at[i.value]};
}

// schema.rs:4628-4628
struct slice isolation_name(enum isolation self) {
    return generated_packed_name(ISOLATION_NAMES, ISOLATION_ENDS, self);
}

// schema.rs:4630-4632
struct isolation_option isolation_from_name(struct slice name) {
    struct size_option i = generated_packed_find(ISOLATION_NAMES, ISOLATION_ENDS, name);
    if (!i.some)
        return (struct isolation_option){};
    return (struct isolation_option){true, ISOLATION_ALL.at[i.value]};
}

// schema.rs:4673-4673
struct slice justify_content_name(enum justify_content self) {
    return generated_packed_name(JUSTIFY_CONTENT_NAMES, JUSTIFY_CONTENT_ENDS, self);
}

// schema.rs:4675-4677
struct justify_content_option justify_content_from_name(struct slice name) {
    struct size_option i = generated_packed_find(JUSTIFY_CONTENT_NAMES, JUSTIFY_CONTENT_ENDS, name);
    if (!i.some)
        return (struct justify_content_option){};
    return (struct justify_content_option){true, JUSTIFY_CONTENT_ALL.at[i.value]};
}

// schema.rs:4760-4760
struct slice justify_items_name(enum justify_items self) {
    return generated_packed_name(JUSTIFY_ITEMS_NAMES, JUSTIFY_ITEMS_ENDS, self);
}

// schema.rs:4762-4764
struct justify_items_option justify_items_from_name(struct slice name) {
    struct size_option i = generated_packed_find(JUSTIFY_ITEMS_NAMES, JUSTIFY_ITEMS_ENDS, name);
    if (!i.some)
        return (struct justify_items_option){};
    return (struct justify_items_option){true, JUSTIFY_ITEMS_ALL.at[i.value]};
}

// schema.rs:4791-4791
struct slice mask_type_name(enum mask_type self) {
    return generated_packed_name(MASK_TYPE_NAMES, MASK_TYPE_ENDS, self);
}

// schema.rs:4793-4795
struct mask_type_option mask_type_from_name(struct slice name) {
    struct size_option i = generated_packed_find(MASK_TYPE_NAMES, MASK_TYPE_ENDS, name);
    if (!i.some)
        return (struct mask_type_option){};
    return (struct mask_type_option){true, MASK_TYPE_ALL.at[i.value]};
}

// schema.rs:4850-4850
struct slice mix_blend_mode_name(enum mix_blend_mode self) {
    return generated_packed_name(MIX_BLEND_MODE_NAMES, MIX_BLEND_MODE_ENDS, self);
}

// schema.rs:4852-4854
struct mix_blend_mode_option mix_blend_mode_from_name(struct slice name) {
    struct size_option i = generated_packed_find(MIX_BLEND_MODE_NAMES, MIX_BLEND_MODE_ENDS, name);
    if (!i.some)
        return (struct mix_blend_mode_option){};
    return (struct mix_blend_mode_option){true, MIX_BLEND_MODE_ALL.at[i.value]};
}

// schema.rs:4887-4887
struct slice object_fit_name(enum object_fit self) {
    return generated_packed_name(OBJECT_FIT_NAMES, OBJECT_FIT_ENDS, self);
}

// schema.rs:4889-4891
struct object_fit_option object_fit_from_name(struct slice name) {
    struct size_option i = generated_packed_find(OBJECT_FIT_NAMES, OBJECT_FIT_ENDS, name);
    if (!i.some)
        return (struct object_fit_option){};
    return (struct object_fit_option){true, OBJECT_FIT_ALL.at[i.value]};
}

// schema.rs:4918-4918
struct slice outline_style_name(enum outline_style self) {
    return generated_packed_name(OUTLINE_STYLE_NAMES, OUTLINE_STYLE_ENDS, self);
}

// schema.rs:4920-4922
struct outline_style_option outline_style_from_name(struct slice name) {
    struct size_option i = generated_packed_find(OUTLINE_STYLE_NAMES, OUTLINE_STYLE_ENDS, name);
    if (!i.some)
        return (struct outline_style_option){};
    return (struct outline_style_option){true, OUTLINE_STYLE_ALL.at[i.value]};
}

// schema.rs:4955-4955
struct slice generated_overflow_name(enum generated_overflow self) {
    return generated_packed_name(GENERATED_OVERFLOW_NAMES, GENERATED_OVERFLOW_ENDS, self);
}

// schema.rs:4957-4959
struct generated_overflow_option generated_overflow_from_name(struct slice name) {
    struct size_option i = generated_packed_find(GENERATED_OVERFLOW_NAMES, GENERATED_OVERFLOW_ENDS, name);
    if (!i.some)
        return (struct generated_overflow_option){};
    return (struct generated_overflow_option){true, GENERATED_OVERFLOW_ALL.at[i.value]};
}

// schema.rs:4977-4984
struct overflow_wrap_option overflow_wrap_from_wire(uint8_t value) {
    switch (value) {
    case 0:
        return (struct overflow_wrap_option){true, OVERFLOW_WRAP_NORMAL};
    case 1:
        return (struct overflow_wrap_option){true, OVERFLOW_WRAP_BREAK_WORD};
    case 2:
        return (struct overflow_wrap_option){true, OVERFLOW_WRAP_ANYWHERE};
    default:
        return (struct overflow_wrap_option){};
    }
}

// schema.rs:4988-4988
struct slice overflow_wrap_name(enum overflow_wrap self) {
    return generated_packed_name(OVERFLOW_WRAP_NAMES, OVERFLOW_WRAP_ENDS, self);
}

// schema.rs:4990-4992
struct overflow_wrap_option overflow_wrap_from_name(struct slice name) {
    struct size_option i = generated_packed_find(OVERFLOW_WRAP_NAMES, OVERFLOW_WRAP_ENDS, name);
    if (!i.some)
        return (struct overflow_wrap_option){};
    return (struct overflow_wrap_option){true, OVERFLOW_WRAP_ALL.at[i.value]};
}

// schema.rs:5021-5021
struct slice overscroll_behavior_name(enum overscroll_behavior self) {
    return generated_packed_name(OVERSCROLL_BEHAVIOR_NAMES, OVERSCROLL_BEHAVIOR_ENDS, self);
}

// schema.rs:5023-5025
struct overscroll_behavior_option overscroll_behavior_from_name(struct slice name) {
    struct size_option i = generated_packed_find(OVERSCROLL_BEHAVIOR_NAMES, OVERSCROLL_BEHAVIOR_ENDS, name);
    if (!i.some)
        return (struct overscroll_behavior_option){};
    return (struct overscroll_behavior_option){true, OVERSCROLL_BEHAVIOR_ALL.at[i.value]};
}

// schema.rs:5070-5070
struct slice pointer_events_name(enum pointer_events self) {
    return generated_packed_name(POINTER_EVENTS_NAMES, POINTER_EVENTS_ENDS, self);
}

// schema.rs:5072-5074
struct pointer_events_option pointer_events_from_name(struct slice name) {
    struct size_option i = generated_packed_find(POINTER_EVENTS_NAMES, POINTER_EVENTS_ENDS, name);
    if (!i.some)
        return (struct pointer_events_option){};
    return (struct pointer_events_option){true, METRIC_POINTER_EVENTS_ALL.at[i.value]};
}

// schema.rs:5181-5181
struct slice position_area_name(enum position_area self) {
    return generated_packed_name(POSITION_AREA_NAMES, POSITION_AREA_ENDS, self);
}

// schema.rs:5183-5185
struct position_area_option position_area_from_name(struct slice name) {
    struct size_option i = generated_packed_find(POSITION_AREA_NAMES, POSITION_AREA_ENDS, name);
    if (!i.some)
        return (struct position_area_option){};
    return (struct position_area_option){true, POSITION_AREA_ALL.at[i.value]};
}

// schema.rs:5218-5218
struct slice position_type_name(enum position_type self) {
    return generated_packed_name(POSITION_TYPE_NAMES, POSITION_TYPE_ENDS, self);
}

// schema.rs:5220-5222
struct position_type_option position_type_from_name(struct slice name) {
    struct size_option i = generated_packed_find(POSITION_TYPE_NAMES, POSITION_TYPE_ENDS, name);
    if (!i.some)
        return (struct position_type_option){};
    return (struct position_type_option){true, POSITION_TYPE_ALL.at[i.value]};
}

// schema.rs:5259-5259
struct slice press_haptic_name(enum press_haptic self) {
    return generated_packed_name(PRESS_HAPTIC_NAMES, PRESS_HAPTIC_ENDS, self);
}

// schema.rs:5261-5263
struct press_haptic_option press_haptic_from_name(struct slice name) {
    struct size_option i = generated_packed_find(PRESS_HAPTIC_NAMES, PRESS_HAPTIC_ENDS, name);
    if (!i.some)
        return (struct press_haptic_option){};
    return (struct press_haptic_option){true, PRESS_HAPTIC_ALL.at[i.value]};
}

// schema.rs:5298-5298
struct slice resize_name(enum resize self) {
    return generated_packed_name(RESIZE_NAMES, RESIZE_ENDS, self);
}

// schema.rs:5300-5302
struct resize_option resize_from_name(struct slice name) {
    struct size_option i = generated_packed_find(RESIZE_NAMES, RESIZE_ENDS, name);
    if (!i.some)
        return (struct resize_option){};
    return (struct resize_option){true, RESIZE_ALL.at[i.value]};
}

// schema.rs:5419-5419
struct slice safe_area_edges_name(enum safe_area_edges self) {
    return generated_packed_name(SAFE_AREA_EDGES_NAMES, SAFE_AREA_EDGES_ENDS, self);
}

// schema.rs:5421-5423
struct safe_area_edges_option safe_area_edges_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SAFE_AREA_EDGES_NAMES, SAFE_AREA_EDGES_ENDS, name);
    if (!i.some)
        return (struct safe_area_edges_option){};
    return (struct safe_area_edges_option){true, SAFE_AREA_EDGES_ALL.at[i.value]};
}

// schema.rs:5427-5439
uint8_t safe_area_edges_keyword_bits(enum safe_area_edges self) {
    if (self == SAFE_AREA_EDGES_NONE)
        return 0;
    uint32_t bit = 0;
    uint8_t no = 0, all = 0;
    for (uint32_t i = 1; i < SAFE_AREA_EDGES_ALL.count; i++) {
        enum safe_area_edges v = SAFE_AREA_EDGES_ALL.at[i];
        struct slice word = safe_area_edges_name(v);
        if (slice_is(word, "none"))
            continue;
        uint8_t own = (uint8_t)(1u << bit);
        bit++;
        if (v == self)
            return own;
        if (slice_starts(word, TEXT("no-")))
            no |= own;
        all |= own;
    }
    return no == 0 ? all : no;
}

// schema.rs:5443-5456
static bool safe_area_edges_paired(enum safe_area_edges v, uint8_t bits) {
    struct slice name = safe_area_edges_name(v), rest;
    if (!slice_strip_prefix(name, TEXT("no-"), &rest))
        return false;
    struct safe_area_edges_option on = safe_area_edges_from_name(rest);
    return on.some && (bits & safe_area_edges_keyword_bits(on.value)) != 0
           && (bits & safe_area_edges_keyword_bits(v)) != 0;
}

struct u8_option safe_area_edges_bits(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(text);
    uint8_t bits = 0;
    EACH (word, words) {
        struct safe_area_edges_option v = safe_area_edges_from_name(*word);
        if (!v.some)
            return (struct u8_option){};
        if ((v.value == SAFE_AREA_EDGES_NONE || slice_is(*word, "none")) && words.count > 1)
            return (struct u8_option){};
        uint8_t b = safe_area_edges_keyword_bits(v.value);
        if (bits & b)
            return (struct u8_option){};
        bits |= b;
    }
    if (words.count > 1) {
        for (uint32_t i = 0; i < SAFE_AREA_EDGES_ALL.count; i++) {
            if (safe_area_edges_paired(SAFE_AREA_EDGES_ALL.at[i], bits))
                return (struct u8_option){};
        }
    }
    if (words.count == 0)
        return (struct u8_option){};
    return (struct u8_option){true, bits};
}

// schema.rs:5491-5491
struct slice scroll_behavior_name(enum scroll_behavior self) {
    return generated_packed_name(SCROLL_BEHAVIOR_NAMES, SCROLL_BEHAVIOR_ENDS, self);
}

// schema.rs:5493-5495
struct scroll_behavior_option scroll_behavior_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SCROLL_BEHAVIOR_NAMES, SCROLL_BEHAVIOR_ENDS, name);
    if (!i.some)
        return (struct scroll_behavior_option){};
    return (struct scroll_behavior_option){true, SCROLL_BEHAVIOR_ALL.at[i.value]};
}

// schema.rs:5528-5530
struct scroll_edge_effect_option scroll_edge_effect_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SCROLL_EDGE_EFFECT_NAMES, SCROLL_EDGE_EFFECT_ENDS, name);
    if (!i.some)
        return (struct scroll_edge_effect_option){};
    return (struct scroll_edge_effect_option){true, SCROLL_EDGE_EFFECT_ALL.at[i.value]};
}

// schema.rs:5585-5585
struct slice scroll_snap_align_name(enum scroll_snap_align self) {
    return generated_packed_name(SCROLL_SNAP_ALIGN_NAMES, SCROLL_SNAP_ALIGN_ENDS, self);
}

// schema.rs:5587-5589
struct scroll_snap_align_option scroll_snap_align_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SCROLL_SNAP_ALIGN_NAMES, SCROLL_SNAP_ALIGN_ENDS, name);
    if (!i.some)
        return (struct scroll_snap_align_option){};
    return (struct scroll_snap_align_option){true, SCROLL_SNAP_ALIGN_ALL.at[i.value]};
}

// schema.rs:5616-5616
struct slice scroll_snap_stop_name(enum scroll_snap_stop self) {
    return generated_packed_name(SCROLL_SNAP_STOP_NAMES, SCROLL_SNAP_STOP_ENDS, self);
}

// schema.rs:5618-5620
struct scroll_snap_stop_option scroll_snap_stop_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SCROLL_SNAP_STOP_NAMES, SCROLL_SNAP_STOP_ENDS, name);
    if (!i.some)
        return (struct scroll_snap_stop_option){};
    return (struct scroll_snap_stop_option){true, SCROLL_SNAP_STOP_ALL.at[i.value]};
}

// schema.rs:5657-5657
struct slice scroll_snap_type_name(enum scroll_snap_type self) {
    return generated_packed_name(SCROLL_SNAP_TYPE_NAMES, SCROLL_SNAP_TYPE_ENDS, self);
}

// schema.rs:5659-5661
struct scroll_snap_type_option scroll_snap_type_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SCROLL_SNAP_TYPE_NAMES, SCROLL_SNAP_TYPE_ENDS, name);
    if (!i.some)
        return (struct scroll_snap_type_option){};
    return (struct scroll_snap_type_option){true, SCROLL_SNAP_TYPE_ALL.at[i.value]};
}

// schema.rs:5690-5690
struct slice scrollbar_width_name(enum scrollbar_width self) {
    return generated_packed_name(SCROLLBAR_WIDTH_NAMES, SCROLLBAR_WIDTH_ENDS, self);
}

// schema.rs:5692-5694
struct scrollbar_width_option scrollbar_width_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SCROLLBAR_WIDTH_NAMES, SCROLLBAR_WIDTH_ENDS, name);
    if (!i.some)
        return (struct scrollbar_width_option){};
    return (struct scrollbar_width_option){true, SCROLLBAR_WIDTH_ALL.at[i.value]};
}

// schema.rs:5721-5721
struct slice smart_invert_name(enum smart_invert self) {
    return generated_packed_name(SMART_INVERT_NAMES, SMART_INVERT_ENDS, self);
}

// schema.rs:5723-5725
struct smart_invert_option smart_invert_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SMART_INVERT_NAMES, SMART_INVERT_ENDS, name);
    if (!i.some)
        return (struct smart_invert_option){};
    return (struct smart_invert_option){true, SMART_INVERT_ALL.at[i.value]};
}

// schema.rs:5754-5754
struct slice stroke_linecap_name(enum stroke_linecap self) {
    return generated_packed_name(STROKE_LINECAP_NAMES, STROKE_LINECAP_ENDS, self);
}

// schema.rs:5756-5758
struct stroke_linecap_option stroke_linecap_from_name(struct slice name) {
    struct size_option i = generated_packed_find(STROKE_LINECAP_NAMES, STROKE_LINECAP_ENDS, name);
    if (!i.some)
        return (struct stroke_linecap_option){};
    return (struct stroke_linecap_option){true, STROKE_LINECAP_ALL.at[i.value]};
}

// schema.rs:5787-5787
struct slice stroke_linejoin_name(enum stroke_linejoin self) {
    return generated_packed_name(STROKE_LINEJOIN_NAMES, STROKE_LINEJOIN_ENDS, self);
}

// schema.rs:5789-5791
struct stroke_linejoin_option stroke_linejoin_from_name(struct slice name) {
    struct size_option i = generated_packed_find(STROKE_LINEJOIN_NAMES, STROKE_LINEJOIN_ENDS, name);
    if (!i.some)
        return (struct stroke_linejoin_option){};
    return (struct stroke_linejoin_option){true, STROKE_LINEJOIN_ALL.at[i.value]};
}

// schema.rs:5832-5832
struct slice symbol_effect_name(enum symbol_effect self) {
    return generated_packed_name(SYMBOL_EFFECT_NAMES, SYMBOL_EFFECT_ENDS, self);
}

// schema.rs:5834-5836
struct symbol_effect_option symbol_effect_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SYMBOL_EFFECT_NAMES, SYMBOL_EFFECT_ENDS, name);
    if (!i.some)
        return (struct symbol_effect_option){};
    return (struct symbol_effect_option){true, SYMBOL_EFFECT_ALL.at[i.value]};
}

// schema.rs:5867-5867
struct slice symbol_rendering_name(enum symbol_rendering self) {
    return generated_packed_name(SYMBOL_RENDERING_NAMES, SYMBOL_RENDERING_ENDS, self);
}

// schema.rs:5869-5871
struct symbol_rendering_option symbol_rendering_from_name(struct slice name) {
    struct size_option i = generated_packed_find(SYMBOL_RENDERING_NAMES, SYMBOL_RENDERING_ENDS, name);
    if (!i.some)
        return (struct symbol_rendering_option){};
    return (struct symbol_rendering_option){true, SYMBOL_RENDERING_ALL.at[i.value]};
}

// schema.rs:5892-5902
struct text_align_option text_align_from_wire(uint8_t value) {
    switch (value) {
    case 0:
        return (struct text_align_option){true, TEXT_ALIGN_LEFT};
    case 1:
        return (struct text_align_option){true, TEXT_ALIGN_CENTER};
    case 2:
        return (struct text_align_option){true, TEXT_ALIGN_RIGHT};
    case 3:
        return (struct text_align_option){true, TEXT_ALIGN_JUSTIFY};
    case 4:
        return (struct text_align_option){true, TEXT_ALIGN_START};
    case 5:
        return (struct text_align_option){true, TEXT_ALIGN_END};
    default:
        return (struct text_align_option){};
    }
}

// schema.rs:5906-5906
struct slice text_align_name(enum text_align self) {
    return generated_packed_name(TEXT_ALIGN_NAMES, TEXT_ALIGN_ENDS, self);
}

// schema.rs:5908-5910
struct text_align_option text_align_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TEXT_ALIGN_NAMES, TEXT_ALIGN_ENDS, name);
    if (!i.some)
        return (struct text_align_option){};
    return (struct text_align_option){true, TEXT_ALIGN_ALL.at[i.value]};
}

// schema.rs:5939-5939
struct slice text_anchor_name(enum text_anchor self) {
    return generated_packed_name(TEXT_ANCHOR_NAMES, TEXT_ANCHOR_ENDS, self);
}

// schema.rs:5941-5943
struct text_anchor_option text_anchor_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TEXT_ANCHOR_NAMES, TEXT_ANCHOR_ENDS, name);
    if (!i.some)
        return (struct text_anchor_option){};
    return (struct text_anchor_option){true, TEXT_ANCHOR_ALL.at[i.value]};
}

// schema.rs:5965-5976
struct text_box_edge_option text_box_edge_from_wire(uint8_t value) {
    switch (value) {
    case 0:
        return (struct text_box_edge_option){true, TEXT_BOX_EDGE_AUTO};
    case 1:
        return (struct text_box_edge_option){true, TEXT_BOX_EDGE_TEXT};
    case 2:
        return (struct text_box_edge_option){true, TEXT_BOX_EDGE_CAP};
    case 3:
        return (struct text_box_edge_option){true, TEXT_BOX_EDGE_EX};
    case 4:
        return (struct text_box_edge_option){true, TEXT_BOX_EDGE_TEXT_ALPHABETIC};
    case 5:
        return (struct text_box_edge_option){true, TEXT_BOX_EDGE_CAP_ALPHABETIC};
    case 6:
        return (struct text_box_edge_option){true, TEXT_BOX_EDGE_EX_ALPHABETIC};
    default:
        return (struct text_box_edge_option){};
    }
}

// schema.rs:5980-5980
struct slice text_box_edge_name(enum text_box_edge self) {
    return generated_packed_name(TEXT_BOX_EDGE_NAMES, TEXT_BOX_EDGE_ENDS, self);
}

// schema.rs:5982-5984
struct text_box_edge_option text_box_edge_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TEXT_BOX_EDGE_NAMES, TEXT_BOX_EDGE_ENDS, name);
    if (!i.some)
        return (struct text_box_edge_option){};
    return (struct text_box_edge_option){true, TEXT_BOX_EDGE_ALL.at[i.value]};
}

// schema.rs:6003-6011
struct text_box_trim_option text_box_trim_from_wire(uint8_t value) {
    switch (value) {
    case 0:
        return (struct text_box_trim_option){true, TEXT_BOX_TRIM_NONE};
    case 1:
        return (struct text_box_trim_option){true, TEXT_BOX_TRIM_TRIM_START};
    case 2:
        return (struct text_box_trim_option){true, TEXT_BOX_TRIM_TRIM_END};
    case 3:
        return (struct text_box_trim_option){true, TEXT_BOX_TRIM_TRIM_BOTH};
    default:
        return (struct text_box_trim_option){};
    }
}

// schema.rs:6015-6015
struct slice text_box_trim_name(enum text_box_trim self) {
    return generated_packed_name(TEXT_BOX_TRIM_NAMES, TEXT_BOX_TRIM_ENDS, self);
}

// schema.rs:6017-6019
struct text_box_trim_option text_box_trim_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TEXT_BOX_TRIM_NAMES, TEXT_BOX_TRIM_ENDS, name);
    if (!i.some)
        return (struct text_box_trim_option){};
    return (struct text_box_trim_option){true, TEXT_BOX_TRIM_ALL.at[i.value]};
}

// schema.rs:6050-6050
struct slice text_decoration_line_name(enum text_decoration_line self) {
    return generated_packed_name(TEXT_DECORATION_LINE_NAMES, TEXT_DECORATION_LINE_ENDS, self);
}

// schema.rs:6052-6054
struct text_decoration_line_option text_decoration_line_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TEXT_DECORATION_LINE_NAMES, TEXT_DECORATION_LINE_ENDS, name);
    if (!i.some)
        return (struct text_decoration_line_option){};
    return (struct text_decoration_line_option){true, TEXT_DECORATION_LINE_ALL.at[i.value]};
}

// schema.rs:6072-6079
struct text_overflow_option text_overflow_from_wire(uint8_t value) {
    switch (value) {
    case 0:
        return (struct text_overflow_option){true, TEXT_OVERFLOW_CLIP};
    case 1:
        return (struct text_overflow_option){true, TEXT_OVERFLOW_ELLIPSIS};
    case 2:
        return (struct text_overflow_option){true, TEXT_OVERFLOW_EXACT_MIDDLE};
    default:
        return (struct text_overflow_option){};
    }
}

// schema.rs:6083-6083
struct slice text_overflow_name(enum text_overflow self) {
    return generated_packed_name(TEXT_OVERFLOW_NAMES, TEXT_OVERFLOW_ENDS, self);
}

// schema.rs:6085-6087
struct text_overflow_option text_overflow_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TEXT_OVERFLOW_NAMES, TEXT_OVERFLOW_ENDS, name);
    if (!i.some)
        return (struct text_overflow_option){};
    return (struct text_overflow_option){true, TEXT_OVERFLOW_ALL.at[i.value]};
}

// schema.rs:6118-6118
struct slice text_transform_name(enum text_transform self) {
    return generated_packed_name(TEXT_TRANSFORM_NAMES, TEXT_TRANSFORM_ENDS, self);
}

// schema.rs:6120-6122
struct text_transform_option text_transform_from_name(struct slice name) {
    struct size_option i = generated_packed_find(TEXT_TRANSFORM_NAMES, TEXT_TRANSFORM_ENDS, name);
    if (!i.some)
        return (struct text_transform_option){};
    return (struct text_transform_option){true, TEXT_TRANSFORM_ALL.at[i.value]};
}
