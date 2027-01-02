// Serialize the remaining Revision tables in the generated Rust wire layout. Strings remain
// offset/count pairs into Revision::utf8; sparse rows are read from map values.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum verify_scene_extra_kind { VERIFY_SCENE_EXTRA_U32, VERIFY_SCENE_EXTRA_U64,
                               VERIFY_SCENE_EXTRA_I64, VERIFY_SCENE_EXTRA_F32,
                               VERIFY_SCENE_EXTRA_COLOUR_ROLE, VERIFY_SCENE_EXTRA_RAMP };
struct verify_scene_extra_field {
    struct slice name;
    size_t offset;
    enum verify_scene_extra_kind kind;
};

static struct json verify_scene_extra_colour_role(uint32_t value) {
    static const char *const names[] = {
        "None", "Canvas", "CanvasText", "LinkText", "GrayText", "Highlight",
        "HighlightText", "AccentColor", "AccentColorText", "Field", "FieldText",
        "ButtonFace", "ButtonText", "Label", "SecondaryLabel", "TertiaryLabel",
        "QuaternaryLabel", "Placeholder", "Separator", "OpaqueSeparator", "Link",
        "Background", "SecondaryBackground", "TertiaryBackground", "GroupedBackground",
        "SecondaryGroupedBackground", "TertiaryGroupedBackground", "Fill", "SecondaryFill",
        "TertiaryFill", "QuaternaryFill", "SystemRed", "SystemOrange", "SystemYellow",
        "SystemGreen", "SystemMint", "SystemTeal", "SystemCyan", "SystemBlue", "SystemIndigo",
        "SystemPurple", "SystemPink", "SystemBrown", "SystemGray", "Symbol"
    };
    if (value >= sizeof names / sizeof *names)
        return json_null();
    return json_text(slice_of(names[value]));
}

static struct json verify_scene_extra_ramp(const struct gradient_ramp *ramp) {
    struct json_list stops = {};
    for (uint32_t i = 0; i < 16; i++)
        PUSH(&stops, OBJECT({TEXT("at"), json_f64(ramp->stops.at[i].at)},
                            {TEXT("rgba"), json_u64(ramp->stops.at[i].rgba)}));
    return OBJECT({TEXT("count"), json_u64(ramp->count)}, {TEXT("stops"), json_array(stops)});
}

static void verify_scene_extra_add(struct json *out, struct slice table, const void *data,
                                   uint32_t count, size_t stride, size_t row_offset,
                                   const struct verify_scene_extra_field *fields,
                                   size_t field_count, bool sparse) {
    if (sparse && !count)
        return;
    struct json_list rows = {};
    const uint8_t *base = data;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *row = base + (size_t)i * stride + row_offset;
        struct json item = json_object();
        for (size_t f = 0; f < field_count; f++) {
            const struct verify_scene_extra_field *field = &fields[f];
            const uint8_t *at = row + field->offset;
            struct json value = json_null();
            switch (field->kind) {
            case VERIFY_SCENE_EXTRA_U32: {
                uint32_t number; memcpy(&number, at, sizeof number); value = json_u64(number); break;
            }
            case VERIFY_SCENE_EXTRA_U64: {
                uint64_t number; memcpy(&number, at, sizeof number); value = json_u64(number); break;
            }
            case VERIFY_SCENE_EXTRA_I64: {
                int64_t number; memcpy(&number, at, sizeof number); value = json_i64(number); break;
            }
            case VERIFY_SCENE_EXTRA_F32: {
                float number; memcpy(&number, at, sizeof number); value = json_f64(number); break;
            }
            case VERIFY_SCENE_EXTRA_COLOUR_ROLE: {
                uint32_t number; memcpy(&number, at, sizeof number);
                value = verify_scene_extra_colour_role(number); break;
            }
            case VERIFY_SCENE_EXTRA_RAMP:
                value = verify_scene_extra_ramp((const struct gradient_ramp *)at); break;
            }
            json_set(&item, field->name, value);
        }
        PUSH(&rows, item);
    }
    json_set(out, table, json_array(rows));
}

#define VERIFY_SCENE_U32(Type, field) \
    {TEXT(#field), offsetof(Type, field), VERIFY_SCENE_EXTRA_U32}
#define VERIFY_SCENE_U64(Type, field) \
    {TEXT(#field), offsetof(Type, field), VERIFY_SCENE_EXTRA_U64}
#define VERIFY_SCENE_I64(Type, field) \
    {TEXT(#field), offsetof(Type, field), VERIFY_SCENE_EXTRA_I64}
#define VERIFY_SCENE_F32(Type, field) \
    {TEXT(#field), offsetof(Type, field), VERIFY_SCENE_EXTRA_F32}
#define VERIFY_SCENE_COLOUR_ROLE(Type, field) \
    {TEXT(#field), offsetof(Type, field), VERIFY_SCENE_EXTRA_COLOUR_ROLE}
#define VERIFY_SCENE_RAMP(Type, field) \
    {TEXT(#field), offsetof(Type, field), VERIFY_SCENE_EXTRA_RAMP}
#define VERIFY_SCENE_STR(Type, field) \
    {TEXT(#field "_offset"), offsetof(Type, field##_offset), VERIFY_SCENE_EXTRA_U32}, \
    {TEXT(#field "_count"), offsetof(Type, field##_count), VERIFY_SCENE_EXTRA_U32}
#define VERIFY_SCENE_TABLE(name, Type, data, count, stride, row_offset, ...) do { \
    static const struct verify_scene_extra_field fields[] = {__VA_ARGS__}; \
    verify_scene_extra_add(out, TEXT(#name), data, count, stride, row_offset, \
                           fields, sizeof fields / sizeof *fields, false); \
} while (0)
#define VERIFY_SCENE_SPARSE_TABLE(name, Type, data, count, stride, row_offset, ...) do { \
    static const struct verify_scene_extra_field fields[] = {__VA_ARGS__}; \
    verify_scene_extra_add(out, TEXT(#name), data, count, stride, row_offset, \
                           fields, sizeof fields / sizeof *fields, true); \
} while (0)

static void verify_scene_extra_json(struct json *out, const struct scene_revision *revision) {
    VERIFY_SCENE_TABLE(slops, struct slop, revision->slops.at, revision->slops.count,
                       sizeof(*revision->slops.at), 0,
                       VERIFY_SCENE_U32(struct slop, node), VERIFY_SCENE_F32(struct slop, top),
                       VERIFY_SCENE_F32(struct slop, right), VERIFY_SCENE_F32(struct slop, bottom),
                       VERIFY_SCENE_F32(struct slop, left));
    VERIFY_SCENE_TABLE(colours, struct text_colour, revision->colours.at, revision->colours.count,
                       sizeof(*revision->colours.at), 0,
                       VERIFY_SCENE_U32(struct text_colour, node),
                       VERIFY_SCENE_U32(struct text_colour, light),
                       VERIFY_SCENE_U32(struct text_colour, dark));
    VERIFY_SCENE_TABLE(headings, struct heading, revision->headings.at, revision->headings.count,
                       sizeof(*revision->headings.at), 0,
                       VERIFY_SCENE_U32(struct heading, node), VERIFY_SCENE_U32(struct heading, level),
                       VERIFY_SCENE_F32(struct heading, size), VERIFY_SCENE_U32(struct heading, weight));
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(effects, struct scene_effect, revision->effects.at, revision->effects.count,
                       sizeof(*revision->effects.at), 0,
                       VERIFY_SCENE_U32(struct scene_effect, node),
                       VERIFY_SCENE_F32(struct scene_effect, opacity),
                       VERIFY_SCENE_U32(struct scene_effect, interactive),
                       VERIFY_SCENE_U32(struct scene_effect, disabled_styled));
    VERIFY_SCENE_TABLE(hrefs, struct scene_href, revision->hrefs.at, revision->hrefs.count,
                       sizeof(*revision->hrefs.at), 0,
                       VERIFY_SCENE_U32(struct scene_href, node),
                       VERIFY_SCENE_U32(struct scene_href, external),
                       VERIFY_SCENE_U32(struct scene_href, springload),
                       VERIFY_SCENE_STR(struct scene_href, destination));
    VERIFY_SCENE_TABLE(chrome, struct chrome, revision->chrome.at, revision->chrome.count,
                       sizeof(*revision->chrome.at), 0,
                       VERIFY_SCENE_U32(struct chrome, node), VERIFY_SCENE_U32(struct chrome, bar),
                       VERIFY_SCENE_U32(struct chrome, mode), VERIFY_SCENE_U32(struct chrome, title_mode),
                       VERIFY_SCENE_U32(struct chrome, scroll), VERIFY_SCENE_U32(struct chrome, header),
                       VERIFY_SCENE_U32(struct chrome, back),
                       VERIFY_SCENE_U32(struct chrome, title_weight),
                       VERIFY_SCENE_U32(struct chrome, subtitle),
                       VERIFY_SCENE_U32(struct chrome, implicit_backgrounds),
                       VERIFY_SCENE_U32(struct chrome, selected_detent),
                       VERIFY_SCENE_U32(struct chrome, detent_request),
                       VERIFY_SCENE_U32(struct chrome, sheet_grabber),
                       VERIFY_SCENE_STR(struct chrome, title));
    VERIFY_SCENE_TABLE(videos, struct video_media, revision->videos.at, revision->videos.count,
                       sizeof(*revision->videos.at), 0,
                       VERIFY_SCENE_U32(struct video_media, node),
                       VERIFY_SCENE_U32(struct video_media, flags),
                       VERIFY_SCENE_U32(struct video_media, fit),
                       VERIFY_SCENE_F32(struct video_media, volume),
                       VERIFY_SCENE_F32(struct video_media, rate),
                       VERIFY_SCENE_F32(struct video_media, position),
                       VERIFY_SCENE_STR(struct video_media, src));
#endif
#if EXACT_VECTORS
    VERIFY_SCENE_TABLE(vectors, struct vector_paint, revision->vectors.at, revision->vectors.count,
                       sizeof(*revision->vectors.at), 0,
                       VERIFY_SCENE_U32(struct vector_paint, node),
                       VERIFY_SCENE_U32(struct vector_paint, site),
                       VERIFY_SCENE_U32(struct vector_paint, current),
                       VERIFY_SCENE_U32(struct vector_paint, light),
                       VERIFY_SCENE_U32(struct vector_paint, dark),
                       VERIFY_SCENE_U32(struct vector_paint, fill),
                       VERIFY_SCENE_U32(struct vector_paint, fill_light),
                       VERIFY_SCENE_U32(struct vector_paint, fill_dark),
                       VERIFY_SCENE_U32(struct vector_paint, stroke),
                       VERIFY_SCENE_U32(struct vector_paint, stroke_light),
                       VERIFY_SCENE_U32(struct vector_paint, stroke_dark),
                       VERIFY_SCENE_F32(struct vector_paint, radius),
                       VERIFY_SCENE_F32(struct vector_paint, stroke_width),
                       VERIFY_SCENE_F32(struct vector_paint, stroke_opacity),
                       VERIFY_SCENE_F32(struct vector_paint, dash_offset),
                       VERIFY_SCENE_STR(struct vector_paint, path));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(dialogparts, struct dialog_part, revision->dialogparts.at, revision->dialogparts.count, sizeof(*revision->dialogparts.at), 0, VERIFY_SCENE_U32(struct dialog_part, node), VERIFY_SCENE_U32(struct dialog_part, owner), VERIFY_SCENE_U32(struct dialog_part, part), VERIFY_SCENE_U32(struct dialog_part, style), VERIFY_SCENE_U32(struct dialog_part, preferred));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(invocations, struct scene_invocation, revision->invocations.at, revision->invocations.count, sizeof(*revision->invocations.at), 0, VERIFY_SCENE_U32(struct scene_invocation, node), VERIFY_SCENE_U32(struct scene_invocation, target), VERIFY_SCENE_U32(struct scene_invocation, command), VERIFY_SCENE_U32(struct scene_invocation, menu_order));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(snapports, struct snap_port, revision->snapports.at, revision->snapports.count, sizeof(*revision->snapports.at), 0, VERIFY_SCENE_U32(struct snap_port, node), VERIFY_SCENE_U32(struct snap_port, axes), VERIFY_SCENE_U32(struct snap_port, mandatory), VERIFY_SCENE_F32(struct snap_port, padding_top), VERIFY_SCENE_F32(struct snap_port, padding_right), VERIFY_SCENE_F32(struct snap_port, padding_bottom), VERIFY_SCENE_F32(struct snap_port, padding_left));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(snapareas, struct snap_area, revision->snapareas.at, revision->snapareas.count, sizeof(*revision->snapareas.at), 0, VERIFY_SCENE_U32(struct snap_area, node), VERIFY_SCENE_U32(struct snap_area, owner), VERIFY_SCENE_U32(struct snap_area, stop_always), VERIFY_SCENE_U32(struct snap_area, x_align), VERIFY_SCENE_U32(struct snap_area, y_align), VERIFY_SCENE_F32(struct snap_area, x), VERIFY_SCENE_F32(struct snap_area, y), VERIFY_SCENE_F32(struct snap_area, width), VERIFY_SCENE_F32(struct snap_area, height));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(reorders, struct reorder, revision->reorders.at, revision->reorders.count, sizeof(*revision->reorders.at), 0, VERIFY_SCENE_U32(struct reorder, node), VERIFY_SCENE_U32(struct reorder, role), VERIFY_SCENE_U32(struct reorder, parent_list), VERIFY_SCENE_U32(struct reorder, row_node), VERIFY_SCENE_U32(struct reorder, flags), VERIFY_SCENE_U32(struct reorder, index), VERIFY_SCENE_U32(struct reorder, id_len), VERIFY_SCENE_F32(struct reorder, first_y), VERIFY_SCENE_STR(struct reorder, text));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(chrome_items, struct chrome_item, revision->chrome_items.at, revision->chrome_items.count, sizeof(*revision->chrome_items.at), 0, VERIFY_SCENE_U32(struct chrome_item, node), VERIFY_SCENE_U32(struct chrome_item, route), VERIFY_SCENE_U32(struct chrome_item, header), VERIFY_SCENE_U32(struct chrome_item, ordinal), VERIFY_SCENE_U32(struct chrome_item, flags), VERIFY_SCENE_U32(struct chrome_item, results), VERIFY_SCENE_STR(struct chrome_item, spec));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(viewports, struct viewport_fit, revision->viewports.at, revision->viewports.count, sizeof(*revision->viewports.at), 0, VERIFY_SCENE_U32(struct viewport_fit, node), VERIFY_SCENE_U32(struct viewport_fit, cover));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(covered, struct scene_covered, revision->covered.at, revision->covered.count, sizeof(*revision->covered.at), 0, VERIFY_SCENE_U32(struct scene_covered, node), VERIFY_SCENE_U32(struct scene_covered, whole));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(native_views, struct native_view_data, revision->native_views.at, revision->native_views.count, sizeof(*revision->native_views.at), 0, VERIFY_SCENE_U32(struct native_view_data, node), VERIFY_SCENE_STR(struct native_view_data, payload));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(materials, struct scene_material, revision->materials.at, revision->materials.count, sizeof(*revision->materials.at), 0, VERIFY_SCENE_U32(struct scene_material, node), VERIFY_SCENE_U32(struct scene_material, material), VERIFY_SCENE_U32(struct scene_material, group), VERIFY_SCENE_F32(struct scene_material, group_spacing), VERIFY_SCENE_U32(struct scene_material, interactive), VERIFY_SCENE_U32(struct scene_material, tinted), VERIFY_SCENE_U32(struct scene_material, tint_light), VERIFY_SCENE_U32(struct scene_material, tint_dark), VERIFY_SCENE_F32(struct scene_material, blur_radius));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(tab_bars, struct tab_bar, revision->tab_bars.at, revision->tab_bars.count, sizeof(*revision->tab_bars.at), 0, VERIFY_SCENE_U32(struct tab_bar, node), VERIFY_SCENE_U32(struct tab_bar, outlet), VERIFY_SCENE_U32(struct tab_bar, accessory), VERIFY_SCENE_U32(struct tab_bar, hidden), VERIFY_SCENE_U32(struct tab_bar, selected_index), VERIFY_SCENE_U32(struct tab_bar, item_count), VERIFY_SCENE_U32(struct tab_bar, minimize), VERIFY_SCENE_U32(struct tab_bar, adaptive));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(tab_bar_accessories, struct tab_bar_accessory, revision->tab_bar_accessories.at, revision->tab_bar_accessories.count, sizeof(*revision->tab_bar_accessories.at), 0, VERIFY_SCENE_U32(struct tab_bar_accessory, node), VERIFY_SCENE_U32(struct tab_bar_accessory, bar));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(tab_bar_items, struct tab_bar_item, revision->tab_bar_items.at, revision->tab_bar_items.count, sizeof(*revision->tab_bar_items.at), 0, VERIFY_SCENE_U32(struct tab_bar_item, node), VERIFY_SCENE_U32(struct tab_bar_item, bar), VERIFY_SCENE_U32(struct tab_bar_item, ordinal), VERIFY_SCENE_U32(struct tab_bar_item, flags), VERIFY_SCENE_STR(struct tab_bar_item, spec));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(shadows, struct scene_box_shadow, revision->shadows.at, revision->shadows.count, sizeof(*revision->shadows.at), 0, VERIFY_SCENE_U32(struct scene_box_shadow, node), VERIFY_SCENE_STR(struct scene_box_shadow, wire));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(menu_commands, struct menu_command, revision->menu_commands.at, revision->menu_commands.count, sizeof(*revision->menu_commands.at), 0, VERIFY_SCENE_U32(struct menu_command, node), VERIFY_SCENE_U32(struct menu_command, flags), VERIFY_SCENE_STR(struct menu_command, spec));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(form_controls, struct form_control, revision->form_controls.at, revision->form_controls.count, sizeof(*revision->form_controls.at), 0, VERIFY_SCENE_U32(struct form_control, node), VERIFY_SCENE_U32(struct form_control, flags), VERIFY_SCENE_F32(struct form_control, value), VERIFY_SCENE_F32(struct form_control, min), VERIFY_SCENE_F32(struct form_control, max), VERIFY_SCENE_F32(struct form_control, step));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(context_menus, struct context_menu, revision->context_menus.at, revision->context_menus.count, sizeof(*revision->context_menus.at), 0, VERIFY_SCENE_U32(struct context_menu, node), VERIFY_SCENE_U32(struct context_menu, target), VERIFY_SCENE_U32(struct context_menu, menu_order));
#endif
#if EXACT_SCENE_ADMISSION
    VERIFY_SCENE_TABLE(titles, struct document_title, revision->titles.at, revision->titles.count, sizeof(*revision->titles.at), 0, VERIFY_SCENE_U32(struct document_title, node), VERIFY_SCENE_STR(struct document_title, title));
#endif
#if EXACT_SCENE_ADMISSION
    VERIFY_SCENE_TABLE(scopes, struct scene_colour_scope, revision->scopes.at, revision->scopes.count, sizeof(*revision->scopes.at), 0, VERIFY_SCENE_U32(struct scene_colour_scope, node), VERIFY_SCENE_U32(struct scene_colour_scope, scheme), VERIFY_SCENE_U32(struct scene_colour_scope, accent), VERIFY_SCENE_U32(struct scene_colour_scope, light), VERIFY_SCENE_U32(struct scene_colour_scope, dark), VERIFY_SCENE_U32(struct scene_colour_scope, caret), VERIFY_SCENE_U32(struct scene_colour_scope, caret_light), VERIFY_SCENE_U32(struct scene_colour_scope, caret_dark));
#endif
#if EXACT_TIER2_TEXT
    VERIFY_SCENE_TABLE(glyph_lines, struct glyph_lines, revision->glyph_lines.at, revision->glyph_lines.count, sizeof(*revision->glyph_lines.at), 0, VERIFY_SCENE_U32(struct glyph_lines, node), VERIFY_SCENE_U32(struct glyph_lines, flags), VERIFY_SCENE_STR(struct glyph_lines, wire));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(field_insets, struct field_insets, revision->field_insets.at, revision->field_insets.count, sizeof(*revision->field_insets.at), 0, VERIFY_SCENE_U32(struct field_insets, node), VERIFY_SCENE_F32(struct field_insets, top), VERIFY_SCENE_F32(struct field_insets, right), VERIFY_SCENE_F32(struct field_insets, bottom), VERIFY_SCENE_F32(struct field_insets, left));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(webview_sources, struct web_view_source, revision->webview_sources.at, revision->webview_sources.count, sizeof(*revision->webview_sources.at), 0, VERIFY_SCENE_U32(struct web_view_source, node), VERIFY_SCENE_STR(struct web_view_source, src));
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    VERIFY_SCENE_TABLE(advisory_titles, struct advisory_title, revision->advisory_titles.at, revision->advisory_titles.count, sizeof(*revision->advisory_titles.at), 0, VERIFY_SCENE_U32(struct advisory_title, node), VERIFY_SCENE_STR(struct advisory_title, text));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(pointer_targets, struct pointer_target, revision->pointer_targets.at, revision->pointer_targets.count, sizeof(*revision->pointer_targets.at), 0, VERIFY_SCENE_U32(struct pointer_target, node), VERIFY_SCENE_U32(struct pointer_target, down), VERIFY_SCENE_U32(struct pointer_target, motion), VERIFY_SCENE_U32(struct pointer_target, up), VERIFY_SCENE_U32(struct pointer_target, wheel), VERIFY_SCENE_U32(struct pointer_target, history), VERIFY_SCENE_U64(struct pointer_target, history_visit), VERIFY_SCENE_STR(struct pointer_target, text));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(drag_offers, struct scene_drag_offer, revision->drag_offers.at, revision->drag_offers.count, sizeof(*revision->drag_offers.at), 0, VERIFY_SCENE_U32(struct scene_drag_offer, node), VERIFY_SCENE_U32(struct scene_drag_offer, plain_end), VERIFY_SCENE_U32(struct scene_drag_offer, html_end), VERIFY_SCENE_U32(struct scene_drag_offer, type_end), VERIFY_SCENE_U32(struct scene_drag_offer, data_end), VERIFY_SCENE_U32(struct scene_drag_offer, assets_end), VERIFY_SCENE_U32(struct scene_drag_offer, has_pictures), VERIFY_SCENE_U32(struct scene_drag_offer, drag_start), VERIFY_SCENE_U32(struct scene_drag_offer, drag_end), VERIFY_SCENE_U32(struct scene_drag_offer, lift_shape), VERIFY_SCENE_F32(struct scene_drag_offer, lift_inset), VERIFY_SCENE_F32(struct scene_drag_offer, lift_radius), VERIFY_SCENE_U32(struct scene_drag_offer, lift_ground), VERIFY_SCENE_STR(struct scene_drag_offer, payload));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(drop_targets, struct drop_target, revision->drop_targets.at, revision->drop_targets.count, sizeof(*revision->drop_targets.at), 0, VERIFY_SCENE_U32(struct drop_target, node), VERIFY_SCENE_U32(struct drop_target, type_end), VERIFY_SCENE_U32(struct drop_target, drag_enter), VERIFY_SCENE_U32(struct drop_target, drag_over), VERIFY_SCENE_U32(struct drop_target, drag_leave), VERIFY_SCENE_STR(struct drop_target, payload));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(press_cues, struct press_cue, revision->press_cues.at, revision->press_cues.count, sizeof(*revision->press_cues.at), 0, VERIFY_SCENE_U32(struct press_cue, node), VERIFY_SCENE_U32(struct press_cue, cue));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(foreground_blurs, struct foreground_blur, revision->foreground_blurs.at, revision->foreground_blurs.count, sizeof(*revision->foreground_blurs.at), 0, VERIFY_SCENE_U32(struct foreground_blur, node), VERIFY_SCENE_F32(struct foreground_blur, radius));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(scroll_edges, struct scroll_edge, revision->scroll_edges.at, revision->scroll_edges.count, sizeof(*revision->scroll_edges.at), 0, VERIFY_SCENE_U32(struct scroll_edge, node), VERIFY_SCENE_U32(struct scroll_edge, effect), VERIFY_SCENE_U32(struct scroll_edge, soft), VERIFY_SCENE_U32(struct scroll_edge, hard), VERIFY_SCENE_U32(struct scroll_edge, hidden));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(refreshes, struct scene_refresh, revision->refreshes.at, revision->refreshes.count, sizeof(*revision->refreshes.at), 0, VERIFY_SCENE_U32(struct scene_refresh, node), VERIFY_SCENE_U32(struct scene_refresh, flags));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(press_feedback, struct press_feedback, revision->press_feedback.at, revision->press_feedback.count, sizeof(*revision->press_feedback.at), 0, VERIFY_SCENE_U32(struct press_feedback, node), VERIFY_SCENE_F32(struct press_feedback, opacity), VERIFY_SCENE_F32(struct press_feedback, scale), VERIFY_SCENE_U32(struct press_feedback, bg_light), VERIFY_SCENE_U32(struct press_feedback, bg_dark), VERIFY_SCENE_U32(struct press_feedback, flags));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(keyframe_anims, struct keyframe_anim, revision->keyframe_anims.at, revision->keyframe_anims.count, sizeof(*revision->keyframe_anims.at), 0, VERIFY_SCENE_U32(struct keyframe_anim, node), VERIFY_SCENE_U32(struct keyframe_anim, flags), VERIFY_SCENE_STR(struct keyframe_anim, wire));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(gradients, struct linear_gradient, revision->gradients.at, revision->gradients.count, sizeof(*revision->gradients.at), 0, VERIFY_SCENE_U32(struct linear_gradient, node), VERIFY_SCENE_F32(struct linear_gradient, start_x), VERIFY_SCENE_F32(struct linear_gradient, start_y), VERIFY_SCENE_F32(struct linear_gradient, end_x), VERIFY_SCENE_F32(struct linear_gradient, end_y), VERIFY_SCENE_RAMP(struct linear_gradient, light), VERIFY_SCENE_RAMP(struct linear_gradient, dark));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(text_selections, struct text_selection, revision->text_selections.at, revision->text_selections.count, sizeof(*revision->text_selections.at), 0, VERIFY_SCENE_U32(struct text_selection, node), VERIFY_SCENE_U32(struct text_selection, enabled));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(keyboard_hints, struct keyboard_hints, revision->keyboard_hints.at, revision->keyboard_hints.count, sizeof(*revision->keyboard_hints.at), 0, VERIFY_SCENE_U32(struct keyboard_hints, node), VERIFY_SCENE_U32(struct keyboard_hints, flags), VERIFY_SCENE_I64(struct keyboard_hints, rank));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(scroll_placements, struct scroll_placement, revision->scroll_placements.at, revision->scroll_placements.count, sizeof(*revision->scroll_placements.at), 0, VERIFY_SCENE_U32(struct scroll_placement, node), VERIFY_SCENE_U32(struct scroll_placement, sequence), VERIFY_SCENE_U32(struct scroll_placement, input_epoch), VERIFY_SCENE_U32(struct scroll_placement, kind), VERIFY_SCENE_U32(struct scroll_placement, run), VERIFY_SCENE_F32(struct scroll_placement, total));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(system_bars, struct system_bars, revision->system_bars.at, revision->system_bars.count, sizeof(*revision->system_bars.at), 0, VERIFY_SCENE_U32(struct system_bars, node), VERIFY_SCENE_U32(struct system_bars, style), VERIFY_SCENE_U32(struct system_bars, visibility), VERIFY_SCENE_U32(struct system_bars, fade));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(scroll_policies, struct scene_scroll_policy, revision->scroll_policies.at, revision->scroll_policies.count, sizeof(*revision->scroll_policies.at), 0, VERIFY_SCENE_U32(struct scene_scroll_policy, node), VERIFY_SCENE_U32(struct scene_scroll_policy, mode), VERIFY_SCENE_U32(struct scene_scroll_policy, indicators), VERIFY_SCENE_F32(struct scene_scroll_policy, content_top), VERIFY_SCENE_F32(struct scene_scroll_policy, content_right), VERIFY_SCENE_F32(struct scene_scroll_policy, content_bottom), VERIFY_SCENE_F32(struct scene_scroll_policy, content_left), VERIFY_SCENE_F32(struct scene_scroll_policy, vertical_top), VERIFY_SCENE_F32(struct scene_scroll_policy, vertical_right), VERIFY_SCENE_F32(struct scene_scroll_policy, vertical_bottom), VERIFY_SCENE_F32(struct scene_scroll_policy, vertical_left), VERIFY_SCENE_F32(struct scene_scroll_policy, horizontal_top), VERIFY_SCENE_F32(struct scene_scroll_policy, horizontal_right), VERIFY_SCENE_F32(struct scene_scroll_policy, horizontal_bottom), VERIFY_SCENE_F32(struct scene_scroll_policy, horizontal_left));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(view_margins, struct view_margins, revision->view_margins.at, revision->view_margins.count, sizeof(*revision->view_margins.at), 0, VERIFY_SCENE_U32(struct view_margins, node), VERIFY_SCENE_U32(struct view_margins, mode), VERIFY_SCENE_U32(struct view_margins, preserve), VERIFY_SCENE_U32(struct view_margins, from_safe_area), VERIFY_SCENE_F32(struct view_margins, top), VERIFY_SCENE_F32(struct view_margins, right_or_leading), VERIFY_SCENE_F32(struct view_margins, bottom), VERIFY_SCENE_F32(struct view_margins, left_or_trailing));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(controller_margins, struct scene_controller_margins, revision->controller_margins.at, revision->controller_margins.count, sizeof(*revision->controller_margins.at), 0, VERIFY_SCENE_U32(struct scene_controller_margins, node), VERIFY_SCENE_U32(struct scene_controller_margins, minimum), VERIFY_SCENE_U32(struct scene_controller_margins, ignores_bottom), VERIFY_SCENE_F32(struct scene_controller_margins, additional_top), VERIFY_SCENE_F32(struct scene_controller_margins, additional_right), VERIFY_SCENE_F32(struct scene_controller_margins, additional_bottom), VERIFY_SCENE_F32(struct scene_controller_margins, additional_left));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(scroll_positions, struct scene_scroll_position, revision->scroll_positions.at, revision->scroll_positions.count, sizeof(*revision->scroll_positions.at), 0, VERIFY_SCENE_U32(struct scene_scroll_position, node), VERIFY_SCENE_U32(struct scene_scroll_position, axes), VERIFY_SCENE_F32(struct scene_scroll_position, left), VERIFY_SCENE_F32(struct scene_scroll_position, top));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(markdown_runs, struct scene_markdown_runs, revision->markdown_runs.at, revision->markdown_runs.count, sizeof(*revision->markdown_runs.at), 0, VERIFY_SCENE_U32(struct scene_markdown_runs, node), VERIFY_SCENE_STR(struct scene_markdown_runs, wire));
#endif
#if EXACT_AUDIO
    VERIFY_SCENE_TABLE(audio_playback, struct audio_playback, revision->audio_playback.at, revision->audio_playback.count, sizeof(*revision->audio_playback.at), 0, VERIFY_SCENE_U32(struct audio_playback, node), VERIFY_SCENE_F32(struct audio_playback, volume), VERIFY_SCENE_F32(struct audio_playback, rate));
#endif
#if EXACT_HATCHES
    VERIFY_SCENE_TABLE(hatches, struct hatch, revision->hatches.at, revision->hatches.count, sizeof(*revision->hatches.at), 0, VERIFY_SCENE_U32(struct hatch, node), VERIFY_SCENE_STR(struct hatch, payload));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(paragraph_links, struct paragraph_links, revision->paragraph_links.at, revision->paragraph_links.count, sizeof(*revision->paragraph_links.at), 0, VERIFY_SCENE_U32(struct paragraph_links, node), VERIFY_SCENE_STR(struct paragraph_links, links));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(button_faces, struct button_face, revision->button_faces.at, revision->button_faces.count, sizeof(*revision->button_faces.at), 0, VERIFY_SCENE_U32(struct button_face, node), VERIFY_SCENE_U32(struct button_face, style), VERIFY_SCENE_U32(struct button_face, control_size), VERIFY_SCENE_U32(struct button_face, image_placement), VERIFY_SCENE_U32(struct button_face, flags), VERIFY_SCENE_F32(struct button_face, image_padding), VERIFY_SCENE_F32(struct button_face, inset_top), VERIFY_SCENE_F32(struct button_face, inset_right), VERIFY_SCENE_F32(struct button_face, inset_bottom), VERIFY_SCENE_F32(struct button_face, inset_left), VERIFY_SCENE_U32(struct button_face, corner_style), VERIFY_SCENE_F32(struct button_face, corner_radius), VERIFY_SCENE_U32(struct button_face, text_align), VERIFY_SCENE_U32(struct button_face, line_break), VERIFY_SCENE_U32(struct button_face, tint_light), VERIFY_SCENE_U32(struct button_face, tint_dark));
#endif
#if EXACT_FIELD_DECORATIONS
    VERIFY_SCENE_TABLE(field_decorations, struct field_decorations, revision->field_decorations.at, revision->field_decorations.count, sizeof(*revision->field_decorations.at), 0, VERIFY_SCENE_U32(struct field_decorations, node), VERIFY_SCENE_STR(struct field_decorations, wire));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(route_sources, struct route_source, revision->route_sources.at, revision->route_sources.count, sizeof(*revision->route_sources.at), 0, VERIFY_SCENE_U32(struct route_source, node), VERIFY_SCENE_U32(struct route_source, source));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(access_actions, struct access_actions, revision->access_actions.at, revision->access_actions.count, sizeof(*revision->access_actions.at), 0, VERIFY_SCENE_U32(struct access_actions, node), VERIFY_SCENE_STR(struct access_actions, targets));
#endif
#if EXACT_NATIVE
    VERIFY_SCENE_TABLE(access_details, struct access_details, revision->access_details.at, revision->access_details.count, sizeof(*revision->access_details.at), 0, VERIFY_SCENE_U32(struct access_details, node), VERIFY_SCENE_STR(struct access_details, items));
#endif
#if EXACT_ACCESS_SETS
    VERIFY_SCENE_TABLE(access_sets, struct access_set, revision->access_sets.at, revision->access_sets.count, sizeof(*revision->access_sets.at), 0, VERIFY_SCENE_U32(struct access_set, node), VERIFY_SCENE_U32(struct access_set, position), VERIFY_SCENE_U32(struct access_set, size), VERIFY_SCENE_U32(struct access_set, rows), VERIFY_SCENE_U32(struct access_set, columns), VERIFY_SCENE_U32(struct access_set, row), VERIFY_SCENE_U32(struct access_set, column), VERIFY_SCENE_U32(struct access_set, multiselectable), VERIFY_SCENE_STR(struct access_set, role));
#endif
#if EXACT_SCENE_COLOURS
    VERIFY_SCENE_SPARSE_TABLE(colour_roles, struct colour_roles, revision->colour_roles.at, revision->colour_roles.count, sizeof(*revision->colour_roles.at), (offsetof(struct u64_colour_roles_slice_pair_map_entry, value) + offsetof(struct colour_roles_slice_pair, first)), VERIFY_SCENE_U32(struct colour_roles, node), VERIFY_SCENE_COLOUR_ROLE(struct colour_roles, background), VERIFY_SCENE_COLOUR_ROLE(struct colour_roles, top), VERIFY_SCENE_COLOUR_ROLE(struct colour_roles, right), VERIFY_SCENE_COLOUR_ROLE(struct colour_roles, bottom), VERIFY_SCENE_COLOUR_ROLE(struct colour_roles, left), VERIFY_SCENE_COLOUR_ROLE(struct colour_roles, text), VERIFY_SCENE_COLOUR_ROLE(struct colour_roles, tint), VERIFY_SCENE_COLOUR_ROLE(struct colour_roles, symbol_tint), VERIFY_SCENE_U32(struct colour_roles, inset));
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    VERIFY_SCENE_SPARSE_TABLE(row_templates, struct row_template, revision->row_templates.at, revision->row_templates.count, sizeof(*revision->row_templates.at), (offsetof(struct u64_row_template_slice_pair_map_entry, value) + offsetof(struct row_template_slice_pair, first)), VERIFY_SCENE_U32(struct row_template, node), VERIFY_SCENE_U32(struct row_template, template_id));
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    VERIFY_SCENE_SPARSE_TABLE(runtime_vectors, struct runtime_vector, revision->runtime_vectors.at, revision->runtime_vectors.count, sizeof(*revision->runtime_vectors.at), (offsetof(struct u64_runtime_vector_slice_pair_map_entry, value) + offsetof(struct runtime_vector_slice_pair, first)), VERIFY_SCENE_U32(struct runtime_vector, node), VERIFY_SCENE_U32(struct runtime_vector, flags), VERIFY_SCENE_U32(struct runtime_vector, fill_role), VERIFY_SCENE_U32(struct runtime_vector, stroke_role), VERIFY_SCENE_U32(struct runtime_vector, grad_top), VERIFY_SCENE_U32(struct runtime_vector, grad_bottom), VERIFY_SCENE_STR(struct runtime_vector, wire));
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    VERIFY_SCENE_SPARSE_TABLE(vector_hit_targets, struct vector_hit_target, revision->vector_hit_targets.at, revision->vector_hit_targets.count, sizeof(*revision->vector_hit_targets.at), (offsetof(struct u64_vector_hit_target_slice_pair_map_entry, value) + offsetof(struct vector_hit_target_slice_pair, first)), VERIFY_SCENE_U32(struct vector_hit_target, node), VERIFY_SCENE_U32(struct vector_hit_target, point_count), VERIFY_SCENE_F32(struct vector_hit_target, x_min), VERIFY_SCENE_F32(struct vector_hit_target, x_max), VERIFY_SCENE_F32(struct vector_hit_target, y_min), VERIFY_SCENE_F32(struct vector_hit_target, y_max), VERIFY_SCENE_STR(struct vector_hit_target, targets));
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    VERIFY_SCENE_SPARSE_TABLE(text_languages, struct scene_text_language, revision->text_languages.at, revision->text_languages.count, sizeof(*revision->text_languages.at), (offsetof(struct u64_scene_text_language_slice_pair_map_entry, value) + offsetof(struct scene_text_language_slice_pair, first)), VERIFY_SCENE_U32(struct scene_text_language, node), VERIFY_SCENE_STR(struct scene_text_language, tag));
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    VERIFY_SCENE_SPARSE_TABLE(scroll_clips, struct scroll_clip, revision->scroll_clips.at, revision->scroll_clips.count, sizeof(*revision->scroll_clips.at), (offsetof(struct u64_scroll_clip_slice_pair_map_entry, value) + offsetof(struct scroll_clip_slice_pair, first)), VERIFY_SCENE_U32(struct scroll_clip, node), VERIFY_SCENE_F32(struct scroll_clip, x), VERIFY_SCENE_F32(struct scroll_clip, y));
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    VERIFY_SCENE_SPARSE_TABLE(hover_feedback, struct hover_feedback, revision->hover_feedback.at, revision->hover_feedback.count, sizeof(*revision->hover_feedback.at), (offsetof(struct u64_hover_feedback_slice_pair_map_entry, value) + offsetof(struct hover_feedback_slice_pair, first)), VERIFY_SCENE_U32(struct hover_feedback, node), VERIFY_SCENE_U32(struct hover_feedback, flags), VERIFY_SCENE_U32(struct hover_feedback, up), VERIFY_SCENE_U32(struct hover_feedback, ink_up), VERIFY_SCENE_F32(struct hover_feedback, opacity), VERIFY_SCENE_F32(struct hover_feedback, scale_x), VERIFY_SCENE_F32(struct hover_feedback, scale_y), VERIFY_SCENE_U32(struct hover_feedback, bg_light), VERIFY_SCENE_U32(struct hover_feedback, bg_dark), VERIFY_SCENE_U32(struct hover_feedback, top_light), VERIFY_SCENE_U32(struct hover_feedback, top_dark), VERIFY_SCENE_U32(struct hover_feedback, right_light), VERIFY_SCENE_U32(struct hover_feedback, right_dark), VERIFY_SCENE_U32(struct hover_feedback, bottom_light), VERIFY_SCENE_U32(struct hover_feedback, bottom_dark), VERIFY_SCENE_U32(struct hover_feedback, left_light), VERIFY_SCENE_U32(struct hover_feedback, left_dark), VERIFY_SCENE_U32(struct hover_feedback, ink_light), VERIFY_SCENE_U32(struct hover_feedback, ink_dark), VERIFY_SCENE_U32(struct hover_feedback, roles), VERIFY_SCENE_U32(struct hover_feedback, border_roles));
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    VERIFY_SCENE_SPARSE_TABLE(scroll_zooms, struct scroll_zoom, revision->scroll_zooms.at, revision->scroll_zooms.count, sizeof(*revision->scroll_zooms.at), (offsetof(struct u64_scroll_zoom_slice_pair_map_entry, value) + offsetof(struct scroll_zoom_slice_pair, first)), VERIFY_SCENE_U32(struct scroll_zoom, node), VERIFY_SCENE_F32(struct scroll_zoom, max));
#endif
}

#undef VERIFY_SCENE_TABLE
#undef VERIFY_SCENE_SPARSE_TABLE
#undef VERIFY_SCENE_STR
#undef VERIFY_SCENE_RAMP
#undef VERIFY_SCENE_COLOUR_ROLE
#undef VERIFY_SCENE_F32
#undef VERIFY_SCENE_I64
#undef VERIFY_SCENE_U64
#undef VERIFY_SCENE_U32
