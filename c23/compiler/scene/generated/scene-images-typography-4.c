// exact-scene/out/scene-images-typography.rs
#include "../scene.h"

#if EXACT_NATIVE
// scene-images-typography.rs:4328-4328
struct tab_bar tab_bar_new(uint32_t node, uint32_t outlet, uint32_t accessory, uint32_t hidden,
                           uint32_t selected_index, uint32_t item_count, uint32_t minimize,
                           uint32_t adaptive) {
    return (struct tab_bar){
        .node = node,
        .outlet = outlet,
        .accessory = accessory,
        .hidden = hidden,
        .selected_index = selected_index,
        .item_count = item_count,
        .minimize = minimize,
        .adaptive = adaptive,
    };
}

// scene-images-typography.rs:4339-4339
struct tab_bar_accessory tab_bar_accessory_new(uint32_t node, uint32_t bar) {
    return (struct tab_bar_accessory){
        .node = node,
        .bar = bar,
    };
}

// scene-images-typography.rs:4354-4354
struct tab_bar_item tab_bar_item_new(uint32_t node, uint32_t bar, uint32_t ordinal, uint32_t flags) {
    return (struct tab_bar_item){
        .node = node,
        .bar = bar,
        .ordinal = ordinal,
        .flags = flags,
    };
}

// scene-images-typography.rs:4366-4366
struct scene_box_shadow scene_box_shadow_new(uint32_t node) {
    return (struct scene_box_shadow){
        .node = node,
    };
}

// scene-images-typography.rs:4397-4397
struct transform transform_new(uint32_t node, float tx, float ty, float tx_pct, float ty_pct, float tz,
                               float scale, float scale_y, float angle, float axis_x, float axis_y,
                               float axis_z, uint32_t continuous, uint32_t touch_action, uint32_t transitions,
                               struct transition_timing scale_timing, struct transition_timing opacity_timing,
                               struct transition_timing translate_timing,
                               struct transition_timing height_timing, struct transition_timing layout_timing,
                               struct transition_timing rotate_timing,
                               struct transition_timing background_timing) {
    return (struct transform){
        .node = node,
        .tx = tx,
        .ty = ty,
        .tx_pct = tx_pct,
        .ty_pct = ty_pct,
        .tz = tz,
        .scale = scale,
        .scale_y = scale_y,
        .angle = angle,
        .axis_x = axis_x,
        .axis_y = axis_y,
        .axis_z = axis_z,
        .continuous = continuous,
        .touch_action = touch_action,
        .transitions = transitions,
        .scale_timing = scale_timing,
        .opacity_timing = opacity_timing,
        .translate_timing = translate_timing,
        .height_timing = height_timing,
        .layout_timing = layout_timing,
        .rotate_timing = rotate_timing,
        .background_timing = background_timing,
    };
}

// scene-images-typography.rs:4410-4410
struct menu_command menu_command_new(uint32_t node, uint32_t flags) {
    return (struct menu_command){
        .node = node,
        .flags = flags,
    };
}

// scene-images-typography.rs:4425-4425
struct form_control form_control_new(uint32_t node, uint32_t flags, float value, float min, float max,
                                     float step) {
    return (struct form_control){
        .node = node,
        .flags = flags,
        .value = value,
        .min = min,
        .max = max,
        .step = step,
    };
}
#endif

#if EXACT_NATIVE || EXACT_SHORTCUTS
// scene-images-typography.rs:4437-4437
struct shortcut shortcut_new(uint32_t node) {
    return (struct shortcut){
        .node = node,
    };
}
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:4449-4449
struct context_menu context_menu_new(uint32_t node, uint32_t target, uint32_t menu_order) {
    return (struct context_menu){
        .node = node,
        .target = target,
        .menu_order = menu_order,
    };
}
#endif

#if EXACT_VECTORS
// scene-images-typography.rs:4475-4475
struct vector_paint vector_paint_new(uint32_t node, uint32_t site, uint32_t current, uint32_t light,
                                     uint32_t dark, uint32_t fill, uint32_t fill_light, uint32_t fill_dark,
                                     uint32_t stroke, uint32_t stroke_light, uint32_t stroke_dark,
                                     float radius, float stroke_width, float stroke_opacity,
                                     float dash_offset) {
    return (struct vector_paint){
        .node = node,
        .site = site,
        .current = current,
        .light = light,
        .dark = dark,
        .fill = fill,
        .fill_light = fill_light,
        .fill_dark = fill_dark,
        .stroke = stroke,
        .stroke_light = stroke_light,
        .stroke_dark = stroke_dark,
        .radius = radius,
        .stroke_width = stroke_width,
        .stroke_opacity = stroke_opacity,
        .dash_offset = dash_offset,
    };
}
#endif

// scene-images-typography.rs:4491-4491
struct scroll_extent scroll_extent_new(uint32_t node, float width, float height, uint32_t keyboard_dismissal,
                                       uint32_t report_axis) {
    return (struct scroll_extent){
        .node = node,
        .width = width,
        .height = height,
        .keyboard_dismissal = keyboard_dismissal,
        .report_axis = report_axis,
    };
}

#if EXACT_NATIVE
// scene-images-typography.rs:4505-4505
struct field_insets field_insets_new(uint32_t node, float top, float right, float bottom, float left) {
    return (struct field_insets){
        .node = node,
        .top = top,
        .right = right,
        .bottom = bottom,
        .left = left,
    };
}

// scene-images-typography.rs:4517-4517
struct web_view_source web_view_source_new(uint32_t node) {
    return (struct web_view_source){
        .node = node,
    };
}
#endif

#if EXACT_NATIVE || EXACT_ADVISORY
// scene-images-typography.rs:4529-4529
struct advisory_title advisory_title_new(uint32_t node) {
    return (struct advisory_title){
        .node = node,
    };
}
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:4571-4571
struct scene_drag_offer scene_drag_offer_new(uint32_t node, uint32_t plain_end, uint32_t html_end,
                                             uint32_t type_end, uint32_t data_end, uint32_t assets_end,
                                             uint32_t has_pictures, uint32_t drag_start, uint32_t drag_end,
                                             uint32_t lift_shape, float lift_inset, float lift_radius,
                                             uint32_t lift_ground) {
    return (struct scene_drag_offer){
        .node = node,
        .plain_end = plain_end,
        .html_end = html_end,
        .type_end = type_end,
        .data_end = data_end,
        .assets_end = assets_end,
        .has_pictures = has_pictures,
        .drag_start = drag_start,
        .drag_end = drag_end,
        .lift_shape = lift_shape,
        .lift_inset = lift_inset,
        .lift_radius = lift_radius,
        .lift_ground = lift_ground,
    };
}

// scene-images-typography.rs:4587-4587
struct drop_target drop_target_new(uint32_t node, uint32_t type_end, uint32_t drag_enter, uint32_t drag_over,
                                   uint32_t drag_leave) {
    return (struct drop_target){
        .node = node,
        .type_end = type_end,
        .drag_enter = drag_enter,
        .drag_over = drag_over,
        .drag_leave = drag_leave,
    };
}

// scene-images-typography.rs:4598-4598
struct press_cue press_cue_new(uint32_t node, uint32_t cue) {
    return (struct press_cue){
        .node = node,
        .cue = cue,
    };
}

// scene-images-typography.rs:4609-4609
struct foreground_blur foreground_blur_new(uint32_t node, float radius) {
    return (struct foreground_blur){
        .node = node,
        .radius = radius,
    };
}

// scene-images-typography.rs:4623-4623
struct scroll_edge scroll_edge_new(uint32_t node, uint32_t effect, uint32_t soft, uint32_t hard,
                                   uint32_t hidden) {
    return (struct scroll_edge){
        .node = node,
        .effect = effect,
        .soft = soft,
        .hard = hard,
        .hidden = hidden,
    };
}

// scene-images-typography.rs:4634-4634
struct scene_refresh scene_refresh_new(uint32_t node, uint32_t flags) {
    return (struct scene_refresh){
        .node = node,
        .flags = flags,
    };
}

// scene-images-typography.rs:4649-4649
struct press_feedback press_feedback_new(uint32_t node, float opacity, float scale, uint32_t bg_light,
                                         uint32_t bg_dark, uint32_t flags) {
    return (struct press_feedback){
        .node = node,
        .opacity = opacity,
        .scale = scale,
        .bg_light = bg_light,
        .bg_dark = bg_dark,
        .flags = flags,
    };
}

// scene-images-typography.rs:4662-4662
struct keyframe_anim keyframe_anim_new(uint32_t node, uint32_t flags) {
    return (struct keyframe_anim){
        .node = node,
        .flags = flags,
    };
}

// scene-images-typography.rs:4684-4684
struct linear_gradient linear_gradient_new(uint32_t node, float start_x, float start_y, float end_x,
                                           float end_y, struct gradient_ramp light,
                                           struct gradient_ramp dark) {
    return (struct linear_gradient){
        .node = node,
        .start_x = start_x,
        .start_y = start_y,
        .end_x = end_x,
        .end_y = end_y,
        .light = light,
        .dark = dark,
    };
}

// scene-images-typography.rs:4695-4695
struct text_selection text_selection_new(uint32_t node, uint32_t enabled) {
    return (struct text_selection){
        .node = node,
        .enabled = enabled,
    };
}

// scene-images-typography.rs:4722-4722
struct scroll_placement scroll_placement_new(uint32_t node, uint32_t sequence, uint32_t input_epoch,
                                             uint32_t kind, uint32_t run, float total) {
    return (struct scroll_placement){
        .node = node,
        .sequence = sequence,
        .input_epoch = input_epoch,
        .kind = kind,
        .run = run,
        .total = total,
    };
}
#endif

// scene-images-typography.rs:4733-4733
struct border_pattern border_pattern_new(uint32_t node, uint32_t styles) {
    return (struct border_pattern){
        .node = node,
        .styles = styles,
    };
}

#if EXACT_NATIVE
// scene-images-typography.rs:4747-4747
struct system_bars system_bars_new(uint32_t node, uint32_t style, uint32_t visibility, uint32_t fade) {
    return (struct system_bars){
        .node = node,
        .style = style,
        .visibility = visibility,
        .fade = fade,
    };
}

// scene-images-typography.rs:4771-4771
struct scene_scroll_policy scene_scroll_policy_new(uint32_t node, uint32_t mode, uint32_t indicators,
                                                   float content_top, float content_right,
                                                   float content_bottom, float content_left,
                                                   float vertical_top, float vertical_right,
                                                   float vertical_bottom, float vertical_left,
                                                   float horizontal_top, float horizontal_right,
                                                   float horizontal_bottom, float horizontal_left) {
    return (struct scene_scroll_policy){
        .node = node,
        .mode = mode,
        .indicators = indicators,
        .content_top = content_top,
        .content_right = content_right,
        .content_bottom = content_bottom,
        .content_left = content_left,
        .vertical_top = vertical_top,
        .vertical_right = vertical_right,
        .vertical_bottom = vertical_bottom,
        .vertical_left = vertical_left,
        .horizontal_top = horizontal_top,
        .horizontal_right = horizontal_right,
        .horizontal_bottom = horizontal_bottom,
        .horizontal_left = horizontal_left,
    };
}

// scene-images-typography.rs:4788-4788
struct view_margins view_margins_new(uint32_t node, uint32_t mode, uint32_t preserve, uint32_t from_safe_area,
                                     float top, float right_or_leading, float bottom,
                                     float left_or_trailing) {
    return (struct view_margins){
        .node = node,
        .mode = mode,
        .preserve = preserve,
        .from_safe_area = from_safe_area,
        .top = top,
        .right_or_leading = right_or_leading,
        .bottom = bottom,
        .left_or_trailing = left_or_trailing,
    };
}

// scene-images-typography.rs:4804-4804
struct scene_controller_margins scene_controller_margins_new(uint32_t node, uint32_t minimum) {
    return (struct scene_controller_margins){
        .node = node,
        .minimum = minimum,
    };
}

// scene-images-typography.rs:4817-4817
struct scene_scroll_position scene_scroll_position_new(uint32_t node, uint32_t axes, float left, float top) {
    return (struct scene_scroll_position){
        .node = node,
        .axes = axes,
        .left = left,
        .top = top,
    };
}
#endif

#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
// scene-images-typography.rs:4829-4829
struct scene_markdown_runs scene_markdown_runs_new(uint32_t node) {
    return (struct scene_markdown_runs){
        .node = node,
    };
}
#endif

#if EXACT_AUDIO
// scene-images-typography.rs:4841-4841
struct audio_playback audio_playback_new(uint32_t node, float volume, float rate) {
    return (struct audio_playback){
        .node = node,
        .volume = volume,
        .rate = rate,
    };
}
#endif

#if EXACT_HATCHES
// scene-images-typography.rs:4853-4853
struct hatch hatch_new(uint32_t node) {
    return (struct hatch){
        .node = node,
    };
}
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:4865-4865
struct paragraph_links paragraph_links_new(uint32_t node) {
    return (struct paragraph_links){
        .node = node,
    };
}
#endif

#if EXACT_FIELD_DECORATIONS
// scene-images-typography.rs:4902-4902
struct field_decorations field_decorations_new(uint32_t node) {
    return (struct field_decorations){
        .node = node,
    };
}
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:4913-4913
struct route_source route_source_new(uint32_t node, uint32_t source) {
    return (struct route_source){
        .node = node,
        .source = source,
    };
}

// scene-images-typography.rs:4925-4925
struct access_actions access_actions_new(uint32_t node) {
    return (struct access_actions){
        .node = node,
    };
}

// scene-images-typography.rs:4937-4937
struct access_details access_details_new(uint32_t node) {
    return (struct access_details){
        .node = node,
    };
}
#endif

#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
// scene-images-typography.rs:5013-5013
struct scene_text_language scene_text_language_new(uint32_t node) {
    return (struct scene_text_language){
        .node = node,
    };
}
#endif

#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
// scene-images-typography.rs:5025-5025
struct scroll_clip scroll_clip_new(uint32_t node, float x, float y) {
    return (struct scroll_clip){
        .node = node,
        .x = x,
        .y = y,
    };
}
#endif

#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
// scene-images-typography.rs:5066-5066
struct scroll_zoom scroll_zoom_new(uint32_t node, float max) {
    return (struct scroll_zoom){
        .node = node,
        .max = max,
    };
}
#endif

// scene-images-typography.rs:5197-5286
struct array_option array_of(uint32_t value) {
    if (value > ARRAY_POSITIONS)
        return (struct array_option){};
    return (struct array_option){true, (enum array)value};
}

// scene-images-typography.rs:5307-5307
bool scene_sparse_equal(const struct scene_sparse *self, const struct scene_sparse *other) {
    return sparse_sides_equal(scene_sparse_deref(self), scene_sparse_deref(other));
}

#if EXACT_SCENE_COLOURS || EXACT_TEXT_LANGUAGE || EXACT_SCROLL_CLIP || EXACT_HOVER_LOOK || EXACT_SCROLL_ZOOM
// scene-images-typography.rs:5311-5323
const struct sparse_sides *scene_sparse_deref(const struct scene_sparse *self) {
    static const struct sparse_sides EMPTY = {};
    return self->value ? self->value : &EMPTY;
}

// scene-images-typography.rs:5326-5328
struct sparse_sides *scene_sparse_deref_mut(struct scene_sparse *self) {
    if (!self->value)
        self->value = NEW(struct sparse_sides);
    return self->value;
}
#endif

// scene-images-typography.rs:5524-5613
struct u8_ref_size_pair scene_revision_array(const struct scene_revision *self, enum array array) {
    switch (array) {
    case ARRAY_NODES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->nodes.at, self->nodes.count};
    case ARRAY_TEXTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->texts.at, self->texts.count};
    case ARRAY_LABELS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->labels.at, self->labels.count};
    case ARRAY_ROLES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->roles.at, self->roles.count};
    case ARRAY_FONTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->fonts.at, self->fonts.count};
    case ARRAY_SLOPS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->slops.at, self->slops.count};
    case ARRAY_ENTRIES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->entries.at, self->entries.count};
    case ARRAY_SITES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->sites.at, self->sites.count};
    case ARRAY_PAINTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->paints.at, self->paints.count};
    case ARRAY_STACKING:
        return (struct u8_ref_size_pair){(const uint8_t *)self->stacking.at, self->stacking.count};
    case ARRAY_COLOURS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->colours.at, self->colours.count};
    case ARRAY_CLIPS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->clips.at, self->clips.count};
    case ARRAY_HEADINGS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->headings.at, self->headings.count};
    case ARRAY_TYPOGRAPHY:
        return (struct u8_ref_size_pair){(const uint8_t *)self->typography.at, self->typography.count};
#if EXACT_CANVAS_IMAGES
    case ARRAY_IMAGES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->images.at, self->images.count};
    case ARRAY_IMAGERY:
        return (struct u8_ref_size_pair){(const uint8_t *)self->imagery.at, self->imagery.count};
#endif
#if EXACT_NATIVE
    case ARRAY_FIELDS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->fields.at, self->fields.count};
    case ARRAY_DIALOGS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->dialogs.at, self->dialogs.count};
    case ARRAY_DIALOGPARTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->dialogparts.at, self->dialogparts.count};
    case ARRAY_INVOCATIONS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->invocations.at, self->invocations.count};
    case ARRAY_EFFECTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->effects.at, self->effects.count};
    case ARRAY_SNAPPORTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->snapports.at, self->snapports.count};
    case ARRAY_SNAPAREAS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->snapareas.at, self->snapareas.count};
    case ARRAY_HREFS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->hrefs.at, self->hrefs.count};
    case ARRAY_GESTURES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->gestures.at, self->gestures.count};
    case ARRAY_REORDERS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->reorders.at, self->reorders.count};
    case ARRAY_CHROME:
        return (struct u8_ref_size_pair){(const uint8_t *)self->chrome.at, self->chrome.count};
    case ARRAY_CHROME_ITEMS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->chrome_items.at, self->chrome_items.count};
    case ARRAY_VIEWPORTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->viewports.at, self->viewports.count};
    case ARRAY_COVERED:
        return (struct u8_ref_size_pair){(const uint8_t *)self->covered.at, self->covered.count};
    case ARRAY_VIDEOS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->videos.at, self->videos.count};
    case ARRAY_NATIVE_VIEWS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->native_views.at, self->native_views.count};
    case ARRAY_MATERIALS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->materials.at, self->materials.count};
    case ARRAY_TAB_BARS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->tab_bars.at, self->tab_bars.count};
    case ARRAY_TAB_BAR_ACCESSORIES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->tab_bar_accessories.at, self->tab_bar_accessories.count};
    case ARRAY_TAB_BAR_ITEMS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->tab_bar_items.at, self->tab_bar_items.count};
    case ARRAY_SHADOWS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->shadows.at, self->shadows.count};
    case ARRAY_TRANSFORMS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->transforms.at, self->transforms.count};
    case ARRAY_MENU_COMMANDS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->menu_commands.at, self->menu_commands.count};
    case ARRAY_FORM_CONTROLS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->form_controls.at, self->form_controls.count};
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    case ARRAY_SHORTCUTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->shortcuts.at, self->shortcuts.count};
#endif
#if EXACT_NATIVE
    case ARRAY_CONTEXT_MENUS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->context_menus.at, self->context_menus.count};
#endif
#if EXACT_SCENE_ADMISSION
    case ARRAY_TITLES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->titles.at, self->titles.count};
    case ARRAY_SCOPES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->scopes.at, self->scopes.count};
#endif
#if EXACT_VECTORS
    case ARRAY_VECTORS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->vectors.at, self->vectors.count};
#endif
    case ARRAY_SCROLL_EXTENTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->scroll_extents.at, self->scroll_extents.count};
#if EXACT_TIER2_TEXT
    case ARRAY_GLYPH_LINES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->glyph_lines.at, self->glyph_lines.count};
#endif
#if EXACT_NATIVE
    case ARRAY_FIELD_INSETS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->field_insets.at, self->field_insets.count};
    case ARRAY_WEBVIEW_SOURCES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->webview_sources.at, self->webview_sources.count};
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    case ARRAY_ADVISORY_TITLES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->advisory_titles.at, self->advisory_titles.count};
#endif
#if EXACT_NATIVE
    case ARRAY_POINTER_TARGETS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->pointer_targets.at, self->pointer_targets.count};
    case ARRAY_DRAG_OFFERS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->drag_offers.at, self->drag_offers.count};
    case ARRAY_DROP_TARGETS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->drop_targets.at, self->drop_targets.count};
    case ARRAY_PRESS_CUES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->press_cues.at, self->press_cues.count};
    case ARRAY_FOREGROUND_BLURS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->foreground_blurs.at, self->foreground_blurs.count};
    case ARRAY_SCROLL_EDGES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->scroll_edges.at, self->scroll_edges.count};
    case ARRAY_REFRESHES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->refreshes.at, self->refreshes.count};
    case ARRAY_PRESS_FEEDBACK:
        return (struct u8_ref_size_pair){(const uint8_t *)self->press_feedback.at, self->press_feedback.count};
    case ARRAY_KEYFRAME_ANIMS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->keyframe_anims.at, self->keyframe_anims.count};
    case ARRAY_GRADIENTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->gradients.at, self->gradients.count};
    case ARRAY_TEXT_SELECTIONS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->text_selections.at, self->text_selections.count};
    case ARRAY_KEYBOARD_HINTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->keyboard_hints.at, self->keyboard_hints.count};
    case ARRAY_SCROLL_PLACEMENTS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->scroll_placements.at, self->scroll_placements.count};
#endif
    case ARRAY_BORDER_PATTERNS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->border_patterns.at, self->border_patterns.count};
#if EXACT_NATIVE
    case ARRAY_SYSTEM_BARS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->system_bars.at, self->system_bars.count};
    case ARRAY_SCROLL_POLICIES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->scroll_policies.at, self->scroll_policies.count};
    case ARRAY_VIEW_MARGINS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->view_margins.at, self->view_margins.count};
    case ARRAY_CONTROLLER_MARGINS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->controller_margins.at, self->controller_margins.count};
    case ARRAY_SCROLL_POSITIONS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->scroll_positions.at, self->scroll_positions.count};
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    case ARRAY_MARKDOWN_RUNS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->markdown_runs.at, self->markdown_runs.count};
#endif
#if EXACT_AUDIO
    case ARRAY_AUDIO_PLAYBACK:
        return (struct u8_ref_size_pair){(const uint8_t *)self->audio_playback.at, self->audio_playback.count};
#endif
#if EXACT_HATCHES
    case ARRAY_HATCHES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->hatches.at, self->hatches.count};
#endif
#if EXACT_NATIVE
    case ARRAY_PARAGRAPH_LINKS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->paragraph_links.at, self->paragraph_links.count};
    case ARRAY_BUTTON_FACES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->button_faces.at, self->button_faces.count};
#endif
#if EXACT_FIELD_DECORATIONS
    case ARRAY_FIELD_DECORATIONS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->field_decorations.at, self->field_decorations.count};
#endif
#if EXACT_NATIVE
    case ARRAY_ROUTE_SOURCES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->route_sources.at, self->route_sources.count};
    case ARRAY_ACCESS_ACTIONS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->access_actions.at, self->access_actions.count};
    case ARRAY_ACCESS_DETAILS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->access_details.at, self->access_details.count};
#endif
#if EXACT_ACCESS_SETS
    case ARRAY_ACCESS_SETS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->access_sets.at, self->access_sets.count};
#endif
    case ARRAY_CHILDREN:
        return (struct u8_ref_size_pair){(const uint8_t *)self->children.at, self->children.count};
    case ARRAY_REMOVALS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->removals.at, self->removals.count};
    case ARRAY_UTF8:
        return (struct u8_ref_size_pair){(const uint8_t *)self->utf8.at, self->utf8.count};
#if EXACT_SCENE_COLOURS
    case ARRAY_COLOUR_ROLES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->colour_roles.at, self->colour_roles.count};
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    case ARRAY_ROW_TEMPLATES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->row_templates.at, self->row_templates.count};
    case ARRAY_RUNTIME_VECTORS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->runtime_vectors.at, self->runtime_vectors.count};
    case ARRAY_VECTOR_HIT_TARGETS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->vector_hit_targets.at, self->vector_hit_targets.count};
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    case ARRAY_TEXT_LANGUAGES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->text_languages.at, self->text_languages.count};
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    case ARRAY_SCROLL_CLIPS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->scroll_clips.at, self->scroll_clips.count};
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    case ARRAY_HOVER_FEEDBACK:
        return (struct u8_ref_size_pair){(const uint8_t *)self->hover_feedback.at, self->hover_feedback.count};
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    case ARRAY_SCROLL_ZOOMS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->scroll_zooms.at, self->scroll_zooms.count};
#endif
    case ARRAY_REPLACES:
        return (struct u8_ref_size_pair){(const uint8_t *)self->replaces.at, self->replaces.count};
#if EXACT_NATIVE
    case ARRAY_POSITIONS:
        return (struct u8_ref_size_pair){(const uint8_t *)self->positions.at, self->positions.count};
#endif
    }
    UNREACHABLE("scene revision array");
}

// scene-images-typography.rs:5615-5705
size_t scene_revision_size(const struct scene_revision *self) {
    size_t size = sizeof(struct scene_header);
    size += self->nodes.count * sizeof *self->nodes.at;
    size += self->texts.count * sizeof *self->texts.at;
    size += self->labels.count * sizeof *self->labels.at;
    size += self->roles.count * sizeof *self->roles.at;
    size += self->fonts.count * sizeof *self->fonts.at;
    size += self->slops.count * sizeof *self->slops.at;
    size += self->entries.count * sizeof *self->entries.at;
    size += self->sites.count * sizeof *self->sites.at;
    size += self->paints.count * sizeof *self->paints.at;
    size += self->stacking.count * sizeof *self->stacking.at;
    size += self->colours.count * sizeof *self->colours.at;
    size += self->clips.count * sizeof *self->clips.at;
    size += self->headings.count * sizeof *self->headings.at;
    size += self->typography.count * sizeof *self->typography.at;
#if EXACT_CANVAS_IMAGES
    size += self->images.count * sizeof *self->images.at;
    size += self->imagery.count * sizeof *self->imagery.at;
#endif
#if EXACT_NATIVE
    size += self->fields.count * sizeof *self->fields.at;
    size += self->dialogs.count * sizeof *self->dialogs.at;
    size += self->dialogparts.count * sizeof *self->dialogparts.at;
    size += self->invocations.count * sizeof *self->invocations.at;
    size += self->effects.count * sizeof *self->effects.at;
    size += self->snapports.count * sizeof *self->snapports.at;
    size += self->snapareas.count * sizeof *self->snapareas.at;
    size += self->hrefs.count * sizeof *self->hrefs.at;
    size += self->gestures.count * sizeof *self->gestures.at;
    size += self->reorders.count * sizeof *self->reorders.at;
    size += self->chrome.count * sizeof *self->chrome.at;
    size += self->chrome_items.count * sizeof *self->chrome_items.at;
    size += self->viewports.count * sizeof *self->viewports.at;
    size += self->covered.count * sizeof *self->covered.at;
    size += self->videos.count * sizeof *self->videos.at;
    size += self->native_views.count * sizeof *self->native_views.at;
    size += self->materials.count * sizeof *self->materials.at;
    size += self->tab_bars.count * sizeof *self->tab_bars.at;
    size += self->tab_bar_accessories.count * sizeof *self->tab_bar_accessories.at;
    size += self->tab_bar_items.count * sizeof *self->tab_bar_items.at;
    size += self->shadows.count * sizeof *self->shadows.at;
    size += self->transforms.count * sizeof *self->transforms.at;
    size += self->menu_commands.count * sizeof *self->menu_commands.at;
    size += self->form_controls.count * sizeof *self->form_controls.at;
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    size += self->shortcuts.count * sizeof *self->shortcuts.at;
#endif
#if EXACT_NATIVE
    size += self->context_menus.count * sizeof *self->context_menus.at;
#endif
#if EXACT_SCENE_ADMISSION
    size += self->titles.count * sizeof *self->titles.at;
    size += self->scopes.count * sizeof *self->scopes.at;
#endif
#if EXACT_VECTORS
    size += self->vectors.count * sizeof *self->vectors.at;
#endif
    size += self->scroll_extents.count * sizeof *self->scroll_extents.at;
#if EXACT_TIER2_TEXT
    size += self->glyph_lines.count * sizeof *self->glyph_lines.at;
#endif
#if EXACT_NATIVE
    size += self->field_insets.count * sizeof *self->field_insets.at;
    size += self->webview_sources.count * sizeof *self->webview_sources.at;
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    size += self->advisory_titles.count * sizeof *self->advisory_titles.at;
#endif
#if EXACT_NATIVE
    size += self->pointer_targets.count * sizeof *self->pointer_targets.at;
    size += self->drag_offers.count * sizeof *self->drag_offers.at;
    size += self->drop_targets.count * sizeof *self->drop_targets.at;
    size += self->press_cues.count * sizeof *self->press_cues.at;
    size += self->foreground_blurs.count * sizeof *self->foreground_blurs.at;
    size += self->scroll_edges.count * sizeof *self->scroll_edges.at;
    size += self->refreshes.count * sizeof *self->refreshes.at;
    size += self->press_feedback.count * sizeof *self->press_feedback.at;
    size += self->keyframe_anims.count * sizeof *self->keyframe_anims.at;
    size += self->gradients.count * sizeof *self->gradients.at;
    size += self->text_selections.count * sizeof *self->text_selections.at;
    size += self->keyboard_hints.count * sizeof *self->keyboard_hints.at;
    size += self->scroll_placements.count * sizeof *self->scroll_placements.at;
#endif
    size += self->border_patterns.count * sizeof *self->border_patterns.at;
#if EXACT_NATIVE
    size += self->system_bars.count * sizeof *self->system_bars.at;
    size += self->scroll_policies.count * sizeof *self->scroll_policies.at;
    size += self->view_margins.count * sizeof *self->view_margins.at;
    size += self->controller_margins.count * sizeof *self->controller_margins.at;
    size += self->scroll_positions.count * sizeof *self->scroll_positions.at;
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    size += self->markdown_runs.count * sizeof *self->markdown_runs.at;
#endif
#if EXACT_AUDIO
    size += self->audio_playback.count * sizeof *self->audio_playback.at;
#endif
#if EXACT_HATCHES
    size += self->hatches.count * sizeof *self->hatches.at;
#endif
#if EXACT_NATIVE
    size += self->paragraph_links.count * sizeof *self->paragraph_links.at;
    size += self->button_faces.count * sizeof *self->button_faces.at;
#endif
#if EXACT_FIELD_DECORATIONS
    size += self->field_decorations.count * sizeof *self->field_decorations.at;
#endif
#if EXACT_NATIVE
    size += self->route_sources.count * sizeof *self->route_sources.at;
    size += self->access_actions.count * sizeof *self->access_actions.at;
    size += self->access_details.count * sizeof *self->access_details.at;
#endif
#if EXACT_ACCESS_SETS
    size += self->access_sets.count * sizeof *self->access_sets.at;
#endif
    size += self->children.count * sizeof *self->children.at;
    size += self->removals.count * sizeof *self->removals.at;
    size += self->utf8.count * sizeof *self->utf8.at;
#if EXACT_SCENE_COLOURS
    size += self->colour_roles.count * sizeof *self->colour_roles.at;
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    size += self->row_templates.count * sizeof *self->row_templates.at;
    size += self->runtime_vectors.count * sizeof *self->runtime_vectors.at;
    size += self->vector_hit_targets.count * sizeof *self->vector_hit_targets.at;
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    size += self->text_languages.count * sizeof *self->text_languages.at;
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    size += self->scroll_clips.count * sizeof *self->scroll_clips.at;
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    size += self->hover_feedback.count * sizeof *self->hover_feedback.at;
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    size += self->scroll_zooms.count * sizeof *self->scroll_zooms.at;
#endif
    size += self->replaces.count * sizeof *self->replaces.at;
#if EXACT_NATIVE
    size += self->positions.count * sizeof *self->positions.at;
#endif
    return size;
}
