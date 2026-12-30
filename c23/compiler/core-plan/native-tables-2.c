// engine/core-plan/src/native_tables.rs
#include "core-plan.h"

enum : uint8_t { NATIVE_TABLES_EFFECT = 8 };
enum : uint8_t { SNAP = 64 };

static bool native_tables_supports_sheets(enum admission_host host);
static bool native_tables_adaptive_panel(const struct plan *plan, const struct nodes_row *node);

// A binding value that is a text, and that the check accepts.
struct sheet_value_check {
    bool (*valid)(struct slice text);
};

static bool sheet_value_valid(void *context, struct plan_value value) {
    const struct sheet_value_check *check = context;
    struct slice_option text = plan_value_as_str(&value);
    return text.some && check->valid(text.value);
}

static bool detent_text_valid(struct slice text) {
    struct detents_error error = {};
    return detents_validate(text, &error);
}

static bool grabber_text_valid(struct slice text) {
    return native_tables_grabber(text).some;
}

static bool not_alertdialog_value(void *context, struct plan_value value) {
    (void)context;
    struct slice_option text = plan_value_as_str(&value);
    return text.some && !native_tables_is_alertdialog_role(text.value);
}

#if !EXACT_CORE_PRODUCT
static bool not_alertdialog_text(void *context, struct slice text) {
    (void)context;
    return !native_tables_is_alertdialog_role(text);
}
#endif

static bool uikit_panel_role_text(void *context, struct slice text) {
    (void)context;
    return native_tables_uikit_panel_role(text);
}

static bool has_prop(struct bindings_row_list bindings, enum generated_prop_id id) {
    EACH (b, bindings)
        if (bindings_row_is_prop(*b, id))
            return true;
    return false;
}

#if !EXACT_CORE_PRODUCT
// Bindings that are not the accessibility role, or whose role is a word outside the alert dialog roles.
static bool ordinary_binding(const struct plan *plan, struct bindings_row b) {
    return !bindings_row_is_prop(b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
           || code_word_domain(true, plan, b, not_alertdialog_text, nullptr);
}

static bool all_ordinary(const struct plan *plan, struct bindings_row_list bindings) {
    EACH (b, bindings)
        if (!ordinary_binding(plan, *b))
            return false;
    return true;
}
#endif

static bool uikit_panel_bindings(const struct plan *plan, struct bindings_row_list bindings) {
    EACH (b, bindings)
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ROLE)
            && !code_word_domain(true, plan, *b, uikit_panel_role_text, nullptr))
            return false;
    return true;
}

// Saturating `as i32` of a double: NaN is 0.
static int32_t saturating_i32(double n) {
    if (n != n)
        return 0;
    if (n >= 2147483647.0)
        return INT32_MAX;
    if (n <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)n;
}

// native_tables.rs:756-801
bool native_tables_portable_metadata(const struct native_tables *self, struct slice key) {
    if (self->record_commands) {
        struct slice command;
        if (slice_in(key, "table.sounds", "command.sendMIDI")
            || (slice_strip_prefix(key, TEXT("command."), &command)
                && slice_list_has(SOUND_COMMANDS, command)))
            return true;
    }
    if (slice_is(key, "handlers.event.paste"))
        return self->unpainted;
#if CORE_PLAN_DESKTOP_AUDIO
    if (slice_in(key, "handlers.event.ended", "handlers.event.error"))
        return self->desktop_audio;
    if (slice_is(key, "command.fastSeek"))
        return self->media_seek;
    if (slice_is(key, "handlers.event.ratechange"))
        return self->media_rate;
    if (slice_in(key, "handlers.event.timeupdate", "handlers.event.durationchange"))
        return self->media_time;
#endif
#if CORE_PLAN_BEFORE_UNLOAD
    if (slice_is(key, "handlers.event.beforeunload"))
        return self->before_unload;
#endif
#if CORE_PLAN_RANGE_TEXT
    if (slice_is(key, "command.setRangeText"))
        return self->range_text;
#endif
#if CORE_PLAN_TEXT_EXPORT
    if (slice_is(key, "command.saveFile.text"))
        return self->text_export;
#endif
#if CORE_PLAN_WEB_LINKS
    if (slice_is(key, "command.openURL"))
        return self->web_links;
#endif
#if CORE_PLAN_KEPT_WINDOW
    if (slice_is(key, "command.hideWindow"))
        return self->kept_window;
#endif
#if CORE_PLAN_FULL_SCREEN
    if (slice_in(key, "command.requestFullscreen.window", "command.exitFullscreen"))
        return self->full_screen;
#endif
#if CORE_PLAN_POINTER_EVENTS
    if (slice_in(key, "handlers.event.pointerdown", "handlers.event.pointermove", "handlers.event.pointerup",
                 "handlers.event.pointercancel"))
        return self->pointer_events;
#endif
#if CORE_PLAN_FRAME_MOVES
    if (slice_in(key, "command.navigate", "command.traverseHistory", "command.stopLoading",
                 "handlers.event.currententrychange", "handlers.event.navigatesuccess",
                 "handlers.event.navigateerror"))
        return self->frame_moves;
#endif
    return false;
}

// native_tables.rs:919-923
// The desktop resolves scroll spacing on the same computed boxes as native hosts.
const struct native_tables NATIVE_TABLES_GTK = {
    .mask = UINT8_MAX,
#if !EXACT_CORE_PRODUCT || !EXACT_NATIVE || EXACT_LINUX
    .host = {true, ADMISSION_HOST_GTK},
#endif
#if EXACT_NATIVE
    .check = rows_check,
    .field = rows_field,
    .viewport = rows_viewport,
#if EXACT_SCENE_ADMISSION
    .title = rows_title,
#endif
    .effect = rows_effect,
    .dialog = rows_dialog,
    .dialog_part = rows_part,
    .snap = rows_snap,
    .presentation = presentation_resolve_with,
#endif
};

#if EXACT_NATIVE
// native_tables.rs:940-949
void native_tables_admit(struct native_tables self, const struct plan *plan, enum admission_host sheet_host,
                         struct vm_admission *admission) {
    if (self.check)
        self.check(plan, sheet_host, admission);
}
#endif

// native_tables.rs:954-961
struct u32_option native_tables_grabber(struct slice value) {
    if (slice_is(value, "auto"))
        return (struct u32_option){true, 0};
    if (slice_is(value, "visible"))
        return (struct u32_option){true, 1};
    if (slice_is(value, "hidden"))
        return (struct u32_option){true, 2};
    return (struct u32_option){};
}

// native_tables.rs:963-981
bool native_tables_sheet_dialog(const struct plan *plan, const struct nodes_row *node) {
    if (!sites_dialog_block(plan, node))
        return false;
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    EACH (b, bindings) {
        if (b->kind != BINDING_KIND_PROP)
            continue;
        if (b->id == GENERATED_PROP_ID_POPOVER)
            return false;
        if (b->id == GENERATED_PROP_ID_ACCESSIBILITY_ROLE
            && !code_binding_closed_values(plan, *b, not_alertdialog_value, nullptr))
            return false;
    }
    return true;
}

#if !(EXACT_NATIVE && EXACT_CORE_PRODUCT)
// native_tables.rs:985-1024
void native_tables_check_dialog_bindings(const struct plan *plan, enum admission_host sheet_host,
                                         struct vm_admission *admission,
                                         void (*_site)(void *context, struct admission_site, struct slice),
                                         void *context) {
#if !EXACT_NATIVE
    if (slice_size_map_has(admission->used, TEXT("prop.navigationDetent"))
        || slice_size_map_has(admission->used, TEXT("prop.navigationGrabber"))) {
        for (uint32_t index = 0; index < plan->nodes.count; index++) {
            const struct nodes_row *node = &plan->nodes.at[index];
            struct bindings_row_list bindings = sites_node_bindings(plan, node);
            EACH (binding, bindings)
                if (binding->kind == BINDING_KIND_PROP)
                    native_tables_check_sheet(plan, node, *binding, sheet_host, admission);
        }
    }
#endif
#if EXACT_CORE_PRODUCT
    (void)_site;
    (void)context;
#else
    if (!native_tables_supports_sheets(sheet_host)
        || !slice_size_map_has(admission->used, TEXT("prop.popover")))
        return;
    struct panel_command_list_option calls = native_tables_panel_commands(plan, true);
    if (!calls.some || calls.value.count == 0)
        return;
    struct slice_list names = {};
    EACH (call, calls.value)
        PUSH(&names, call->target);
    for (uint32_t index = 0; index < plan->nodes.count; index++) {
        const struct nodes_row *node = &plan->nodes.at[index];
        struct slice_option id = sites_literal_text(plan, node, GENERATED_PROP_ID_ID);
        if (!id.some || !slice_list_has(names, id.value))
            continue;
        if (sites_dialog_block(plan, node))
            continue;
        struct bindings_row_list bindings = sites_node_bindings(plan, node);
        if (!all_ordinary(plan, bindings) || !has_prop(bindings, GENERATED_PROP_ID_POPOVER))
            continue;
        struct slice key = TEXT("command.showModal.target");
        vm_admission_count_str(admission, key, 1, false);
        _site(context, (struct admission_site){.kind = ADMISSION_SITE_NODE, .node = index}, key);
    }
#endif
}
#endif

// native_tables.rs:1027-1030
static bool native_tables_supports_sheets(enum admission_host host) {
    return host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_APP_KIT
           || host == ADMISSION_HOST_ANDROID_CANVAS;
}

// native_tables.rs:1033-1046
static bool native_tables_adaptive_panel(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_VIEW || sites_dialog_block(plan, node))
        return false;
    struct slice_option id = sites_literal_text(plan, node, GENERATED_PROP_ID_ID);
    if (!id.some || id.value.length == 0)
        return false;
    struct slice_option popover = sites_literal_text(plan, node, GENERATED_PROP_ID_POPOVER);
    if (!popover.some || !native_tables_uikit_panel_mode(popover.value))
        return false;
    struct slice_option detent = sites_literal_text(plan, node, GENERATED_PROP_ID_NAVIGATION_DETENT);
    if (!detent.some)
        return false;
    struct slice trimmed = slice_trim(detent.value);
    if (trimmed.length == 0 || slice_contains(detent.value, TEXT("fit-content")))
        return false;
    return uikit_panel_bindings(plan, sites_node_bindings(plan, node));
}

// native_tables.rs:1049-1081
void native_tables_check_sheet(const struct plan *plan, const struct nodes_row *node,
                               struct bindings_row binding, enum admission_host sheet_host,
                               struct vm_admission *admission) {
    struct sheet_value_check check;
    if (binding.id == GENERATED_PROP_ID_NAVIGATION_DETENT)
        check.valid = detent_text_valid;
    else if (binding.id == GENERATED_PROP_ID_NAVIGATION_GRABBER)
        check.valid = grabber_text_valid;
    else
        return;
#if EXACT_NATIVE
    bool panel = sheet_host == ADMISSION_HOST_UI_KIT;
#else
    bool panel = sheet_host == ADMISSION_HOST_UI_KIT || sheet_host == ADMISSION_HOST_PORTABLE;
#endif
    bool dialog = (native_tables_supports_sheets(sheet_host) && native_tables_sheet_dialog(plan, node))
                  || (panel && native_tables_adaptive_panel(plan, node));
    bool routed = binding.id == GENERATED_PROP_ID_NAVIGATION_GRABBER && !sites_dialog_block(plan, node)
                  && has_prop(sites_node_bindings(plan, node), GENERATED_PROP_ID_NAVIGATION_KEY)
                  && queries_route_sheets(plan);
    if (!dialog && !routed) {
        struct slice key = style_selection_binding_name(binding);
        size_t *missing = slice_size_map_entry(&admission->missing, key, nullptr);
        *missing += 1;
    } else if (!code_binding_closed_values(plan, binding, sheet_value_valid, &check)) {
        vm_admission_count(admission, format("value.{}", style_selection_binding_name(binding)), 1, false);
    }
}

#if EXACT_NATIVE
// native_tables.rs:1092-1097
void command_targets_record(struct command_targets *self, struct slice id, uint32_t node) {
    bool fresh = false;
    uint32_t *first = slice_u32_map_entry(&self->value, id, &fresh);
    if (fresh || node < *first)
        *first = node;
}

// native_tables.rs:1099-1101
struct u32_option command_targets_resolve(const struct command_targets *self, struct slice id) {
    const uint32_t *node = slice_u32_map_get(self->value, id);
    return node ? (struct u32_option){true, *node} : (struct u32_option){};
}

// native_tables.rs:1103-1105
bool command_targets_is_empty(const struct command_targets *self) {
    return self->value.count == 0;
}
#endif

// native_tables.rs:1119-1147
struct i32_x4 native_tables_scroll_edges(const struct core_session *core, struct slot_id slot, bool margin) {
    struct i32_x4 edges = {};
    const struct computed_style *style = core_session_computed_style(core, slot);
    if (!style)
        return edges;
    if (margin)
        return computed_style_scroll_margins(style);
    struct scroll_port_option port = {};
    bool port_read = false;
    for (uint32_t i = 0; i < STYLE_PROP_ID_SCROLL_PADDING.count; i++) {
        struct value_style_value_option value =
            computed_style_extension(style, STYLE_PROP_ID_SCROLL_PADDING.at[i]);
        if (!value.some)
            continue;
        if (!port_read) {
            port = core_session_scroll_port(core, slot);
            port_read = true;
        }
        if (!port.some)
            continue;
        float basis = i % 2 == 0 ? port.value.height : port.value.width;
        int32_t units = saturating_i32(vocab_f64_round((double)(basis * 64.0f)));
        struct i32_option length = {};
        struct core_fault fault = {};
        if (value_style_value_length(value.value, units, &length, &fault) && length.some)
            edges.at[i] = length.value > 0 ? length.value : 0;
    }
    return edges;
}

// native_tables.rs:1151-1155
bool native_tables_editor(const struct plan *plan, const struct nodes_row *node, bool single_line) {
    if (node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
        return false;
    if (single_line)
        return true;
    struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
    return tag.some && slice_is(tag.value, "textarea");
}

// native_tables.rs:1158-1160
bool native_tables_is_refresh_owner(uint8_t node_type) {
    return node_type == GENERATED_NODE_TYPE_SCROLL_VIEW || node_type == GENERATED_NODE_TYPE_LIST;
}

// native_tables.rs:1163-1165
bool native_tables_node_binds_refreshing(const struct plan *p, const struct nodes_row *node) {
    for (uint32_t i = 0; i < node->bindings.len; i++)
        if (native_tables_binding_is_refreshing(p, node->bindings.start + i))
            return true;
    return false;
}

// native_tables.rs:1167-1171
bool native_tables_binding_is_refreshing(const struct plan *p, uint32_t id) {
    struct bindings_row b = plan_binding(p, id);
    if (!bindings_row_is_prop(b, GENERATED_PROP_ID_REFRESHING))
        return false;
    struct u8_list code = plan_code_at(p, b.expr);
    return !(code.count == 2 && code.at[0] == OPCODE_NONE && code.at[1] == OPCODE_RETURN);
}
