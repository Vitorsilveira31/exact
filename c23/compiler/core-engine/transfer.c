// engine/core-engine/src/transfer.rs
#include "core-engine.h"

#if EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG
// The drop that `transfer_payload` checks against the policy of its element.
struct transfer_accept {
    bool external;
    struct slice kind;
    struct slice data;
};

static struct slice transfer_accept_encode(void *context) {
    return url_encode_uri_component(((const struct transfer_accept *)context)->data);
}

static bool transfer_accept_policy(void *context, struct slice accepted, struct slice rejected) {
    const struct transfer_accept *accept = context;
    if (accept->external)
        return slice_is(accepted, "x-exact/file");
    return transfer_accepts(accepted, rejected, accept->kind, transfer_accept_encode, context);
}

static struct plan_value transfer_value_number(double n) {
    return (struct plan_value){PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value transfer_value_bool(bool b) {
    return (struct plan_value){PLAN_VALUE_BOOL, .bool_ = b};
}

// The pixel value of a column: a float is its bits, an integer converts directly.
static struct f32_option transfer_pixels(struct set *columns, enum generated_prop_id key) {
    const struct columns_value *value = columns->get(columns->self, key);
    if (value && value->kind == COLUMNS_VALUE_FLOAT)
        return (struct f32_option){true, (float)bits_double(value->float_)};
    if (value && value->kind == COLUMNS_VALUE_INT)
        return (struct f32_option){true, (float)value->int_};
    return (struct f32_option){};
}
#endif

#if EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_DEVELOPMENT
// The length of the text after appending the column `prop`, if it is text.
static uint32_t transfer_offer_append(struct builder *b, struct set *columns, enum generated_prop_id prop) {
    const struct columns_value *value = columns->get(columns->self, prop);
    if (value && value->kind == COLUMNS_VALUE_STR)
        put(b, value->str.value);
    return built(b).length;
}
#endif

#if (EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_DEVELOPMENT)                                      \
    && (EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG)
// transfer.rs:21-28
struct slice drop_effect_name(enum drop_effect self) {
    switch (self) {
    case DROP_EFFECT_NONE:
        return TEXT("none");
    case DROP_EFFECT_COPY:
        return TEXT("copy");
#if CORE_ENGINE_TYPED_DRAG
    case DROP_EFFECT_MOVE:
        return TEXT("move");
#endif
    }
    UNREACHABLE("drop effect");
}

// transfer.rs:46-55
struct scene_delta_text_ref_scene_delta_text_ref_pair_option transfer_policy(struct set *columns) {
    const struct columns_value *accept = columns->get(columns->self, GENERATED_PROP_ID_DROP_ACCEPT);
    if (!accept || accept->kind != COLUMNS_VALUE_STR)
        return (struct scene_delta_text_ref_scene_delta_text_ref_pair_option){};
    const struct columns_value *reject = columns->get(columns->self, GENERATED_PROP_ID_DROP_REJECT);
    if (!reject)
        return (struct scene_delta_text_ref_scene_delta_text_ref_pair_option){true, {&accept->str, nullptr}};
    if (reject->kind == COLUMNS_VALUE_STR)
        return (struct scene_delta_text_ref_scene_delta_text_ref_pair_option){true,
                                                                              {&accept->str, &reject->str}};
    return (struct scene_delta_text_ref_scene_delta_text_ref_pair_option){};
}

// transfer.rs:58-67
struct slice_slice_pair_option transfer_drop_policy(const struct properties_properties *props) {
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return (struct slice_slice_pair_option){};
    struct scene_delta_text_ref_scene_delta_text_ref_pair_option policy = transfer_policy(columns);
    if (!policy.some)
        return (struct slice_slice_pair_option){};
    struct core_fault error = {};
    struct slice rejected = {};
    if (policy.value.second && !scene_delta_text_try_string(policy.value.second, &rejected, &error))
        return (struct slice_slice_pair_option){};
    struct slice kind = {};
    if (!scene_delta_text_try_string(policy.value.first, &kind, &error))
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {kind, rejected}};
}

// transfer.rs:70-80
struct bool_option transfer_with_drop_policy(const struct properties_properties *props,
                                             bool (*read)(void *context, struct slice, struct slice),
                                             void *context) {
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return (struct bool_option){};
    struct scene_delta_text_ref_scene_delta_text_ref_pair_option policy = transfer_policy(columns);
    if (!policy.some)
        return (struct bool_option){};
    const struct scene_delta_text *ids = policy.value.second;
    return (struct bool_option){true, read(context, policy.value.first->value, ids ? ids->value : TEXT(""))};
}
#endif

#if EXACT_NATIVE
// transfer.rs:85-96
struct plan_value_option transfer_local_drop(const struct properties_properties *props, struct slice wire,
                                             enum event_kind event) {
    // `splitn(6, '\n')`: four coordinates, then the data, which may hold line ends.
    struct slice fields[6];
    uint32_t count = 0;
    struct slice rest = wire;
    while (count < 5 && slice_split_once(rest, TEXT("\n"), &fields[count], &rest))
        count++;
    fields[count] = rest;
    count++;
    if (count < 6)
        return (struct plan_value_option){};
    struct f64_x4 point = {};
    for (uint32_t i = 0; i < 4; i++) {
        if (!slice_f64(fields[i + 1], &point.at[i]) || !isfinite(point.at[i]))
            return (struct plan_value_option){};
    }
    return transfer_payload(props, fields[0], fields[5], point, event, DROP_EFFECT_COPY);
}
#endif

#if (EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_DEVELOPMENT)                                      \
    && (EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG)
// transfer.rs:99-112
bool transfer_accepts(struct slice accepted, struct slice rejected, struct slice kind,
                      struct slice (*encode)(void *context), void *context) {
    if (!slice_equal(kind, accepted) || !rejected.length)
        return slice_equal(kind, accepted);
    struct slice id = encode(context);
    // `split_terminator`: the empty piece after a final line end is no item.
    struct slice_list items = slice_split(rejected, TEXT("\n"));
    uint32_t count = items.count;
    if (count && !items.at[count - 1].length)
        count--;
    for (uint32_t i = 0; i < count; i++) {
        if (slice_equal(items.at[i], id))
            return false;
    }
    return true;
}

// transfer.rs:115-165
struct plan_value_option transfer_payload(const struct properties_properties *props, struct slice kind,
                                          struct slice data, struct f64_x4 point, enum event_kind event,
                                          enum drop_effect effect) {
    bool external = EXACT_NATIVE && EXACT_MAC_FILE_DROPS && slice_is(kind, "Files");
    bool finite =
        isfinite(point.at[0]) && isfinite(point.at[1]) && isfinite(point.at[2]) && isfinite(point.at[3]);
    if ((!external && (!slice_starts(kind, TEXT("x-exact/")) || kind.length == 8)) || !finite)
        return (struct plan_value_option){};
    // As in the DOM, a leave has no operation.
    if (event == EVENT_KIND_DRAGLEAVE)
        effect = DROP_EFFECT_NONE;
    // A leave closes a preview even if the item just became ineligible.
    if (event != EVENT_KIND_DRAGLEAVE) {
        struct transfer_accept accept = {external, kind, data};
        struct bool_option allowed = transfer_with_drop_policy(props, transfer_accept_policy, &accept);
        if (!(allowed.some ? allowed.value : event != EVENT_KIND_DROP))
            return (struct plan_value_option){};
    }
    struct plan_value files = plan_value_list((struct plan_value_list){});
#if EXACT_NATIVE && EXACT_MAC_FILE_DROPS
    if (external && event == EVENT_KIND_DROP) {
        struct plan_value_option picked = controls_picked_files(data, true);
        if (!picked.some)
            return (struct plan_value_option){};
        files = picked.value;
    }
#endif
    struct plan_value_list items = {};
    if (!external && event == EVENT_KIND_DROP) {
        struct plan_value_list fields = LIST_OF(struct plan_value_list, transfer_value_number(0),
                                                plan_value_str(kind), plan_value_str(data));
        PUSH(&items, plan_value_record(fields));
    }
    return (struct plan_value_option){true, transfer_record(kind, point, files, items, effect)};
}

// transfer.rs:169-197
struct plan_value transfer_record(struct slice kind, struct f64_x4 point, struct plan_value files,
                                  struct plan_value_list items, enum drop_effect effect) {
    struct plan_value_list types = {};
    if (kind.length)
        PUSH(&types, plan_value_str(kind));
    return plan_value_record(LIST_OF(
        struct plan_value_list, transfer_value_number(point.at[2]), transfer_value_number(point.at[3]), files,
        transfer_value_bool(false), transfer_value_bool(false), transfer_value_bool(false),
        transfer_value_bool(false), transfer_value_number(point.at[0]), transfer_value_number(point.at[1]),
        plan_value_list(types), plan_value_list(items), plan_value_str(drop_effect_name(effect))));
}

// transfer.rs:207-224
struct lift_style_option transfer_lift(const struct properties_properties *props) {
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return (struct lift_style_option){};
    struct f32_option inset = transfer_pixels(columns, GENERATED_PROP_ID_LIFT_INSET);
    struct f32_option radius = transfer_pixels(columns, GENERATED_PROP_ID_LIFT_RADIUS);
    struct f32_f32_pair_option shape = {};
    if (inset.some && radius.some && isfinite(inset.value) && isfinite(radius.value) && radius.value >= 0.0f)
        shape = (struct f32_f32_pair_option){true, {inset.value, radius.value}};
    enum lift_background background = LIFT_BACKGROUND_AUTO;
    const struct columns_value *text = columns->get(columns->self, GENERATED_PROP_ID_LIFT_BACKGROUND);
    if (text && text->kind == COLUMNS_VALUE_STR) {
        struct lift_background_option parsed = lift_background_parse(text->str.value);
        if (parsed.some)
            background = parsed.value;
    }
    return (struct lift_style_option){true, {shape, background}};
}
#endif

#if EXACT_NATIVE || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_DEVELOPMENT
// transfer.rs:238-284
bool transfer_offer(const struct properties_properties *props, struct offer_option *out,
                    struct slice *error) {
    // A payload longer than `u32::MAX` bytes cannot be built here, so the refusal is left out.
    (void)error;
    *out = (struct offer_option){};
    struct bool_option draggable = properties_properties_flag(props, GENERATED_PROP_ID_DRAGGABLE);
    if (!draggable.some || !draggable.value)
        return true;
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return true;
    struct builder b = {};
    uint32_t plain_end = transfer_offer_append(&b, columns, GENERATED_PROP_ID_TRANSFER_TEXT);
    uint32_t html_end = transfer_offer_append(&b, columns, GENERATED_PROP_ID_TRANSFER_HTML);
    uint32_t type_end = transfer_offer_append(&b, columns, GENERATED_PROP_ID_TRANSFER_TYPE);
    uint32_t data_end = transfer_offer_append(&b, columns, GENERATED_PROP_ID_TRANSFER_DATA);
    bool files = columns->get(columns->self, GENERATED_PROP_ID_TRANSFER_FILES) != nullptr;
    // An empty picture list still constrains which images HTML may use.
    bool pictures = columns->get(columns->self, GENERATED_PROP_ID_TRANSFER_PICTURES) != nullptr;
    uint32_t assets_end = transfer_offer_append(
        &b, columns, files ? GENERATED_PROP_ID_TRANSFER_FILES : GENERATED_PROP_ID_TRANSFER_PICTURES);
    if (files) {
        transfer_offer_append(&b, columns, GENERATED_PROP_ID_TRANSFER_NAMES);
        struct slice text = built(&b);
        struct slice assets = slice_range(text, data_end, assets_end);
        struct slice names = slice_from(text, assets_end);
        if (!assets.length || slice_lines(assets).count != slice_lines(names).count)
            return true;
    }
    // Without a text field a typed item is private. An empty text offers nothing.
    bool is_private =
        type_end > html_end && columns->get(columns->self, GENERATED_PROP_ID_TRANSFER_TEXT) == nullptr;
    if (html_end > 0 || files || is_private) {
        struct slice payload = built(&b);
        *out = (struct offer_option){
            true, {payload, plain_end, html_end, type_end, data_end, assets_end, pictures, files}};
    }
    return true;
}
#endif
