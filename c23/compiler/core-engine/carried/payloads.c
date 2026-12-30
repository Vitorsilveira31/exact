// engine/core-engine/src/carried/payloads.rs
#include "../core-engine.h"

#define ARRANGEMENTS true

// The text `tag`, a NUL byte, then `rest`: the wire form of a payload.
static struct slice payloads_tagged(struct slice tag, struct slice rest) {
    struct builder b = {};
    put(&b, tag);
    put_byte(&b, '\0');
    put(&b, rest);
    return built(&b);
}

static struct slice_option payloads_panes(struct slice dataset) {
    if (!presentation_uses_native_panes(dataset))
        return (struct slice_option){};
    return (struct slice_option){true, payloads_tagged(TEXT("arranged-panes"), dataset)};
}

// Whether a scene row is an arranged-panes container: the pane list of two scroll children.
static bool payloads_arranged(const struct snapshot_snapshot *scene, uint32_t node) {
    struct u32_option parent = snapshot_snapshot_parent(scene, node);
    if (!parent.some)
        return false;
    uint32_t id = parent.value;
    const struct native_view_data_slice_pair *view =
        u64_native_view_data_slice_pair_map_get(native_view_data_of(&scene->sides), id);
    if (!view || !slice_starts(view->second, TEXT("arranged-panes\0")))
        return false;
    const struct scene_item *item = snapshot_snapshot_item(scene, id);
    if (!item || item->children.count != 2)
        return false;
    for (uint32_t i = 0; i < item->children.count; i++) {
        const struct scene_item *child = snapshot_snapshot_item(scene, item->children.at[i]);
        if (!child || child->node.kind != SCENE_KIND_SCROLL)
            return false;
    }
    return true;
}

#if EXACT_NATIVE
// payloads.rs:8-31
bool payloads_controller_child(const struct snapshot_snapshot *scene, uint32_t node) {
    if (node == 0)
        return false;
    if (ARRANGEMENTS && payloads_arranged(scene, node))
        return true;
    struct u64_chrome_item_slice_pair_map chrome = chrome_item_of(&scene->sides);
    EACH (entry, chrome) {
        if (entry->value.first.results == node)
            return true;
    }
    return false;
}

// payloads.rs:35-68
struct slice_option payloads_native_view_payload(enum scene_kind kind,
                                                 const struct properties_properties *properties) {
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return (struct slice_option){};
    if (kind != SCENE_KIND_NATIVE_VIEW) {
        if (!ARRANGEMENTS || kind != SCENE_KIND_BOX)
            return (struct slice_option){};
        const struct scene_delta_text *hatch = carried_column_text(set, GENERATED_PROP_ID_HATCH);
        if (!hatch)
            return (struct slice_option){};
        const struct scene_delta_text *data = carried_column_text(set, GENERATED_PROP_ID_DATASET);
        if (slice_is(hatch->value, "navigation-bar")) {
            if (!data)
                return (struct slice_option){};
            return (struct slice_option){true, payloads_tagged(TEXT("navigation-bar"), data->value)};
        }
        if (!slice_is(hatch->value, "arranged-panes"))
            return (struct slice_option){};
        return payloads_panes(data ? data->value : TEXT("{}"));
    }
    const struct scene_delta_text *module =
        carried_column_text(set, GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME);
    if (!module || !module->value.length)
        return (struct slice_option){};
    const struct scene_delta_text *props = carried_column_text(set, GENERATED_PROP_ID_NATIVE_VIEW_PROPS);
    return (struct slice_option){true, payloads_tagged(module->value, props ? props->value : TEXT("{}"))};
}
#endif

#if EXACT_NATIVE && EXACT_HATCHES
// payloads.rs:73-101
struct slice_option payloads_hatch_payload(enum scene_kind kind,
                                           const struct properties_properties *properties,
                                           const struct plan *plan, bool uikit) {
    if (!uikit || kind == SCENE_KIND_NATIVE_VIEW)
        return (struct slice_option){};
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return (struct slice_option){};
    const struct scene_delta_text *hatch = carried_column_text(set, GENERATED_PROP_ID_HATCH);
    if (!hatch || slice_is(hatch->value, "arranged-panes"))
        return (struct slice_option){};
    uint16_t ios = plan_hatch_platform_bit(TEXT("ios"));
    bool declared = false;
    if (hatch->value.length) {
        EACH (h, plan->hatches) {
            if (slice_equal(plan_str(plan, h->word), hatch->value) && (h->platforms & ios) != 0) {
                declared = true;
                break;
            }
        }
    }
    if (!declared)
        return (struct slice_option){};
    const struct scene_delta_text *props = carried_column_text(set, GENERATED_PROP_ID_DATASET);
    return (struct slice_option){true, payloads_tagged(hatch->value, props ? props->value : TEXT("{}"))};
}
#endif

static struct plan_value payloads_bool(bool value) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value};
}

// payloads.rs:130-146
struct plan_value payloads_keyboard_record(struct slice key, struct bool_x4 arg1,
                                           struct slice_bool_bool_triple arg2) {
    return plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(key), payloads_bool(arg1.at[0]),
                                     payloads_bool(arg1.at[1]), payloads_bool(arg1.at[2]),
                                     payloads_bool(arg1.at[3]), plan_value_str(arg2.first),
                                     payloads_bool(arg2.second), payloads_bool(arg2.third)));
}

// payloads.rs:106-127
struct slice_plan_value_pair payloads_keyboard_event(struct slice chord,
                                                     struct slice_bool_bool_triple_option native) {
    bool shift = false, ctrl = false, alt = false, meta = false;
    struct slice rest = chord, name, key;
    while (slice_split_once(rest, TEXT("+"), &name, &key) && key.length) {
        if (slice_is(name, "Shift"))
            shift = true;
        else if (slice_is(name, "Control"))
            ctrl = true;
        else if (slice_is(name, "Alt"))
            alt = true;
        else if (slice_is(name, "Meta"))
            meta = true;
        else
            break;
        rest = key;
    }
    if (!native.some && slice_is(rest, "Space"))
        rest = TEXT(" ");
    struct slice_bool_bool_triple none = {};
    struct plan_value record = payloads_keyboard_record(rest, (struct bool_x4){{shift, ctrl, alt, meta}},
                                                        native.some ? native.value : none);
    return (struct slice_plan_value_pair){rest, record};
}

#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
// The keyboard record of a release, which a host marks with a last line `up`.
// payloads.rs:150-152
struct slice_option payloads_released_key(struct slice payload) {
    struct slice rest;
    if (!slice_strip_suffix(payload, TEXT("\nup"), &rest))
        return (struct slice_option){};
    return (struct slice_option){true, rest};
}
#endif

// The next line of a payload split at its line feeds.
static struct slice_option payloads_line(struct slice_list lines, uint32_t *next) {
    if (*next >= lines.count)
        return (struct slice_option){};
    return (struct slice_option){true, lines.at[(*next)++]};
}

// `true` or `false` as a line of a keyboard record; none for another line or no line.
static struct bool_option payloads_flag(struct slice_option line) {
    if (!line.some)
        return (struct bool_option){};
    if (slice_is(line.value, "true"))
        return (struct bool_option){true, true};
    if (slice_is(line.value, "false"))
        return (struct bool_option){true, false};
    return (struct bool_option){};
}

#if EXACT_NATIVE
// payloads.rs:156-180
struct slice_plan_value_pair_option payloads_parse_keyboard_event(struct slice payload) {
    struct slice_list lines = slice_split(payload, TEXT("\n"));
    uint32_t next = 0;
    struct slice_option first = payloads_line(lines, &next);
    if (!first.some || !first.value.length)
        return (struct slice_plan_value_pair_option){};
    struct slice chord = first.value, code = {};
    bool repeat = false, is_composing = false;
    struct slice_option line = payloads_line(lines, &next);
    if (line.some) {
        for (uint32_t i = 0; i < line.value.length; i++) {
            if (!is_ascii_alphanumeric((uint8_t)line.value.at[i]))
                return (struct slice_plan_value_pair_option){};
        }
        code = line.value;
        struct bool_option flag = payloads_flag(payloads_line(lines, &next));
        if (!flag.some)
            return (struct slice_plan_value_pair_option){};
        repeat = flag.value;
        struct slice_option composing = payloads_line(lines, &next);
        if (composing.some) {
            flag = payloads_flag(composing);
            if (!flag.some)
                return (struct slice_plan_value_pair_option){};
            is_composing = flag.value;
        }
        if (payloads_line(lines, &next).some)
            return (struct slice_plan_value_pair_option){};
    }
    struct slice_bool_bool_triple_option native = {true, {code, repeat, is_composing}};
    return (struct slice_plan_value_pair_option){true, payloads_keyboard_event(chord, native)};
}
#endif
