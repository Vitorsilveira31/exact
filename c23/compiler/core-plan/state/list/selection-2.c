// engine/core-plan/src/state/list/selection.rs
#include "../../core-plan.h"

#if CORE_PLAN_LIST_SELECTION

static bool staging_reconcile_list(struct staging *self, struct core_turn *turn,
                                   struct mounted_region *region, const struct sole_site *site,
                                   struct list_list *list, struct slice_u32_plan_value_map_map *locals,
                                   bool *out, struct rows_failure *error);
static bool staging_stage_bound(struct staging *self, struct core_turn *turn,
                                struct slice_u32_plan_value_map_map *locals, const struct sole_site *site,
                                uint32_t slot, struct plan_value value, struct core_fault *error);

static bool stage_bound_equal(void *context, const struct plan_value *a, const struct plan_value *b) {
    (void)context;
    return core_eval_equivalent(a, b);
}

static bool stage_bound_is(void *context, uint32_t id) {
    return id == *(const uint32_t *)context;
}

static bool stepped_takes(struct size_set before, bool (*refuses)(void *context, size_t), void *context,
                          size_t i) {
    return size_set_has(before, i) || !refuses(context, i);
}

// The nearest row beyond `from`, or from the edge of the list, that can be selected.
static struct size_option stepped_next(size_t len, struct size_set before,
                                       bool (*refuses)(void *context, size_t), void *context,
                                       struct size_option from, bool up) {
    if (up) {
        for (size_t i = from.some ? from.value : len; i-- > 0;)
            if (stepped_takes(before, refuses, context, i))
                return (struct size_option){true, i};
    } else {
        for (size_t i = from.some ? from.value + 1 : 0; i < len; i++)
            if (stepped_takes(before, refuses, context, i))
                return (struct size_option){true, i};
    }
    return (struct size_option){};
}

static struct size_option stepped_kept(struct size_option at, struct size_set before) {
    return at.some && size_set_has(before, at.value) ? at : (struct size_option){};
}

static struct size_option stepped_last(struct size_set set) {
    return set.count ? (struct size_option){true, set.at[set.count - 1]} : (struct size_option){};
}

// selection.rs:434-534
struct size_set_size_option_size_option_triple_option list_selection_stepped(
    const struct list_selection *self, struct selection_step step, struct size_set before,
    bool (*refuses)(void *context, size_t), void *context) {
    size_t len = list_list_len(self->list);
    bool single = self->binding.single;
    struct slice_option ends_option = plan_value_as_str(&self->anchor);
    struct slice ends = ends_option.some ? ends_option.value : (struct slice){};
    struct slice anchor_id = ends, lead_id = ends, before_id, after_id;
    if (slice_split_once(ends, TEXT("\0"), &before_id, &after_id)) {
        anchor_id = before_id;
        lead_id = after_id;
    }
    struct size_index *index = self->list->index;
    struct size_option anchor = stepped_kept(size_index_position(index, anchor_id), before);
    struct size_option lead = stepped_kept(size_index_position(index, lead_id), before);
    if (!lead.some)
        lead = stepped_last(before);

    struct size_set selected = {};
    struct size_option from = {}, end_lead = {};
    if (step.kind == SELECTION_STEP_TOGGLE && size_set_has(before, step.toggle)) {
        selected = size_set_clone(before);
        size_set_remove(&selected, step.toggle);
        from = end_lead = stepped_last(selected);
    } else if (single && step.kind != SELECTION_STEP_KEY) {
        size_t row = step.kind == SELECTION_STEP_ONLY     ? step.only
                     : step.kind == SELECTION_STEP_TOGGLE ? step.toggle
                                                          : step.range;
        selected = (struct size_set){};
        size_set_add(&selected, row);
        from = end_lead = (struct size_option){true, row};
    } else if (step.kind == SELECTION_STEP_ONLY) {
        selected = (struct size_set){};
        size_set_add(&selected, step.only);
        from = end_lead = (struct size_option){true, step.only};
    } else if (step.kind == SELECTION_STEP_TOGGLE) {
        selected = size_set_clone(before);
        size_set_add(&selected, step.toggle);
        from = end_lead = (struct size_option){true, step.toggle};
    } else if (step.kind == SELECTION_STEP_RANGE) {
        // The new range takes the place of the run that holds its first row.
        size_t row = step.range;
        struct size_option start = anchor.some ? anchor : lead;
        if (!start.some)
            start = stepped_next(len, before, refuses, context, (struct size_option){}, false);
        size_t first = start.some ? start.value : row;
        selected = size_set_clone(before);
        for (int pass = 0; pass < 2; pass++) {
            bool up = pass == 0;
            struct size_option at = {true, first};
            while (at.some && size_set_has(before, at.value)) {
                size_set_remove(&selected, at.value);
                at = stepped_next(len, before, refuses, context, at, up);
            }
        }
        size_t low = first < row ? first : row, high = first > row ? first : row;
        for (size_t i = low; i <= high; i++)
            if ((i == first && size_set_has(before, i)) || !refuses(context, i))
                size_set_add(&selected, i);
        from = (struct size_option){true, first};
        end_lead = (struct size_option){true, row};
    } else if (step.key == ALL && single) {
        return (struct size_set_size_option_size_option_triple_option){};
    } else if (step.key == ALL) {
        for (size_t i = 0; i < len; i++)
            if (!refuses(context, i))
                size_set_add(&selected, i);
        from = anchor;
        end_lead = stepped_last(selected);
    } else {
        bool up = step.key & UP;
        bool extend = step.key & KEYS_EXTEND && !single;
        struct size_option to = step.key & TO_END
                                    ? stepped_next(len, before, refuses, context, (struct size_option){}, !up)
                                    : stepped_next(len, before, refuses, context, lead, up);
        if (!to.some)
            to = lead;
        if (!to.some)
            return (struct size_set_size_option_size_option_triple_option){};
        if (lead.some && extend && (step.key & TO_END)) {
            size_t low = lead.value < to.value ? lead.value : to.value;
            size_t high = lead.value > to.value ? lead.value : to.value;
            for (size_t i = low; i <= high; i++)
                if (stepped_takes(before, refuses, context, i))
                    size_set_add(&selected, i);
            from = anchor;
            end_lead = to;
        } else if (lead.some && extend) {
            selected = size_set_clone(before);
            struct size_option behind =
                stepped_kept(stepped_next(len, before, refuses, context, lead, !up), before);
            struct size_option end = to;
            if (!behind.some && to.value != lead.value && size_set_has(before, to.value)) {
                size_set_remove(&selected, lead.value);
            } else {
                size_set_add(&selected, to.value);
                // It goes on to the end of a run that it meets.
                for (;;) {
                    struct size_option i =
                        stepped_kept(stepped_next(len, before, refuses, context, end, up), before);
                    if (!i.some)
                        break;
                    end = i;
                }
            }
            from = anchor;
            end_lead = end;
        } else {
            selected = (struct size_set){};
            size_set_add(&selected, to.value);
            from = end_lead = to;
        }
    }
    // A partial range could send the wrong keys to a batch action.
    if (selected.count > self->maximum)
        return (struct size_set_size_option_size_option_triple_option){};
    if (from.some && !size_set_has(selected, from.value))
        from = (struct size_option){};
    if (!from.some)
        from = end_lead;
    return (struct size_set_size_option_size_option_triple_option){true, {selected, from, end_lead}};
}

// The keys of rows that the list still holds, by identity, in the order of the identities.
MAP(selection_wanted, struct slice, const struct plan_value *, slice_order);

static bool rows_fault(struct rows_failure *error, struct core_fault fault) {
    error->kind = ROWS_FAILURE_FAULT;
    error->fault = fault;
    return false;
}

static struct size_list size_set_list(struct size_set set) {
    struct size_list list = {};
    for (size_t i = 0; i < set.count; i++)
        PUSH(&list, set.at[i]);
    return list;
}

// `list.enclosing_change`, `subject.contains` and `enclosing_reads` of the Rust, as one test.
static bool list_unchanged(struct staging *self, struct list_list *list, const struct sole_site *site,
                           struct slice_u32_plan_value_map_map *locals) {
    if (self->state->now_ms != self->state->settled_ms
        && size_set_has(*list->subject,
                        bindings_bindings_plan_value_unit_destination_clock_source(&self->state->graph)))
        return false;
    for (uint32_t i = 0; i < list->subject->count; i++)
        if (size_plan_value_map_has(self->candidate.changes, list->subject->at[i]))
            return false;
    if (list_list_enclosing_change(list, self->plan, site) == ENCLOSING_CHANGE_MEMBERSHIP)
        return false;
    return !list_list_enclosing_reads(list, size_set_list(*list->subject), *locals);
}

static struct size_option retained_position_of(const struct size_index *index, struct slice id,
                                               const struct occurrences *found) {
    if (!index)
        return (struct size_option){};
    struct size_option at = size_index_position(index, id);
    return at.some ? selection_retained_position(at.value, found) : at;
}

// The occurrences of the region's rows in the site's scope, and the window that reads them.
struct window_found {
    const struct plan *plan;
    struct mounted_region *region;
    const struct sole_site *site;
    struct template_kept *kept;
    struct kept_links *links;
};

static void window_no_record(void *context, struct window_read read) {
    (void)context;
    (void)read;
}

static bool found_occurrences(void *context, struct core_eval_scope *scope, struct occurrences *out,
                              struct trap *error) {
    struct window_found *f = context;
    return f->links->occurrences(mounted_region_program(f->region), f->plan, f->site->region, scope, f->kept,
                                 out, error);
}

static bool found_window_inputs(void *context, struct core_eval_scope *scope, struct occurrences *out,
                                struct trap *error) {
    struct window_found *f = context;
    return template_window_inputs_occurrences_trap_result(&f->site->context, scope, window_no_record, nullptr,
                                                          found_occurrences, f, out, error);
}

// selection.rs:652-686: the selection that the rows of the scope give for the values, in the order of the rows.
static bool selection_rescan(struct staging *self, struct mounted_region *region,
                             const struct sole_site *site, struct list_list *list,
                             const struct selection_binding *binding, const struct plan_value *previous,
                             struct plan_value_list values, struct plan_value *next,
                             struct rows_failure *error) {
    const struct size_index *index = list ? list->index : nullptr;
    struct list_standing standing = {list, index, 0};
    struct template_fresh fresh = {0};
    struct template_kept kept =
        list ? list_standing_as_template_kept(&standing) : template_fresh_as_template_kept(&fresh);
    struct image scope = image_new(UINT32_MAX, self->state, self->candidate.changes);
    scope.questions = (struct size_core_data_question_map_option){true, self->questions};
    if (!region->kept_links.some)
        return rows_fault(error, (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
    struct kept_links links = region->kept_links.value;
    struct core_eval_scope view = image_as_core_eval_scope(UINT32_MAX, &scope);
    struct window_found found_context = {self->plan, region, site, &kept, &links};
    struct occurrences found;
    struct trap trap;
    if (!template_within_occurrences_trap_result(site->frames, &view, found_window_inputs, &found_context,
                                                 &found, &trap)) {
        error->kind = ROWS_FAILURE_TRAP;
        error->trap = trap;
        return false;
    }
    struct selection_wanted wanted = {};
    EACH (v, values) {
        struct slice_option identity = core_regions_key_identity(v);
        if (identity.some)
            selection_wanted_put(&wanted, identity.value, v);
    }
    struct size_plan_value_map selected = {};
    EACH (row, found.keyed)
        if (selection_wanted_remove(&wanted, row->second.identity, nullptr))
            size_plan_value_map_put(&selected, row->first, plan_value_clone(&row->second.key));
    EACH (e, wanted) {
        struct size_option at = retained_position_of(index, e->key, &found);
        if (at.some)
            size_plan_value_map_put(&selected, at.value, plan_value_clone(e->value));
    }
    struct plan_value_list keys = {};
    EACH (e, selected)
        PUSH(&keys, e->value);
    *next = selection_binding_selection(binding, previous, keys);
    return true;
}

// selection.rs:612-692
static bool staging_reconcile_list(struct staging *self, struct core_turn *turn,
                                   struct mounted_region *region, const struct sole_site *site,
                                   struct list_list *list, struct slice_u32_plan_value_map_map *locals,
                                   bool *out, struct rows_failure *error) {
    struct selection_binding_option binding_option = selection_binding_at(self->plan, site->region);
    if (!binding_option.some) {
        *out = false;
        return true;
    }
    struct selection_binding binding = binding_option.value;
    struct list_list *unchanged = list && list_unchanged(self, list, site, locals) ? list : nullptr;
    if (unchanged) {
        struct size_list slot_reads = {};
        PUSH(&slot_reads, (size_t)binding.keys);
        if (!size_plan_value_map_has(self->candidate.changes, binding.keys)
            && !list_list_enclosing_reads(unchanged, slot_reads, *locals)) {
            *out = false;
            return true;
        }
    }
    struct plan_value_option bound_now =
        selection_bound(self->state, self->candidate.changes, &site->context, binding.keys);
    if (!bound_now.some)
        return rows_fault(error, (struct core_fault){.kind = CORE_FAULT_STALE_SCOPE});
    struct plan_value previous = bound_now.value;
    struct plan_value_list_option values = selection_binding_held(&binding, &previous);
    if (!values.some || values.value.count == 0) {
        struct core_fault fault;
        if (!staging_stage_bound(self, turn, locals, site, binding.anchor, plan_value_str(TEXT("")), &fault))
            return rows_fault(error, fault);
        *out = false;
        return true;
    }
    struct plan_value next;
    if (unchanged)
        next = list_list_ordered(unchanged, &binding, &previous, values.value);
    else if (!selection_rescan(self, region, site, list, &binding, &previous, values.value, &next, error))
        return false;
    bool reordered = !plan_value_equal(&previous, &next);
    if (reordered) {
        struct core_fault fault;
        if (!staging_stage_bound(self, turn, locals, site, binding.keys, next, &fault))
            return rows_fault(error, fault);
    }
    *out = reordered;
    return true;
}

// The publisher of the rows of a repeated region: `field::repeated` with what it captures.
struct repeated_publisher {
    const struct plan *plan;
    const struct column_link *columns;
    struct operands *styles;
    const struct session_theme *theme;
    const struct description_margins *descriptions;
    struct u32_option *refused;
};

static bool publish_repeated(void *context, struct properties_field field, struct core_turn *turn,
                             struct slot_id slot, const struct plan_value *value, struct core_fault *error) {
    const struct repeated_publisher *p = context;
    return field_repeated(p->plan, p->columns, p->styles, p->theme, p->descriptions, p->refused, field, turn,
                          slot, value, error);
}

// The row of a refusal test, rendered alone in the list's own scope.
struct refusal_row {
    struct list_list *list;
    const struct rows_program *program;
    const struct plan *plan;
    const struct instances_instances_plan_value *previous;
    size_t row;
};

static bool refusal_row_render(void *context, struct core_eval_scope *scope, struct rendered_child *out,
                               struct trap *error) {
    struct refusal_row *r = context;
    struct core_plan_list_child child = {.kind = CORE_PLAN_LIST_CHILD_ROW, .row = r->row};
    struct slice_u32_plan_value_map_map writes = {};
    struct instances_instances_plan_value live = {};
    return list_list_render(r->list, child, r->program, r->plan, scope, r->previous, writes, &live,
                            MAX_STRING,
#if CORE_PLAN_LIST_SELECTION
                            nullptr,
#endif
                            out, error);
}

// A range leaves out a disabled row, also one that is not built. AppKit's table does the same
// with each row that its delegate refuses.
bool state_session_refuses_selection(struct state_session *self, struct list_list *list, size_t row) {
    // The session holds its State in a font wrapper, the State first. A row that cannot be read is refused.
    struct any mounted = self->state.value;
    if (!mounted.at || mounted.kind != ANY_STATE_STATE_ROOT_FONT_OPTION_PAIR)
        return true;
    struct state_state *state = &((struct state_state_root_font_option_pair *)mounted.at)->first;
    if (!state->region.some)
        return true;
    struct mounted_region *region = &state->region.value;
    struct u32_option refused_style = {};
    struct repeated_publisher publisher = {
        self->plan,           state->columns, self->styles, state->theme.some ? &state->theme.value : nullptr,
        region->descriptions, &refused_style,
    };
    if (!region->kept_links.some)
        return true;
    struct rows_program program =
        rows_program_new(state, region->kept_links.value, mounted_region_program(region), region->positions,
                         publish_repeated, &publisher);
    struct image image = image_new(UINT32_MAX, state, (struct size_plan_value_map){});
    struct core_eval_scope view = image_as_core_eval_scope(UINT32_MAX, &image);
    struct refusal_row render = {list, &program, self->plan, &region->live, row};
    struct rendered_child rendered = {};
    struct trap trap = {};
    if (!template_within_rendered_child_trap_result(list->site->frames, &view, refusal_row_render, &render,
                                                    &rendered, &trap))
        return true;
    if (!rendered.node.children.count)
        return false;
    struct core_tree_node_plan_value *first = &rendered.node.children.at[0];
    EACH (field, first->fields) {
        bool refusal = field->first.kind == PROPERTIES_FIELD_COLUMN
                       && (field->first.column.first == GENERATED_PROP_ID_DISABLED
                           || field->first.column.first == GENERATED_PROP_ID_INERT);
        if (refusal && field->second.some && field->second.value.kind == PLAN_VALUE_BOOL
            && field->second.value.bool_)
            return true;
    }
    return false;
}

// selection.rs:538-610
bool staging_reconcile_selection(struct staging *self, struct core_turn *turn,
                                 struct slice_u32_plan_value_map_map *locals, struct operands *styles,
                                 struct u32_option *refused_style, bool *out, struct rows_failure *error) {
    struct mounted_region *region = self->state->region.some ? &self->state->region.value : nullptr;
    if (!region) {
        *out = false;
        return true;
    }
    bool reordered = false;
    const struct windows *windows = mounted_region_windows(region);
    if (windows) {
        bool bound = false;
        EACH (r, windows->regions)
            if (selection_binding_at(self->plan, *r).some) {
                bound = true;
                break;
            }
        if (!bound) {
            *out = false;
            return true;
        }
        struct size_set changed = {};
        EACH (e, self->candidate.changes)
            size_set_add(&changed, e->key);
        if (self->state->now_ms != self->state->settled_ms)
            size_set_add(&changed,
                         bindings_bindings_plan_value_unit_destination_clock_source(&self->state->graph));
        if (locals->count != 0 || mounted_region_reads_any(region, changed)) {
            // Replay the enclosing arms only. A new list has no installed site, and a retained one can have a new
            // match payload.
            struct any source = mounted_region_program(region);
            if (!region->kept_links.some)
                return rows_fault(error, (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
            struct kept_links links = region->kept_links.value;
            struct repeated_publisher publisher = {self->plan,
                                                   self->state->columns,
                                                   styles,
                                                   self->state->theme.some ? &self->state->theme.value
                                                                           : nullptr,
                                                   region->descriptions,
                                                   refused_style};
            struct rows_program program =
                rows_program_new(self->state, links, source, region->positions, publish_repeated, &publisher);
            struct image scope = image_new(UINT32_MAX, self->state, self->candidate.changes);
            scope.questions = (struct size_core_data_question_map_option){true, self->questions};
            struct forest_sites sites = windows_sites(windows, program, changed, *locals, (struct any){});
            sites.selection_sites = (struct sole_site_list_option){true, {}};
            struct sole hook = forest_sites_as_sole(&sites);
            struct core_eval_scope view = image_as_core_eval_scope(UINT32_MAX, &scope);
            struct core_tree_node_plan_value_list_instances_instances_plan_value_pair rendered = {};
            struct trap trap;
            if (!region->render(source, self->plan, &view, &region->live, *locals, &hook, &rendered, &trap)) {
                error->kind = ROWS_FAILURE_TRAP;
                error->trap = trap;
                return false;
            }
            EACH (site, sites.selection_sites.value) {
                bool changed_here;
                if (!staging_reconcile_list(self, turn, region, site, windows_at_site(windows, site), locals,
                                            &changed_here, error))
                    return false;
                reordered |= changed_here;
            }
            *out = reordered;
            return true;
        }
    }
    EACH (pair, window_reader_lists(window_reader_new(self->state))) {
        bool changed_here;
        if (!staging_reconcile_list(self, turn, region, pair->second->site, pair->second, locals,
                                    &changed_here, error))
            return false;
        reordered |= changed_here;
    }
    *out = reordered;
    return true;
}

// selection.rs:694-716
static bool staging_stage_bound(struct staging *self, struct core_turn *turn,
                                struct slice_u32_plan_value_map_map *locals, const struct sole_site *site,
                                uint32_t slot, struct plan_value value, struct core_fault *error) {
    if (!plan_slot(self->plan, slot)->owner.some)
        return staging_stage(self, turn, slot, value, error);
    if (!instances_context_plan_value_stage(&site->context, locals, slot, value, stage_bound_equal, nullptr,
                                            error))
        return false;
    bool visits = false;
    EACH (input, self->plan->visit_inputs) {
        if (input->slot == slot) {
            visits = true;
            break;
        }
    }
    if (visits)
        PUSH(&self->opened, instances_context_plan_value_clone(&site->context));
    return staging_ask_visits(self, stage_bound_is, &slot, error);
}
#endif
