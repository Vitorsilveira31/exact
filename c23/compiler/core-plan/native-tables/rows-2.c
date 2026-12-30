// engine/core-plan/src/native_tables/rows.rs
#include "../core-plan.h"

// The inset that a string property of the set gives, or none when it is not text.
static struct inset_value_option rows_inset_read(struct set *set, enum generated_prop_id key) {
    const struct columns_value *value = set->get(set->self, key);
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return (struct inset_value_option){};
    return safe_area_inset_value(key, value->str.value);
}

// As `rows_inset_read`, with an unset inset taken as no inset.
static struct inset_value_option rows_inset_set_read(struct set *set, enum generated_prop_id key) {
    struct inset_value_option value = rows_inset_read(set, key);
    if (value.some && value.value.kind == INSET_VALUE_UNSET)
        return (struct inset_value_option){};
    return value;
}

static uint32_t rows_inset_choice(struct inset_value_option value) {
    return value.some && value.value.kind == INSET_VALUE_POLICY ? value.value.policy : 0;
}

static bool rows_inset_is_edges(struct inset_value_option value) {
    return value.some && value.value.kind == INSET_VALUE_EDGES;
}

static struct f32_x4 rows_inset_edges(struct inset_value_option value) {
    return rows_inset_is_edges(value) ? value.value.edges : (struct f32_x4){};
}

// The one-based position of a string property's text among the choices, or 0.
static uint32_t rows_choice_code(struct set *set, enum generated_prop_id key, struct slice_list choices) {
    const struct columns_value *value = set->get(set->self, key);
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return 0;
    for (uint32_t i = 0; i < choices.count; i++)
        if (slice_equal(value->str.value, choices.at[i]))
            return i + 1;
    return 0;
}

#if EXACT_NATIVE
// rows.rs:256-292
bool rows_autocomplete(struct slice value, struct u32_option_bool_pair *out, struct slice *error) {
    struct slice_list tokens = slice_split_ascii_whitespace(slice_ascii_lower(value));
    bool off = tokens.count == 1 && slice_is(tokens.at[0], "off");
    struct slice *last = LAST(tokens);
    if (last && slice_is(*last, "webauthn"))
        (void)POP(&tokens);
    struct slice *popped = POP(&tokens);
    struct slice content = popped ? *popped : TEXT("on");
    last = LAST(tokens);
    if ((slice_in(content, "tel", "email", "impp") || slice_starts(content, TEXT("tel-"))) && last
        && slice_in(*last, "home", "work", "mobile", "fax", "pager"))
        (void)POP(&tokens);
    last = LAST(tokens);
    if (last && slice_in(*last, "shipping", "billing"))
        (void)POP(&tokens);
    last = LAST(tokens);
    if (last && slice_starts(*last, TEXT("section-")) && last->length > 8)
        (void)POP(&tokens);
    if (tokens.count) {
        *error = format(
            "autocomplete `{}` has invalid HTML autofill tokens; use one field token after its section "
            "and address/contact qualifiers",
            value);
        return false;
    }
    struct u32_option field = {};
    if (!slice_is(content, "on")) {
        uint32_t number = 0;
        if (!scene_field_content(content, &number, error))
            return false;
        field = (struct u32_option){true, number};
    }
    *out = (struct u32_option_bool_pair){field, off};
    return true;
}

// rows.rs:294-410
bool rows_viewport(const struct properties_properties *props, uint32_t node, bool root,
                   struct scene_sides *sides, struct slice *error) {
    struct slice_option value = {};
    TRY(rows_word(props, GENERATED_PROP_ID_VIEWPORT_FIT, &value, error));
    if (value.some) {
        uint32_t cover = 0;
        TRY(rows_viewport_cover(value.value, &cover, error));
        if (root) {
            struct viewport_fit row = viewport_fit_new(node, cover);
            u64_viewport_fit_slice_pair_map_put(viewport_fit_of_mut(sides), viewport_fit_key(row),
                                                (struct viewport_fit_slice_pair){row, TEXT("")});
        }
    }
    struct set *set = properties_properties_carried(props);
    if (!set)
        return true;
    struct u16_columns_value_pair_list rows = set->rows(set->self);
    struct u16_columns_value_pair *lastp = LAST(rows);
    // Skip inset declarations for the common case without native inset overrides.
    uint16_t last = lastp ? lastp->first : 0;
    if (last >= GENERATED_PROP_ID_SCROLL_INSET_ADJUSTMENT) {
        struct inset_value_option respects =
            rows_inset_read(set, GENERATED_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS);
        if (respects.some) {
            struct scene_controller_margins row =
                scene_controller_margins_new(node, rows_inset_choice(respects));
            u64_scene_controller_margins_slice_pair_map_put(
                scene_controller_margins_of_mut(sides), scene_controller_margins_key(row),
                (struct scene_controller_margins_slice_pair){row, TEXT("")});
        }
        if (last >= GENERATED_PROP_ID_LAYOUT_MARGINS) {
            // Keep a declared unset on the view tier. UIKit's getters
            // already include the safe area after attachment.
            struct inset_value_option values[4];
            bool any = false;
            for (uint32_t i = 0; i < 4; i++) {
                values[i] = rows_inset_read(set, MARGIN_PROPERTIES.at[i]);
                any |= values[i].some;
            }
            if (any) {
                struct inset_value_option physical = values[0], directional = values[1];
                struct inset_value_option preserve = values[2], safe = values[3];
                uint32_t mode = 0;
                struct f32_x4 margins = {};
                if (rows_inset_is_edges(physical)) {
                    mode = 1;
                    margins = physical.value.edges;
                } else if (rows_inset_is_edges(directional)) {
                    mode = 2;
                    margins = directional.value.edges;
                }
                struct view_margins row =
                    view_margins_new(node, mode, rows_inset_choice(preserve), rows_inset_choice(safe),
                                     margins.at[0], margins.at[1], margins.at[2], margins.at[3]);
                u64_view_margins_slice_pair_map_put(view_margins_of_mut(sides), view_margins_key(row),
                                                    (struct view_margins_slice_pair){row, TEXT("")});
            }
        }
        struct inset_value_option scroll[5];
        bool any = false;
        for (uint32_t i = 0; i < 5; i++) {
            scroll[i] = rows_inset_set_read(set, SCROLL_PROPERTIES.at[i]);
            any |= scroll[i].some;
        }
        if (any) {
            struct f32_x4 content = rows_inset_edges(scroll[2]);
            struct f32_x4 vertical = rows_inset_edges(scroll[3]);
            struct f32_x4 horizontal = rows_inset_edges(scroll[4]);
            struct scene_scroll_policy row = scene_scroll_policy_new(
                node, rows_inset_choice(scroll[0]), rows_inset_choice(scroll[1]), content.at[0],
                content.at[1], content.at[2], content.at[3], vertical.at[0], vertical.at[1], vertical.at[2],
                vertical.at[3], horizontal.at[0], horizontal.at[1], horizontal.at[2], horizontal.at[3]);
            u64_scene_scroll_policy_slice_pair_map_put(
                scene_scroll_policy_of_mut(sides), scene_scroll_policy_key(&row),
                (struct scene_scroll_policy_slice_pair){row, TEXT("")});
        }
    }
    uint32_t style = rows_choice_code(
        set, GENERATED_PROP_ID_STATUS_BAR_STYLE,
        LIST_OF(struct slice_list, TEXT("auto"), TEXT("light-content"), TEXT("dark-content")));
    const struct columns_value *hidden = set->get(set->self, GENERATED_PROP_ID_SYSTEM_BARS_HIDDEN);
    uint32_t visibility = 0;
    if (hidden && hidden->kind == COLUMNS_VALUE_BOOL)
        visibility = hidden->bool_ ? 2 : 1;
    if (style != 0 || visibility != 0) {
        uint32_t fade = rows_choice_code(set, GENERATED_PROP_ID_STATUS_BAR_ANIMATION,
                                         LIST_OF(struct slice_list, TEXT("fade")));
        struct system_bars row = system_bars_new(node, style, visibility, fade);
        u64_system_bars_slice_pair_map_put(system_bars_of_mut(sides), system_bars_key(row),
                                           (struct system_bars_slice_pair){row, TEXT("")});
    }
    return true;
}

// rows.rs:412-420
bool rows_viewport_cover(struct slice value, uint32_t *out, struct slice *error) {
    if (slice_is(value, "cover")) {
        *out = 1;
        return true;
    }
    if (slice_in(value, "auto", "contain")) {
        *out = 0;
        return true;
    }
    *error = format("viewport-fit `{}` is unknown; use auto, contain or cover", value);
    return false;
}

// rows.rs:431-447
void rows_effect(uint32_t node, struct f32_option opacity, struct bool_option interactive, bool styled,
                 struct scene_sides *sides) {
    if (opacity.some || interactive.some || styled) {
        struct scene_effect row =
            scene_effect_new(node, opacity.some ? opacity.value : 1.0f,
                             (uint32_t)(interactive.some ? interactive.value : true), (uint32_t)styled);
        u64_scene_effect_slice_pair_map_put(scene_effect_of_mut(sides), scene_effect_key(row),
                                            (struct scene_effect_slice_pair){row, TEXT("")});
    }
}
#endif

// The scroll edges of a slot, in points.
static struct f32_x4 rows_scroll_edges(const struct core_session *core, struct slot_id slot, bool margin) {
    struct i32_x4 edges = native_tables_scroll_edges(core, slot, margin);
    struct f32_x4 out = {};
    for (uint32_t i = 0; i < 4; i++)
        out.at[i] = (float)edges.at[i] / 64.0f;
    return out;
}

// The alignment along an axis of a snap type, or 0 when the axis does not snap.
static uint32_t rows_snap_axis(bool enabled, uint8_t align, bool vertical) {
    return enabled ? literal_scroll_snap_align_along(align, vertical) : 0;
}

#if EXACT_NATIVE
// rows.rs:449-510
void rows_snap(const struct core_session *core, struct slot_id slot, uint32_t node, uint8_t snap, struct f32_x4 frame, struct u32_u8_bool_f32_x2_tuple_option port, struct scene_sides *sides) {
    struct bool_bool_bool_triple type = literal_scroll_snap_type_axes(snap);
    if (type.first || type.second) {
        struct f32_x4 edges = rows_scroll_edges(core, slot, false);
        struct snap_port row =
            snap_port_new(node, (uint32_t)type.first | ((uint32_t)type.second << 1), (uint32_t)type.third,
                          edges.at[0], edges.at[1], edges.at[2], edges.at[3]);
        u64_snap_port_slice_pair_map_put(snap_port_of_mut(sides), snap_port_key(row),
                                         (struct snap_port_slice_pair){row, TEXT("")});
    }
    uint8_t align = snap >> 4;
    if (align == 0)
        return;
    if (!port.some)
        return;
    uint32_t owner = port.value.first;
    uint8_t owner_type = port.value.second;
    bool rtl = port.value.third;
    float dx = port.value.fourth.at[0], dy = port.value.fourth.at[1];
    struct bool_bool_bool_triple owner_axes = literal_scroll_snap_type_axes(owner_type);
    // The scroller's direction says which side is the start (CSS Scroll Snap 1 §6.1).
    uint32_t x_align = rows_snap_axis(owner_axes.first, align, false);
    if ((x_align == 1 || x_align == 2) && rtl)
        x_align = 3 - x_align;
    uint32_t y_align = rows_snap_axis(owner_axes.second, align, true);
    if (x_align != 0 || y_align != 0) {
        struct f32_x4 edges = rows_scroll_edges(core, slot, true);
        float top = edges.at[0], right = edges.at[1], bottom = edges.at[2], left = edges.at[3];
        struct snap_area row =
            snap_area_new(node, owner, (snap & SNAP_STOP_ALWAYS) != 0, x_align, y_align, dx - left, dy - top,
                          fmaxf(frame.at[2] + left + right, 0.0f), fmaxf(frame.at[3] + top + bottom, 0.0f));
        u64_snap_area_slice_pair_map_put(snap_area_of_mut(sides), snap_area_key(&row),
                                         (struct snap_area_slice_pair){row, TEXT("")});
    }
}
#endif
