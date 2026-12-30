// engine/core-engine/src/carried.rs
#include "core-engine.h"

static const enum generated_prop_id CARRIED_METADATA[] = {
    GENERATED_PROP_ID_MEDIA_TITLE,
    GENERATED_PROP_ID_MEDIA_ARTIST,
    GENERATED_PROP_ID_MEDIA_ALBUM,
    GENERATED_PROP_ID_MEDIA_ARTWORK,
};

// Whether the column holds `true`: `matches!(set.get(key), Some(Value::Bool(true)))`.
static bool carried_enabled(struct set *set, enum generated_prop_id key) {
    const struct columns_value *value = set->get(set->self, key);
    return value && value->kind == COLUMNS_VALUE_BOOL && value->bool_;
}

static double carried_clamp(double n, double min, double max) {
    return n < min ? min : n > max ? max : n;
}

static float carried_clamp_f32(float n, float min, float max) {
    return n < min ? min : n > max ? max : n;
}

// carried.rs:58-63
const struct scene_delta_text *carried_column_text(struct set *set, enum generated_prop_id key) {
    const struct columns_value *value = set->get(set->self, key);
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return nullptr;
    return &value->str;
}

// carried.rs:73-79
struct f64_option carried_number(struct set *set, enum generated_prop_id key) {
    const struct columns_value *value = set->get(set->self, key);
    if (!value)
        return (struct f64_option){};
    if (value->kind == COLUMNS_VALUE_INT)
        return (struct f64_option){true, (double)value->int_};
    if (value->kind == COLUMNS_VALUE_FLOAT && isfinite(bits_double(value->float_)))
        return (struct f64_option){true, bits_double(value->float_)};
    return (struct f64_option){};
}

// carried.rs:130-134
struct slice_option carried_owned_text(const struct properties_properties *props,
                                       enum generated_prop_id key) {
    struct set *set = properties_properties_carried(props);
    const struct scene_delta_text *text = set ? carried_column_text(set, key) : nullptr;
    struct slice value = {};
    struct core_fault error = {};
    if (!text || !scene_delta_text_try_string(text, &value, &error))
        return (struct slice_option){};
    return (struct slice_option){true, value};
}

static bool carried_button_word(void *context, struct slice word) {
    return paint_order_button_policy(word, *(const bool *)context);
}

// The native button's stacking policy is read only in a product with carried columns.
// carried.rs:184-186
bool carried_button_policy(const struct properties_properties *properties) {
    return carried_button_policy_in(properties_properties_carried(properties));
}

// carried.rs:188-197
bool carried_button_policy_in(struct set *set) {
    if (!set)
        return false;
    const struct scene_delta_text *style = carried_column_text(set, GENERATED_PROP_ID_BUTTON_STYLE);
    if (!style)
        return false;
    bool disabled = carried_enabled(set, GENERATED_PROP_ID_DISABLED);
    return scene_delta_text_with_str_bool(style, carried_button_word, &disabled);
}

static bool carried_hr_word(void *context, struct slice word) {
    (void)context;
    return slice_is(word, "hr");
}

#if EXACT_NATIVE
// An HTML rule separates native menu sections (LLP 1245.000 S4, LLP 1253.001 D1).
// carried.rs:201-225
struct u32_option carried_separator_role(enum scene_kind kind, const struct text_node *row,
                                         const struct core_session *core) {
    if (!(EXACT_HOST_APPKIT || UIKIT_BAR_MENUS) || kind != SCENE_KIND_BOX)
        return (struct u32_option){};
    struct scene_delta_text_option tag =
        properties_properties_string(&row->properties, STRING_PROPERTY_SEMANTIC_TAG);
    if (!tag.some || !scene_delta_text_with_str_bool(&tag.value, carried_hr_word, nullptr))
        return (struct u32_option){};
    if (!EXACT_HOST_APPKIT) {
        struct reader_projection reader = core_session_reader(core);
        if (!row->layout.some || !row->layout.value.parent.some)
            return (struct u32_option){};
        struct text_node_option found = reader_projection_get(&reader, row->layout.value.parent.value);
        if (!found.some)
            return (struct u32_option){};
        struct text_node parent = found.value;
        // A section's rules separate the rows of its menu.
        struct u32_option role = properties_properties_role(&parent.properties);
        if (role.some && role.value == SCENE_ROLE_GROUP) {
            if (!parent.layout.some || !parent.layout.value.parent.some)
                return (struct u32_option){};
            found = reader_projection_get(&reader, parent.layout.value.parent.value);
            if (!found.some)
                return (struct u32_option){};
            parent = found.value;
        }
        role = properties_properties_role(&parent.properties);
        if (!role.some || role.value != SCENE_ROLE_MENU)
            return (struct u32_option){};
    }
    return (struct u32_option){true, SCENE_ROLE_SEPARATOR};
}
#endif

static bool carried_audio_word(void *context, struct slice word) {
    (void)context;
    return slice_is(word, "audio");
}

static float carried_level(struct set *set, enum generated_prop_id key, double min, double max) {
    struct f64_option n = carried_number(set, key);
    return (float)carried_clamp(n.some ? n.value : 1.0, min, max);
}

#if EXACT_NATIVE
// The volume and the speed.
// carried.rs:311-317
struct f32_x2 carried_levels(struct set *set) {
    return (struct f32_x2){{carried_level(set, GENERATED_PROP_ID_VOLUME, 0.0, 1.0),
                            carried_level(set, GENERATED_PROP_ID_PLAYBACK_RATE, 0.25, 4.0)}};
}

// The levels and the second to seek to, or -1 without a usable `currentTime`. An audio's
// player reads its levels in AudioPlayback, so a new one leaves the VideoMedia row unchanged.
// carried.rs:322-331
struct f32_x3 carried_video_playback(struct set *set, bool audio) {
    struct f32_x2 levels = audio ? (struct f32_x2){{1.0f, 1.0f}} : carried_levels(set);
#if EXACT_CORE_PRODUCT && !EXACT_AUDIO_REPORTS
    struct f64_option time =
        audio ? (struct f64_option){} : carried_number(set, GENERATED_PROP_ID_CURRENT_TIME);
#else
    struct f64_option time = carried_number(set, GENERATED_PROP_ID_CURRENT_TIME);
#endif
    float position = -1.0f;
    if (time.some && time.value >= 0.0)
        position = (float)fmin(time.value, (double)FLT_MAX);
    return (struct f32_x3){{levels.at[0], levels.at[1], position}};
}

// Audio shares the source and transport flags of its VideoMedia row.
// carried.rs:229-269
bool carried_publish_media(struct scene_sides *sides, uint32_t node,
                           const struct properties_properties *properties, uint32_t fit,
                           struct core_fault *error) {
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return true;
    struct scene_delta_text_option tag =
        properties_properties_string(properties, STRING_PROPERTY_SEMANTIC_TAG);
    bool audio = tag.some && scene_delta_text_with_str_bool(&tag.value, carried_audio_word, nullptr);
    if (audio) {
#if !EXACT_AUDIO
        return true;
#else
        struct f32_x2 levels = carried_levels(set);
        struct audio_playback row = {node, levels.at[0], levels.at[1]};
        u64_audio_playback_slice_pair_map_put(audio_playback_of_mut(sides), audio_playback_key(row),
                                              (struct audio_playback_slice_pair){.first = row});
#endif
    }
    struct f32_x3 playback = carried_video_playback(set, audio);
    const struct columns_value *src_value = set->get(set->self, GENERATED_PROP_ID_SRC);
    struct slice text = {};
    if (src_value && src_value->kind == COLUMNS_VALUE_STR
        && !scene_delta_text_try_string(&src_value->str, &text, error))
        return false;
    struct builder src = {};
    put(&src, text);
    uint32_t flags = carried_video_flags(set, built(&src));
#if EXACT_NOW_PLAYING
    uint32_t metadata = 0;
    if (!carried_append_metadata(&src, set, &metadata, error))
        return false;
    flags |= metadata;
#endif
#if EXACT_VIDEO_PART
    if (!audio)
        flags |= carried_append_part(&src, set);
#endif
    struct video_media media = {
        .node = node,
        .flags = flags,
        .fit = fit,
        .volume = playback.at[0],
        .rate = playback.at[1],
        .position = playback.at[2],
    };
    u64_video_media_slice_pair_map_put(
        video_media_of_mut(sides), video_media_key(media),
        (struct video_media_slice_pair){.first = media, .second = built(&src)});
    return true;
}
#endif

#if EXACT_NOW_PLAYING
// carried.rs:272-288
bool carried_append_metadata(struct builder *src, struct set *set, uint32_t *out, struct core_fault *error) {
    if (slice_contains(built(src), TEXT("\0")) || !carried_column_text(set, GENERATED_PROP_ID_MEDIA_TITLE)) {
        *out = 0;
        return true;
    }
    for (size_t i = 0; i < sizeof CARRIED_METADATA / sizeof CARRIED_METADATA[0]; i++) {
        put_byte(src, '\0');
        const struct scene_delta_text *text = carried_column_text(set, CARRIED_METADATA[i]);
        if (!text)
            continue;
        struct slice value = {};
        if (!scene_delta_text_try_string(text, &value, error))
            return false;
        put(src, slice_replace(value, TEXT("\0"), TEXT("\xEF\xBF\xBD")));
    }
    *out = 128;
    return true;
}
#endif

#if EXACT_VIDEO_PART
// The part of its file that a video plays: `startTime` and `endTime`, each as the hexadecimal bits
// of a double, or empty.
// carried.rs:293-307
uint32_t carried_append_part(struct builder *src, struct set *set) {
    struct f64_option times[2] = {
        carried_number(set, GENERATED_PROP_ID_START_TIME),
        carried_number(set, GENERATED_PROP_ID_END_TIME),
    };
    if (!times[0].some && !times[1].some)
        return 0;
    for (size_t i = 0; i < 2; i++) {
        put_byte(src, '\0');
        if (!times[i].some)
            continue;
        uint64_t bits = double_bits(times[i].value);
        for (int shift = 60; shift >= 0; shift -= 4)
            put_byte(src, "0123456789abcdef"[(uint32_t)(bits >> shift) & 15]);
    }
    return 1 << 10;
}
#endif

static bool carried_is_scheme(struct slice text) {
    if (!text.length)
        return false;
    for (uint32_t i = 0; i < text.length; i++) {
        uint32_t code = (unsigned char)text.at[i];
        if (!is_ascii_alphanumeric(code) && code != '+' && code != '-' && code != '.')
            return false;
    }
    return true;
}

static bool carried_continues_word(void *context, struct slice word) {
    (void)context;
    return slice_is(word, "continuesIfPossible");
}

#if EXACT_NATIVE
// carried.rs:334-359
uint32_t carried_video_flags(struct set *set, struct slice src) {
    struct slice scheme = {};
    bool has_scheme = slice_split_once(src, TEXT(":"), &scheme, nullptr) && carried_is_scheme(scheme);
    const struct columns_value *paused_value = set->get(set->self, GENERATED_PROP_ID_PAUSED);
    bool paused = (paused_value && paused_value->kind == COLUMNS_VALUE_BOOL)
                      ? paused_value->bool_
                      : !carried_enabled(set, GENERATED_PROP_ID_AUTOPLAY);
#if EXACT_VIDEO_POLICY
    const struct scene_delta_text *policy =
        carried_column_text(set, GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY);
    bool continues = policy && scene_delta_text_with_str_bool(policy, carried_continues_word, nullptr);
#else
    bool continues = false;
#endif
#if EXACT_VIDEO_PICTURE
    bool stays = carried_enabled(set, GENERATED_PROP_ID_DISABLEPICTUREINPICTURE);
#else
    bool stays = false;
#endif
#if EXACT_VIDEO_ALPHA
    bool stacked = carried_column_text(set, GENERATED_PROP_ID_ALPHA) != nullptr;
    return (uint32_t)paused | ((uint32_t)carried_enabled(set, GENERATED_PROP_ID_LOOP) << 1)
           | ((uint32_t)carried_enabled(set, GENERATED_PROP_ID_MUTED) << 2)
           | ((uint32_t)carried_enabled(set, GENERATED_PROP_ID_PLAYSINLINE) << 3)
           | ((uint32_t)(src.length > 0 && !has_scheme) << 4)
           | ((uint32_t)carried_enabled(set, GENERATED_PROP_ID_CONTROLS) << 5) | ((uint32_t)continues << 6)
           | ((uint32_t)stays << 8) | ((uint32_t)stacked << 9);
#else
    return (uint32_t)paused | ((uint32_t)carried_enabled(set, GENERATED_PROP_ID_LOOP) << 1)
           | ((uint32_t)carried_enabled(set, GENERATED_PROP_ID_MUTED) << 2)
           | ((uint32_t)carried_enabled(set, GENERATED_PROP_ID_PLAYSINLINE) << 3)
           | ((uint32_t)(src.length > 0 && !has_scheme) << 4)
           | ((uint32_t)carried_enabled(set, GENERATED_PROP_ID_CONTROLS) << 5) | ((uint32_t)continues << 6)
           | ((uint32_t)stays << 8);
#endif
}
#endif

static struct u32_option carried_name_position(void *context, struct slice name) {
    const struct slice_list *names = context;
    for (uint32_t i = 0; i < names->count; i++) {
        if (slice_equal(names->at[i], name))
            return (struct u32_option){true, i};
    }
    return (struct u32_option){};
}

#if EXACT_NATIVE
// carried.rs:375-379
uint32_t carried_style_index(struct set *set, enum generated_prop_id key, struct slice_list names) {
    const struct scene_delta_text *text = set ? carried_column_text(set, key) : nullptr;
    if (!text)
        return 0;
    struct u32_option index = scene_delta_text_with_str_u32_option(text, carried_name_position, &names);
    return index.some ? index.value + 1 : 0;
}
#endif

// carried.rs:382-396
struct f32_option carried_spacing(struct value_style_value value) {
    switch (value.kind) {
    case VALUE_STYLE_VALUE_LENGTH:
        return (struct f32_option){true, fmaxf((float)value.length / 64.0f, 0.0f)};
    case VALUE_STYLE_VALUE_POINTS: {
        float px = bits_float(value.points);
        if (isfinite(px) && px >= 0.0f)
            return (struct f32_option){true, px};
        return (struct f32_option){};
    }
    default:
        // What layout puts between two boxes that are not text.
        if (SYSTEM_SPACING && value_style_value_equal(value, VALUE_STYLE_VALUE_SYSTEM_GAP))
            return (struct f32_option){true, BETWEEN_BOXES};
        return (struct f32_option){};
    }
}

// The authored padding of box `id` in points, from its top edge clockwise. A calculation has
// the points that layout gave it.
// carried.rs:401-412
struct f32_option_x4 carried_padding(const struct computed_style *style, struct layout_driver *layout,
                                     struct slot_id id) {
    struct f32_option_x4 out = {};
    for (uint32_t edge = 0; edge < 4; edge++) {
        out.at[edge] = carried_spacing(style->padding.at[edge]);
        if (!out.at[edge].some && value_style_value_math_input(style->padding.at[edge]).some && layout) {
            int32_t scroll = layout->scroll_padding(layout->self, id).first.at[edge];
            out.at[edge] = (struct f32_option){true, (float)scroll / 64.0f};
        }
    }
    return out;
}

static float carried_gap_px(struct value_style_value raw) {
    struct f32_option px = carried_spacing(raw);
    return carried_clamp_f32(px.some ? px.value : 0.0f, 0.0f, 10000.0f);
}

static float carried_auto_gap(const struct computed_style *style) {
    if (style->display == VALUE_DISPLAY_FLEX) {
        bool row = style->flex_direction == VALUE_FLEX_DIRECTION_ROW
                   || style->flex_direction == VALUE_FLEX_DIRECTION_ROW_REVERSE;
        return carried_gap_px(style->gap.at[row ? 1 : 0]);
    }
    if (style->display == VALUE_DISPLAY_GRID)
        return fminf(carried_gap_px(style->gap.at[0]), carried_gap_px(style->gap.at[1]));
    return 0.0f;
}

#if EXACT_NATIVE
// Carried material / Liquid Glass backdrop state (`LLP 1053.000`).
// carried.rs:416-476
struct scene_material_option carried_material_row_in(uint32_t node, struct set *set,
                                                     const struct computed_style *computed_style,
                                                     struct u32_x2_option glass_tint) {
    if (!set)
        return (struct scene_material_option){};
    struct scene_material row = {.node = node};
    row.material = carried_style_index(set, GENERATED_PROP_ID_BACKGROUND_MATERIAL, MATERIALS);
    struct f64_option group = carried_number(set, GENERATED_PROP_ID_GLASS_GROUP);
    if (group.some) {
        if (group.value == -1.0) {
            row.group = 1;
            row.group_spacing = computed_style ? carried_auto_gap(computed_style) : 0.0f;
        } else {
            row.group = 2;
            row.group_spacing = carried_clamp_f32((float)group.value, 0.0f, 10000.0f);
        }
    }
    // `progressive-blur` (37) reads the authored radius; unset uses 16 pt, and zero or less draws no blur.
    if (row.material == 37) {
        const struct columns_value *radius = set->get(set->self, GENERATED_PROP_ID_PROGRESSIVE_BLUR_RADIUS);
        if (radius && radius->kind == COLUMNS_VALUE_FLOAT) {
            double v = bits_double(radius->float_);
            row.blur_radius = isfinite(v) ? carried_clamp_f32((float)v, 0.0f, 100.0f) : 16.0f;
        } else if (radius && radius->kind == COLUMNS_VALUE_INT) {
            row.blur_radius = carried_clamp_f32((float)radius->int_, 0.0f, 100.0f);
        } else {
            row.blur_radius = 16.0f;
        }
    }
    // Only glass (21) and glass-clear (22) honor tint and interaction.
    if (row.material == 21 || row.material == 22) {
        const struct columns_value *interactive = set->get(set->self, GENERATED_PROP_ID_GLASS_INTERACTIVE);
        if (interactive && interactive->kind == COLUMNS_VALUE_BOOL)
            row.interactive = 1 + (uint32_t)interactive->bool_;
        if (glass_tint.some) {
            row.tinted = 1;
            row.tint_light = glass_tint.value.at[0];
            row.tint_dark = glass_tint.value.at[1];
        }
    }
    if (row.material != 0 || row.group != 0)
        return (struct scene_material_option){true, row};
    return (struct scene_material_option){};
}
#endif
