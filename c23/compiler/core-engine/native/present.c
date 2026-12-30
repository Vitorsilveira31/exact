// engine/core-engine/src/native/present.rs
#include "../core-engine.h"

#if EXACT_NATIVE
static struct f32_x4_gradient_ramp_x2_pair present_gradient_layer(const struct linear_fill *fill,
                                                                  struct f32_x2 arg1);

// The side table that holds the rows of one table.
static const struct side *present_side_of(enum scene_table table) {
    EACH_SIDE(side) {
        if (side->table == table)
            return side;
    }
    UNREACHABLE("no side table holds these rows");
}

static bool present_is_textarea(void *context, struct slice word) {
    (void)context;
    return slice_is(word, "textarea");
}

// The Debug text of a fault, as `CoreFault` derives it.
static struct slice present_fault_debug(struct core_fault fault) {
    static const struct slice NAMES[] = {
        [CORE_FAULT_DIV_BY_ZERO] = TEXT("DivByZero"),
        [CORE_FAULT_CYCLE_DETECTED] = TEXT("CycleDetected"),
        [CORE_FAULT_INVALID_PHASE] = TEXT("InvalidPhase"),
        [CORE_FAULT_STEP_BUDGET_EXCEEDED] = TEXT("StepBudgetExceeded"),
        [CORE_FAULT_DEPTH_BUDGET_EXCEEDED] = TEXT("DepthBudgetExceeded"),
        [CORE_FAULT_TYPE_MISMATCH] = TEXT("TypeMismatch"),
        [CORE_FAULT_OUT_OF_BOUNDS] = TEXT("OutOfBounds"),
        [CORE_FAULT_ALLOCATION_REFUSED] = TEXT("AllocationRefused"),
        [CORE_FAULT_RESOURCE_EXHAUSTED] = TEXT("ResourceExhausted"),
        [CORE_FAULT_INVALID_PLAN] = TEXT("InvalidPlan"),
        [CORE_FAULT_MALFORMED_RECORD] = TEXT("MalformedRecord"),
        [CORE_FAULT_MALFORMED_STYLE] = TEXT("MalformedStyle"),
        [CORE_FAULT_INTEGER_OVERFLOW] = TEXT("IntegerOverflow"),
        [CORE_FAULT_STALE_SLOT] = TEXT("StaleSlot"),
        [CORE_FAULT_STALE_BASE] = TEXT("StaleBase"),
        [CORE_FAULT_BUDGET_EXCEEDED] = TEXT("BudgetExceeded"),
        [CORE_FAULT_STALE_SCOPE] = TEXT("StaleScope"),
        [CORE_FAULT_SENDS_WAITING] = TEXT("SendsWaiting"),
        [CORE_FAULT_LAYOUT_REFUSED] = TEXT("LayoutRefused"),
    };
    static const struct slice KEYS[] = {
        [LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT] = TEXT("GridTrackLimit"),
        [LAYOUT_REFUSAL_KEY_WRITING_MODE] = TEXT("WritingMode"),
        [LAYOUT_REFUSAL_KEY_UNLINKED_FLEX] = TEXT("UnlinkedFlex"),
        [LAYOUT_REFUSAL_KEY_UNLINKED_GRID] = TEXT("UnlinkedGrid"),
        [LAYOUT_REFUSAL_KEY_UNLINKED_INLINE] = TEXT("UnlinkedInline"),
        [LAYOUT_REFUSAL_KEY_UNLINKED_COLUMNS] = TEXT("UnlinkedColumns"),
        [LAYOUT_REFUSAL_KEY_UNLINKED_SOLVER] = TEXT("UnlinkedSolver"),
        [LAYOUT_REFUSAL_KEY_SPACE] = TEXT("Space"),
        [LAYOUT_REFUSAL_KEY_FRAGMENTATION] = TEXT("Fragmentation"),
        [LAYOUT_REFUSAL_KEY_LENGTH] = TEXT("Length"),
        [LAYOUT_REFUSAL_KEY_LEAF] = TEXT("Leaf"),
        [LAYOUT_REFUSAL_KEY_NODE] = TEXT("Node"),
        [LAYOUT_REFUSAL_KEY_FONT_RANGE] = TEXT("FontRange"),
        [LAYOUT_REFUSAL_KEY_REVERSE_SCROLL] = TEXT("ReverseScroll"),
#if EXACT_LAYOUT_DIAGNOSTICS
        [LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS] = TEXT("UnstableInsets"),
#endif
    };
    if (fault.kind == CORE_FAULT_LAYOUT_REFUSED)
        return format("{}({})", NAMES[fault.kind], KEYS[fault.layout_refused]);
    return NAMES[fault.kind];
}
#endif

#if EXACT_NATIVE
// present.rs:4-61
bool present_field(struct scene_sides *sides, uint32_t node, struct f32_x2 margins, struct sites_site site,
                   struct slice_option control, const struct text_node *source,
                   struct native_tables_option linked, struct slice *error) {
    struct slice raw_ty = control.some ? slice_ascii_lower(control.value) : TEXT("text");
    struct scene_delta_text_option tag =
        properties_properties_string(&source->properties, STRING_PROPERTY_SEMANTIC_TAG);
    bool is_textarea = tag.some && scene_delta_text_with_str_bool(&tag.value, present_is_textarea, nullptr);
    struct slice ty = is_textarea ? TEXT("text") : raw_ty;
    bool special = slice_in(ty, "email", "url", "password");
    struct slice keyboard_word = ty, content_word = TEXT("on"), returnkey_word = TEXT("done");
    if (is_textarea) {
        keyboard_word = TEXT("text");
        returnkey_word = TEXT("enter");
    } else if (slice_is(ty, "email")) {
        content_word = TEXT("email");
    } else if (slice_is(ty, "password")) {
        keyboard_word = TEXT("text");
        content_word = TEXT("current-password");
    } else if (slice_is(ty, "search")) {
        returnkey_word = TEXT("search");
    }
    uint32_t keyboard = 0, capitalization = 0, returnkey = 0, content = 0;
    struct slice ignored = {};
    if (!scene_field_keyboard(keyboard_word, &keyboard, &ignored)
        && !scene_field_keyboard(TEXT("text"), &keyboard, error))
        return false;
    if (!scene_field_capitalization(special ? TEXT("none") : TEXT("sentences"), &capitalization, error))
        return false;
    if (!scene_field_returnkey(returnkey_word, &returnkey, error))
        return false;
    if (!scene_field_content(content_word, &content, error))
        return false;
    struct u32_x2_option colour = site.placeholder_colour;
    // Site::SELECTION is on, so bit 0 of the editor events is the selection flag itself.
    struct field_hints row = {
        .node = node,
        .capitalization = capitalization,
        .keyboard = keyboard,
        .returnkey = returnkey,
        .content = content,
        .correction_off = special,
        .search = slice_is(ty, "search"),
        .secure = slice_is(ty, "password"),
        .editor_events = (uint32_t)site.selection_change | ((uint32_t)site.composition_end << 1)
                         | ((uint32_t)site.paste << 2) | ((uint32_t)site.composition_start << 3),
        .content_sizing = site.content_sizing,
        .coloured = colour.some,
        .light = colour.some ? colour.value.at[0] : 0,
        .dark = colour.some ? colour.value.at[1] : 0,
        .scroll_margin_top = margins.at[0],
        .scroll_margin_bottom = margins.at[1],
    };
    if (linked.some && linked.value.field && !linked.value.field(&source->properties, ty, &row, error))
        return false;
    struct slice_option placeholder = {};
    struct core_fault fault = {};
    if (!properties_properties_owned(&source->properties, STRING_PROPERTY_PLACEHOLDER, &placeholder,
                                     &fault)) {
        *error = present_fault_debug(fault);
        return false;
    }
    publication_insert(present_side_of(SCENE_TABLE_FIELD_HINTS), sides, &row,
                       placeholder.some ? placeholder.value : (struct slice){});
    return true;
}

// present.rs:63-74
void present_press_feedback(struct scene_sides *sides, uint32_t node, uint32_t flags,
                            const struct paint_inputs *paint) {
    if ((flags & (PRESSABLE | EDITABLE)) != 0 && paint && paint->press_haptic != 0) {
        struct press_cue cue = press_cue_new(node, paint->press_haptic);
        publication_side(present_side_of(SCENE_TABLE_PRESS_CUE), sides, &cue);
    }
}

// present.rs:76-107
// The start, the end and the light and dark stops of a layer, as fractions of its box. A radial
// layer starts at its centre and ends at the corner of the box its shape fills.
static struct f32_x4_gradient_ramp_x2_pair present_gradient_layer(const struct linear_fill *fill,
                                                                  struct f32_x2 arg1) {
    float w = arg1.at[0], h = arg1.at[1];
    struct f32_x2 axis = {{bits_float(fill->axis.at[0]), bits_float(fill->axis.at[1])}};
    struct f32_f32_pair_x2 line = gradient_line((struct f32_x2){{w, h}}, axis, fill->corner);
#if EXACT_BACKGROUND_LAYERS
    struct radial_option shape = linear_fill_shape(fill);
    if (shape.some) {
        struct f32_f32_pair_x2 placed = radial_place(shape.value, arg1, hypotf);
        struct f32_f32_pair centre = placed.at[0], radii = placed.at[1];
        // A shape without an area paints its last colour (CSS Images 3 §3.2.3).
        float rx = 1e-3f, ry = 1e-3f;
        if (radii.first > 0.f && radii.second > 0.f) {
            rx = radii.first;
            ry = radii.second;
        }
        line.at[0] = centre;
        line.at[1] = (struct f32_f32_pair){centre.first + rx, centre.second + ry};
    }
#endif
    float x = line.at[0].first, y = line.at[0].second, u = line.at[1].first, v = line.at[1].second;
    struct gradient_ramp_x2 ramps = {};
    for (uint32_t r = 0; r < 2; r++) {
        struct u32_x2_list stops = fill->ramps.at[r];
        struct gradient_ramp ramp = {.count = stops.count};
        for (uint32_t i = 0; i < stops.count && i < 16; i++)
            ramp.stops.at[i] = scene_gradient_stop_new(bits_float(stops.at[i].at[0]), stops.at[i].at[1]);
        ramps.at[r] = ramp;
    }
    struct f32_x4 box = {{x / w, y / h, u / w, v / h}};
    return (struct f32_x4_gradient_ramp_x2_pair){box, ramps};
}

// present.rs:109-233
bool present(const struct core_plan_paint_reader *core, struct scene_sides *sides, struct f32_x2 arg2,
             uint32_t node, enum scene_kind kind, const struct text_node *row,
             const struct computed_style *style, const struct paint_inputs *paint,
             struct presentation_presentation presentation, struct slice *error) {
    // An `iframe` opens its document there.
#if EXACT_READER_PLACE
    if (kind == SCENE_KIND_SCROLL || kind == SCENE_KIND_WEB_VIEW) {
#else
    if (kind == SCENE_KIND_SCROLL) {
#endif
        struct f32_option left = lists_scroll_offset(&row->properties, GENERATED_PROP_ID_SCROLL_LEFT);
        struct f32_option top = lists_scroll_offset(&row->properties, GENERATED_PROP_ID_SCROLL_TOP);
        uint32_t axes = (uint32_t)left.some | ((uint32_t)top.some << 1);
        struct u32_option total = core_plan_paint_reader_list_total_count(core, row->id);
        // Leave the first request pending until a window has rows to position.
        if (axes != 0 && (!EXACT_HOST_APPKIT || !(total.some && total.value == 0))) {
            float x = left.some ? left.value : 0.f, y = top.some ? top.value : 0.f;
            uint32_t request = axes + 3 * (uint32_t)presentation.smooth_scroll;
            struct scene_scroll_position position = scene_scroll_position_new(node, request, x, y);
            publication_side(present_side_of(SCENE_TABLE_SCROLL_POSITION), sides, &position);
        }
    }
    // A symbol-only button has no text run to carry its own foreground.
    if (kind == SCENE_KIND_BUTTON && row->layout.some && text_presentation_colour(row->layout.value.text)) {
        struct layout_output l = row->layout.value;
        struct u32_x2 ink = text_presentation_ink(l.text, l.color, l.dark);
        struct text_colour colour = text_colour_new(node, ink.at[0], ink.at[1]);
        publication_side(present_side_of(SCENE_TABLE_TEXT_COLOUR), sides, &colour);
    }
    struct f32_x4 extra = presentation.slop;
    if (extra.at[0] != 0.f || extra.at[1] != 0.f || extra.at[2] != 0.f || extra.at[3] != 0.f) {
        struct slop slop = slop_new(node, extra.at[0], extra.at[1], extra.at[2], extra.at[3]);
        publication_side(present_side_of(SCENE_TABLE_SLOP), sides, &slop);
    }
    if (presentation.selection.some) {
        struct text_selection selection = text_selection_new(node, presentation.selection.value);
        publication_side(present_side_of(SCENE_TABLE_TEXT_SELECTION), sides, &selection);
    }
    // AppKit presents only swipes. SELECT holds every bit, so the gesture row is always recorded.
#if !EXACT_HOST_APPKIT || EXACT_MAC_SWIPES
    native_record_gesture(sides, node, row, style, paint, presentation);
#endif
    if ((scene_kind_flags(kind) & SCROLLS) != 0) {
        struct scroll_edge_option edge = carried_scroll_edge_row(node, paint);
        if (edge.some)
            publication_side(present_side_of(SCENE_TABLE_SCROLL_EDGE), sides, &edge.value);
    }
    if (paint && paint->foreground_blur.some) {
        struct foreground_blur blur = foreground_blur_new(node, paint->foreground_blur.value);
        publication_side(present_side_of(SCENE_TABLE_FOREGROUND_BLUR), sides, &blur);
    }
    if (paint && paint->gradient && arg2.at[0] > 0.f && arg2.at[1] > 0.f) {
        const struct linear_fill *fill = paint->gradient;
        struct f32_x4_gradient_ramp_x2_pair layer = present_gradient_layer(fill, arg2);
        struct f32_x4 box = layer.first;
        struct linear_gradient gradient = linear_gradient_new(
            node, box.at[0], box.at[1], box.at[2], box.at[3], layer.second.at[0], layer.second.at[1]);
#if EXACT_BACKGROUND_LAYERS
        gradient.radial = (uint32_t)linear_fill_shape(fill).some;
        struct linear_fill_list above = linear_fill_above(fill);
        gradient.above_count = above.count;
        for (uint32_t i = 0; i < above.count && i < 3; i++) {
            struct f32_x4_gradient_ramp_x2_pair upper = present_gradient_layer(&above.at[i], arg2);
            struct f32_x4 upper_box = upper.first;
            gradient.above.at[i] =
                gradient_layer_new(upper_box.at[0], upper_box.at[1], upper_box.at[2], upper_box.at[3],
                                   upper.second.at[0], upper.second.at[1]);
            gradient.radial |= (uint32_t)linear_fill_shape(&above.at[i]).some << (i + 1);
        }
#endif
        publication_side(present_side_of(SCENE_TABLE_LINEAR_GRADIENT), sides, &gradient);
    }
    struct scene_box_shadow_slice_pair_option shadow = carried_box_shadow_row(node, row, paint);
    if (shadow.some)
        publication_insert(present_side_of(SCENE_TABLE_BOX_SHADOW), sides, &shadow.value.first,
                           shadow.value.second);
    // An AppKit swipe moves the box from the place that its transform gives it.
    if (EXACT_MAC_SWIPES || presentation.depth != 0
        || !u64_gesture_slice_pair_map_has(sides->gestures, node)) {
        // The release and cancellation bits stay, for a contact that is still down.
#if !EXACT_CORE_PRODUCT
        if ((presentation.touch & 4) != 0 && gesture_commit_pan_off(&row->properties))
            presentation.touch &= ~4u;
#endif
        struct transform_option tr = carried_transform_row(node, paint, presentation);
        if (tr.some)
            publication_side(present_side_of(SCENE_TABLE_TRANSFORM), sides, &tr.value);
    } else if (EXACT_ANDROID_CANVAS) {
        // The gesture's row has the values of this box, except the percentages of its translation.
        // Send those and how the values change.
        const uint32_t TIMED = 1 | 4 | 128;
        struct transform_option tr = carried_transform_row(node, paint, presentation);
        if (tr.some
            && ((tr.value.transitions & TIMED) != 0 || tr.value.tx_pct != 0.f || tr.value.ty_pct != 0.f)) {
            struct transform moved = {
                .node = node,
                .tx_pct = tr.value.tx_pct,
                .ty_pct = tr.value.ty_pct,
                .scale = 1.f,
                .scale_y = 1.f,
                .axis_z = 1.f,
                .transitions = tr.value.transitions & TIMED,
                .scale_timing = tr.value.scale_timing,
                .translate_timing = tr.value.translate_timing,
                .rotate_timing = tr.value.rotate_timing,
            };
            publication_side(present_side_of(SCENE_TABLE_TRANSFORM), sides, &moved);
        }
    }
    struct press_feedback_option press = carried_press_feedback_row(node, paint);
    if (press.some)
        publication_side(present_side_of(SCENE_TABLE_PRESS_FEEDBACK), sides, &press.value);
    struct keyframe_anim_slice_pair_option animation = {};
    if (!carried_keyframe_anim_row(node, paint, &animation, error))
        return false;
    if (animation.some)
        publication_insert(present_side_of(SCENE_TABLE_KEYFRAME_ANIM), sides, &animation.value.first,
                           animation.value.second);
    return true;
}
#endif
