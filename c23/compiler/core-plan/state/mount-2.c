// engine/core-plan/src/state/mount.rs
#include "../core-plan.h"

typedef struct
    properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple
        mount_binding;
typedef struct
    properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple_list
        mount_binding_list;
typedef struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple
    mount_rendered;

// The region as it was rendered before the first transaction, which places it.
struct mount_region {
    bool some;
    uint32_t parent;
    size_t cut;
    struct core_tree_node_plan_value_list rows;
    struct any program;
    struct siblings_subscriptions_plan_value reads;
    struct instances_instances_plan_value live;
    struct kept_links_any_pair_option kept;
    bool positions;
    // The windows and where their first render left them.
    struct windows_forest_landing_pair *windows;
};

// What one stateful mount holds from its first step to its last.
struct mounting {
    struct state_session *session;
    struct core_session *core;
    const struct boot_admitted *admitted;
    // `regions` changes when the region selects its renderer.
    struct core_plan_links links;
    struct plan *p;
    struct slice_size_map used;
    struct u32_list order;
    const struct launch_scene *launch;
    struct viewport_geometry split_geom;
    const struct kept_image *kept_seed;
    struct state_state *state;
    struct size_plan_value_map changes;
    struct size_core_data_question_map questions;
    struct slice_list journal;
    struct demand_cell_id_list alias_cells;
    // What the first transaction publishes.
    struct style_site_lookup headers;
    struct paint_rows *paint;
    struct session_theme_option theme;
    struct mount_region region;
    struct slot_id_option owner;
    struct mounted_sites mounted;
    mount_binding_list *fields; // by the place of each node in `order`
    // Why it refused.
    struct u32_option refused_style;
    bool trapped;
    struct trap boot_trap;
#if CORE_PLAN_LIST_SELECTION
    struct action_intents_option initial_selection;
#endif
};

static struct builder mount_trap_text(const struct trap *trap) {
    struct builder text = {};
    trap_debug(&text, trap);
    return text;
}

static bool mount_source(struct mounting *m, struct plan_value value, uint32_t *slot, struct slice *error) {
    struct core_fault fault = {};
    if (bindings_bindings_plan_value_unit_destination_source(&m->state->graph, m->core, value, slot, &fault))
        return true;
    struct builder text = {};
    core_fault_debug(&text, fault);
    *error = built(&text);
    return false;
}

static bool mount_evaluate(struct mounting *m, struct image *image, struct core_eval_step_list body,
                           struct plan_value *out, struct trap *trap) {
    struct core_eval_scope scope = image_as_core_eval_scope(UINT32_MAX, image);
    return m->state->run(body, m->p, &scope, out, trap);
}

// The image of an expression that is evaluated while the state is built.
static struct image mount_image(struct mounting *m, bool questions) {
    struct image image = image_new(UINT32_MAX, m->state, m->changes);
    if (questions)
        image.questions = (struct size_core_data_question_map_option){true, m->questions};
    return image;
}

static void mount_take_journal(struct mounting *m, struct image *image) {
    EXTEND(&m->journal, image->turn.journal);
    image->turn.journal = (struct slice_list){};
}

// mount.rs:203-228
static bool mount_routes(struct mounting *m, struct slice location,
                         bool (*launch_rooted)(const struct plan *, struct slice,
                                               struct core_route_routes_plan_value_pair *out,
                                               struct slice *error),
                         struct core_route_routes_mut_route_links_pair_option *routes,
                         struct plan_value_option *router, struct slice *error) {
    if (!m->p->router.some)
        return true;
    if (!m->links.routes.some) {
        *error = TEXT("link the declared router");
        return false;
    }
    struct route_links link = m->links.routes.value;
    struct core_route_routes_mut_plan_value_pair mounted = {};
    TRY(link.operations->mount(launch_rooted ? launch_rooted : link.launch, m->p, location, &mounted, error));
    struct core_route_routes *table = mounted.first;
    struct plan_value initial = mounted.second;
#if !EXACT_CORE_PRODUCT
    const struct development_launch *development = m->admitted->development;
    if (development && development->router.some)
        initial = link.operations->reload_value(table, &development->router.value);
#endif
    // The launch router is installed by the check every later router passes.
    if (!route_links_admits(&link, m->p, table, &initial)) {
        *error = TEXT("the route link refuses the launch router");
        return false;
    }
    struct slice_option refusal = core_route_routes_launch_refusal(table);
    if (refusal.some)
        PUSH(&m->journal, refusal.value);
    *routes = (struct core_route_routes_mut_route_links_pair_option){true, {table, link}};
    *router = (struct plan_value_option){true, initial};
    return true;
}

// The state before any slot has a value. mount.rs:229-351
static bool mount_state(struct mounting *m, struct core_route_routes_mut_route_links_pair_option routes,
                        struct core_data_viewport_sample viewport_sample, struct host_facts_option host_facts,
                        size_t *pages, size_t *mutations, struct size_list *root_order, struct slice *error) {
    const struct plan *p = m->p;
    const struct source_links *link = m->links.data;
    if (!m->links.run) {
        *error = TEXT("link the evaluator for a stateful plan");
        return false;
    }
    struct size_list failure_readers = {};
    if (slice_size_map_has(m->used, TEXT("opcode.FailureResource")))
        failure_readers = state_data_failure_readers(p);
    *pages = p->resource_pages.count;
    size_t resource_slots = (size_t)p->resources.count * 4 + *pages * PAGE_CELLS + failure_readers.count;
    *mutations = delivered_mutations(true, UINT32_MAX, p);
    size_t *each = slice_size_map_get(m->used, TEXT("resources.each"));
    struct size_list_size_list_pair ordered = {};
    TRY(code_derive_order(p, link && link->members != LINK_MEMBERS_NONE && each && *each > 1, &ordered,
                          error));
    *root_order = ordered.first;
    struct size_list dependent_joins = ordered.second;
    // Owned slots live in their instances. A settled derive defines one cell
    // even when it aliases a slot, while an at-read body defines none.
    size_t roots = 0, settled = 0, settled_len = 0;
    EACH (slot, p->slots)
        roots += !slot->owner.some;
    for (uint32_t i = 0; i < p->derives.count; i++) {
        if (p->derives.at[i].unsettled)
            continue;
        settled++;
        settled_len = i + 1;
    }
    struct core_fault fault = {};
    if (!core_session_reserve_cells(m->core, roots + settled + resource_slots + *mutations * 2, &fault)) {
        struct builder text = {};
        core_fault_debug(&text, fault);
        *error = built(&text);
        return false;
    }
    struct geometry_samples *geometry = nullptr;
    struct book *data = nullptr;
    if (admission_support_uses_data(p, m->used)) {
        if (!link) {
            *error = TEXT("link the declared sources");
            return false;
        }
        TRY(geometry_samples_new(p, link->geometry, &geometry, error));
        struct viewport_reader_core_data_viewport_sample_pair_option viewport = {};
        if (link->viewport)
            viewport = (struct viewport_reader_core_data_viewport_sample_pair_option){
                true, {{link->viewport}, viewport_sample}};
        if (link->lower) {
            TRY(link->lower(p, m->links.body.lower, m->links.fetches, failure_readers, dependent_joins,
                            viewport, link->terminal_surface, link->host_facts, &data, error));
        } else {
            TRY(link_selected_link(link->paginated, link->failures, link->mutation_owners,
                                   link->sends || link->failures, link->calls, link->members, p,
                                   m->links.body.lower, m->links.fetches, failure_readers, dependent_joins,
                                   viewport, link->terminal_surface, link->host_facts, &data, error));
        }
    }

    struct state_state *state = m->state;
    const struct column_link *columns = core_plan_links_selected_columns(&m->links);
    double now_ms = m->session->now_ms;
    *state = state_state_default();
    state->dials = inks_of(p, &m->links);
    state->settings = m->admitted->settings;
    state->layout_reads = layout_reads_of(m->used);
#if !EXACT_CORE_PRODUCT
    if (m->admitted->development && m->admitted->development->watch_sends)
        state->sent = NEW(struct u32_u64_plan_value_list_pair_map);
#endif
    state->plan = m->p;
    state->settled_ms = now_ms;
    state->now_ms = now_ms;
    state->routes = routes;
    if (p->router.some)
        state->split_geometry = (struct viewport_geometry_option){true, m->split_geom};
    state->run = m->links.run;
    state->columns = columns;
    for (size_t i = 0; i < settled_len; i++)
        PUSH(&state->derives, (struct derived_option){});
    state->mutation_start = p->slots.count + resource_slots;
    state->graph = bindings_bindings_plan_value_unit_destination_new(p->slots.count + settled + resource_slots
                                                                     + *mutations * 2);
    state->bodies = mounted_bodies_new(m->links.body.lower);
    state->order_members = dependent_joins.count != 0;
    if (link && p->visit_inputs.count)
        state->visit_inputs = link->visit_inputs;
    state->schedule = link && link->schedule;
    state->geometry = geometry;
    state->data = data;
    if (columns
        && (slice_size_map_has(m->used, TEXT("prop.datetime"))
            || slice_size_map_has(m->used, TEXT("prop.start"))))
        state->live_times = BOX(live_times_new(columns, host_facts.some ? &host_facts.value : nullptr));
    if (m->kept_seed && m->kept_seed->entries.count)
        state->kept_seed = BOX(kept_image_clone(m->kept_seed));
    return true;
}

// A slot initializer can read the locale before its row exists. The launch
// sample is available here even when the plan has no host resources. mount.rs:352-394
static void mount_host_facts(struct mounting *m, struct host_facts_option host_facts) {
    const struct plan *p = m->p;
    struct state_state *state = m->state;
#if CORE_PLAN_LOCALIZED
    state->locale = device_sample(p, host_facts.some ? &host_facts.value : nullptr, nullptr);
    if (state->locale)
        device_restore(state->locale, p, state->settings);
    struct u32_slice_pair_option locale = state_state_stage_host_facts(state, p, host_facts, nullptr).first;
#else
    struct u32_slice_pair_option locale = state_state_stage_host_facts_true(state, p, host_facts).first;
#endif
    if (locale.some) {
        struct slice table = locale.value.second;
#if CORE_PLAN_LOCALIZED
        if (state->locale) {
            struct u32_plan_value_pair_option format_value = device_format(state->locale, p, table);
            if (format_value.some)
                size_plan_value_map_put(&m->changes, format_value.value.first, format_value.value.second);
        }
#endif
        size_plan_value_map_put(&m->changes, locale.value.first, plan_value_str(table));
    }
    if (m->links.data && m->links.data->accounts && state->data)
        state->data->enable_accounts(state->data->self);
}

// mount.rs:399-466
static bool mount_slots(struct mounting *m, struct plan_value_option router, struct slice *error) {
    const struct plan *p = m->p;
    struct state_state *state = m->state;
    uint32_t slot = 0;
    for (uint32_t i = 0; i < p->slots.count; i++) {
        const struct slots_row *row = &p->slots.at[i];
        if (row->owner.some || row->late) {
            struct plan_value unit = {.kind = PLAN_VALUE_UNIT};
            if (row->owner.some)
                PUSH(&state->graph.slots, (struct bindings_source_plan_value){.value = unit});
            else
                TRY(mount_source(m, unit, &slot, error));
            continue;
        }
        struct image scope = mount_image(m, false);
        struct plan_value value = {};
        struct plan_value_option restored = {};
        const struct plan_value *changed = nullptr;
        if (p->router.some && p->router.value == i) {
            if (!router.some) {
                *error = TEXT("missing route table");
                return false;
            }
            value = plan_value_clone(&router.value);
        } else if ((restored = mount_restored_setting(p, state, i)).some) {
            value = restored.value;
        } else if ((changed = size_plan_value_map_get(m->changes, i))) {
            value = plan_value_clone(changed);
        } else {
            struct core_eval_step_list body = {};
            TRY(m->links.body.lower(plan_code_at(p, row->init), &body, error));
            struct trap trap = {};
            if (!mount_evaluate(m, &scope, body, &value, &trap)) {
                *error = format("slot {}: {}", i, mount_trap_text(&trap));
                return false;
            }
        }
        mount_take_journal(m, &scope);
        if (!plan_value_conforms(&value, p, row->ty)) {
            *error =
                plan_value_typed(&value, p, row->ty)
                    ? format("slot `{}` initialized with a number that is not finite", plan_str(p, row->name))
                    : format("slot {} initializer violates its declared type", i);
            return false;
        }
        TRY(mount_source(m, value, &slot, error));
    }
    return true;
}

// A derive that only names a slot shares its cell: the slot it names, if it does.
static struct u32_option mount_alias(const struct plan *p, size_t index) {
    struct u32_option slot = bytecode_direct(plan_code_at(p, p->derives.at[index].body), OPCODE_LOAD_SLOT);
    return slot.some ? slot : append_alias(p, index);
}

// mount.rs:472-553
static bool mount_root_derive(struct mounting *m, size_t index, struct slice *error) {
    const struct plan *p = m->p;
    struct state_state *state = m->state;
    const struct derives_row *row = &p->derives.at[index];
    if (row->unsettled)
        return true;
    struct u8_list code = plan_code_at(p, row->body);
    struct core_eval_step_list body = {};
    struct derived derived = {};
    struct u32_option alias = mount_alias(p, index);
    TRY(m->links.body.lower(code, &body, error));
    if (alias.some) {
        struct demand_cell_id_option source = state->graph.slots.at[alias.value].cell;
        if (!source.some) {
            *error = TEXT("root derive reads an owned slot");
            return false;
        }
        struct demand_expr read = {.kind = DEMAND_EXPR_READ, .read = source.value};
        struct demand_cell_id cell = {};
        struct core_fault fault = {};
        if (!core_session_derive(m->core, read, &cell, &fault)) {
            struct builder text = {};
            core_fault_debug(&text, fault);
            *error = built(&text);
            return false;
        }
        PUSH(&m->alias_cells, cell);
        derived = (struct derived){alias.value,
                                   {true, alias.value >= p->slots.count ? ALIAS_PROJECTION : ALIAS_SLOT}};
    } else {
        struct slice name = plan_str(p, row->name);
        struct image image = mount_image(m, true);
        if (state->order_members)
            image.deriving = (uint32_t)index;
        bool patched = append_lengths(p, code, &body, image.deriving);
        struct plan_value value = {};
        struct trap trap = {};
        if (!mount_evaluate(m, &image, body, &value, &trap)) {
            *error = format("derive {}: {}", name, mount_trap_text(&trap));
            return false;
        }
        if (!plan_value_conforms(&value, p, row->ty)) {
            *error = plan_value_typed(&value, p, row->ty)
                         ? format("derive `{}` holds a number that is not finite", name)
                         : format("derive {} violates its declared type", name);
            return false;
        }
        mount_take_journal(m, &image);
        uint32_t slot = 0;
        TRY(mount_source(m, value, &slot, error));
        if (image.reads.count) {
            if (patched)
                size_core_eval_step_list_map_put(&state->patched_bodies, state->graph.bindings.count, body);
            bindings_bindings_plan_value_unit_destination_subscribe(
                &state->graph,
                (struct bindings_binding_unit_destination){
                    .target = {.kind = DESTINATION_DERIVE, .derive = {slot, row->ty, (uint32_t)index}},
                    .reads = image.reads});
        }
        derived = (struct derived){.slot = slot};
    }
    state->derives.at[index] = (struct derived_option){true, derived};
    return true;
}

// The arguments of a resource that asks at boot, or null.
static struct plan_value_list *mount_asked(struct mounting *m, size_t resource) {
    struct core_data_question *question = size_core_data_question_map_get(m->questions, resource);
    return question && question->kind == CORE_DATA_QUESTION_ASK ? &question->ask.args : nullptr;
}

// mount.rs:554-569
static bool mount_seed_resource(struct mounting *m, size_t resource, struct slice *error) {
    TRY(data_boot_question(m->p, m->state, m->changes, &m->questions, resource, error));
    struct plan_value_list *args = m->kept_seed ? mount_asked(m, resource) : nullptr;
    if (args) {
        struct plan_value_option kept = kept_image_match_resource(m->kept_seed, m->p, resource, *args);
        if (kept.some)
            m->state->graph.slots.at[core_data_cell(m->p, resource, RESOURCE_PART_VALUE)].value = kept.value;
    }
    return true;
}

// Whether a derive reads what the route guards settle: the router, a resource that no guard asks for,
// or another derive that waits for them.
static bool mount_waits_for_guards(const struct plan *p, size_t index, struct size_set guarded,
                                   struct size_set deferred) {
    struct u32_option hold = plan_route_hold_slot(p);
    struct bytes_reader reader = bytes_reader_new(plan_code_at(p, p->derives.at[index].body));
    while (!bytes_reader_is_empty(&reader)) {
        struct opcode_u64_x3_pair step = {};
        struct trap trap = {};
        if (!steps_instruction(&reader, &step, &trap))
            return false;
        uint32_t operand = (uint32_t)step.second.at[0];
        switch (step.first) {
        case OPCODE_LOAD_SLOT:
            if ((p->router.some && p->router.value == operand) || (hold.some && hold.value == operand))
                return true;
            break;
        case OPCODE_LOAD_DERIVE:
            if (size_set_has(deferred, operand))
                return true;
            break;
        case OPCODE_LOAD_RESOURCE:
        case OPCODE_PENDING_RESOURCE:
        case OPCODE_FAILED_RESOURCE:
        case OPCODE_CURRENT_RESOURCE:
        case OPCODE_HAS_MORE_RESOURCE:
        case OPCODE_CAPPED_RESOURCE:
        case OPCODE_PENDING_MORE_RESOURCE:
        case OPCODE_FAILED_MORE_RESOURCE:
        case OPCODE_FAILURE_MORE_RESOURCE:
            if (!size_set_has(guarded, operand))
                return true;
            break;
        default:
            break;
        }
    }
    return false;
}

// Boot in three phases, for a plan whose routes have guards (`LLP 1212.001` D1/D2). mount.rs:594-690
static bool mount_guarded(struct mounting *m, struct size_list root_order, struct size_set guarded,
                          struct slice *error) {
    const struct plan *p = m->p;
    struct state_state *state = m->state;
    // Phase 1: evaluate the boot questions of the guards and the root derives that do not
    // read the router.
    struct size_set deferred_derives = {};
    struct size_list deferred_order = {};
    EACH (at, root_order) {
        size_t index = *at;
        if (index >= p->derives.count) {
            size_t resource = index - p->derives.count;
            if (size_set_has(guarded, resource))
                TRY(mount_seed_resource(m, resource, error));
            else
                PUSH(&deferred_order, index);
        } else if (mount_waits_for_guards(p, index, guarded, deferred_derives)) {
            size_set_add(&deferred_derives, index);
            PUSH(&deferred_order, index);
        } else {
            TRY(mount_root_derive(m, index, error));
        }
    }
    // Phase 2: enforce route guards (Allow / Hold / Redirect) before router-dependent work.
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (!routing.some) {
        *error = TEXT("link the guarded router");
        return false;
    }
    // A server renders no tab beside the page that a guard refuses, but answers with the redirect.
    state->settled.clean = (struct slice_set_option){.some = !core_plan_links_mounts_scene(&m->links)};
    struct guards_settled settled = guards_settled_clone(&state->settled);
    struct guard_writes_option writes =
        routing.value.second.operations->guards(p, state, m->changes, &settled, true);
    if (!writes.some) {
        *error = TEXT("route guard redirect refused at boot");
        return false;
    }
    state->settled = settled;
    for (uint32_t i = 0; i < 2; i++) {
        struct size_plan_value_pair_option write = writes.value.slots.at[i];
        if (!write.some)
            continue;
        if (write.value.first >= state->graph.slots.count) {
            *error = TEXT("missing guard slot");
            return false;
        }
        state->graph.slots.at[write.value.first].value = write.value.second;
    }
    // Phase 3: evaluate the derives that depend on the router and the lifted `each` resources.
    EACH (index, deferred_order) {
        if (*index >= p->derives.count)
            TRY(mount_seed_resource(m, *index - p->derives.count, error));
        else
            TRY(mount_root_derive(m, *index, error));
    }
    return true;
}

// The root derives and the questions of the resources, in the order they read each other.
// mount.rs:570-690
static bool mount_roots(struct mounting *m, struct size_list root_order, struct size_set guarded,
                        struct slice *error) {
    const struct plan *p = m->p;
    if (m->state->route_guards.count)
        return mount_guarded(m, root_order, guarded, error);
    EACH (index, root_order) {
        if (*index < p->derives.count) {
            TRY(mount_root_derive(m, *index, error));
            continue;
        }
        size_t resource = *index - p->derives.count;
        TRY(mount_seed_resource(m, resource, error));
    }
    return true;
}

// The slots whose initial value reads derives or resources. mount.rs:691-713
static bool mount_late_slots(struct mounting *m, struct slice *error) {
    const struct plan *p = m->p;
    for (uint32_t i = 0; i < p->slots.count; i++) {
        const struct slots_row *row = &p->slots.at[i];
        if (!row->late)
            continue;
        struct image scope = mount_image(m, true);
        struct plan_value_option value = mount_restored_setting(p, m->state, i);
        if (!value.some) {
            struct core_eval_step_list body = {};
            TRY(m->links.body.lower(plan_code_at(p, row->init), &body, error));
            struct trap trap = {};
            if (!mount_evaluate(m, &scope, body, &value.value, &trap)) {
                *error = format("slot {}: {}", i, mount_trap_text(&trap));
                return false;
            }
        }
        mount_take_journal(m, &scope);
        if (!plan_value_conforms(&value.value, p, row->ty)) {
            *error = format("slot {} initializer violates its declared type", i);
            return false;
        }
        m->state->graph.slots.at[i].value = value.value;
    }
    return true;
}

// The publisher of a repeated row's field.
static bool mount_publish_row(void *context, struct properties_field field, struct core_turn *turn,
                              struct slot_id id, const struct plan_value *value, struct core_fault *error) {
    struct mounting *m = context;
    return field_repeated(m->p, core_plan_links_selected_columns(&m->links), m->session->styles,
                          m->theme.some ? &m->theme.value : nullptr,
                          m->links.regions.some ? m->links.regions.value.descriptions : nullptr,
                          &m->refused_style, field, turn, id, value, error);
}

static bool mount_list_shape(
    const struct plan *p, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
    const struct column_link *columns, struct template_template *out, struct slice *error) {
    return regions_shape(true, UINT32_MAX, p, styles, columns, out, error);
}

static bool mount_plain_shape(
    const struct plan *p, struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles,
    const struct column_link *columns, struct template_template *out, struct slice *error) {
    return regions_shape(false, UINT32_MAX, p, styles, columns, out, error);
}

static struct u32_option mount_first_region(struct any program) {
    (void)program;
    return (struct u32_option){true, 0};
}

// Selects the region's renderer and renders its first rows. mount.rs:731-884
static bool mount_render_region(struct mounting *m, struct u32_size_pair marker, struct slice *error) {
    const struct plan *p = m->p;
    if (!m->links.regions.some) {
        *error = TEXT("link the declared region");
        return false;
    }
    struct region_links link = m->links.regions.value;
    uint32_t parent = marker.first;
    const struct column_link *columns = core_plan_links_selected_columns(&m->links);
    bool has_lists = slice_size_map_has(m->used, TEXT("node.List"));
    bool select_lists = has_lists && (m->links.property_mask & LISTS) != 0;
    struct any program = {};
    TRY(link.lower(p, m->links.body.lower, core_plan_links_region_styles(&m->links), columns,
                   select_lists                             ? mount_list_shape
                   : (m->links.property_mask & IMAGES) != 0 ? mount_plain_shape
                                                            : nullptr,
                   &program, error));
    if (select_lists) {
        struct region_links_any_pair selected = cells_select(p, &m->links, link, program);
        link = selected.first;
        program = selected.second;
    }
    struct window_link_option window_link = tabs_window_link(cells_authored(program));
    bool contextual = theme_contextual(m->links);
    bool windowed = has_lists && mount_windowed_parent(p, parent)
                    && !(contextual && lists_fallback_eager(p, parent, &m->links));
    bool direct = windowed && !window_link.some;
    if (direct)
        link = list_select(p, parent, link);
    m->links.regions.value = link;
    struct image image = mount_image(m, true);
    struct u32_option keyed = {};
    if (link.kept.some && (!windowed || direct))
        keyed = link.kept.value.rows(program);
    struct u32_set regions = {};
    if (has_lists && !direct) {
        struct u32_u32_pair_list found = lists_window_regions(p, &m->links);
        EACH (region, found)
            u32_set_add(&regions, region->first);
    }
    // The root's lists turn apart from the content among them. A window's or a panel's
    // program keeps its own.
    struct forest *forest = nullptr;
    struct trap refused = {};
    bool beside = link.beside.some && !keyed.some && !windowed && !regions.count
                  && links_forest(program, &forest, &refused) && beside_has_lists(p);
    if (link.kept.some && beside) {
        link.kept.value.fns = link.beside.value.value;
        link.kept.value.rows = mount_first_region;
        keyed = (struct u32_option){true, 0};
        m->links.regions.value = link;
    }
    bool positions = (keyed.some || regions.count) && slice_size_map_has(m->used, TEXT("opcode.LoadIndex"));
    struct rows_program base = {};
    if (link.kept.some)
        base = rows_program_new(m->state, link.kept.value, program, positions, mount_publish_row, m);
    if (!keyed.some || beside)
        image.siblings = NEW(struct siblings_plan_value);
    struct instances_instances_plan_value none = {};
    struct slice_u32_plan_value_map_map unwritten = {};
    struct windows_forest_landing_pair *windows = nullptr;
    struct forest_sites sites = {};
    if (regions.count) {
        windows = NEW(struct windows_forest_landing_pair);
        windows->first = windows_new(
            regions, bindings_bindings_plan_value_unit_destination_clock_source(&m->state->graph) + 1,
            window_link);
        if (!link.kept.some)
            UNREACHABLE("window link");
        sites = windows_sites(&windows->first, base, (struct size_set){}, unwritten, (struct any){});
        base.hook = forest_row_hook(&sites);
    }
    mount_rendered rendered = {};
    struct trap trap = {};
    if (!mounted_region_whole(p, link.render, program, link.kept.some ? &base : nullptr, keyed, &image, &none,
                              unwritten, &rendered, &trap)) {
        *error = trap_message(&trap, p);
        return false;
    }
    if (windows)
        windows->second = forest_sites_into_landing(sites);
    mount_take_journal(m, &image);
    m->region = (struct mount_region){
        .some = true,
        .parent = parent,
        .cut = marker.second,
        .rows = rendered.first,
        .program = program,
        .reads = siblings_subscriptions_plan_value_new(image.reads, image.siblings),
        .live = rendered.second,
        .kept = rendered.third,
        .positions = positions,
        .windows = windows,
    };
    return true;
}

// The field a node's binding writes, or none for one that the session does not publish.
static struct properties_field_option mount_field(struct mounting *m, const struct nodes_row *node,
                                                  struct bindings_row b) {
    const struct column_link *columns = core_plan_links_selected_columns(&m->links);
    struct support_lower_option rule = columns_rule_of(b, columns);
    if (!rule.some && slice_is(m->p->surface, "terminal"))
        rule = terminal_lookup(style_selection_binding_name(b));
    if (!rule.some)
        rule = theme_lookup_extra(m->links, style_selection_binding_name(b));
    if (!rule.some)
        return (struct properties_field_option){};
    if (rule.value.kind == SUPPORT_LOWER_CONTROL_TYPE
        && (theme_contextual(m->links) || (columns && node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT)))
        return theme_dynamic_control_field(m->p, b);
    return support_lower_field(rule.value, b.written);
}

// Evaluates the bindings of every node that mounts. mount.rs:889-960
static bool mount_fields(struct mounting *m, struct slice *error) {
    const struct plan *p = m->p;
    struct bool_option datasets = {};
    struct cache_shared shared = {};
    m->fields = allocate((m->order.count + 1) * sizeof *m->fields);
    for (uint32_t place = 0; place < m->order.count; place++) {
        struct nodes_row *node = BOX(plan_node(p, m->order.at[place]));
        struct computed_mounted at = {node, &datasets};
        struct u32_list indices = bindings_range_iter(node->bindings);
        EACH (index, indices) {
            struct bindings_row b = plan_binding(p, *index);
            struct properties_field_option field = mount_field(m, node, b);
            if (!field.some)
                continue;
            bool paint = field.value.kind == PROPERTIES_FIELD_HOST_STYLE;
            if (paint && computed_literal_value(p, b).some)
                continue;
            struct u8_list code = plan_code_at(p, b.expr);
            struct core_eval_step_list body = {};
            TRY(m->links.body.lower(code, &body, error));
            struct image image = mount_image(m, true);
            struct core_eval_step_list_option patched_body = {};
            if (append_lengths(p, code, &body, image.deriving))
                patched_body = (struct core_eval_step_list_option){true, body};
            image.shared = shared;
            struct plan_value_option value = {.some = true};
            struct trap trap = {};
            if (!mount_evaluate(m, &image, body, &value.value, &trap)) {
                if (!trap_refused(&trap) || !properties_field_unsets_on_refusal(field.value)) {
                    *error = format("binding {}: {}", *index, mount_trap_text(&trap));
                    return false;
                }
                value = (struct plan_value_option){};
            }
            mount_take_journal(m, &image);
            shared = image.shared;
            struct bound_style *forms = nullptr;
            if ((paint || field.value.kind == PROPERTIES_FIELD_STYLE) && !code_scan_scalar(code).some)
                TRY(mount_prepare_style(&m->links, p, b, paint, at, &forms, error));
            properties_field_push_binding_properties_field_plan_value_option_core_eval_step_list_option_size_set_bound_style_mut_u32_tuple(
                field.value, &m->fields[place],
                (mount_binding){field.value, value, patched_body, image.reads, forms, *index});
        }
    }
    return true;
}

// Publishes one evaluated binding and subscribes it to what it read.
static bool mount_publish_binding(struct mounting *m, struct core_turn *turn, struct slot_id site,
                                  uint32_t place, mount_binding *b, struct core_fault *error) {
    const struct plan *p = m->p;
    struct state_state *state = m->state;
    struct destination target = {};
    if (b->fifth) {
        struct style_target *style =
            BOX(((struct style_target){site, b->first, b->fifth, place + 1, b->sixth}));
        TRY(style_target_publish(style, p, m->paint, turn, b->second.some ? &b->second.value : nullptr,
                                 &m->journal, &m->refused_style, error));
        target = (struct destination){.kind = DESTINATION_STYLE, .style = style};
    } else {
        if (m->theme.some && b->second.some)
            b->second.value = session_theme_themed(&m->theme.value, p, b->first, b->second.value);
        if (!field_publish(p, core_plan_links_selected_columns(&m->links), b->first, turn, &m->mounted.names,
                           site, b->second.some ? &b->second.value : nullptr, &m->journal, error)) {
            // Nothing was written, so the style has its initial value.
            bool keeps = (m->links.property_mask & LINKS_CONTROLS) != 0
                         || (m->links.columns && column_link_lenient(m->links.columns));
            if (!keeps || error->kind != CORE_FAULT_MALFORMED_STYLE)
                return false;
        }
        target = (struct destination){.kind = DESTINATION_PROPERTY, .property = {site, b->first, b->sixth}};
    }
    if (b->fourth.count) {
        if (b->third.some)
            size_core_eval_step_list_map_put(&state->patched_bodies, state->graph.bindings.count,
                                             b->third.value);
        bindings_bindings_plan_value_unit_destination_subscribe(
            &state->graph, (struct bindings_binding_unit_destination){.target = target, .reads = b->fourth});
    }
    return true;
}

static bool mount_invalid(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
    return false;
}

// Mounts the node at `index` of the launch, which `site` now holds. mount.rs:969-1036
static bool mount_node(void *context, struct core_turn *turn, size_t index, struct slot_id site,
                       struct core_fault *error) {
    struct mounting *m = context;
    const struct plan *p = m->p;
    uint32_t id = m->order.at[index];
    struct nodes_row node = plan_node(p, id);
    struct str_id_option control = {};
    if (node.node_type == GENERATED_NODE_TYPE_CONTROL)
        control = sites_literal_prop(p, &node, GENERATED_PROP_ID_TYPE);
    TRY(mounted_sites_mount(&m->mounted, p, site, id, control, error));
    if (m->headers.call) {
        struct style_site_option style = m->headers.call(m->headers.context, id);
        if (style.some)
            TRY(core_turn_set_layout_style(turn, site, style.value, error));
    }
    mount_binding_list bindings = m->fields[index];
    m->fields[index] = (mount_binding_list){};
    EACH (binding, bindings)
        TRY(mount_publish_binding(m, turn, site, (uint32_t)index, binding, error));
    if (m->region.some) {
        if (id == m->region.parent)
            m->owner = (struct slot_id_option){true, site};
        if (index + 1 == m->region.cut) {
            if (!m->links.regions.some || !m->owner.some)
                return mount_invalid(error);
            TRY(m->links.regions.value.tree->attach(turn, m->owner.value, error));
        }
    }
    return true;
}

// Places the rows of the region's windows, which were rendered before the transaction, and stages the
// rows that the windows need now.
static bool mount_place_windows(struct mounting *m, struct core_turn *turn, struct slot_id parent,
                                struct region_links links, struct any *program, struct core_fault *error) {
    struct mount_region *region = &m->region;
    if (!links.kept.some)
        return mount_invalid(error);
    struct forest_payload *payload = NEW(struct forest_payload);
    payload->windows = region->windows->first;
    struct rows_program rows = rows_program_new(m->state, links.kept.value, region->program,
                                                region->positions, mount_publish_row, m);
    struct instances_instances_plan_value none = {};
    struct slice_u32_plan_value_map_map unwritten = {};
    struct forest_sites sites = forest_sites_resume(
        windows_sites(&payload->windows, rows, (struct size_set){}, unwritten, (struct any){}),
        region->windows->second);
    TRY(forest_sites_place(&sites, turn, parent, region->rows, &none, &region->live, nullptr, error));
    struct image image = mount_image(m, true);
    struct core_eval_scope scope = image_as_core_eval_scope(UINT32_MAX, &image);
    struct forest_changes patch = {};
    struct rows_failure failure = {};
    if (!forest_sites_stage(sites, true, m->p, turn, &scope, &patch, &failure)) {
        if (failure.kind == ROWS_FAILURE_FAULT) {
            *error = failure.fault;
            return false;
        }
        m->trapped = true;
        m->boot_trap = failure.trap;
        return mount_invalid(error);
    }
    forest_changes_install(patch, &payload->windows);
    mount_take_journal(m, &image);
    payload->program = region->program;
    *program = (struct any){payload, ANY_FOREST_PAYLOAD};
    return true;
}

// Places the region under its owner. mount.rs:1038-1117
static bool mount_place_region(struct mounting *m, struct core_turn *turn, struct core_fault *error) {
    struct mount_region *region = &m->region;
    struct state_state *state = m->state;
    if (!m->owner.some || !m->links.regions.some)
        return mount_invalid(error);
    struct slot_id parent = m->owner.value;
    struct region_links links = m->links.regions.value;
    struct any program = region->program;
    if (region->windows) {
        TRY(mount_place_windows(m, turn, parent, links, &program, error));
    } else {
        struct instances_instances_plan_value none = {};
        TRY(links.tree->reconcile(turn, parent, region->rows, &none, &region->live, nullptr,
                                  mount_publish_row, m, state_state_row_literals(state).call, error));
    }
    if (region->kept.some)
        region->kept.value.first.fns->placed(region->kept.value.second, turn, parent);
    state->region = (struct mounted_region_option){
        true,
        {
            .render = links.render,
            .tree = links.tree,
            .descriptions = links.descriptions,
            .kept_links = links.kept,
#if !EXACT_CORE_PRODUCT
            .hostless_lists = links.hostless_lists,
#endif
            .uikit = admission_host_uikit_viewport(core_plan_links_admission_host(m->links),
                                                   m->links.style_column),
            .live = region->live,
            .program = program,
            .position = {parent, region->cut},
            .reads = region->reads,
            .rows = region->kept,
            .positions = region->positions,
        },
    };
    region->some = false;
    struct action_fault_u32_event_error_trap failed = {};
    if (!timers_boot_instances(m->p, state, m->questions, &failed)) {
        if (failed.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP) {
            m->trapped = true;
            m->boot_trap = failed.trap;
        }
        return mount_invalid(error);
    }
    return true;
}

static struct f64_option mount_dial_value(void *context, uint32_t id) {
    struct state_state *state = context;
    struct derived_option derived = state->derives.at[id];
    if (!derived.some)
        return (struct f64_option){};
    return plan_value_as_number(&state->graph.slots.at[derived.value.slot].value);
}

static struct root_reads_option mount_root_reads(void *context, size_t index) {
    struct state_state *state = context;
    return data_root_reads(&state->graph, nullptr, index);
}

// The first transaction. mount.rs:964-1196
static bool mount_publish(void *context, struct core_turn *turn, struct any_box_live_times_box_pair *out,
                          struct core_fault *error) {
    struct mounting *m = context;
    const struct plan *p = m->p;
    struct state_state *state = m->state;
    EACH (cell, m->alias_cells)
        TRY(core_turn_retain(turn, *cell, ROOT_KIND_SETTLEMENT, error));
    TRY(core_turn_mount_launch(turn, m->launch, mount_node, m, error));
    if (m->region.some)
        TRY(mount_place_region(m, turn, error));
    const struct column_link *columns = core_plan_links_selected_columns(&m->links);
    if (columns)
        columns->store->lines(turn, &m->journal);
    if (p->router.some
        && (slice_size_map_has(m->used, TEXT("prop.navigationPresentation"))
            || (p->route_splits.count && slice_size_map_has(m->used, TEXT("prop.navigationSplit"))
                && splits_asks_width(p))))
        state->split_saved_styles.requests = NEW(struct requests);
    if (p->router.some) {
        // A guard can have redirected the launch.
        const struct plan_value *router = p->router.value < state->graph.slots.count
                                              ? &state->graph.slots.at[p->router.value].value
                                              : nullptr;
        TRY(splits_apply_column_styles(p, state, router ? BOX(plan_value_clone(router)) : nullptr, turn,
                                       m->split_geom, error));
    }
    if (state->dials)
        TRY(dials_stage(p, turn, state->dials, m->paint, mount_dial_value, state, error));
    if (state->live_times) {
        struct live_times_bool_pair next = {};
        TRY(live_times_stage(state->live_times, turn, &m->mounted.names, state->now_ms,
                             state->live_times->context, &next, error));
        out->second = BOX(next.first);
    }
    // A restored selection may name deleted rows. Keep the boot questions
    // pending until their arguments reflect the mounted collection.
#if CORE_PLAN_LIST_SELECTION
    struct action_intents_option intents = state_state_initial_selection(state, p);
    if (intents.some) {
        intents.value.boot_questions = m->questions;
        m->initial_selection = intents;
        return true;
    }
#endif
    if (state->data) {
        struct any work = {};
        TRY(state->data->prepare(state->data->self, p, turn, m->questions, (struct mutation_effects_option){},
                                 mount_root_reads, state, &work, error));
        out->first = BOX(work);
    }
    return true;
}

static bool mount_turn(void *context, struct core_turn *turn, struct any_box_live_times_box_pair *out,
                       struct core_fault *error) {
    struct mounting *m = context;
    struct operands *styles = m->session->styles;
    return core_turn_with_baked_styles_any_box_live_times_box_pair(
        turn, styles ? styles->values(styles->self) : nullptr, mount_publish, m, out, error);
}

// mount.rs:185-1116
bool mount_stateful(struct state_session session, const struct boot_admitted *admitted, struct u32_list order,
                    struct u32_size_pair_option marker, const struct launch_scene *launch,
                    struct slice location, struct core_data_viewport_sample viewport_sample,
                    bool (*launch_rooted)(const struct plan *, struct slice,
                                          struct core_route_routes_plan_value_pair *out, struct slice *error),
                    struct viewport_geometry split_geom, struct host_facts_option host_facts,
                    [[maybe_unused]] struct carry_seed *carry, const struct kept_image *kept_seed,
                    struct state_session *out, struct slice *error) {
    struct state_state_root_font_option_pair *installed = NEW(struct state_state_root_font_option_pair);
    struct mounting *m = BOX(((struct mounting){
        .session = &session,
        .core = &session.core,
        .admitted = admitted,
        .links = admitted->links,
        .p = session.plan,
        .used = admitted->used,
        .order = order,
        .launch = launch,
        .split_geom = split_geom,
        .kept_seed = kept_seed,
        .state = &installed->first,
    }));
    const struct plan *p = m->p;
    struct state_state *state = m->state;
    struct core_route_routes_mut_route_links_pair_option routes = {};
    struct plan_value_option router = {};
    TRY(mount_routes(m, location, launch_rooted, &routes, &router, error));
    size_t pages = 0, mutations = 0;
    struct size_list root_order = {};
    TRY(mount_state(m, routes, viewport_sample, host_facts, &pages, &mutations, &root_order, error));
    mount_host_facts(m, host_facts);
    struct size_set guarded = {};
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (routing.some)
        TRY(routing.value.second.operations->lower(p, state, m->links.body.lower, &guarded, error));
    TRY(mount_slots(m, router, error));
    TRY(data_sources(state, m->core, pages, mutations, error));
    TRY(mount_roots(m, root_order, guarded, error));
    TRY(mount_late_slots(m, error));
    TRY(timers_init(p, m->links.body.lower, state, m->questions, error));

    m->headers = baked_sheet_headers(session.styles);
    m->paint = session.styles ? session.styles->paint(session.styles->self) : nullptr;
    m->theme = session_theme_of(&m->links, p);
    if (marker.some)
        TRY(mount_render_region(m, marker.value, error));
    TRY(mounted_sites_new(p, m->links.body.lower, &m->mounted, error));
    TRY(mount_fields(m, error));

    struct any_box_live_times_box_pair work = {};
    struct core_verdict verdict = {};
    if (!core_session_turn_any_box_live_times_box_pair(m->core, mount_turn, m, &work, &verdict)) {
        *error = m->refused_style.some ? field_style_refusal(p, m->refused_style.value)
                 : m->trapped          ? trap_message(&m->boot_trap, p)
                                       : admission_support_boot_refused(verdict);
        return false;
    }
    dials_refill(session.styles, m->core);
    if (work.second)
        state->live_times = work.second;
    if (work.first)
        state->data->install(state->data->self, *work.first, state->now_ms);
    delivered_named(state, p, m->links.property_mask);
    state->theme = m->theme;
    if (core_plan_sets_root_font(m->used))
        installed->second =
            (struct root_font_option){true, root_font_new(p, order, core_session_body_font(m->core),
                                                          (m->links.property_mask & LINKS_CONTROLS) != 0)};
    session.state = (struct mounted_state){{installed, ANY_STATE_STATE_ROOT_FONT_OPTION_PAIR}};
    session.mounted = m->mounted;
    session.journal = state_once(m->journal);
#if CORE_PLAN_LIST_SELECTION
    if (m->initial_selection.some) {
        struct u32_list settled = {};
        struct action_fault_u32_event_error_trap failed = {};
        if (!state_session_settle_intents(&session, m->initial_selection.value, &settled, &failed)) {
            struct builder text = {};
            action_fault_u32_event_error_trap_debug(&text, &failed);
            *error = built(&text);
            return false;
        }
    }
#endif
    *out = session;
    return true;
}
