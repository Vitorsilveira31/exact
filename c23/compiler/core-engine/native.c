// engine/core-engine/src/native.rs
#include "core-engine.h"

static struct slice_list native_offered_lists(const struct properties_properties *props);
uint32_t native_popover_mode(const struct columns_value *popover);
uint32_t native_popover_default_closedby(const struct columns_value *popover);
static bool dialogs_in_details(const struct dialogs *self, const struct snapshot_snapshot *scene,
                               uint32_t node);
static bool dialogs_suppression_checkbox(const struct dialogs *self, const struct snapshot_snapshot *scene,
                                         uint32_t node);

// The column of a node's set, or null when the set is absent.
static const struct columns_value *native_prop(const struct set *columns, enum generated_prop_id id) {
    return columns ? columns->get(columns->self, id) : nullptr;
}

// The dialog facts a node holds, as options; `None` when it holds none.
static struct dialog_root_option native_root_at(const struct dialogs *self, uint32_t node) {
    const struct dialog_root *root = u32_dialog_root_map_get(self->roots, node);
    return root ? (struct dialog_root_option){true, *root} : (struct dialog_root_option){};
}

static struct slice_option native_id_at(const struct dialogs *self, uint32_t node) {
    const struct slice *id = u32_slice_map_get(self->ids, node);
    return id ? (struct slice_option){true, *id} : (struct slice_option){};
}

static struct properties_properties_bool_pair_option native_part_at(const struct dialogs *self,
                                                                    uint32_t node) {
    const struct properties_properties_bool_pair *part =
        u32_properties_properties_bool_pair_map_get(self->parts, node);
    return part ? (struct properties_properties_bool_pair_option){true, *part}
                : (struct properties_properties_bool_pair_option){};
}

#if EXACT_POPOVER_ANCHOR
static struct slice_option_x2_option native_names_at(const struct dialogs *self, uint32_t node) {
    const struct slice_option_x2 *names = u32_slice_option_x2_map_get(self->names, node);
    return names ? (struct slice_option_x2_option){true, *names} : (struct slice_option_x2_option){};
}
#endif

// The text of a fault's Debug form. `owned` can only fail by refusing an allocation.
static struct slice native_fault_debug(struct core_fault fault) {
    static const struct slice NAMES[] = {
        [CORE_FAULT_DIV_BY_ZERO] = TEXT("DivByZero"),
        [CORE_FAULT_CYCLE_DETECTED] = TEXT("CycleDetected"),
        [CORE_FAULT_INVALID_PHASE] = TEXT("InvalidPhase"),
        [CORE_FAULT_STEP_BUDGET_EXCEEDED] = TEXT("StepBudgetExceeded"),
        [CORE_FAULT_DEPTH_BUDGET_EXCEEDED] = TEXT("DepthBudgetExceeded"),
        [CORE_FAULT_TYPE_MISMATCH] = TEXT("TypeMismatch"),
        [CORE_FAULT_OUT_OF_BOUNDS] = TEXT("OutOfBounds"),
        [CORE_FAULT_ALLOCATION_REFUSED] = TEXT("AllocationRefused"),
        [CORE_FAULT_RESOURCE_EXHAUSTED] = TEXT("ResourceExhausted"),
        [CORE_FAULT_INVALID_PLAN] = TEXT("InvalidPlan"),
        [CORE_FAULT_MALFORMED_RECORD] = TEXT("MalformedRecord"),
        [CORE_FAULT_MALFORMED_STYLE] = TEXT("MalformedStyle"),
        [CORE_FAULT_INTEGER_OVERFLOW] = TEXT("IntegerOverflow"),
        [CORE_FAULT_STALE_SLOT] = TEXT("StaleSlot"),
        [CORE_FAULT_STALE_BASE] = TEXT("StaleBase"),
        [CORE_FAULT_BUDGET_EXCEEDED] = TEXT("BudgetExceeded"),
        [CORE_FAULT_STALE_SCOPE] = TEXT("StaleScope"),
        [CORE_FAULT_SENDS_WAITING] = TEXT("SendsWaiting"),
    };
    // Its Debug form prints the key too, and no C form of that exists; `owned` never refuses with it.
    if (fault.kind == CORE_FAULT_LAYOUT_REFUSED)
        UNREACHABLE("the Debug form of a layout refusal");
    return NAMES[fault.kind];
}

// The context menu of a node whose context popover names a target (native.rs:372-379).
#if EXACT_NATIVE
static struct context_menu_option native_context_menu(const struct dialogs *self, uint32_t node,
                                                      const struct properties_properties *props) {
    struct set *columns = properties_properties_carried(props);
    const struct columns_value *id = native_prop(columns, GENERATED_PROP_ID_CONTEXT_POPOVER);
    if (!id || id->kind != COLUMNS_VALUE_STR)
        return (struct context_menu_option){};
    const struct u32_set *targets = slice_u32_set_map_get(self->targets, id->str.value);
    if (!targets || !targets->count)
        return (struct context_menu_option){};
    return (struct context_menu_option){true, context_menu_new(node, targets->at[0], 0)};
}
#endif

#if EXACT_NATIVE
// native.rs:33-40
struct u32_option native_modal_target(struct u64_scene_invocation_slice_pair_map rows, uint32_t node) {
    const struct scene_invocation_slice_pair *entry = u64_scene_invocation_slice_pair_map_get(rows, node);
    if (!entry || entry->first.command != scene_dialog_command(DIALOG_ACTION_SHOW_MODAL))
        return (struct u32_option){};
    return (struct u32_option){true, entry->first.target};
}

// native.rs:44-48
bool native_is_return_default(const struct properties_properties *props) {
    const struct set *columns = properties_properties_carried(props);
    const struct columns_value *value = native_prop(columns, GENERATED_PROP_ID_RETURN_PRESSES);
    return value && value->kind == COLUMNS_VALUE_STR && slice_is(value->str.value, "default");
}

// native.rs:50-52
struct bool_option native_content_scroll_bar(const struct chrome *bar) {
    if (bar->bar != BARS_BAR_HIDDEN && bar->scroll != 0)
        return (struct bool_option){true, bar->mode == 2};
    return (struct bool_option){};
}

// native.rs:56-64
void native_remove_named_node(struct slice_u32_set_map *names, struct slice_option name, uint32_t node) {
    if (!name.some)
        return;
    struct u32_set *nodes = slice_u32_set_map_get(*names, name.value);
    if (!nodes)
        return;
    u32_set_remove(nodes, node);
    if (!nodes->count)
        slice_u32_set_map_remove(names, name.value, nullptr);
}

// native.rs:67-71
bool native_needs_dialogs(const struct plan *plan) {
#if EXACT_INVOKERS
    return queries_needs_dialogs(plan) || core_plan_access_actions(plan) || core_plan_access_details(plan);
#else
    return queries_needs_dialogs(plan);
#endif
}
#endif

#if EXACT_NATIVE && EXACT_INVOKERS
// native.rs:101-110
static struct slice_list native_offered_lists(const struct properties_properties *props) {
    const struct set *columns = properties_properties_carried(props);
    const struct columns_value *ids = native_prop(columns, GENERATED_PROP_ID_ACCESSIBILITY_DETAILS);
    if (!ids || ids->kind != COLUMNS_VALUE_STR)
        return (struct slice_list){};
    return slice_split_ascii_whitespace(ids->str.value);
}
#endif

#if EXACT_NATIVE
// native.rs:138-147
// The mode of a popover: `manual` (0), `hint` (1) or `auto` (2).
uint32_t native_popover_mode(const struct columns_value *popover) {
    if (!popover || popover->kind != COLUMNS_VALUE_STR)
        return 0;
    struct slice words = popover->str.value;
    if (!words.length || slice_is_ignore_case(words, "auto"))
        return 2;
    return slice_is_ignore_case(words, "hint");
}

// native.rs:149-151
uint32_t native_popover_default_closedby(const struct columns_value *popover) {
    return 2 * (native_popover_mode(popover) != 0);
}

// native.rs:216-302
bool publication_sites_dialog_entry(struct publication_sites *self, const struct core_plan_paint_reader *core,
                                    const struct host_row *host, struct dialog_entry *out,
                                    struct slice *error) {
    const struct native_tables *links = self->native;
    struct scene_kind_sites_site_pair_option site = publication_sites_site(self, core->core, host->row.id);
    const struct properties_properties *props = &host->row.properties;
    struct scene_delta_text_option role = properties_properties_string(props, STRING_PROPERTY_ROLE_TOKENS);
    bool alert = role.some && native_tables_is_alertdialog_role(role.value.value);
    struct set *columns = properties_properties_carried(props);
    const struct columns_value *popover = native_prop(columns, GENERATED_PROP_ID_POPOVER);
    bool has_popover = popover != nullptr;
    struct scene_delta_text_option semantic =
        properties_properties_string(props, STRING_PROPERTY_SEMANTIC_TAG);
    bool dialog = semantic.some && slice_is(semantic.value.value, "dialog");
#if EXACT_INVOKERS
    bool invokers = self->invokers;
#else
    bool invokers = false;
#endif
    struct dialog_entry entry = {};
#if EXACT_POPOVER_ANCHOR
    entry.names = columns ? anchors_names(columns) : (struct slice_option_x2_option){};
#endif
    if (alert || dialog || has_popover) {
        struct slice_option label = {};
        struct core_fault fault = {};
        if (!properties_properties_owned(props, STRING_PROPERTY_LABEL, &label, &fault)) {
            *error = native_fault_debug(fault);
            return false;
        }
        struct u32_slice_u32_triple read = {1, {}, 0};
        if (links && links->dialog && !links->dialog(props, &read, error))
            return false;
        uint32_t closes = read.first;
        uint32_t kind = 1;
        if (alert) {
            kind = closes == 2 ? 2 : 0;
        } else if (has_popover) {
            if (!native_prop(columns, GENERATED_PROP_ID_CLOSEDBY)) {
                if (!EXACT_ANDROID_CANVAS)
                    closes = native_popover_default_closedby(popover);
                else if (popover->kind == COLUMNS_VALUE_STR && slice_is(popover->str.value, "auto"))
                    closes = 2;
            }
            kind = 3;
        }
#if EXACT_POPOVER_SIDE
        uint32_t side = 0;
        if (kind == 3) {
            if (!site.some) {
                *error = TEXT("missing popover site");
                return false;
            }
            struct paint_inputs_option paint = core_plan_paint_reader_paint(
                core, site.value.second.declaration, &host->row, (struct f32_x2){});
            side = paint.some ? paint.value.popover_side : 0;
        }
#endif
        entry.root = (struct dialog_root_option){
            true,
            {
                .id = properties_properties_string(props, STRING_PROPERTY_ID),
                .label = label,
                .kind = kind,
                .accepts_modal = dialog_target_accepts(DIALOG_TARGET_MODAL, dialog, alert, has_popover),
                .closes = closes,
                .detents = read.second,
                .grabber = read.third,
#if EXACT_POPOVER_SIDE
                .side = side,
#endif
                .popover = has_popover,
            }};
    }
    if ((links && links->dialog_part) || invokers || has_popover
        || native_prop(columns, GENERATED_PROP_ID_CONTEXT_POPOVER)) {
        struct core_fault fault = {};
        if (!properties_properties_owned(props, STRING_PROPERTY_ID, &entry.id, &fault)) {
            *error = native_fault_debug(fault);
            return false;
        }
        if (columns)
            entry.part = (struct properties_properties_bool_pair_option){
                true, {properties_properties_clone(props), site.some && site.value.second.press}};
    }
    *out = entry;
    return true;
}

// native.rs:307-327
void dialogs_apply(struct dialogs *self, uint32_t node, struct dialog_entry entry) {
    dialogs_remove(self, node);
    if (entry.root.some)
        u32_dialog_root_map_put(&self->roots, node, entry.root.value);
    if (entry.id.some) {
        u32_set_add(slice_u32_set_map_entry(&self->targets, entry.id.value, nullptr), node);
        u32_slice_map_put(&self->ids, node, entry.id.value);
    }
    if (entry.part.some) {
#if EXACT_INVOKERS
        struct slice_list offers = native_offered_lists(&entry.part.value.first);
        EACH (id, offers)
            u32_set_add(slice_u32_set_map_entry(&self->offers, *id, nullptr), node);
#endif
        u32_properties_properties_bool_pair_map_put(&self->parts, node, entry.part.value);
    }
#if EXACT_POPOVER_ANCHOR
    if (entry.names.some)
        u32_slice_option_x2_map_put(&self->names, node, entry.names.value);
#endif
}
#endif

#if EXACT_NATIVE && EXACT_INVOKERS
// native.rs:330-335
bool dialogs_invoker(const struct dialogs *self, uint32_t node) {
    const struct properties_properties_bool_pair *part =
        u32_properties_properties_bool_pair_map_get(self->parts, node);
    if (!part)
        return false;
    const struct set *columns = properties_properties_carried(&part->first);
    if (!columns)
        return false;
    return native_prop(columns, GENERATED_PROP_ID_COMMANDFOR)
           || native_prop(columns, GENERATED_PROP_ID_POPOVERTARGET);
}
#endif

#if EXACT_NATIVE
// native.rs:337-344
bool dialogs_has_dialog_binding(const struct dialogs *self, uint32_t node) {
    const struct properties_properties_bool_pair *part =
        u32_properties_properties_bool_pair_map_get(self->parts, node);
    return u32_dialog_root_map_has(self->roots, node) || u32_slice_map_has(self->ids, node)
           || (part && native_has_dialog_prop(&part->first));
}

// native.rs:346-349
bool dialogs_in_dialog(const struct dialogs *self, const struct snapshot_snapshot *scene, uint32_t node) {
    for (struct u32_option x = {true, node}; x.some; x = snapshot_snapshot_parent(scene, x.value))
        if (u32_dialog_root_map_has(self->roots, x.value))
            return true;
    return false;
}
#endif

#if EXACT_NATIVE && EXACT_INVOKERS
// native.rs:353-358
// Whether an element offers a list around `node` as its details.
static bool dialogs_in_details(const struct dialogs *self, const struct snapshot_snapshot *scene,
                               uint32_t node) {
    if (!self->offers.count)
        return false;
    for (struct u32_option x = {true, node}; x.some; x = snapshot_snapshot_parent(scene, x.value)) {
        const struct slice *id = u32_slice_map_get(self->ids, x.value);
        if (id && slice_u32_set_map_has(self->offers, *id))
            return true;
    }
    return false;
}
#endif

#if EXACT_NATIVE
// native.rs:360-370
void dialogs_remove(struct dialogs *self, uint32_t node) {
    u32_dialog_root_map_remove(&self->roots, node, nullptr);
    struct properties_properties_bool_pair part = {};
    if (u32_properties_properties_bool_pair_map_remove(&self->parts, node, &part)) {
#if EXACT_INVOKERS
        struct slice_list offers = native_offered_lists(&part.first);
        EACH (id, offers)
            native_remove_named_node(&self->offers, (struct slice_option){true, *id}, node);
#endif
    }
#if EXACT_POPOVER_ANCHOR
    u32_slice_option_x2_map_remove(&self->names, node, nullptr);
#endif
    struct slice id = {};
    bool had_id = u32_slice_map_remove(&self->ids, node, &id);
    native_remove_named_node(&self->targets, (struct slice_option){had_id, id}, node);
}

// native.rs:382-390
static bool dialogs_suppression_checkbox(const struct dialogs *self, const struct snapshot_snapshot *scene,
                                         uint32_t node) {
    const struct scene_item *item = snapshot_snapshot_item(scene, node);
    if (!item || item->node.kind != SCENE_KIND_CHECKBOX)
        return false;
    struct u32_option parent = snapshot_snapshot_parent(scene, node);
    if (!parent.some)
        return false;
    const struct dialog_root *root = u32_dialog_root_map_get(self->roots, parent.value);
    return root && root->kind == 0;
}

// native.rs:393-398
bool dialogs_turns(const struct dialogs *self, const struct snapshot_snapshot *_scene, uint32_t _node) {
#if EXACT_POPOVER_SIDE
    if (snapshot_snapshot_parent(_scene, _node).some)
        return false;
    EACH (r, self->roots)
        if (r->value.side > 4)
            return true;
    return false;
#else
    (void)self;
    (void)_scene;
    (void)_node;
    return false;
#endif
}

// native.rs:402-454
bool dialogs_independent(const struct dialogs *self, const struct snapshot_snapshot *scene, uint32_t node,
                         const struct dialog_entry *next) {
    if (dialogs_turns(self, scene, node))
        return false;
    // A term can enter or leave a list whose own facts stay the same.
#if EXACT_INVOKERS
    if (dialogs_in_details(self, scene, node))
        return false;
#endif
    // A named box can enter or leave far from the popover it places.
#if EXACT_POPOVER_ANCHOR
    struct slice_option_x2_option names_now = next ? next->names : (struct slice_option_x2_option){};
    if (!slice_option_x2_option_equal(native_names_at(self, node), names_now))
        return false;
#endif
    struct properties_properties_bool_pair_option part_now =
        next ? next->part : (struct properties_properties_bool_pair_option){};
    if (UIKIT_BAR_MENUS && part_now.some) {
        struct scene_delta_text_option id = menus_context_id(&part_now.value.first);
        if (id.some) {
            const struct properties_properties_bool_pair *old =
                u32_properties_properties_bool_pair_map_get(self->parts, node);
            struct scene_delta_text_option old_id =
                old ? menus_context_id(&old->first) : (struct scene_delta_text_option){};
            if (!scene_delta_text_option_equal(old_id, id))
                return false;
        }
    }
    struct slice_option id_now = next ? next->id : (struct slice_option){};
    if (!slice_option_equal(native_id_at(self, node), id_now) || (next && next->root.some)
        || (dialogs_in_dialog(self, scene, node)
            && (!next || !dialogs_suppression_checkbox(self, scene, node))))
        return false;
    if (part_now.some) {
        const struct set *columns = properties_properties_carried(&part_now.value.first);
        if (columns
            && (native_prop(columns, GENERATED_PROP_ID_COMMANDFOR)
                || native_prop(columns, GENERATED_PROP_ID_COMMAND)
                || native_prop(columns, GENERATED_PROP_ID_POPOVERTARGET)
#if EXACT_INVOKERS
                || native_prop(columns, GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS)
                || native_prop(columns, GENERATED_PROP_ID_ACCESSIBILITY_DETAILS)
#endif
#if EXACT_INTEREST
                || native_prop(columns, GENERATED_PROP_ID_INTERESTFOR)
#endif
                    ))
            return false;
    }
    return true;
}

// native.rs:458-468
bool dialogs_keeps_dialog(const struct dialogs *self, const struct snapshot_snapshot *scene, uint32_t node,
                          const struct dialog_entry *next) {
    if (!EXACT_HOST_APPKIT || dialogs_turns(self, scene, node))
        return false;
    if (!dialog_root_option_equal(native_root_at(self, node), next->root))
        return false;
    if (!slice_option_equal(native_id_at(self, node), next->id))
        return false;
    if (!properties_properties_bool_pair_option_equal(native_part_at(self, node), next->part))
        return false;
    uint32_t roots_on_path = 0;
    for (struct u32_option x = {true, node}; x.some; x = snapshot_snapshot_parent(scene, x.value))
        roots_on_path += u32_dialog_root_map_has(self->roots, x.value);
    return roots_on_path < 2;
}

// native.rs:470-484
struct context_menu_option dialogs_menu_for(const struct dialogs *self, const struct snapshot_snapshot *scene,
                                            uint32_t node, const struct dialog_entry *entry) {
    if (UIKIT_BAR_MENUS) {
        if (!entry->part.some)
            return (struct context_menu_option){};
        const struct properties_properties *props = &entry->part.value.first;
        if (!menus_context_id(props).some)
            return (struct context_menu_option){};
        const struct context_menu_slice_pair *row =
            u64_context_menu_slice_pair_map_get(context_menu_of(&scene->sides), node);
        if (!row)
            return (struct context_menu_option){};
        struct context_menu menu = row->first;
        menu.menu_order = menus_menu_order(props);
        return (struct context_menu_option){true, menu};
    }
    if (!entry->part.some)
        return (struct context_menu_option){};
    return native_context_menu(self, node, &entry->part.value.first);
}
#endif
