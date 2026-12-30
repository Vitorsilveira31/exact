// engine/core-plan/src/state/list/feedback.rs
#include "../../core-plan.h"
#include "authored.h"

static struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option state_session_locate_row(
    struct state_session *self, struct slice list_id, const struct plan_value *key,
    const struct plan_value *outer);
static struct size_size_section_triple_option state_session_find_in_sections(struct state_session *self,
                                                                             struct list_list *list,
                                                                             struct size_range sections,
                                                                             struct slice ident);
bool state_session_seek_row(struct state_session *self, struct slice list_id, const struct plan_value *key,
                            struct slice block, const struct plan_value *outer, struct f64_option offset,
                            enum seek how, struct slot_id_f64_option_pair_option *out,
                            struct action_fault_u32_event_error_trap *error);
static bool state_session_seek_position(struct state_session *self, struct slot_id slot, size_t pos,
                                        struct size_option inside, struct slice block,
                                        struct f64_option offset, enum seek how,
                                        struct slot_id_f64_option_pair_option *out,
                                        struct action_fault_u32_event_error_trap *error);

// The closure of `seek_position` that gives the offset of the row, captured by value.
struct seek_target {
    struct slot_id slot;
    size_t pos;
    struct size_option inside;
    struct slice block;
    struct f64_option offset;
    bool force;
    struct f64_option start;
};

// feedback.rs:46-49
double feedback_extent(const struct size_index *index, const struct scroll_port *port) {
    double top = (double)port->padding.at[0];
    double bottom = (double)port->padding.at[2];
    return size_index_total_height(index) + top + bottom;
}

// feedback.rs:41-43
double feedback_physical_max(const struct size_index *index, const struct scroll_port *port) {
    return fmax(feedback_extent(index, port) - (double)port->height, 0.0);
}

// feedback.rs:51-53
double feedback_row_width(const struct scroll_port *port) {
    return fmax((double)port->width - (double)port->padding.at[1] - (double)port->padding.at[3], 0.0);
}

// feedback.rs:62-72
struct window_reader_option window_reader_new(struct state_state *state) {
    if (!state || !state->region.some)
        return (struct window_reader_option){};
    struct mounted_region *region = &state->region.value;
    const struct windows *windows = mounted_region_windows(region);
    if (windows)
        return (struct window_reader_option){true, {.kind = WINDOW_READER_FOREST, .forest = windows}};
    if (!region->rows.some)
        return (struct window_reader_option){};
    struct any rows = region->rows.value.second;
    if (!rows.at || rows.kind != ANY_LIST_LIST)
        return (struct window_reader_option){};
    return (struct window_reader_option){
        true, {.kind = WINDOW_READER_SINGLE, .single = {region->position.parent, rows.at, &region->live}}};
}

// feedback.rs:74-79
struct list_list_ref_instances_instances_plan_value_ref_pair_option window_reader_get(
    struct window_reader self, struct slot_id id) {
    if (self.kind == WINDOW_READER_SINGLE) {
        if (!slot_id_equal(self.single.first, id))
            return (struct list_list_ref_instances_instances_plan_value_ref_pair_option){};
        return (struct list_list_ref_instances_instances_plan_value_ref_pair_option){
            true, {self.single.second, self.single.third}};
    }
    const struct forest_window *w = windows_get(self.forest, id);
    if (!w)
        return (struct list_list_ref_instances_instances_plan_value_ref_pair_option){};
    return (struct list_list_ref_instances_instances_plan_value_ref_pair_option){
        true, {(struct list_list *)&w->list, &w->live}};
}

// feedback.rs:81-86
struct scroll_placement_request_option window_reader_request(struct window_reader self, struct slot_id id) {
    if (EXACT_WASM)
        return (struct scroll_placement_request_option){};
    struct list_list_ref_instances_instances_plan_value_ref_pair_option found = window_reader_get(self, id);
    if (!found.some)
        return (struct scroll_placement_request_option){};
    return planner_pending(&found.value.first->placement.planner);
}

// feedback.rs:88-93
bool window_reader_counts(struct window_reader self, struct slot_id id) {
    if (EXACT_WASM)
        return false;
    struct list_list_ref_instances_instances_plan_value_ref_pair_option found = window_reader_get(self, id);
    return found.some && core_plan_placement_placement_counts(&found.value.first->placement);
}

// feedback.rs:95-98
struct u32_option window_reader_total_count(struct window_reader self, struct slot_id id) {
    struct list_list_ref_instances_instances_plan_value_ref_pair_option found = window_reader_get(self, id);
    if (!found.some)
        return (struct u32_option){};
    size_t len = list_list_len(found.value.first);
    return (struct u32_option){true, len > UINT32_MAX ? UINT32_MAX : (uint32_t)len};
}

// feedback.rs:100-105
struct u32_option window_reader_generation(struct window_reader self, const struct core_session *core,
                                           struct slot_id id) {
    if (self.kind == WINDOW_READER_FOREST)
        return windows_generation(self.forest, core, id);
    const uint32_t *generation = slot_id_u32_map_get(self.single.second->mounts->live, id);
    return generation ? (struct u32_option){true, *generation} : (struct u32_option){};
}

// feedback.rs:109-114
struct window_reader_option state_session_window_reader(struct state_session *self) {
    return window_reader_new(mounted_state_as_ref(&self->state));
}

// Whether a node, or one of the nodes that enclose it, is an arm.
static bool node_chain_has_arm(const struct plan *p, struct nodes_row node) {
    for (;;) {
        if (node.arm.some)
            return true;
        if (!node.parent.some)
            return false;
        node = plan_node(p, node.parent.value);
    }
}

// feedback.rs:116-133
struct window_reader_option state_session_unnamed_windows(struct state_session *self) {
    struct window_reader_option windows = state_session_window_reader(self);
    if (!windows.some)
        return (struct window_reader_option){};
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->region.some)
        return (struct window_reader_option){};
    struct mounted_region *region = &state->region.value;
    // A row can mount a different arm later. Look for declarations,
    // including descendants of a component or a slot fill.
    if (!region->row_names.some) {
        bool named = false;
        for (uint32_t n = 0; n < self->plan->nodes.count && !named; n++) {
            struct nodes_row node = self->plan->nodes.at[n];
            bool test_id = false;
            for (uint32_t b = node.bindings.start; b < node.bindings.start + node.bindings.len && !test_id;
                 b++)
                test_id = bindings_row_is_prop(plan_binding(self->plan, b), GENERATED_PROP_ID_TEST_ID);
            named = test_id && node_chain_has_arm(self->plan, node);
        }
        region->row_names = (struct bool_option){true, named};
    }
    return region->row_names.value ? (struct window_reader_option){} : windows;
}

// feedback.rs:135-137
struct slot_id_list_list_ref_pair_list state_session_mounted_lists(struct state_session *self) {
    return window_reader_lists(state_session_window_reader(self));
}

// feedback.rs:141-150
struct slot_id_list_list_ref_pair_list window_reader_lists(struct window_reader_option reader) {
    struct slot_id_list_list_ref_pair_list out = {};
    if (!reader.some)
        return out;
    if (reader.value.kind == WINDOW_READER_SINGLE) {
        PUSH(&out,
             ((struct slot_id_list_list_ref_pair){reader.value.single.first, reader.value.single.second}));
        return out;
    }
    EXTEND(&out, windows_lists(reader.value.forest));
    return out;
}

// feedback.rs:154-156
struct list_list *state_session_list(struct state_session *self, struct slot_id id) {
    struct window_reader_option reader = state_session_window_reader(self);
    if (!reader.some)
        return nullptr;
    struct list_list_ref_instances_instances_plan_value_ref_pair_option found =
        window_reader_get(reader.value, id);
    return found.some ? found.value.first : nullptr;
}

// feedback.rs:159-168
bool state_session_drops_several(struct state_session *self, struct slot_id id) {
    struct u32_plan_value_list_instances_context_plan_value_triple handler = {};
    struct action_fault_u32_event_error_trap error = {};
    if (!state_session_invocation(self, id, EVENT_KIND_REORDERDROP, (struct plan_value_option){}, &handler,
                                  &error))
        return false;
    const struct actions_row *action = plan_action(self->plan, handler.first);
    // `params.nth(args.len())`: the parameter that follows the arguments the action takes.
    if (handler.second.count >= action->params.len)
        return false;
    const struct params_row *param = plan_param(self->plan, action->params.start + handler.second.count);
    return plan_type(self->plan, param->ty)->kind == TYPE_KIND_LIST;
}

// The identities of the rows of `rows` in the index, in their order, skipping any that are gone.
static struct slice_list reorder_moved(const struct size_index *index, struct size_list rows) {
    struct slice_list moved = {};
    for (size_t i = 0; i < rows.count; i++) {
        struct slice_option key = size_index_key(index, rows.at[i]);
        if (key.some)
            PUSH(&moved, key.value);
    }
    return moved;
}

// Whether a sorted list holds `item`, as `binary_search` finds it.
static bool size_list_holds_sorted(struct size_list rows, size_t item) {
    size_t lo = 0, hi = rows.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (rows.at[mid] == item)
            return true;
        if (rows.at[mid] < item)
            lo = mid + 1;
        else
            hi = mid;
    }
    return false;
}

// feedback.rs:174-204
struct slice_list_slice_option_pair_option state_session_reorder_drop(
    struct state_session *self, struct slot_id source, struct slot_id target, struct slice item,
    struct slice_option before, bool several) {
    struct list_list *list = state_session_list(self, source);
    if (!list)
        return (struct slice_list_slice_option_pair_option){};
    const struct size_index *index = list->index;
    struct size_option at = size_index_position(index, item);
    if (!at.some)
        return (struct slice_list_slice_option_pair_option){};
    // A list whose own action takes one key lifts one row.
    several = several && state_session_drops_several(self, source);
    struct size_list_option with = {};
    if (several)
        with = state_session_selected_with(self, list, at.value);
    struct size_list rows = with.some ? with.value : (struct size_list){};
    if (!with.some)
        PUSH(&rows, at.value);
    if (!slot_id_equal(source, target)) {
        struct list_list *other = state_session_list(self, target);
        if (!other)
            return (struct slice_list_slice_option_pair_option){};
        const struct size_index *target_index = other->index;
        bool lands = !before.some || size_index_position(target_index, before.value).some;
        struct slice_list moved = reorder_moved(index, rows);
        for (uint32_t i = 0; lands && i < moved.count; i++)
            lands = !size_index_position(target_index, moved.at[i]).some;
        if (!lands)
            return (struct slice_list_slice_option_pair_option){};
        return (struct slice_list_slice_option_pair_option){true, {moved, before}};
    }
    struct size_option to = before.some ? size_index_position(index, before.value)
                                        : (struct size_option){true, size_index_len(index)};
    if (!to.some)
        return (struct slice_list_slice_option_pair_option){};
    size_t at_to = to.value;
    // Only a row that stays can be the one in front of which the others land.
    while (size_list_holds_sorted(rows, at_to))
        at_to++;
    size_t first = rows.at[0], end = rows.at[rows.count - 1] + 1;
    if (end - first == rows.count && at_to == end)
        return (struct slice_list_slice_option_pair_option){};
    return (struct slice_list_slice_option_pair_option){
        true, {reorder_moved(index, rows), size_index_key(index, at_to)}};
}

// feedback.rs:212-219
void state_session_list_remember_reorder_drop(struct state_session *self, struct slot_id id,
                                              struct slice_set rows) {
    struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
        state_session_window_mut(self, id);
    if (window.some)
        window.value.first->pending_reorder_drop = (struct slice_set_option){true, rows};
}

// feedback.rs:223-225
struct slot_id_list state_session_virtualized_list_slots(struct state_session *self) {
    struct slot_id_list out = {};
    struct slot_id_list_list_ref_pair_list mounted = state_session_mounted_lists(self);
    EACH (pair, mounted)
        PUSH(&out, pair->first);
    return out;
}

// feedback.rs:282-289
struct list_rows_option state_session_list_rows(struct state_session *self, struct slot_id id) {
    struct list_list *list = state_session_list(self, id);
    if (!list)
        return (struct list_rows_option){};
    return (struct list_rows_option){true, {list_list_len(list), list->options.follow_end ? END_SLACK : 0.}};
}

// feedback.rs:292-294
struct f64_option state_session_list_shift(struct state_session *self, struct slot_id id) {
    struct list_list *list = state_session_list(self, id);
    return list ? (struct f64_option){true, list->anchor_shift} : (struct f64_option){};
}

// feedback.rs:299-303
bool state_session_seek_window_by_id(struct state_session *self, struct slice list_id,
                                     const struct plan_value *key, bool *out,
                                     struct action_fault_u32_event_error_trap *error) {
    struct slot_id_f64_option_pair_option found = {};
    if (!state_session_seek_row(self, list_id, key, TEXT("start"), nullptr, (struct f64_option){},
                                SEEK_PREPARED, &found, error))
        return false;
    *out = found.some;
    return true;
}

// Whether the row a list holds is enclosed by the key `key`: its last declared
// occurrence, of a node, a slot or a block, is that key.
static bool list_enclosed_by(const struct list_list *list, struct slice key) {
    struct slice last = {};
    bool found = false;
    EACH (occurrence, template_occurrences(list->site->node)) {
        if (slice_starts(*occurrence, TEXT("n:")) || slice_starts(*occurrence, TEXT("s:"))
            || slice_starts(*occurrence, TEXT("b:"))) {
            last = *occurrence;
            found = true;
        }
    }
    return found && slice_equal(last, key);
}

// The text of a scene name, compared with the id that a seek names.
static bool name_is(void *context, struct slice name) {
    return slice_equal(name, *(const struct slice *)context);
}

// feedback.rs:338-375
// The list and the row that a key names. A key can also name a row inside a section, whose own
// key `outer` can give.
static struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option state_session_locate_row(
    struct state_session *self, struct slice list_id, const struct plan_value *key,
    const struct plan_value *outer) {
    struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option none = {};
    struct slice_option identity = core_regions_key_identity(key);
    if (!identity.some)
        return none;
    struct slice ident = identity.value;
    struct slice owner = {};
    if (outer) {
        struct slice_option outer_identity = core_regions_key_identity(outer);
        if (!outer_identity.some)
            return none;
        owner = outer_identity.value;
    }
    struct reader_projection reader = core_session_reader(&self->core);
    struct slot_id_list_list_ref_pair_list mounted = state_session_mounted_lists(self);
    EACH (pair, mounted) {
        struct text_node_option node = reader_projection_get(&reader, pair->first);
        if (!node.some)
            continue;
        struct scene_delta_text_option name =
            properties_properties_string(&node.value.properties, STRING_PROPERTY_ID);
        if (!name.some || !scene_delta_text_with_str_bool(&name.value, name_is, &list_id))
            continue;
        struct list_list *list = pair->second;
        bool enclosed = !outer || list_enclosed_by(list, owner);
        struct size_option row = size_index_position(list->index, ident);
        if (row.some && enclosed)
            return (struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option){
                true, {pair->first, list, row.value, {}}};
        struct size_range sections = {0, list_list_len(list)};
        if (outer) {
            struct size_option owner_row = size_index_position(list->index, owner);
            if (owner_row.some)
                sections = (struct size_range){owner_row.value, owner_row.value + 1};
            else if (!enclosed)
                continue;
        }
        struct size_size_section_triple_option found =
            state_session_find_in_sections(self, list, sections, ident);
        if (!found.some)
            continue;
        return (struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option){
            true, {pair->first, list, found.value.first, {true, {found.value.second, found.value.third}}}};
    }
    return none;
}

// The publisher of the rows that `find_in_sections` reads: each field of a row, as the rows of
// the list publish it.
struct find_publish {
    const struct plan *plan;
    const struct column_link *columns;
    struct operands *styles;
    const struct session_theme *theme;
    const struct description_margins *descriptions;
};

static bool find_publish_field(void *context, struct properties_field field, struct core_turn *turn,
                               struct slot_id node, const struct plan_value *value,
                               struct core_fault *error) {
    const struct find_publish *p = context;
    // The refusal cell is local to the call, and nothing in it reads that cell.
    struct u32_option refused = {};
    return field_repeated(p->plan, p->columns, p->styles, p->theme, p->descriptions, &refused, field, turn,
                          node, value, error);
}

// The row of `sections` that holds `ident`: the first row whose section has it, with its position
// in that section. A row that cannot be read is skipped.
struct find_row {
    struct list_list *list;
    const struct rows_program *program;
    const struct plan *plan;
    struct size_range sections;
    struct slice ident;
};

static struct size_size_section_triple_option find_section_row(void *context, struct core_eval_scope *scope) {
    const struct find_row *f = context;
    for (size_t row = f->sections.start; row < f->sections.end; row++) {
        struct section_option section = {};
        struct trap error = {};
        if (!list_list_read_rows(f->list, row, f->program, f->plan, scope, &section, &error) || !section.some)
            continue;
        struct size_option at = section_position(&section.value, f->ident);
        if (at.some)
            return (struct size_size_section_triple_option){true, {row, at.value, section.value}};
    }
    return (struct size_size_section_triple_option){};
}

// feedback.rs:378-413
// Read the keys of each section until one has the row.
static struct size_size_section_triple_option state_session_find_in_sections(struct state_session *self,
                                                                             struct list_list *list,
                                                                             struct size_range sections,
                                                                             struct slice ident) {
    if (!sections_grouped(&list->sections))
        return (struct size_size_section_triple_option){};
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->region.some)
        return (struct size_size_section_triple_option){};
    struct mounted_region *region = &state->region.value;
    struct find_publish publish_context = {
        self->plan,           state_state_columns(state),
        self->styles,         state->theme.some ? &state->theme.value : nullptr,
        region->descriptions,
    };
    if (!region->kept_links.some)
        return (struct size_size_section_triple_option){};
    struct rows_program program =
        rows_program_new(state, region->kept_links.value, mounted_region_program(region), region->positions,
                         find_publish_field, &publish_context);
    struct size_plan_value_map changes = {};
    struct image image = image_new(0, state, changes);
    struct core_eval_scope scope = image_as_core_eval_scope(0, &image);
    struct find_row find = {list, &program, self->plan, sections, ident};
    return template_within_size_size_section_triple_option(list->site->frames, &scope, find_section_row,
                                                           &find);
}

#if EXACT_ENGINE_DEVELOPMENT
// A reveal can track movement only when both the viewport and the requested row have bounds.
struct slot_id_option state_session_authored_row(struct state_session *self, struct slice list_id,
                                                 const struct plan_value *key, const struct plan_value *outer) {
    struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option row =
        state_session_locate_row(self, list_id, key, outer);
    if (!row.some || !core_session_scroll_port(&self->core, row.value.first).some)
        return (struct slot_id_option){};
    struct list_list *list = row.value.second;
    struct size_section_ref_pair_option inside = {};
    if (row.value.fourth.some) {
        struct size_section_pair *pair = &row.value.fourth.value;
        inside = (struct size_section_ref_pair_option){true, {pair->first, &pair->second}};
    }
    if (!list_list_span(list, list->index, row.value.third, inside).some)
        return (struct slot_id_option){};
    return (struct slot_id_option){true, row.value.first};
}
#endif

// feedback.rs:415-434
bool state_session_seek_row(struct state_session *self, struct slice list_id, const struct plan_value *key,
                            struct slice block, const struct plan_value *outer, struct f64_option offset,
                            enum seek how, struct slot_id_f64_option_pair_option *out,
                            struct action_fault_u32_event_error_trap *error) {
    struct slot_id_list_list_ref_size_size_section_pair_option_tuple_option located =
        state_session_locate_row(self, list_id, key, outer);
    if (!located.some) {
        *out = (struct slot_id_f64_option_pair_option){};
        return true;
    }
    struct size_option inside = {};
    if (located.value.fourth.some) {
        struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
            state_session_window_mut(self, located.value.first);
        if (window.some)
            list_list_expect_section(window.value.first, located.value.third,
                                     located.value.fourth.value.second);
        inside = (struct size_option){true, located.value.fourth.value.first};
    }
    return state_session_seek_position(self, located.value.first, located.value.third, inside, block, offset,
                                       how, out, error);
}

// The row of the list that the seek means, as the mounted rows give it, when the row is mounted.
static struct slot_id_option seek_mounted(struct state_session *session, struct slot_id slot, size_t pos,
                                          struct size_option inside) {
    struct list_list *list = state_session_list(session, slot);
    if (!list)
        return (struct slot_id_option){};
    EACH (m, *list->mounted) {
        if (m->child.kind != CORE_PLAN_LIST_CHILD_ROW || m->child.row != pos)
            continue;
        if (!m->slot.some)
            return (struct slot_id_option){};
        if (!inside.some)
            return m->slot;
        const struct section *section = list_list_section(list, pos);
        if (!section)
            return (struct slot_id_option){};
        return section_slot(section, &session->core, m->slot.value, inside.value);
    }
    return (struct slot_id_option){};
}

// The offset that the seek moves the clip to: the row's top, and the offset past it.
static struct f64_option seek_target_at(struct state_session *session, const struct seek_target *t) {
    struct list_list *list = state_session_list(session, t->slot);
    if (!list)
        return (struct f64_option){};
    const struct size_index *index = list->index;
    struct scroll_port_option port = core_session_scroll_port(&session->core, t->slot);
    if (!port.some)
        return (struct f64_option){};
    struct size_section_ref_pair_option inside = {};
    if (t->inside.some) {
        const struct section *section = list_list_section(list, t->pos);
        if (section)
            inside = (struct size_section_ref_pair_option){true, {t->inside.value, section}};
    }
    struct f64_x2_option span = list_list_span(list, index, t->pos, inside);
    if (!span.some)
        return (struct f64_option){};
    double top = span.value.at[0] + (double)port.value.padding.at[0];
    double height = span.value.at[1] - top + (double)port.value.padding.at[0];
    if (!t->offset.some) {
        struct f64_x2 margins = {{0., 0.}};
        struct slot_id_option row = seek_mounted(session, t->slot, t->pos, t->inside);
        if (row.some)
            margins = state_session_clearance(session, row.value, true);
        return state_session_landing(session, t->slot, t->block, t->start,
                                     (struct f64_x2){{top, top + height}}, margins);
    }
    double offset = t->offset.value;
    if (t->force || size_index_range_measured(index, (struct size_range){t->pos, t->pos + 1}))
        return state_session_reach(session, t->slot, top + offset);
    // An offset past an estimated row must not keep that row from mounting.
    double low = -(double)port.value.height;
    double clamped = offset < low ? low : offset > height ? height : offset;
    return state_session_reach(session, t->slot, top + clamped);
}

// The offset the seek settles to, for `settle_window`.
static struct f64_option seek_target_settle(void *context, struct state_session *session) {
    return seek_target_at(session, context);
}

// The top of the window's row, for `settle_window`.
static struct f64_option window_top_settle(void *context, struct state_session *session) {
    struct f64_f64_pair_option position =
        state_session_window_position(session, *(const struct slot_id *)context);
    return position.some ? (struct f64_option){true, position.value.first} : (struct f64_option){};
}

// feedback.rs:446-543
static bool state_session_seek_position(struct state_session *self, struct slot_id slot, size_t pos,
                                        struct size_option inside, struct slice block,
                                        struct f64_option offset, enum seek how,
                                        struct slot_id_f64_option_pair_option *out,
                                        struct action_fault_u32_event_error_trap *error) {
    bool force = how == SEEK_PREPARED;
    struct list_list *list = state_session_list(self, slot);
    if (!list) {
        *out = (struct slot_id_f64_option_pair_option){};
        return true;
    }
    // Whoever moves the window without a host aligns the row at its start.
    bool raw = force && !slice_in(block, "center", "end", "nearest");
    if (!offset.some && raw)
        offset = (struct f64_option){true, 0.};
    bool nearest = !force && !offset.some && slice_is(block, "nearest");
    struct f64_option start = state_session_clip_start(self, list);
    struct seek_target target = {slot, pos, inside, block, offset, force, start};
    bool prepared = !force && !state_session_window_preparation(self, slot).some;
    struct scroll_port_option scroll = core_session_scroll_port(&self->core, slot);
    float port = scroll.some ? scroll.value.height : 0.f;
    // UIKit's host measures the row again while it scrolls there.
    struct state_state *state = mounted_state_as_ref(&self->state);
    bool uikit = state && state->region.some && state->region.value.uikit;
    // A paint-only change can invalidate the measurements while the
    // laid-out rows still cover every clip in the quiet interval.
    bool quiet =
        nearest && start.some && list->remeasure && state_session_window_quiet_interval(self, slot).some;
    bool shown = seek_mounted(self, slot, pos, inside).some;
    struct f64_option at = seek_target_at(self, &target);
    struct list_list_mut_instances_instances_plan_value_mut_pair_option window =
        state_session_window_mut(self, slot);
    if (!at.some || !window.some) {
        *out = (struct slot_id_f64_option_pair_option){};
        return true;
    }
    list = window.value.first;
    core_plan_placement_placement_reveal(&list->placement, nearest);
    struct slice_option row = size_index_held_key(list->index, pos);
    const struct size_index *index = list->index;
    struct size_list mounted_rows = list_list_mounted_row_indices(list);
    struct size_option first =
        mounted_rows.count ? (struct size_option){true, mounted_rows.at[0]} : (struct size_option){};
    // A smooth reveal reports on its way, which brings in the rows it passes.
    // An instant one moves the clip before the next report.
    bool glides = how == SEEK_SMOOTH && list_list_glides_to(list, start, at.value, port);
    bool follows = glides && uikit;
    bool stands =
        prepared && (!list->remeasure || quiet) && shown && first.some
        && (quiet || list_list_rows_measured(list, index, (struct size_range){first.value, pos + 1}))
        && (glides || list_list_fills_port_at(list, index, at.value));
    if (follows || (glides && EXACT_HOST_APPKIT))
        list->placement.goal = row;
    if (follows) {
        // The reader still sees the rows around the clip, and the way to the row is measured
        // as the clip passes. Mount the row beside them.
        if (!stands && !state_session_settle_window(self, slot, window_top_settle, &slot, error))
            return false;
    } else if (force && !state_session_hostless_lists(self)) {
        struct window_feedback feedback = {};
        if (!state_session_report_window(self, slot, at.value, &feedback, error))
            return false;
    } else if (!stands) {
        if (!state_session_settle_window(self, slot, seek_target_settle, &target, error))
            return false;
    }
    struct slot_id_option mounted = seek_mounted(self, slot, pos, inside);
    if (mounted.some) {
        *out = (struct slot_id_f64_option_pair_option){true, {mounted.value, offset}};
        return true;
    }
    // The host needs a mounted row to carry the command out.
    struct f64_option shown_at = seek_target_at(self, &target);
    if (!force && offset.some && shown_at.some) {
        *out = state_session_row_at(self, slot, shown_at.value);
        return true;
    }
    *out = (struct slot_id_f64_option_pair_option){};
    return true;
}
