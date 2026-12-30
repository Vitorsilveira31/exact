// engine/core-plan/src/support.rs
#include "check-profile.h"

#if EXACT_VERTICAL_INPUT
#define VERTICAL_INPUT true
#else
#define VERTICAL_INPUT HOST_TOOL
#endif
#if EXACT_POPOVER_SIDE
#define POPOVER_SIDE true
#else
#define POPOVER_SIDE HOST_TOOL
#endif
#if HOST_TOOL || EXACT_SOUNDS
#define SOUND_ROWS true
#else
#define SOUND_ROWS false
#endif

static struct support_lower_option support_row(size_t index) {
    if (index >= SUPPORT.count)
        return (struct support_lower_option){};
    return (struct support_lower_option){true, SUPPORT.at[index].second};
}

static struct support_lower_option lower_of(enum support_lower_kind kind) {
    return (struct support_lower_option){true, {.kind = kind}};
}

static struct support_lower_option paint_lower(uint16_t id) {
    return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_PAINT, .paint = id}};
}

// Every column the admission rules give a row here is a string.
static struct support_lower_option column_lower(uint16_t id) {
    return (struct support_lower_option){true,
                                         {.kind = SUPPORT_LOWER_COLUMN, .column = {id, COLUMNS_KIND_STR}}};
}

// The shared tables omit the optional scene_nodes and scene_readers rows
// from tables/admission.in. Name and ordinal lookups must agree on them.
#if EXACT_COMPILER || (EXACT_NATIVE && EXACT_SCENE_ADMISSION)
#define SCENE_METADATA 1
static struct support_lower_option head_lower(void) {
    return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_NODE, .node = LAYOUT_KIND_METADATA}};
}
#endif

static enum columns_kind carried_kind(uint8_t kind) {
    switch (kind) {
    case 0:
        return COLUMNS_KIND_STR;
    case 1:
        return COLUMNS_KIND_BOOL;
    case 2:
        return COLUMNS_KIND_INT;
    default:
        return COLUMNS_KIND_FLOAT;
    }
}

// support.rs:20-25
struct style_prop_id_option support_lower_style(struct support_lower self) {
    if (self.kind == SUPPORT_LOWER_STYLE)
        return (struct style_prop_id_option){true, self.style};
    return (struct style_prop_id_option){};
}

// support.rs:26-28
bool support_lower_column(struct support_lower self) {
    return self.kind == SUPPORT_LOWER_COLUMN;
}

// support.rs:29-40
struct properties_field_option support_lower_field(struct support_lower self, bool written) {
    switch (self.kind) {
    case SUPPORT_LOWER_STYLE:
        return (struct properties_field_option){
            true, {.kind = PROPERTIES_FIELD_STYLE, .style = {self.style, written}}};
    case SUPPORT_LOWER_PAINT:
        return (struct properties_field_option){
            true, {.kind = PROPERTIES_FIELD_HOST_STYLE, .host_style = self.paint}};
    case SUPPORT_LOWER_PLACEHOLDER_COLOUR:
        return (struct properties_field_option){
            true, {.kind = PROPERTIES_FIELD_HOST_STYLE, .host_style = GENERATED_STYLE_ID_PLACEHOLDER_COLOR}};
    case SUPPORT_LOWER_PROPERTY:
        return (struct properties_field_option){true, self.property};
    case SUPPORT_LOWER_COLUMN:
        return (struct properties_field_option){
            true, {.kind = PROPERTIES_FIELD_COLUMN, .column = {self.column.first, self.column.second}}};
    default:
        return (struct properties_field_option){};
    }
}

// support.rs:70-78
struct columns_kind_option support_carried(uint16_t prop) {
#if SCENE_METADATA
    if (prop == GENERATED_PROP_ID_HEAD_TITLE)
        return (struct columns_kind_option){true, COLUMNS_KIND_STR};
#endif
    uint32_t low = 0, high = SUPPORT_CARRIED.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        const struct u16_u8_pair *row = &SUPPORT_CARRIED.at[mid];
        if (row->first == prop)
            return (struct columns_kind_option){true, carried_kind(row->second)};
        if (row->first < prop)
            low = mid + 1;
        else
            high = mid;
    }
    return (struct columns_kind_option){};
}

// support.rs:113-119
bool support_sound(struct slice key) {
    struct slice name = {};
    return SOUND_ROWS
           && (slice_is(key, "table.sounds")
               || (slice_strip_prefix(key, TEXT("command."), &name) && slice_list_has(SOUND_COMMANDS, name)));
}

// support.rs:122-134
struct support_lower_option support_screen(enum admission_host host, struct slice key, uint32_t mask) {
    uint32_t bit;
    enum generated_prop_id prop;
    bool apple_or_canvas = host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_ANDROID_CANVAS
                           || host == ADMISSION_HOST_PORTABLE;
    if (apple_or_canvas && slice_is(key, "prop.orientationlock") && ORIENTATION_ROWS) {
        bit = ORIENTATIONLOCK;
        prop = GENERATED_PROP_ID_ORIENTATIONLOCK;
    } else if ((apple_or_canvas || host == ADMISSION_HOST_APP_KIT) && slice_is(key, "prop.wakelock")
               && WAKE_ROWS) {
        bit = WAKELOCK;
        prop = GENERATED_PROP_ID_WAKELOCK;
    } else {
        return (struct support_lower_option){};
    }
    if ((mask & bit) == 0)
        return (struct support_lower_option){};
    return column_lower(prop);
}

// support.rs:137-151
struct columns_kind_option support_held_kind(uint16_t prop) {
    struct columns_kind_option carried = support_carried(prop);
    if (carried.some)
        return carried;
    bool held = (FIELD_PAINT && prop == GENERATED_PROP_ID_DECORATIONS)
                || (INLINE_ATOMS && prop == GENERATED_PROP_ID_ATOM_FACES)
                || (SUPPORT_VIDEO_POLICY && prop == GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY)
                || (WAKE_ROWS && prop == GENERATED_PROP_ID_WAKELOCK)
                || (ORIENTATION_ROWS && prop == GENERATED_PROP_ID_ORIENTATIONLOCK)
#if !EXACT_CORE_PRODUCT || EXACT_MAC_TYPE_SELECT
                || prop == GENERATED_PROP_ID_TYPE_SELECT
#endif
                || (WRITING_SUGGESTIONS && prop == GENERATED_PROP_ID_WRITING_SUGGESTIONS)
                || (WHEEL_ROWS && prop == GENERATED_PROP_ID_NAVIGATION_HISTORY);
    return held ? (struct columns_kind_option){true, COLUMNS_KIND_STR} : (struct columns_kind_option){};
}

// support.rs:154-157
bool support_noted(struct bindings_row b) {
    return VERTICAL_INPUT && bindings_row_is_prop(b, GENERATED_PROP_ID_TEXT_AXIS);
}

// support.rs:160-163
struct slice_option support_named(struct properties_field field) {
    EACH (row, SUPPORT) {
        if (row->second.kind == SUPPORT_LOWER_PROPERTY
            && properties_field_equal(row->second.property, field)) {
            struct slice rest = {};
            if (slice_strip_prefix(row->first, TEXT("prop."), &rest))
                return (struct slice_option){true, rest};
            return (struct slice_option){};
        }
    }
    return (struct slice_option){};
}

// support.rs:167-261
struct support_lower_option support_lookup_for(struct slice key, bool uikit, enum admission_host host) {
    bool appkit = host == ADMISSION_HOST_APP_KIT;
    bool apple = uikit || appkit;
    bool canvas = host == ADMISSION_HOST_ANDROID_CANVAS;
    bool apple_canvas = apple || canvas;
    bool ui_kit = host == ADMISSION_HOST_UI_KIT;
#if !EXACT_CORE_PRODUCT || EXACT_MAC_TYPE_SELECT
    if (slice_is(key, "prop.typeSelect") && appkit)
        return column_lower(GENERATED_PROP_ID_TYPE_SELECT);
#endif
    if (slice_is(key, "prop.writingSuggestions") && WRITING_SUGGESTIONS && apple)
        return column_lower(GENERATED_PROP_ID_WRITING_SUGGESTIONS);
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
    if (slice_is(key, "prop.audiovisualBackgroundPlaybackPolicy") && SUPPORT_VIDEO_POLICY
        && (ui_kit || canvas))
        return column_lower(GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY);
    if (slice_is(key, "prop.navigationHistory") && appkit)
        return column_lower(GENERATED_PROP_ID_NAVIGATION_HISTORY);
#endif
    if (slice_is(key, "prop.decorations") && FIELD_PAINT && (canvas || ui_kit))
        return column_lower(GENERATED_PROP_ID_DECORATIONS);
#if !EXACT_CORE_PRODUCT || EXACT_INLINE_ATOMS
    if (slice_is(key, "prop.atomFaces") && INLINE_ATOMS && apple_canvas)
        return column_lower(GENERATED_PROP_ID_ATOM_FACES);
#endif
    if (slice_is(key, "prop.textAxis") && VERTICAL_INPUT && canvas)
        return lower_of(SUPPORT_LOWER_METADATA);
    if (slice_is(key, "style.cursor") && appkit)
        return paint_lower(GENERATED_STYLE_ID_CURSOR);
    if (slice_is(key, "style.font_smoothing") && appkit)
        return paint_lower(GENERATED_STYLE_ID_FONT_SMOOTHING);
    if (slice_is(key, "style.transition") && !apple)
        return lower_of(SUPPORT_LOWER_METADATA);
    // The system places UIKit menus, so an app without a panel links no side.
    if (slice_is(key, "style.position_area") && (!apple || !POPOVER_SIDE))
        return lower_of(SUPPORT_LOWER_METADATA);
#if !EXACT_CORE_PRODUCT || EXACT_GEOMETRY_OBSERVERS
    if (slice_is(key, "handlers.event.resize") && !(appkit || canvas || ui_kit))
        return (struct support_lower_option){};
    if (slice_is(key, "handlers.event.intersect") && !appkit && !ui_kit)
        return (struct support_lower_option){};
#endif
    if (slice_is(key, "handlers.event.toggle") && !appkit && !ui_kit && !(canvas && SWIPE_TOGGLES))
        return (struct support_lower_option){};
    if (slice_in(key, "command.showPopover", "command.hidePopover") && !apple)
        return (struct support_lower_option){};
    if (slice_in(key, "style.resize", "style.overscroll_behavior_y") && !appkit)
        return (struct support_lower_option){};
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_CLIPS || EXACT_VECTOR_GRADIENTS
    if (slice_is(key, "node.SvgDefs") && !ui_kit)
        return (struct support_lower_option){};
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_CLIPS
    if (slice_in(key, "node.SvgClipPath", "node.SvgMask", "style.clip_path", "style.svg_mask") && !ui_kit)
        return (struct support_lower_option){};
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_GRADIENTS
    if (slice_in(key, "node.SvgLinearGradient", "node.SvgRadialGradient", "node.SvgStop", "style.stop_color",
                 "style.stop_opacity")
        && !ui_kit)
        return (struct support_lower_option){};
#endif
    if (slice_is(key, "style.field_sizing") && !apple_canvas)
        return (struct support_lower_option){};
    if (slice_is(key, "style.scroll_behavior") && !uikit)
        return (struct support_lower_option){};
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE
    if (slice_in(key, "style.scroll_timeline_name", "style.scroll_timeline_axis") && !uikit)
        return (struct support_lower_option){};
    // The Android canvas follows a drag but no scroller.
    if (slice_in(key, "style.animation_timeline", "style.animation_range", "style.timeline_scope",
                 "style.drag_timeline")
        && !uikit && !canvas)
        return (struct support_lower_option){};
#endif
    if (slice_is(key, "style.scroll_snap_stop") && !uikit && !canvas)
        return (struct support_lower_option){};
    if (slice_is(key, "style.press_haptic") && !apple)
        return lower_of(SUPPORT_LOWER_METADATA);
    return support_lookup(key);
}

// support.rs:264-269
bool support_drawing_value(struct slice key) {
    return slice_in(key, "value.style.clip_path", "value.style.svg_mask", "value.style.transform");
}

// support.rs:273-280
bool support_moves_no_box(struct slice key) {
    if (slice_is(key, "value.style.outline_style") || support_drawing_value(key))
        return true;
    struct slice name = {};
    if (!slice_strip_prefix(key, TEXT("style."), &name))
        return false;
    struct generated_style_id_option id = generated_style_id_from_name(name);
    return id.some
           && (!generated_style_id_affects_layout(id.value)
               || slice_starts(generated_style_id_name(id.value), TEXT("font_")));
}

// support.rs:282-288
struct support_lower_option support_binding(enum binding_kind kind, uint16_t id) {
#if SCENE_METADATA
    if (kind == BINDING_KIND_PROP && id == GENERATED_PROP_ID_HEAD_TITLE)
        return column_lower(id);
#endif
    const struct u16_list *rows = kind == BINDING_KIND_PROP ? &PROP_RULES : &STYLE_RULES;
    if (id >= rows->count)
        return (struct support_lower_option){};
    return support_row(rows->at[id]);
}

// support.rs:292-301
struct slice_option support_style_name(uint16_t id) {
    if (id >= STYLE_RULES.count)
        return (struct slice_option){};
    size_t index = STYLE_RULES.at[id];
    if (index < SUPPORT.count) {
        struct slice rest = {};
        if (slice_strip_prefix(SUPPORT.at[index].first, TEXT("style."), &rest))
            return (struct slice_option){true, rest};
        return (struct slice_option){};
    }
    size_t start = index - SUPPORT.count;
    if (start > UNLINKED_STYLES.length)
        return (struct slice_option){};
    struct slice name = {}, after = {};
    if (!slice_split_once(slice_from(UNLINKED_STYLES, start), TEXT("\0"), &name, &after))
        return (struct slice_option){};
    return (struct slice_option){true, name};
}

// support.rs:306-310
struct support_lower_option support_node(uint8_t id) {
#if SCENE_METADATA
    if (id == GENERATED_NODE_TYPE_HEAD)
        return head_lower();
#endif
    if (id >= NODE_RULES.count)
        return (struct support_lower_option){};
    return support_row(NODE_RULES.at[id]);
}

// support.rs:314-332
struct support_lower_option support_lookup(struct slice key) {
#if SCENE_METADATA
    if (slice_is(key, "node.Head"))
        return head_lower();
    if (slice_is(key, "prop.headTitle"))
        return column_lower(GENERATED_PROP_ID_HEAD_TITLE);
#endif
    struct slice name = {};
    if (slice_strip_prefix(key, TEXT("stdlib."), &name)) {
        struct stdlib_option f = stdlib_from_name(name);
        if (f.some && f.value != STDLIB_RANGE_FRAME && f.value != STDLIB_SCROLL_METRICS
            && calls_supports(f.value))
            return lower_of(SUPPORT_LOWER_LITERAL);
        return (struct support_lower_option){};
    }
    struct slice kind_name = {};
    if (slice_is(key, "slots.init")
        || (slice_strip_prefix(key, TEXT("types.kind."), &kind_name) && type_kind_from_name(kind_name).some))
        return lower_of(SUPPORT_LOWER_METADATA);
    EACH (row, SUPPORT) {
        if (slice_equal(row->first, key))
            return (struct support_lower_option){true, row->second};
    }
    return (struct support_lower_option){};
}
