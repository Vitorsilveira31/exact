// engine/core-engine/src/carried.rs
#include "core-engine.h"

static bool carried_web_link(struct slice href);

// Whether the text equals the context's slice, ignoring the case of ASCII letters.
static bool carried_text_equal_ignore_case(void *context, struct slice text) {
    return slice_equal_ignore_case(text, *(const struct slice *)context);
}

// Whether the text equals the context's slice.
static bool carried_text_equal(void *context, struct slice text) {
    return slice_equal(text, *(const struct slice *)context);
}

static bool carried_markdown_links_read(void *context, struct slice dataset) {
    (void)context;
    return presentation_markdown_links(dataset);
}

// The number of a text that parses as a finite `f32` once trimmed.
static struct f32_option carried_finite_number(struct slice text) {
    float number = 0;
    if (slice_f32(slice_trim(text), &number) && isfinite(number))
        return (struct f32_option){true, number};
    return (struct f32_option){};
}

// The text of a column, empty when the column is absent. False when its text is not UTF-8.
static bool carried_column_string(struct set *set, enum generated_prop_id key, struct slice *out,
                                  struct core_fault *error) {
    const struct scene_delta_text *text = set ? carried_column_text(set, key) : nullptr;
    *out = (struct slice){};
    return !text || scene_delta_text_try_string(text, out, error);
}

#if EXACT_NATIVE
// The side table that holds paragraph links.
static const struct side *carried_paragraph_links_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_PARAGRAPH_LINKS)
            return side;
    }
    UNREACHABLE("no side table holds paragraph links");
}
#endif

// carried.rs:1001-1006
struct slice carried_markdown_text(struct slice text) {
    struct builder out = {};
    struct markdown_pieces_piece_list list = pieces(text);
    EACH (piece, list)
        put(&out, piece->text);
    return built(&out);
}

#if EXACT_NATIVE
// carried.rs:1009-1035
void carried_publish_markdown_links(struct scene_sides *sides, uint32_t node,
                                    const struct properties_properties *properties,
                                    struct markdown_pieces_piece_list pieces) {
    struct set *set = properties_properties_carried(properties);
    const struct scene_delta_text *dataset =
        set ? carried_column_text(set, GENERATED_PROP_ID_DATASET) : nullptr;
    if (!dataset || !scene_delta_text_with_str_bool(dataset, carried_markdown_links_read, nullptr))
        return;
    struct builder links = {};
    uint32_t start = 0;
    EACH (piece, pieces) {
        uint32_t length = utf16_length(piece->text);
        if (length > 0 && carried_web_link(piece->href))
            put_format(&links, "{}:{}:{}\n", start, length, piece->href);
        start += length;
    }
    struct slice text = built(&links);
    if (!text.length)
        return;
    struct paragraph_links row = paragraph_links_new(node);
    publication_insert(carried_paragraph_links_side(), sides, &row, text);
}

// carried.rs:1038-1049
static bool carried_web_link(struct slice href) {
    struct slice scheme = {};
    struct slice rest = {};
    if (!slice_split_once(href, TEXT("://"), &scheme, &rest))
        return false;
    uint32_t end = 0;
    while (end < rest.length && rest.at[end] != '/' && rest.at[end] != '?' && rest.at[end] != '#')
        end++;
    struct slice authority = slice_to(rest, end);
    if (!slice_equal_ignore_case(scheme, TEXT("https")) && !slice_equal_ignore_case(scheme, TEXT("http")))
        return false;
    if (!authority.length || slice_contains(authority, TEXT("@")))
        return false;
    for (uint32_t i = 0; i < href.length;) {
        uint32_t c = next_code_point(href, &i);
        if (c == '\\' || is_control(c) || is_whitespace(c))
            return false;
    }
    return true;
}
#endif

// carried.rs:1051-1056
bool carried_markdown_in(struct set *set) {
    const struct scene_delta_text *markup =
        set ? carried_column_text(set, GENERATED_PROP_ID_MARKUP) : nullptr;
    struct slice markdown = TEXT("markdown");
    return markup && scene_delta_text_with_str_bool(markup, carried_text_equal_ignore_case, &markdown);
}

// carried.rs:1059-1071
struct slice_option carried_target_prop(const struct properties_properties *properties) {
    struct slice_option target = carried_owned_text(properties, GENERATED_PROP_ID_TARGET);
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    struct set *set = properties_properties_carried(properties);
    if (set && !set->get(set->self, GENERATED_PROP_ID_TARGET)) {
        struct slice_option shortcut = carried_shortcut_prop(properties);
        if (shortcut.some && native_tables_appkit_settings_shortcut(shortcut.value))
            return (struct slice_option){true, TEXT("settings")};
    }
#endif
    return target;
}

// carried.rs:1073-1083
bool carried_control_is(const struct properties_properties *properties, struct slice_option fallback,
                        struct slice kind) {
    struct set *set = properties ? properties_properties_carried(properties) : nullptr;
    const struct scene_delta_text *type = set ? carried_column_text(set, GENERATED_PROP_ID_TYPE) : nullptr;
    if (type)
        return scene_delta_text_with_str_bool(type, carried_text_equal_ignore_case, &kind);
    return fallback.some && slice_equal_ignore_case(fallback.value, kind);
}

// carried.rs:1086-1094
struct slice_slice_pair_option carried_dialog_command_of(struct state_session *session, struct slot_id id) {
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option node = reader_projection_get(&reader, id);
    if (!node.some)
        return (struct slice_slice_pair_option){};
    struct slice_option command = carried_owned_text(&node.value.properties, GENERATED_PROP_ID_COMMAND);
    if (!command.some)
        return (struct slice_slice_pair_option){};
    struct slice_option target = carried_owned_text(&node.value.properties, GENERATED_PROP_ID_COMMANDFOR);
    if (!target.some)
        return (struct slice_slice_pair_option){};
    if (!command.value.length || !target.value.length)
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {command.value, target.value}};
}

// carried.rs:1097-1121
enum verdict carried_run_dialog_command_button(struct state_session *session, struct slice command,
                                               struct slice target_id) {
    struct reader_projection reader = state_session_reader(session);
    bool found = false;
    for (uint32_t i = 0; !found && i < reader_projection_len(&reader); i++) {
        struct text_node_option row = reader_projection_node_at(&reader, i);
        struct scene_delta_text_option id = {};
        if (row.some)
            id = properties_properties_string(&row.value.properties, STRING_PROPERTY_ID);
        found = id.some && scene_delta_text_with_str_bool(&id.value, carried_text_equal, &target_id);
    }
    if (!found)
        return VERDICT_COMMIT_REFUSED;
    if (slice_is(command, "show-modal"))
        state_session_open_modal(session, target_id);
    else if (slice_is(command, "close") || slice_is(command, "request-close"))
        state_session_close_modal(session, target_id);
    else
        return VERDICT_COMMIT_REFUSED;
    return VERDICT_ACCEPTED;
}

// carried.rs:1149-1167
bool carried_image_edges(const struct text_node *row, uint32_t *out, struct core_fault *error) {
    struct set *set = properties_properties_carried(&row->properties);
    const struct scene_delta_text *text =
        set ? carried_column_text(set, GENERATED_PROP_ID_SAFE_AREA_EXTEND) : nullptr;
    if (!text) {
        *out = 0;
        return true;
    }
    enum generated_direction direction =
        row->layout.some && row->layout.value.direction == VALUE_DIRECTION_RTL ? GENERATED_DIRECTION_RTL
                                                                               : GENERATED_DIRECTION_LTR;
    struct slice value = {};
    TRY(scene_delta_text_try_string(text, &value, error));
    struct u32_option edges = generated_direction_image_edges(direction, value);
    *out = edges.some ? edges.value : 0;
    return true;
}

// carried.rs:1180-1193
enum image_loading image_loading_read(struct set *set) {
    const struct scene_delta_text *text = set ? carried_column_text(set, GENERATED_PROP_ID_LOADING) : nullptr;
    if (!text)
        return IMAGE_LOADING_NORMAL;
    struct slice lazy = TEXT("lazy");
    if (scene_delta_text_with_str_bool(text, carried_text_equal_ignore_case, &lazy))
        return IMAGE_LOADING_LAZY;
    struct slice only_if_cached = TEXT("only-if-cached");
    if (scene_delta_text_with_str_bool(text, carried_text_equal_ignore_case, &only_if_cached))
        return IMAGE_LOADING_CACHE_ONLY;
    return IMAGE_LOADING_NORMAL;
}

// carried.rs:1196-1202
uint32_t image_loading_kind(enum image_loading self, uint32_t kind) {
    return kind == 0 && self == IMAGE_LOADING_CACHE_ONLY ? 3 : kind;
}

// carried.rs:1206-1221
bool carried_progress_valued_state(const struct properties_properties *props, struct u32_option *out,
                                   struct core_fault *error) {
    struct slice_option value = {};
    TRY(properties_properties_owned(props, STRING_PROPERTY_VALUE, &value, error));
    if (!value.some) {
        *out = (struct u32_option){};
        return true;
    }
    struct f32_option number = carried_finite_number(value.value);
    float scale = 1.0f;
    struct slice_option max_text = carried_owned_text(props, GENERATED_PROP_ID_MAX);
    struct f32_option max = max_text.some ? carried_finite_number(max_text.value) : (struct f32_option){};
    if (max.some && max.value > 0.0f)
        scale = max.value;
    float clamped = number.some ? number.value : 0.0f;
    if (clamped < 0.0f)
        clamped = 0.0f;
    if (clamped > scale)
        clamped = scale;
    float fraction = clamped / scale;
    *out = (struct u32_option){true, (uint32_t)((double)(fraction * 1e6f) + 0.5)};
    return true;
}

// carried.rs:1233-1249
#if (EXACT_NATIVE && !EXACT_ADVISORY) || (EXACT_ADVISORY && EXACT_HOST_APPKIT)
bool carried_advisory([[maybe_unused]] enum scene_kind kind, [[maybe_unused]] uint32_t role, struct set *set,
                      struct slice_option *out, struct core_fault *error) {
    struct slice title = {};
    TRY(carried_column_string(set, GENERATED_PROP_ID_TITLE, &title, error));
#if EXACT_ADVISORY
    struct slice hint = {};
    TRY(carried_column_string(set, GENERATED_PROP_ID_ACCESSIBILITY_HINT, &hint, error));
    if (hint.length) {
        struct builder joined = {};
        put(&joined, title);
        put_byte(&joined, '\0');
        put(&joined, hint);
        *out = (struct slice_option){true, built(&joined)};
        return true;
    }
#endif
    *out = title.length ? (struct slice_option){true, title} : (struct slice_option){};
    return true;
}
#endif

// carried.rs:1253-1270
#if EXACT_ADVISORY && !EXACT_HOST_APPKIT
bool carried_advisory(enum scene_kind kind, uint32_t role, struct set *set, struct slice_option *out,
                      struct core_fault *error) {
    const struct scene_delta_text *text =
        set ? carried_column_text(set, GENERATED_PROP_ID_ACCESSIBILITY_HINT) : nullptr;
    if (!text) {
        *out = (struct slice_option){};
        return true;
    }
    switch (kind) {
    case SCENE_KIND_BUTTON:
    case SCENE_KIND_PRESSABLE:
    case SCENE_KIND_FIELD:
    case SCENE_KIND_SWITCH:
        break;
    case SCENE_KIND_NATIVE_VIEW:
        *out = (struct slice_option){};
        return true;
    default:
        if (role != SCENE_ROLE_LINK && role != SCENE_ROLE_IMAGE) {
            *out = (struct slice_option){};
            return true;
        }
    }
    struct slice hint = {};
    TRY(scene_delta_text_try_string(text, &hint, error));
    *out = hint.length ? (struct slice_option){true, hint} : (struct slice_option){};
    return true;
}
#endif

// carried.rs:1273-1275
// The Rust function is compiled out where AppKit is the host, and nothing calls it there.
#if !EXACT_MACOS
bool carried_places_touch(struct set *set) {
    return carried_column_text(set, GENERATED_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT) != nullptr;
}
#endif

#if EXACT_ACCESS_OPTIONS
// carried.rs:1282-1312
bool carried_access_options(struct slice_option advice, struct set *set, struct slice_option *out,
                            struct core_fault *error) {
    struct slice labels = {};
    struct slice point_text = {};
    TRY(carried_column_string(set, GENERATED_PROP_ID_ACCESSIBILITY_INPUT_LABELS, &labels, error));
    TRY(carried_column_string(set, GENERATED_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT, &point_text, error));
    struct f32_f32_pair_x2_option point = activation_point_parse(point_text);
    bool valued = set && carried_column_text(set, GENERATED_PROP_ID_ACCESSIBILITY_VALUE) != nullptr;
    if (!labels.length && !point.some && !valued) {
        *out = advice;
        return true;
    }
    struct builder row = {};
    put(&row, advice.some ? advice.value : (struct slice){});
    put_byte(&row, '\x01');
    put(&row, labels);
    if (point.some) {
        put_byte(&row, '\x01');
        put_format(&row, "{} {} {} {}", point.value.at[0].first, point.value.at[0].second,
                   point.value.at[1].first, point.value.at[1].second);
    } else if (valued) {
        put_byte(&row, '\x01');
    }
    if (valued) {
        struct slice value = {};
        put_byte(&row, '\x01');
        TRY(carried_column_string(set, GENERATED_PROP_ID_ACCESSIBILITY_VALUE, &value, error));
        put(&row, value);
    }
    *out = (struct slice_option){true, built(&row)};
    return true;
}
#endif

// carried.rs:1314-1374
bool carried_display_fields(const struct text_node *row, enum scene_kind kind, struct display_fields *out,
                            struct core_fault *error) {
#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)
    bool input = kind == SCENE_KIND_FIELD || kind == SCENE_KIND_SELECT
                 || (COLOR_WELLS && kind == SCENE_KIND_COLOR) || kind == SCENE_KIND_DATE
                 || kind == SCENE_KIND_TIME || kind == SCENE_KIND_DATE_TIME_LOCAL;
#else
    bool input =
        kind == SCENE_KIND_FIELD || kind == SCENE_KIND_SELECT || (COLOR_WELLS && kind == SCENE_KIND_COLOR);
#endif
    struct display_fields fields = {};
    TRY(text_node_display_fields(row, kind == SCENE_KIND_TEXT, input, &fields, error));
    // An empty bound value can match an option. Only an unbound select defaults
    // to its first enabled option.
#if !EXACT_CORE_PRODUCT || EXACT_SELECT_CONTROL
    if (kind == SCENE_KIND_SELECT && !fields.text.some)
        TRY(properties_properties_owned(&row->properties, STRING_PROPERTY_VALUE, &fields.text, error));
#endif
    // The heading row carries the weight of a system face. Hosts resolve any other family
    // from the text style row.
#if EXACT_TYPOGRAPHY
    if (fields.heading.some && fields.typography.some && row->layout.some) {
        struct properties_typography *text = &fields.typography.value;
        if (text->face.family >= 3)
            text->weight = text_presentation_scene_weight(row->layout.value.text, false);
    }
#endif
#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_FILE_INPUT)
    if (kind == SCENE_KIND_FILE) {
        struct set *set = properties_properties_carried(&row->properties);
        const struct scene_delta_text *accept =
            set ? carried_column_text(set, GENERATED_PROP_ID_ACCEPT) : nullptr;
        if (accept) {
            struct slice text = {};
            TRY(scene_delta_text_try_string(accept, &text, error));
            fields.text = (struct slice_option){true, text};
        }
#if EXACT_HOST_APPKIT
        // AppKit keeps a folder under the input's `id`, which follows the accept list after a NUL.
        struct slice_option id = {};
        TRY(properties_properties_owned(&row->properties, STRING_PROPERTY_ID, &id, error));
        if (id.some && id.value.length) {
            struct builder joined = {};
            put(&joined, fields.text.some ? fields.text.value : (struct slice){});
            put_byte(&joined, '\0');
            put(&joined, id.value);
            fields.text = (struct slice_option){true, built(&joined)};
        }
#endif
    }
#endif
    // The label row of an option carries its value. An accessible name follows it after a NUL.
    // A product without selects has no option to find under a name.
    struct scene_delta_text_option tag =
        properties_properties_string(&row->properties, STRING_PROPERTY_SEMANTIC_TAG);
    struct slice option = TEXT("option");
#if !EXACT_CORE_PRODUCT || EXACT_SELECT_CONTROL
    if (kind == SCENE_KIND_TEXT && tag.some
        && scene_delta_text_with_str_bool(&tag.value, carried_text_equal, &option)) {
#else
    if (kind == SCENE_KIND_TEXT && !fields.label.some && tag.some
        && scene_delta_text_with_str_bool(&tag.value, carried_text_equal, &option)) {
#endif
        struct slice_option name = fields.label;
        fields.label = (struct slice_option){};
        if (name.some && !slice_trim(name.value).length)
            name = (struct slice_option){};
        TRY(properties_properties_owned(&row->properties, STRING_PROPERTY_VALUE, &fields.label, error));
        if (name.some) {
            struct slice_option value = fields.label;
            fields.label = (struct slice_option){};
            if (!value.some)
                value = fields.text;
            struct builder joined = {};
            put(&joined, value.some ? value.value : (struct slice){});
            put_byte(&joined, '\0');
            put(&joined, name.value);
            fields.label = (struct slice_option){true, built(&joined)};
        }
    }
    *out = fields;
    return true;
}
