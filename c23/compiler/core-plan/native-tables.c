// engine/core-plan/src/native_tables.rs
#include "core-plan.h"

enum : uint8_t { NATIVE_TABLES_EFFECT = 8 };
enum : uint8_t { SNAP = 64 };
#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
enum : uint8_t { TITLE = 4 };
#endif

static bool native_tables_has_datasets(const struct plan *p);
static struct nodes_row_option native_tables_view_root(const struct plan *plan);
static uint8_t native_tables_binding_for(struct bindings_row b, uint8_t (*reader)(void *context, uint16_t),
                                         void *context);

// The first binding of the node that has the property (the `find` closure).
// native_tables.rs:43
static struct u32_option native_tables_find_prop(const struct plan *p, const struct nodes_row *n,
                                                 enum generated_prop_id prop) {
    EACH (id, bindings_range_iter(n->bindings))
        if (bindings_row_is_prop(plan_binding(p, *id), prop))
            return (struct u32_option){true, *id};
    return (struct u32_option){};
}

// native_tables.rs:42-45
struct u32_option native_tables_private_item(const struct plan *p, const struct nodes_row *n) {
    struct u32_option typed = native_tables_find_prop(p, n, GENERATED_PROP_ID_TRANSFER_TYPE);
    if (!typed.some || native_tables_find_prop(p, n, GENERATED_PROP_ID_TRANSFER_TEXT).some)
        return (struct u32_option){};
    return typed;
}

struct lift_background_name {
    struct slice name;
    enum lift_background value;
};

static const struct lift_background_name LIFT_BACKGROUND_NAMES[] = {
    {TEXT("auto"), LIFT_BACKGROUND_AUTO},
    {TEXT("transparent"), LIFT_BACKGROUND_TRANSPARENT},
    {TEXT("-exact-background"), LIFT_BACKGROUND_BACKGROUND},
    {TEXT("-exact-grouped-background"), LIFT_BACKGROUND_GROUPED},
    {TEXT("-exact-secondary-grouped-background"), LIFT_BACKGROUND_SECONDARY_GROUPED},
    {TEXT("-exact-tertiary-grouped-background"), LIFT_BACKGROUND_TERTIARY_GROUPED},
};

// native_tables.rs:61-71
struct lift_background_option lift_background_parse(struct slice value) {
    for (size_t i = 0; i < sizeof LIFT_BACKGROUND_NAMES / sizeof LIFT_BACKGROUND_NAMES[0]; i++)
        if (slice_equal(value, LIFT_BACKGROUND_NAMES[i].name))
            return (struct lift_background_option){true, LIFT_BACKGROUND_NAMES[i].value};
    return (struct lift_background_option){};
}

// native_tables.rs:75-79
bool native_tables_bundled_tab_icon(struct slice src) {
    if (!slice_starts(src, TEXT("assets/")) || !slice_ends(src, TEXT(".png")))
        return false;
    EACH (part, slice_split(src, TEXT("/")))
        if (slice_in(*part, "", ".", ".."))
            return false;
    return true;
}

// The characters that may stand unescaped in the path, the query and the fragment, besides letters and digits.
static bool remote_tab_icon_reserved(uint8_t b) {
    return slice_find(TEXT("/?-._~!$&'()*+,;=:@"), (struct slice){(const char *)&b, 1}, 0) != NONE;
}

// One dot-separated label of a host name.
static bool remote_tab_icon_label(struct slice label) {
    if (!label.length || label.at[0] == '-' || label.at[label.length - 1] == '-')
        return false;
    for (uint32_t i = 0; i < label.length; i++) {
        uint8_t b = (uint8_t)label.at[i];
        if (!is_ascii_alphanumeric(b) && b != '-')
            return false;
    }
    return true;
}

// native_tables.rs:82-113
bool native_tables_remote_tab_icon(struct slice src) {
    struct slice rest;
    if (!slice_strip_prefix(src, TEXT("https://"), &rest))
        return false;
    uint32_t end = 0;
    while (end < rest.length && rest.at[end] != '/' && rest.at[end] != '?')
        end++;
    struct slice authority = slice_to(rest, end), tail = slice_from(rest, end);
    struct slice host = authority;
    struct slice port = {};
    if (slice_split_once(authority, TEXT(":"), &host, &port)) {
        uint16_t number;
        if (slice_starts(port, TEXT("+")) || !slice_u16(port, &number))
            return false;
    }
    EACH (label, slice_split(host, TEXT(".")))
        if (!remote_tab_icon_label(*label))
            return false;
    for (uint32_t i = 0; i < tail.length;) {
        uint8_t b = (uint8_t)tail.at[i++];
        bool kept = true;
        if (b == '%') {
            // Two hexadecimal digits must follow the percent sign.
            for (int k = 0; k < 2 && kept; k++)
                kept = i < tail.length && is_ascii_hex((uint8_t)tail.at[i++]);
        } else {
            kept = is_ascii_alphanumeric(b) || remote_tab_icon_reserved(b);
        }
        if (!kept)
            return false;
    }
    return true;
}

// native_tables.rs:117-127
struct slice_option native_tables_unsupported_field_type(const struct plan *p, struct bindings_row b) {
    if (!bindings_row_is_prop(b, GENERATED_PROP_ID_TYPE))
        return (struct slice_option){};
    struct u32_option id = bytecode_direct(plan_code_at(p, b.expr), OPCODE_STR);
    if (!id.some)
        return (struct slice_option){};
    struct slice word = plan_str(p, (struct str_id){id.value});
    if (slice_equal_ignore_case(word, TEXT("password")))
        return (struct slice_option){};
    EACH (keyboard, KEYBOARDS)
        if (slice_equal_ignore_case(*keyboard, word))
            return (struct slice_option){};
    return (struct slice_option){true, word};
}

// native_tables.rs:158-161
struct slice_option native_tables_literal_string(const struct plan *plan, struct plan_code expr) {
    struct u8_list_u32_option_option_pair read = plan_read_code_at(plan, expr);
    struct u32_option id = bytecode_direct(read.first, OPCODE_STR);
    if (!id.some)
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(plan, (struct str_id){id.value})};
}

// native_tables.rs:164-166
bool native_tables_new_window_target(struct slice target) {
    return slice_equal_ignore_case(target, TEXT("_blank")) || slice_starts(target, TEXT("_exact_"));
}

// Whether the whitespace-separated words of the text include the token.
static bool native_tables_has_word(struct slice text, struct slice token) {
    EACH (word, slice_split_whitespace(text))
        if (slice_equal(*word, token))
            return true;
    return false;
}

// native_tables.rs:219-235
bool native_tables_binding_uses_menu_placement(const struct plan *plan, struct bindings_row binding,
                                               struct slice token) {
    if (!bindings_row_is_prop(binding, GENERATED_PROP_ID_MENU_PLACEMENT))
        return false;
    struct slice_option literal = native_tables_literal_string(plan, binding.expr);
    if (!literal.some)
        return true;
    // A custom title can itself contain a placement token.
    struct slice value = literal.value;
    struct slice before = value, title = {}, after = {};
    if (slice_split_once(value, TEXT("menu("), &before, &title))
        slice_split_once(title, TEXT(")"), nullptr, &after);
    return native_tables_has_word(before, token) || native_tables_has_word(after, token);
}

// native_tables.rs:245-250
struct u32_nodes_row_pair_list native_tables_listeners(const struct plan *plan, enum event_kind event) {
    struct u32_nodes_row_pair_list out = {};
    for (uint32_t i = 0; i < plan->nodes.count; i++)
        if (sites_handles(plan, &plan->nodes.at[i], event))
            PUSH(&out, {i, plan->nodes.at[i]});
    return out;
}

// native_tables.rs:281-285
static bool native_tables_has_datasets(const struct plan *p) {
    EACH (b, p->bindings)
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_DATASET))
            return true;
    return false;
}

// native_tables.rs:273-279
bool native_tables_tracks_dimension(const struct plan *p, struct bindings_row b, struct computed_mounted at) {
#if !EXACT_CORE_PRODUCT || EXACT_VECTORS
    bool rectangle = at.node->node_type == GENERATED_NODE_TYPE_SVG_RECT;
#else
    bool rectangle = false;
#endif
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_WIDTH) && rectangle)
        return true;
    if (!bindings_row_is_style(b, GENERATED_STYLE_ID_HEIGHT))
        return false;
    if (rectangle)
        return true;
    // The dataset scan runs at most once per mounted node.
    struct bool_option *datasets = at.datasets;
    if (!datasets->some)
        *datasets = (struct bool_option){true, native_tables_has_datasets(p)};
    return datasets->value;
}

// native_tables.rs:332-343
struct slice_list native_tables_invocation_scope(const struct core_session *core, struct slot_id slot) {
    const struct keyed_row *row = core_session_repeated_row(core, slot);
    const struct keyed_scalar *key = row ? keyed_row_key(row, 0) : nullptr;
    if (!key || key->kind != KEYED_SCALAR_UTF8)
        return (struct slice_list){};
    struct slice_list out = {};
    EACH (occurrence, template_occurrences(key->utf8))
        if (slice_contains(*occurrence, TEXT(":")))
            PUSH(&out, *occurrence);
    return out;
}

#if EXACT_INVOKERS
// native_tables.rs:346-355
bool native_tables_uses_invokers(const struct plan *plan) {
    EACH (b, plan->bindings)
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_COMMANDFOR)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_POPOVERTARGET)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_DETAILS)
#if !EXACT_CORE_PRODUCT || EXACT_INTEREST
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_INTERESTFOR)
#endif
        )
            return true;
    return false;
}
#endif

// native_tables.rs:360-362
bool native_tables_is_alertdialog_role(struct slice role) {
    return slice_is(role, "alertdialog");
}

// native_tables.rs:365-367
bool native_tables_is_popover_command(struct slice cmd) {
    return slice_ends(slice_ascii_lower(cmd), TEXT("-popover"));
}

// native_tables.rs:371-373
bool native_tables_is_show_modal_command(struct slice cmd) {
    return slice_equal_ignore_case(cmd, TEXT("show-modal"));
}

// native_tables.rs:376-378
bool native_tables_is_popover_hide_action(struct slice action) {
    return slice_equal_ignore_case(action, TEXT("hide"));
}

// native_tables.rs:410-412
bool native_tables_uikit_panel_role(struct slice role) {
    return slice_in(role, "dialog", "group", "generic", "alert", "status");
}

// native_tables.rs:414-416
bool native_tables_uikit_panel_mode(struct slice mode) {
    return slice_in(mode, "auto", "manual");
}

// The command names that the panel scan looks for: only `showModal` when the modals are asked for.
static bool native_tables_panel_candidate(struct slice name, bool modals) {
    return modals ? slice_is(name, "showModal") : slice_in(name, "showPopover", "hidePopover");
}

// native_tables.rs:426-477
#if !EXACT_CORE_PRODUCT
struct panel_command_list_option native_tables_panel_commands(const struct plan *plan, bool modals) {
#else
struct panel_command_list_option native_tables_panel_commands(const struct plan *plan) {
    const bool modals = false;
#endif
    struct panel_command_list commands = {};
    bool found = false;
    EACH (name, plan->strings)
        if (native_tables_panel_candidate(*name, modals)) {
            found = true;
            break;
        }
    if (!found)
        return (struct panel_command_list_option){true, commands};
    EACH (row, plan->actions) {
        struct size_set joins = {};
        struct slice_option args[2] = {};
        struct bytecode_instruction_bytecode_decode_error_result_list instructions =
            bytecode_instructions_of(plan_code_at(plan, row->body));
        EACH (decoded, instructions) {
            if (!decoded->ok)
                return (struct panel_command_list_option){};
            const struct bytecode_instruction *ins = &decoded->value;
            if (size_set_remove(&joins, ins->pc)) {
                args[0] = (struct slice_option){};
                args[1] = (struct slice_option){};
            }
            switch (ins->op) {
            case OPCODE_STR:
            case OPCODE_NONE:
                args[0] = args[1];
                args[1] =
                    ins->op == OPCODE_STR
                        ? (struct slice_option){true,
                                                plan_str(plan, (struct str_id){(uint32_t)ins->args.at[0]})}
                        : (struct slice_option){};
                continue;
            case OPCODE_JUMP:
            case OPCODE_JUMP_IF_FALSE:
            case OPCODE_JUMP_IF_NONE:
                size_set_add(&joins, (size_t)ins->args.at[0]);
                break;
            case OPCODE_COMMAND: {
                struct slice name = plan_str(plan, (struct str_id){(uint32_t)ins->args.at[0]});
                if (!native_tables_panel_candidate(name, modals))
                    break;
#if !EXACT_CORE_PRODUCT
                if (modals && !args[1].some)
                    continue;
#endif
                bool opens = slice_is(name, "showPopover");
                struct slice target;
                struct slice_option source = {};
                if (opens && ins->args.at[1] == 2) {
                    if (!args[0].some)
                        return (struct panel_command_list_option){};
                    target = args[0].value;
                    source = args[1];
                } else if (!opens && ins->args.at[1] == 1) {
                    if (!args[1].some)
                        return (struct panel_command_list_option){};
                    target = args[1].value;
                } else {
                    return (struct panel_command_list_option){};
                }
                PUSH(&commands, {target, source, opens});
                break;
            }
            default:
                break;
            }
            args[0] = (struct slice_option){};
            args[1] = (struct slice_option){};
        }
    }
    return (struct panel_command_list_option){true, commands};
}

// native_tables.rs:480-482
bool native_tables_uikit_refuses_popover_root(bool has_popover, bool is_alertdialog) {
    return has_popover && !is_alertdialog;
}

// native_tables.rs:485-491
bool native_tables_uikit_admits_popover_close(bool has_commandfor, bool action_is_hide,
                                              bool target_is_alertdialog_popover) {
    return !has_commandfor && action_is_hide && target_is_alertdialog_popover;
}

// native_tables.rs:508-512
static struct nodes_row_option native_tables_view_root(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (!node->parent.some && !node->arm.some && !node->surface.some && node->order == 0)
            return (struct nodes_row_option){true, *node};
    return (struct nodes_row_option){};
}

// native_tables.rs:515-522
bool native_tables_opening_viewport_cover(const struct plan *plan) {
    struct nodes_row_option root = native_tables_view_root(plan);
    if (!root.some)
        return false;
    EACH (b, sites_node_bindings(plan, &root.value)) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_VIEWPORT_FIT))
            continue;
        struct plan_value_option value = computed_literal_value(plan, *b);
        struct slice_option text = value.some ? plan_value_as_str(&value.value) : (struct slice_option){};
        if (text.some && slice_is(text.value, "cover"))
            return true;
    }
    return false;
}

// native_tables.rs:525-530
bool native_tables_uikit_scene(enum admission_host host, struct metrics_column_option column) {
#if EXACT_NATIVE
    return host == ADMISSION_HOST_UI_KIT
           || (host == ADMISSION_HOST_PORTABLE && column.some && column.value == METRICS_COLUMN_IOS);
#else
    (void)column;
    return host == ADMISSION_HOST_UI_KIT;
#endif
}

// native_tables.rs:532-541
uint8_t native_tables_handlers(const struct plan *plan, bool selection) {
    if (presentation_hears_pan(plan) || (selection && style_selection_uses_selection_group(plan, false)))
        return PRESENTATION;
    return 0;
}

#if EXACT_NATIVE
// The reader of the native tables' properties, in the shape that `native_tables_binding_for` takes.
static uint8_t native_tables_support_reader(void *context, uint16_t prop) {
    (void)context;
#if EXACT_SCENE_ADMISSION
    if (prop == GENERATED_PROP_ID_HEAD_TITLE)
        return TITLE;
#endif
    return support_native_reader(prop);
}
#endif

#if EXACT_NATIVE
// native_tables.rs:571-573
uint8_t native_tables_binding(struct bindings_row b) {
    return native_tables_binding_for(b, native_tables_support_reader, nullptr);
}
#endif

// native_tables.rs:575-602
static uint8_t native_tables_binding_for(struct bindings_row b, uint8_t (*reader)(void *context, uint16_t),
                                         void *context) {
    if (presentation_resolves_policy(b) || presentation_grouped_row(b)
        || (!b.written
            && (bindings_row_is_prop(b, GENERATED_PROP_ID_SWIPE_LEADING)
                || bindings_row_is_prop(b, GENERATED_PROP_ID_SWIPE_TRAILING))))
        return PRESENTATION;
    if (b.kind == BINDING_KIND_PROP)
        return reader(context, b.id);
    if (b.kind == BINDING_KIND_STYLE
        && (b.id == GENERATED_STYLE_ID_OPACITY || b.id == GENERATED_STYLE_ID_POINTER_EVENTS))
        return NATIVE_TABLES_EFFECT;
    if (b.kind == BINDING_KIND_STYLE
        && (b.id == GENERATED_STYLE_ID_SCROLL_SNAP_TYPE || b.id == GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN
            || b.id == GENERATED_STYLE_ID_SCROLL_SNAP_STOP))
        return SNAP;
    return 0;
}

// native_tables.rs:690-714
struct native_tables native_tables_select(uint8_t mask) {
    return (struct native_tables){
        .mask = mask,
#if EXACT_NATIVE
        .check = (mask & (NATIVE_TABLES_FIELD | VIEWPORT | NATIVE_TABLES_DIALOG | DIALOG_PART)) ? rows_check
                                                                                                : nullptr,
        .field = (mask & NATIVE_TABLES_FIELD) ? rows_field : nullptr,
        .viewport = (mask & VIEWPORT) ? rows_viewport : nullptr,
#if EXACT_SCENE_ADMISSION
        .title = (mask & TITLE) ? rows_title : nullptr,
#endif
        .effect = (mask & NATIVE_TABLES_EFFECT) ? rows_effect : nullptr,
        .dialog = (mask & NATIVE_TABLES_DIALOG) ? rows_dialog : nullptr,
        .dialog_part = (mask & DIALOG_PART) ? rows_part : nullptr,
        .snap = (mask & SNAP) ? rows_snap : nullptr,
        .presentation = (mask & PRESENTATION) ? presentation_resolve_with : nullptr,
#endif
    };
}

// native_tables.rs:671-685
uint8_t native_tables_mask(struct native_tables self) {
#if !EXACT_NATIVE
    return self.mask;
#else
    uint8_t installed = 0;
    if (self.field)
        installed |= NATIVE_TABLES_FIELD;
    if (self.viewport)
        installed |= VIEWPORT;
#if EXACT_SCENE_ADMISSION
    if (self.title)
        installed |= TITLE;
#endif
    if (self.effect)
        installed |= NATIVE_TABLES_EFFECT;
    if (self.dialog)
        installed |= NATIVE_TABLES_DIALOG;
    if (self.dialog_part)
        installed |= DIALOG_PART;
    if (self.snap)
        installed |= SNAP;
    if (self.presentation)
        installed |= PRESENTATION;
    return self.mask & installed;
#endif
}

// native_tables.rs:739-742
struct native_tables native_tables_with_sheet_headers(struct native_tables self) {
    self.sheet_headers = tags_prepare_headers;
    return self;
}

// native_tables.rs:744-748
struct native_tables native_tables_with_selection(struct native_tables self, bool paragraphs, bool groups) {
    self.selectable_paragraphs = paragraphs;
    self.selection_groups = groups;
    return self;
}

// Every reader, the sheet headers and the selection of `NativeTables::DYNAMIC`.
#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
#define NATIVE_TABLES_DYNAMIC_FIELDS                                                                         \
    .mask = UINT8_MAX, .sheet_headers = tags_prepare_headers, .selectable_paragraphs = true,                 \
    .selection_groups = true, .check = rows_check, .field = rows_field, .viewport = rows_viewport,           \
    .title = rows_title, .effect = rows_effect, .dialog = rows_dialog, .dialog_part = rows_part,             \
    .snap = rows_snap, .presentation = presentation_resolve_with
#elif EXACT_NATIVE
#define NATIVE_TABLES_DYNAMIC_FIELDS                                                                         \
    .mask = UINT8_MAX, .sheet_headers = tags_prepare_headers, .selectable_paragraphs = true,                 \
    .selection_groups = true, .check = rows_check, .field = rows_field, .viewport = rows_viewport,           \
    .effect = rows_effect, .dialog = rows_dialog, .dialog_part = rows_part, .snap = rows_snap,               \
    .presentation = presentation_resolve_with
#else
#define NATIVE_TABLES_DYNAMIC_FIELDS                                                                         \
    .mask = UINT8_MAX, .sheet_headers = tags_prepare_headers, .selectable_paragraphs = true,                 \
    .selection_groups = true
#endif

// native_tables.rs:717-719
const struct native_tables NATIVE_TABLES_DYNAMIC = {NATIVE_TABLES_DYNAMIC_FIELDS};

// native_tables.rs:728-731
const struct native_tables NATIVE_TABLES_PREVIEW = {NATIVE_TABLES_DYNAMIC_FIELDS, .preview = true};

// native_tables.rs:751-754
const struct native_tables NATIVE_TABLES_COMMAND_OBSERVER = {NATIVE_TABLES_DYNAMIC_FIELDS,
                                                             .record_commands = true};

#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
// native_tables.rs:934-937
const struct native_tables NATIVE_TABLES_UIKIT_TEST = {NATIVE_TABLES_DYNAMIC_FIELDS,
                                                       .host = {true, ADMISSION_HOST_UI_KIT}};
#endif
