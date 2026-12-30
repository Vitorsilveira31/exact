// engine/core-engine/src/publication_helpers.rs
#include "core-engine.h"

#if EXACT_NATIVE
// publication_helpers.rs:20-22
const struct scene_tables *helpers_projection_as_ref(const struct helpers_projection *self) {
    return &self->tables;
}
#endif

#if EXACT_NATIVE
// The table of the scene side of view margins, which `publication_side` takes with the row.
static const struct side *view_margins_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_VIEW_MARGINS)
            return side;
    }
    UNREACHABLE("scene table without a side");
}
#endif

#if EXACT_NATIVE
// publication_helpers.rs:26-43
void helpers_route_insets(uint32_t node, struct scene_sides *sides, struct f32_x4 edges,
                          bool ignores_bottom) {
    bool fresh = false;
    struct scene_controller_margins_slice_pair *row =
        u64_scene_controller_margins_slice_pair_map_entry(&sides->controller_margins, node, &fresh);
    if (fresh)
        row->first = scene_controller_margins_new(node, 0);
    struct scene_controller_margins *policy = &row->first;
    policy->ignores_bottom = ignores_bottom;
    policy->additional_top = edges.at[0];
    policy->additional_right = edges.at[1];
    policy->additional_bottom = edges.at[2];
    policy->additional_left = edges.at[3];
}

// publication_helpers.rs:48-64
void helpers_mount_view_reader(const struct core_session *core, struct slot_id slot, uint32_t node,
                               struct scene_sides *sides) {
    struct layout_driver *driver = core_session_layout_driver(core);
    struct slot_id_view_regions_map_option regions =
        driver ? driver->view_regions(driver->self) : (struct slot_id_view_regions_map_option){};
    const struct view_regions *region =
        regions.some ? slot_id_view_regions_map_get(regions.value, slot) : nullptr;
    if (region && region->edges != 0) {
        struct view_margins margins = view_margins_new(node, 0, 0, 0, 0.f, 0.f, 0.f, 0.f);
        publication_side(view_margins_side(), sides, &margins);
    }
}
#endif

// publication_helpers.rs:98-116
// Whether the control at `id` is the one whose press `owner` declares.
static bool place_press_owns(struct publication_sites *self, const struct core_session *core,
                             struct slot_id id, uint32_t owner) {
    struct scene_kind_sites_site_pair_option site = publication_sites_site(self, core, id);
    return site.some && site.value.second.declaration == owner;
}

#if EXACT_NATIVE
void publication_sites_place_press(struct publication_sites *self, struct scene_sides *sides, uint32_t node,
                                   const struct core_session *core, struct slot_id id, uint32_t owner) {
    struct press_feedback_slice_pair *row =
        u64_press_feedback_slice_pair_map_get(sides->press_feedback, node);
    // The box, then each ancestor up to the root. `up` counts the steps to the first one owned by `owner`.
    struct slot_id at = id;
    uint32_t up = 0;
    while (!place_press_owns(self, core, at, owner)) {
        struct layout_output_option output = core_session_layout_output(core, at);
        if (!output.some || !output.value.parent.some)
            return;
        at = output.value.parent.value;
        up++;
    }
    if (row)
        row->first.flags |= up << UP_SHIFT;
}

// publication_helpers.rs:119-138
bool publication_sites_publish_controls(struct publication_sites *self, struct helpers_projection *projection,
                                        const struct core_session *core, const struct node_numbers *numbers,
                                        const struct routing_entries *entries, struct slice *error) {
    struct native_tables_option links =
        self->native ? (struct native_tables_option){true, *self->native} : (struct native_tables_option){};
    if (!helpers_projection_publish_bars_and_dialogs(projection, core, numbers, entries->pushed, self->plan,
                                                     self->dialogs, links, error))
        return false;
    const struct core_engine_navigation_navigation *nav =
        navigation_with_bar_4294967295_core_engine_navigation_navigation_ref(
            projection->nav.some ? &projection->nav.value : nullptr);
    if (nav) {
        struct reader_projection reader = core_session_reader(core);
        publication_sites_publish_tab_bars(self, &reader, numbers, &projection->tables, nav->tabbed);
    }
    return true;
}
#endif

// The site of a repeated declaration, read from the plan.
static struct scene_kind_sites_site_pair_option publication_sites_repeated_read(
    struct publication_sites *self, uint32_t declaration) {
    struct sites_site site = sites_site_with_styles(self->plan, declaration, nullptr, self->clips);
    struct scene_kind_sites_site_pair pair = {};
    struct core_fault error = {};
    if (!publication_sites_kind(self->plan, site, nullptr, self->hidden_text, &pair, &error))
        return (struct scene_kind_sites_site_pair_option){};
    return (struct scene_kind_sites_site_pair_option){true, pair};
}

// publication_helpers.rs:140-183
struct scene_kind_sites_site_pair_option publication_sites_repeated_site(struct publication_sites *self,
                                                                         uint32_t declaration) {
    if (declaration == VIEW) {
        struct sites_site view = {.declaration = declaration, .node_type = GENERATED_NODE_TYPE_VIEW};
        return (struct scene_kind_sites_site_pair_option){true, {SCENE_KIND_BOX, view}};
    }
    // Only declaration facts are shared. A control's live role and value
    // still select its kind each time the row is projected.
    // The cache is on in this program, since `SELECT` includes `WINDOWS`.
#if EXACT_NATIVE || EXACT_HOST_APPKIT || EXACT_LINUX
#if EXACT_HOST_APPKIT || EXACT_LINUX
    struct u32_scene_kind_sites_site_pair_option_map *cache = &self->repeated;
#else
    struct u32_scene_kind_sites_site_pair_option_map *cache = self->repeated;
#endif
    if (!cache)
        return publication_sites_repeated_read(self, declaration);
    bool fresh = false;
    struct scene_kind_sites_site_pair_option *value =
        u32_scene_kind_sites_site_pair_option_map_entry(cache, declaration, &fresh);
    if (fresh)
        *value = publication_sites_repeated_read(self, declaration);
    return *value;
#else
    return publication_sites_repeated_read(self, declaration);
#endif
}

// publication_helpers.rs:186-200
uint32_t helpers_header_flags(const struct plan *plan, struct sites_site site, const struct text_node *row) {
    if (row->layout.some && layout_output_sticky_top_edge(row->layout.value) && site.declaration != VIEW
        && sites_site_section_header(plan, site.declaration))
        return STICKYTOPHEADER;
    return 0;
}

// publication_helpers.rs:202-207
bool helpers_custom_segments(uint32_t role, const struct text_node *row) {
    return (role == SCENE_ROLE_RADIOGROUP || role == SCENE_ROLE_TABLIST) && row->layout.some
           && (row->layout.value.appearance & 3) == 2;
}

// publication_helpers.rs:225-232
bool helpers_read_only_picker(enum scene_kind kind, const struct properties_properties *properties) {
    if (!PICKERS
        || (kind != SCENE_KIND_DATE && kind != SCENE_KIND_TIME && kind != SCENE_KIND_DATE_TIME_LOCAL))
        return false;
    struct bool_option editable = properties_properties_flag(properties, GENERATED_PROP_ID_EDITABLE);
    return editable.some && !editable.value;
}

// publication_helpers.rs:234-254
uint32_t helpers_editor_flags(enum scene_kind kind, const struct text_node *row) {
    if (helpers_read_only_picker(kind, &row->properties)) {
        return EXACT_ANDROID_CANVAS ? FIELDREADONLY : FLAG_DISABLED;
    }
    if (kind != SCENE_KIND_FIELD)
        return 0;
    struct scene_delta_text_option semantic_tag =
        properties_properties_string(&row->properties, STRING_PROPERTY_SEMANTIC_TAG);
    bool multiline = semantic_tag.some && slice_is(semantic_tag.value.value, "textarea");
    // The low two bits hold the computed appearance, including an implied
    // none when an authored background or border resolves to transparent.
    bool bare = row->layout.some && (row->layout.value.appearance & 3) == 2;
    return (multiline * FIELDMULTILINE) | (bare * FIELDBARE);
}

// publication_helpers.rs:268-270
bool helpers_keyed_holds(const struct helpers_keyed *self, uint32_t node) {
    return u32_u64_u32_pair_map_has(self->nodes, node) || u32_set_has(self->backs, node);
}

// publication_helpers.rs:271-278
void helpers_keyed_walked_with_key(struct helpers_keyed *self, const struct host_row *host,
                                   struct u64_option key) {
    if (helpers_has_back_action(&host->row))
        u32_set_add(&self->backs, host->node);
    if (key.some && host->outlet.some)
        helpers_keyed_put(self, host->node,
                          (struct u64_u32_pair_option){true, {key.value, host->outlet.value}});
}

// publication_helpers.rs:280-295
void helpers_keyed_put(struct helpers_keyed *self, uint32_t node, struct u64_u32_pair_option keyed) {
    struct u64_u32_pair old = {};
    if (u32_u64_u32_pair_map_remove(&self->nodes, node, &old)) {
        struct u32_set *set = u64_u32_set_map_get(self->by_key, old.first);
        if (!set)
            UNREACHABLE("a keyed node is listed by key");
        u32_set_remove(set, node);
        if (set->count == 0)
            u64_u32_set_map_remove(&self->by_key, old.first, nullptr);
    }
    if (keyed.some) {
        u32_u64_u32_pair_map_put(&self->nodes, node, keyed.value);
        struct u32_set *set = u64_u32_set_map_entry(&self->by_key, keyed.value.first, nullptr);
        u32_set_add(set, node);
    }
}

// publication_helpers.rs:299-304
bool helpers_is_split_placeholder(const struct text_node *row) {
    struct set *carried = properties_properties_carried(&row->properties);
    if (!carried)
        return false;
    const struct columns_value *value = carried->get(carried->self, GENERATED_PROP_ID_NAVIGATION_SPLIT);
    return value && value->kind == COLUMNS_VALUE_STR && slice_is(value->str.value, "placeholder");
}

// publication_helpers.rs:306-310
bool helpers_has_back_action(const struct text_node *row) {
    return properties_properties_string(&row->properties, STRING_PROPERTY_NAVIGATION_BACK).some;
}

// publication_helpers.rs:313-319
bool helpers_navigates(const struct text_node *row) {
    return properties_properties_string(&row->properties, STRING_PROPERTY_NAVIGATION_KEY).some
           || helpers_has_back_action(row) || helpers_is_split_placeholder(row);
}

// The text of a fault's Debug form: its variant's name.
static struct slice publication_fault_debug(struct core_fault fault) {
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
    // Its Debug form prints the layout refusal's key too, and no C form of that exists.
    if (fault.kind == CORE_FAULT_LAYOUT_REFUSED)
        UNREACHABLE("the Debug form of a layout refusal");
    return NAMES[fault.kind];
}

// publication_helpers.rs:321-323
struct slice helpers_fault(struct core_fault e) {
    return format("published scene: {}", publication_fault_debug(e));
}

// The catalogue assigns table numbers in visitor order.
static int removal_by_table_key(const void *a, const void *b) {
    const struct removal *x = a, *y = b;
    if (x->table != y->table)
        return x->table < y->table ? -1 : 1;
    if (x->key != y->key)
        return x->key < y->key ? -1 : 1;
    return 0;
}

// publication_helpers.rs:325-328
void helpers_sort_removals(struct removal_list *removals) {
    SORT(removals, removal_by_table_key);
}

// The `table_work().count` closure of the comparisons: each adds one compared entry.
static void count_entries_compared(void *context, struct table_counters *counts) {
    (void)context;
    counts->entries_compared += 1;
}

// Counts one comparison of a row's `id` with `id`, as the Rust closure does, and compares them.
static int compare_row_id(const struct core_session *core, const struct text_node *row, struct slot_id id) {
    table_work_table_work_count(core_session_table_work(core), count_entries_compared, nullptr);
    return slot_id_order(&row->id, &id);
}

#if EXACT_NATIVE || EXACT_TIER2_TEXT
// publication_helpers.rs:332-338
// `binary_search_by` in its current form: the comparisons, and so the count, are the Rust ones.
bool helpers_is_updated(const struct core_session *core, struct text_node_list rows, struct slot_id id) {
    uint32_t size = rows.count;
    if (size == 0)
        return false;
    uint32_t base = 0;
    while (size > 1) {
        uint32_t half = size / 2;
        uint32_t mid = base + half;
        if (compare_row_id(core, &rows.at[mid], id) <= 0)
            base = mid;
        size -= half;
    }
    return compare_row_id(core, &rows.at[base], id) == 0;
}
#endif

// publication_helpers.rs:341-380
struct slot_id_stacking_inputs_pair_list_option publication_sites_check_stacking_updates(
    struct publication_sites *self, const struct core_plan_paint_reader *core,
    const struct node_numbers *numbers, const struct helpers_projection *last,
    struct text_node_list updates) {
    if (!self->stacking || !last->stacking_inputs)
        return (struct slot_id_stacking_inputs_pair_list_option){true, {}};
    const struct scene_stacking_retained_slot_id *inputs = last->stacking_inputs;
    const struct core_session *session = core_plan_paint_reader_deref(core);
    struct reader_projection reader = core_session_reader(session);
    struct slot_id_stacking_inputs_pair_list changed = {};
    EACH (row, updates) {
        struct stacking_inputs_option held = scene_stacking_retained_slot_id_get(inputs, row->id);
        if (!held.some)
            continue;
        struct scene_kind_sites_site_pair_option site = publication_sites_site(self, session, row->id);
        if (!site.some)
            return (struct slot_id_stacking_inputs_pair_list_option){};
        struct stacking_inputs next =
            publication_sites_stacking_inputs(core, row, site.value.first, site.value.second);
        if (stacking_inputs_equal(next, held.value))
            continue;
        if (!numbers || !stacking_inputs_own_eq(next, held.value))
            return (struct slot_id_stacking_inputs_pair_list_option){};
        struct size_option index = published_rows_index(&last->rows, row->id);
        if (!index.some)
            return (struct slot_id_stacking_inputs_pair_list_option){};
        struct u32_list children = last->tables.items.at[index.value].children;
        EACH (child, children) {
            struct slot_id_option id = node_numbers_id(numbers, *child);
            if (!id.some)
                return (struct slot_id_stacking_inputs_pair_list_option){};
            struct scene_kind_sites_site_pair_option child_site =
                publication_sites_site(self, session, id.value);
            if (!child_site.some)
                return (struct slot_id_stacking_inputs_pair_list_option){};
            struct text_node_option item = reader_projection_get(&reader, id.value);
            if (!item.some)
                return (struct slot_id_stacking_inputs_pair_list_option){};
            if (stacking_child_reads_item(core, &item.value, child_site.value.second))
                return (struct slot_id_stacking_inputs_pair_list_option){};
        }
        struct slot_id_stacking_inputs_pair change = {row->id, next};
        PUSH(&changed, change);
    }
    return (struct slot_id_stacking_inputs_pair_list_option){true, changed};
}
