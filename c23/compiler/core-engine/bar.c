// engine/core-engine/src/bar.rs
#include "core-engine.h"

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// bar.rs:10-14
bool bar_search_control(struct set *columns) {
    const struct columns_value *value =
        columns ? columns->get(columns->self, GENERATED_PROP_ID_TOOLBAR_PLACEMENT) : nullptr;
    return value && value->kind == COLUMNS_VALUE_STR
           && scene_delta_text_equal_slice(&value->str, TEXT("search"));
}

// bar.rs:17-19
bool bar_scopes_on_entry(struct set *columns) {
    return columns && columns->get(columns->self, GENERATED_PROP_ID_SEARCH_SCOPE_ACTIVATION) != nullptr;
}
#endif

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
static uint32_t button_role_code(void *context, struct slice word) {
    (void)context;
    if (slice_is(word, "close"))
        return 1;
    if (slice_is(word, "cancel"))
        return 2;
    if (slice_is(word, "confirm"))
        return 3;
    return 0;
}

// bar.rs:22-35
// The value of `-exact-button-role` as the item's flags carry it (LLP 1172.023.000 R10).
uint32_t bar_button_role(struct set *columns) {
#if EXACT_CORE_PRODUCT && !EXACT_HEADER_DEFAULT
    return 0;
#endif
    const struct columns_value *value =
        columns ? columns->get(columns->self, GENERATED_PROP_ID_BUTTON_ROLE) : nullptr;
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return 0;
    return scene_delta_text_with_str_u32(&value->str, button_role_code, nullptr);
}
#endif

// The carried word of a key, when it is text that is not empty.
static bool carried_text_nonempty(struct set *carried, enum generated_prop_id key) {
    const struct columns_value *value = carried ? carried->get(carried->self, key) : nullptr;
    return value && value->kind == COLUMNS_VALUE_STR && scene_delta_text_len(&value->str) > 0;
}

// A string property read as owned text. Its only fault is a refused allocation, which the
// fault's Debug text names.
static bool read_owned(const struct properties_properties *props, enum string_property field,
                       struct slice_option *out, struct slice *error) {
    struct core_fault fault = {};
    if (properties_properties_owned(props, field, out, &fault))
        return true;
    *error = TEXT("AllocationRefused");
    return false;
}

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
// bar.rs:49-101
bool bar_read(const struct text_node *row, struct sites_site site, const struct plan *plan,
              struct bar_node *out, struct slice *error) {
    const struct properties_properties *props_read = &row->properties;
    struct slice_option role = {};
    if (!read_owned(props_read, STRING_PROPERTY_ROLE_TOKENS, &role, error))
        return false;
    struct slice_option semantic_tag = {};
    if (!read_owned(props_read, STRING_PROPERTY_SEMANTIC_TAG, &semantic_tag, error))
        return false;
    struct scene_delta_text_option href = properties_properties_string(props_read, STRING_PROPERTY_HREF);
    bool has_href = href.some && scene_delta_text_len(&href.value) > 0;
    struct slice_option bar = {};
    if (!read_owned(props_read, STRING_PROPERTY_NAVIGATION_BAR, &bar, error))
        return false;

    struct set *carried = properties_properties_carried(props_read);
    const struct columns_value *disabled_value =
        carried ? carried->get(carried->self, GENERATED_PROP_ID_DISABLED) : nullptr;
    bool disabled = disabled_value && disabled_value->kind == COLUMNS_VALUE_BOOL && disabled_value->bool_;
    bool has_popover = carried && carried->get(carried->self, GENERATED_PROP_ID_POPOVER) != nullptr;
    bool opens = carried_text_nonempty(carried, GENERATED_PROP_ID_POPOVERTARGET)
                 || carried_text_nonempty(carried, GENERATED_PROP_ID_COMMANDFOR);

    enum generated_node_type node_type = GENERATED_NODE_TYPE_VIEW;
    if (!site.hidden) {
        struct generated_node_type_option wire = generated_node_type_from_wire(site.node_type);
        if (!wire.some)
            UNREACHABLE("admitted node kind");
        node_type = wire.value;
    }
    bool search_control = bar_search_control(carried);

    struct slice_option control = sites_site_control(&site, plan);
    if (!control.some)
        control = (struct slice_option){true, TEXT("text")};
    struct u32_option heading = properties_properties_heading_level(props_read);
    struct i64_option heading_level =
        heading.some ? (struct i64_option){true, heading.value} : (struct i64_option){};
    bool display_none = row->layout.some && row->layout.value.display == VALUE_DISPLAY_NONE;
    bool authored_appearance_none = row->layout.some && (row->layout.value.appearance & 0x0b) == 10;

    struct bar_attrs attrs = {
        .node_type = {true, node_type},
        .role = role,
        .heading_level = heading_level,
        .control_type = control,
        .semantic_tag = semantic_tag,
        .has_href = has_href,
        .has_popover = has_popover,
        .navigation_bar = bar,
        .display_none = display_none,
        .authored_appearance_none = authored_appearance_none,
        .disabled = disabled,
        .press = site.press,
        .opens = opens || search_control,
    };
    *out = (struct bar_node){
        .facts = fact_from_attrs(attrs),
        .role = role,
        .bar = bar,
        .disabled = disabled,
        .node_type = node_type,
        .search_control = search_control,
        .scopes_on_entry = bar_scopes_on_entry(carried),
        .button_role = bar_button_role(carried),
    };
    return true;
}
#endif
