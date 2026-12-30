// engine/core-engine/src/carried.rs
#include "core-engine.h"

// The `f32` of an option of bits, as `Option::map(f32::from_bits)`.
static struct f32_option bits_option(struct u32_option bits) {
    return bits.some ? (struct f32_option){true, bits_float(bits.value)} : (struct f32_option){};
}

// `x.is_finite() ? x : 0.0`.
static float finite_or_zero(float v) {
    return isfinite(v) ? v : 0.0f;
}

// `v.clamp(0.0, 1.0)`; NaN stays NaN.
static float clamp_unit(float v) {
    if (v < 0.0f)
        v = 0.0f;
    if (v > 1.0f)
        v = 1.0f;
    return v;
}

// The layers of a box shadow, in the order of the Rust: a box's shadows, then the text shadow, then
// the drop shadows. A layer with no visible colour is skipped.
static void box_shadow_layer(const struct text_node *row, const struct core_plan_shadows_shadow_layer *layer,
                             bool glyph, struct scene_shadow_shadow_layer_list *out) {
    struct u32_x2 colour = {{0x000000ff, 0xffffffff}};
    if (layer->colour.kind == SHADOW_COLOUR_CURRENT) {
        // UIKit resolves text roles to light and dark ink before scene publication.
        if (row->layout.some && text_presentation_colour(row->layout.value.text)
            && !text_presentation_role_ink(row->layout.value.text))
            colour = text_presentation_ink(row->layout.value.text, row->layout.value.color,
                                           row->layout.value.dark);
    } else if (layer->colour.kind == SHADOW_COLOUR_FIXED) {
        colour = (struct u32_x2){{layer->colour.fixed, layer->colour.fixed}};
    } else {
        colour = layer->colour.pair;
    }
    if (((colour.at[0] | colour.at[1]) & 0xff) == 0)
        return;
    float x = bits_float(layer->geometry.at[0]), y = bits_float(layer->geometry.at[1]);
    float blur = bits_float(layer->geometry.at[2]), spread = bits_float(layer->geometry.at[3]);
    PUSH(out, ((struct scene_shadow_shadow_layer){
                  .inset = layer->inset,
                  .drop = layer->drop,
                  .glyph = glyph,
                  .offset_x = finite_or_zero(x),
                  .offset_y = finite_or_zero(y),
                  .blur = fmaxf(finite_or_zero(blur), 0.0f),
                  .spread = finite_or_zero(spread),
                  .light_rgba = colour.at[0],
                  .dark_rgba = colour.at[1],
              }));
}

// The side of the `Refresh` table, which `publication_side` takes with the row.
static const struct side *refresh_side(void) {
    EACH_SIDE(side)
    if (side->table == SCENE_TABLE_REFRESH)
        return side;
    UNREACHABLE("scene table without a side");
}

// The easing of a keyframe, its control points and piecewise stops read from their bits.
static struct wire_easing keyframe_easing(const struct anim_easing *e) {
    switch (e->kind) {
    case ANIM_EASING_LINEAR:
        return (struct wire_easing){.kind = WIRE_EASING_LINEAR};
    case ANIM_EASING_EASE:
        return (struct wire_easing){.kind = WIRE_EASING_EASE};
    case ANIM_EASING_EASE_IN:
        return (struct wire_easing){.kind = WIRE_EASING_EASE_IN};
    case ANIM_EASING_EASE_OUT:
        return (struct wire_easing){.kind = WIRE_EASING_EASE_OUT};
    case ANIM_EASING_EASE_IN_OUT:
        return (struct wire_easing){.kind = WIRE_EASING_EASE_IN_OUT};
    case ANIM_EASING_CUBIC_BEZIER: {
        const struct u32_x4 *b = &e->cubic_bezier;
        return (struct wire_easing){.kind = WIRE_EASING_CUBIC_BEZIER,
                                    .cubic_bezier = {bits_float(b->at[0]), bits_float(b->at[1]),
                                                     bits_float(b->at[2]), bits_float(b->at[3])}};
    }
    case ANIM_EASING_PIECEWISE_LINEAR: {
        struct f32_f32_pair_list stops = {};
        EACH (stop, e->piecewise_linear)
            PUSH(&stops, {bits_float(stop->at[0]), bits_float(stop->at[1])});
        return (struct wire_easing){.kind = WIRE_EASING_PIECEWISE_LINEAR, .piecewise_linear = stops};
    }
    }
    UNREACHABLE("anim easing kind");
}

// One stop of a keyframe track.
static struct wire_stop keyframe_stop(const struct anim_stop *s) {
    struct wire_stop out = {
        .offset = bits_float(s->offset),
        .opacity = bits_option(s->opacity),
        .rotate = bits_option(s->rotate),
        .background = s->background,
    };
    if (s->easing.some)
        out.easing = (struct wire_easing_option){true, keyframe_easing(&s->easing.value)};
    if (s->translate.some) {
        out.translate.some = true;
        for (uint32_t i = 0; i < 4; i++)
            out.translate.value.at[i] = bits_float(s->translate.value.at[i]);
    }
    if (s->scale.some) {
        out.scale.some = true;
        out.scale.value.at[0] = bits_float(s->scale.value.at[0]);
        out.scale.value.at[1] = bits_float(s->scale.value.at[1]);
    }
    return out;
}

// The entries of one track (enter or exit) as the wire format writes them.
static struct wire_anim_list keyframe_entries(struct anim_entry_list entries) {
    struct wire_anim_list out = {};
    EACH (entry, entries) {
        struct wire_stop_list stops = {};
        EACH (stop, entry->stops)
            PUSH(&stops, keyframe_stop(stop));
        PUSH(&out, ((struct wire_anim){
                       .name = entry->name,
                       .duration_ms = bits_float(entry->duration_ms),
                       .delay_ms = bits_float(entry->delay_ms),
                       .iterations = bits_float(entry->iterations),
                       .infinite = entry->infinite,
                       .paused = entry->paused,
                       .direction = entry->direction,
                       .fill_mode = entry->fill_mode,
                       .easing = keyframe_easing(&entry->easing),
                       .stops = stops,
                   }));
    }
    return out;
}

#if EXACT_NATIVE
// carried.rs:481-564
struct button_face_option carried_button_face_row(uint32_t node, struct set *set,
                                                  const struct computed_style *computed_style,
                                                  struct f32_option_x4 padding,
                                                  const struct computed_style *caption_style,
                                                  const struct paint_inputs *paint, bool symbol_after_text) {
    struct button_face face = {};
    struct u32_x2 configuration =
        computed_style ? computed_style_button_configuration(computed_style) : (struct u32_x2){};
    face.style = configuration.at[0];
    face.control_size = configuration.at[1];
    if (face.style == 0)
        face.style = carried_style_index(set, GENERATED_PROP_ID_BUTTON_STYLE, BUTTON_STYLES);
    // The placement follows the flex direction; without a style the direction is absent.
    int direction = computed_style ? computed_style->flex_direction : -1;
    if ((direction == VALUE_FLEX_DIRECTION_COLUMN && !symbol_after_text)
        || (direction == VALUE_FLEX_DIRECTION_COLUMN_REVERSE && symbol_after_text))
        face.image_placement = 3;
    else if ((direction == VALUE_FLEX_DIRECTION_COLUMN && symbol_after_text)
             || (direction == VALUE_FLEX_DIRECTION_COLUMN_REVERSE && !symbol_after_text))
        face.image_placement = 4;
    else if (direction == VALUE_FLEX_DIRECTION_ROW_REVERSE && symbol_after_text)
        face.image_placement = 1;
    else if ((direction == VALUE_FLEX_DIRECTION_ROW_REVERSE && !symbol_after_text) || symbol_after_text)
        face.image_placement = 2;
    else
        face.image_placement = 0;
    if (computed_style) {
        const struct style_prop_id pads[4] = {STYLE_PROP_ID_PAD_TOP, STYLE_PROP_ID_PAD_RIGHT,
                                              STYLE_PROP_ID_PAD_BOTTOM, STYLE_PROP_ID_PAD_LEFT};
        float insets[4] = {};
        for (uint32_t i = 0; i < 4; i++) {
            if (padding.at[i].some
                && (computed_style_written(computed_style, STYLE_PROP_ID_PADDING)
                    || computed_style_written(computed_style, pads[i]))) {
                insets[i] = padding.at[i].value;
                face.flags |= 1u << i;
            }
        }
        face.inset_top = insets[0];
        face.inset_right = insets[1];
        face.inset_bottom = insets[2];
        face.inset_left = insets[3];
        struct bool_value_style_value_pair axis = computed_style_caption_axis(computed_style);
        const struct style_prop_id prop = axis.first ? STYLE_PROP_ID_ROW_GAP : STYLE_PROP_ID_COLUMN_GAP;
        struct f32_option gap = carried_spacing(axis.second);
        if (gap.some
            && (computed_style_written(computed_style, STYLE_PROP_ID_GAP)
                || computed_style_written(computed_style, prop))) {
            face.image_padding = gap.value;
            face.flags |= 1u << 4;
        }
        face.corner_style = computed_style_control_corner_style(computed_style);
    }
    // The text's alignment comes from the first of the button's style and the caption's that writes it.
    const struct computed_style *text_style = nullptr;
    if (computed_style && computed_style_written(computed_style, STYLE_PROP_ID_TEXT_ALIGN))
        text_style = computed_style;
    else if (caption_style && computed_style_written(caption_style, STYLE_PROP_ID_TEXT_ALIGN))
        text_style = caption_style;
    if (text_style) {
        switch (text_style->text.alignment) {
        case 5:
            face.text_align = 1;
            break;
        case 6:
            face.text_align = 2;
            break;
        case 1:
            face.text_align = 3;
            break;
        case 3:
            face.text_align = 4;
            break;
        case 2:
            face.text_align = 5;
            break;
        default:
            face.text_align = 0;
            break;
        }
    }
    face.line_break = computed_style_title_line_break(caption_style, computed_style);
    if (paint && paint->corners_written) {
        float r = paint->corners.at[0].at[0];
        if (isfinite(r) && r >= 0.0f) {
            face.corner_style = 6;
            face.corner_radius = r;
            face.flags |= 1u << 5;
        }
    }
    if (paint && face.style >= 9 && face.style <= 12 && paint->glass_tint.some
        && ((paint->glass_tint.value.at[0] | paint->glass_tint.value.at[1]) & 255) != 0) {
        face.flags |= 1u << 6;
        face.tint_light = paint->glass_tint.value.at[0];
        face.tint_dark = paint->glass_tint.value.at[1];
    }
    if (button_face_equal(&face, &(struct button_face){}))
        return (struct button_face_option){};
    face.node = node;
    return (struct button_face_option){true, face};
}

// carried.rs:568-613
struct scene_box_shadow_slice_pair_option carried_box_shadow_row(uint32_t node, const struct text_node *row,
                                                                 const struct paint_inputs *paint) {
    if (!paint)
        return (struct scene_box_shadow_slice_pair_option){};
    struct scene_shadow_shadow_layer_list out = {};
    EACH (layer, paint->shadows)
        box_shadow_layer(row, layer, false, &out);
    if (paint->text_shadow)
        box_shadow_layer(row, paint->text_shadow, true, &out);
    EACH (layer, paint->drop_shadows)
        box_shadow_layer(row, layer, false, &out);
    if (!out.count)
        return (struct scene_box_shadow_slice_pair_option){};
    struct slice wire, error;
    if (!shadow_encode_base64_wire(out, &wire, &error))
        return (struct scene_box_shadow_slice_pair_option){};
    return (struct scene_box_shadow_slice_pair_option){true, {scene_box_shadow_new(node), wire}};
}
#endif

#if EXACT_SHORTCUTS || (EXACT_NATIVE && EXACT_HOST_APPKIT)
// carried.rs:617-619
struct slice_option carried_shortcut_prop(const struct properties_properties *properties) {
    struct slice_option text = carried_owned_text(properties, GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS);
    if (!text.some || !slice_trim(text.value).length)
        return (struct slice_option){};
    return text;
}
#endif

#if EXACT_NATIVE
// carried.rs:622-626
bool carried_uses_reorder(struct slice_size_map uses) {
    return slice_size_map_has(uses, TEXT("handlers.event.reorderdrop"))
           || slice_size_map_has(uses, TEXT("prop.reorderFor"))
           || slice_size_map_has(uses, TEXT("prop.reorderGroup"));
}

// carried.rs:631-659
void publication_sites_publish_refresh(struct publication_sites *self, struct scene_sides *sides,
                                       uint32_t node, enum scene_kind kind, uint32_t declaration,
                                       const struct properties_properties *properties) {
    if (!self->refresh || kind != SCENE_KIND_SCROLL)
        return;
    bool has_handler = false;
    if (declaration != VIEW) {
        struct u32_list handlers = handlers_range_iter(plan_node(self->plan, declaration).handlers);
        EACH (id, handlers) {
            if (plan_handler(self->plan, *id)->event == EVENT_KIND_REFRESH) {
                has_handler = true;
                break;
            }
        }
    }
    struct set *carried = properties_properties_carried(properties);
    const struct columns_value *refreshing_prop =
        carried ? carried->get(carried->self, GENERATED_PROP_ID_REFRESHING) : nullptr;
    if (!has_handler && !refreshing_prop)
        return;
    bool refreshing =
        refreshing_prop && refreshing_prop->kind == COLUMNS_VALUE_BOOL && refreshing_prop->bool_;
    uint32_t flags = (uint32_t)refreshing | ((uint32_t)has_handler << 1);
    struct scene_refresh refresh = scene_refresh_new(node, flags);
    publication_side(refresh_side(), sides, &refresh);
}

// carried.rs:664-747
struct transform_option carried_transform_row(uint32_t node, const struct paint_inputs *paint,
                                              struct presentation_presentation policy) {
    float scale = 1.0f, scale_y = 1.0f;
    if (paint && paint->scale.some && isfinite(paint->scale.value.at[0])
        && isfinite(paint->scale.value.at[1])) {
        scale = paint->scale.value.at[0];
        scale_y = paint->scale.value.at[1];
    }
    float tx = 0.0f, ty = 0.0f;
    if (paint && paint->translate.some) {
        tx = paint->translate.value.at[0];
        ty = paint->translate.value.at[1];
    }
    if (paint) {
        // Keep the same policy and keys. The next change starts at the model
        // value reached during direct manipulation, including a reversal.
        if (paint->transition)
            css_list_apply(paint->transition, &policy);
        if (paint->skip_transition.at[0]) {
            // Distinguish none from a zero-duration linear transition.
            struct transition_timing disabled = {.curve = UINT32_MAX};
            policy.timing = (struct transition_timing_x4){.at = {disabled, disabled, disabled, disabled}};
            policy.background = disabled;
            policy.rotate = disabled;
        }
        if (paint->layout_duration.some)
            policy.layout.duration = paint->layout_duration.value;
        if (paint->skip_transition.at[1])
            policy.layout = (struct transition_timing){};
    }
    if (paint && paint->scale_origin.some) {
        // Scaling around P with a centre-anchored layer adds (P - centre) * (1 - scale).
        tx += paint->scale_origin.value.at[0] * (1.0f - scale);
        ty += paint->scale_origin.value.at[1] * (1.0f - scale_y);
        // Recomputing the pivot on resize is not a translate transition. The pivot follows the
        // clock of the scale or of the height.
        policy.transitions &= ~4u;
        if ((policy.transitions & 9) != 0)
            policy.transitions |= 32;
    }
    float tx_pct = 0.0f, ty_pct = 0.0f;
    if (paint && paint->translate_percent.some) {
        tx_pct = paint->translate_percent.value.at[0];
        ty_pct = paint->translate_percent.value.at[1];
    }
    float tz = paint && paint->translate_z.some ? paint->translate_z.value : 0.0f;
    tx = finite_or_zero(tx);
    ty = finite_or_zero(ty);
    tx_pct = finite_or_zero(tx_pct);
    ty_pct = finite_or_zero(ty_pct);
    tz = finite_or_zero(tz);
    struct f32_x3_f32_pair turn = IDENTITY_ROTATION;
    if (paint && paint->rotation.some)
        turn = rotation_transform(paint->rotation.value);
    float axis_x = turn.first.at[0], axis_y = turn.first.at[1], axis_z = turn.first.at[2];
    float angle = turn.second;
    if (tx == 0.0f && ty == 0.0f && tx_pct == 0.0f && ty_pct == 0.0f && tz == 0.0f && angle == 0.0f
        && scale == 1.0f && scale_y == 1.0f && !presentation_presentation_styled(policy))
        return (struct transform_option){};
    return (struct transform_option){
        true,
        transform_new(node, tx, ty, tx_pct, ty_pct, tz, scale, scale_y, angle, axis_x, axis_y, axis_z,
                      (uint32_t)policy.continuous, policy.touch, policy.transitions, policy.timing.at[0],
                      policy.timing.at[1], policy.timing.at[2], policy.timing.at[3], policy.layout,
                      policy.rotate, policy.background),
    };
}

// carried.rs:751-761
struct scroll_edge_option carried_scroll_edge_row(uint32_t node, const struct paint_inputs *paint) {
    if (!paint)
        return (struct scroll_edge_option){};
    struct u32_u32_u32_triple style = scroll_edge_effect_unpack_style(paint->scroll_edge_effect);
    uint32_t hidden = paint->scroll_edge_hidden;
    if ((style.first | style.second | style.third | hidden) == 0)
        return (struct scroll_edge_option){};
    return (struct scroll_edge_option){true,
                                       scroll_edge_new(node, style.first, style.second, style.third, hidden)};
}

// carried.rs:767-801
struct press_feedback_option carried_press_feedback_row(uint32_t node, const struct paint_inputs *paint) {
    if (!paint)
        return (struct press_feedback_option){};
    uint32_t flags = 0;
    float opacity = 1.0f, scale = 1.0f;
    if (paint->press_opacity_to.some && isfinite(paint->press_opacity_to.value)) {
        flags |= PRESS_FLAG_HAS_OPACITY | OPACITY_ABSOLUTE;
        opacity = clamp_unit(paint->press_opacity_to.value);
    } else if (paint->press_opacity.some && motion_press_opacity_active(paint->press_opacity.value)) {
        flags |= PRESS_FLAG_HAS_OPACITY;
        opacity = clamp_unit(paint->press_opacity.value);
    }
    // A child's scale replaces its own, so 1 can be a change.
    if (paint->press_scale.some
        && (motion_press_scale_active(paint->press_scale.value)
            || (paint->press_owner.some && isfinite(paint->press_scale.value)))) {
        flags |= PRESS_FLAG_HAS_SCALE;
        scale = paint->press_scale.value;
    }
    uint32_t bg_light = 0, bg_dark = 0;
    if (paint->press_background_color.some) {
        flags |= PRESS_FLAG_HAS_BG;
        bg_light = paint->press_background_color.value.at[0];
        bg_dark = paint->press_background_color.value.at[1];
    }
    if (flags == 0)
        return (struct press_feedback_option){};
    return (struct press_feedback_option){true,
                                          press_feedback_new(node, opacity, scale, bg_light, bg_dark, flags)};
}

// carried.rs:806-890
bool carried_keyframe_anim_row(uint32_t node, const struct paint_inputs *paint,
                               struct keyframe_anim_slice_pair_option *out, struct slice *error) {
    if (!paint) {
        *out = (struct keyframe_anim_slice_pair_option){};
        return true;
    }
    struct anim_entry_list enters = paint->animations.at[0];
    struct anim_entry_list exits = paint->animations.at[1];
    const struct timeline_inputs *t = &paint->timeline;
    struct wire_timeline_option timeline = {};
    if (t->source != 0 || t->scope.count || (t->consumer != 0 && enters.count)) {
        struct f32_x2 range = {{0.0f, 100.0f}};
        uint8_t percent_mask = 3;
        if (t->range.some) {
            range = t->range.value.first;
            percent_mask = t->range.value.second;
        }
        timeline = (struct wire_timeline_option){true,
                                                 {
                                                     .source = t->source,
                                                     .consumer = t->consumer,
                                                     .horizontal = t->horizontal,
                                                     .drag = t->drag,
                                                     .percent_mask = percent_mask,
                                                     .range = range,
                                                     .scope = t->scope,
                                                 }};
    }
    if (!enters.count && !exits.count && !timeline.some) {
        *out = (struct keyframe_anim_slice_pair_option){};
        return true;
    }
    struct wire_anim_list enter_wire = keyframe_entries(enters);
    struct wire_anim_list exit_wire = keyframe_entries(exits);
    uint32_t flags = (enter_wire.count ? HAS_ENTER : 0) | (exit_wire.count ? HAS_EXIT : 0);
    struct slice wire, encode_error;
    if (!motion_encode_base64_motion(enter_wire, exit_wire, timeline.some ? &timeline.value : nullptr, &wire,
                                     &encode_error)) {
        *error = format("node {} keyframe animation wire encoding failed: {}", node, encode_error);
        return false;
    }
    *out = (struct keyframe_anim_slice_pair_option){true, {keyframe_anim_new(node, flags), wire}};
    return true;
}
#endif
