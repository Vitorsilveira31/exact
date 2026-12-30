// engine/core-plan/src/state/delivered.rs
#include "../core-plan.h"

static const struct plan_value DELIVERED_NAMED = {.kind = PLAN_VALUE_BOOL, .bool_ = true};

static size_t state_state_landing_source(struct state_state *self, const struct plan *plan);
static void state_state_set_landing(struct state_state *self, const struct plan *plan,
                                    struct plan_value landing);

// Whether two lists are one allocation (`Items::ptr_eq`).
static bool items_same(struct plan_value_list a, struct plan_value_list b) {
    return a.at == b.at;
}

static bool u32_has(struct u32_list list, uint32_t item) {
    EACH (x, list)
        if (*x == item)
            return true;
    return false;
}

static bool delivered_keyed(const struct plan *p, uint32_t r) {
    return p->regions.at[r].kind == REGION_KIND_EACH;
}

// The regions a keyed region's rows can hang from: `!keyed(r) && !skip[r]`.
static bool delivered_choice(const struct plan *p, struct bool_list skip, uint32_t r) {
    return !delivered_keyed(p, r) && !skip.at[r];
}

// The region around `r`: the region of its arm.
static struct u32_option delivered_around(const struct plan *p, uint32_t r) {
    const struct regions_row *row = &p->regions.at[r];
    if (!row->arm.some)
        return (struct u32_option){};
    return (struct u32_option){true, plan_arm(p, row->arm.value)->region};
}

static bool delivered_in_panel(const struct plan *p, struct u32_list panels, uint32_t r) {
    struct u32_option parent = p->regions.at[r].parent;
    return parent.some && u32_has(panels, parent.value);
}

// Whether `r` or a region around it is in a panel.
static bool delivered_reached(const struct plan *p, struct u32_list panels, uint32_t r) {
    for (struct u32_option at = {true, r}; at.some; at = delivered_around(p, at.value))
        if (delivered_in_panel(p, panels, at.value))
            return true;
    return false;
}

static bool delivered_window(const struct plan *p, uint32_t r) {
    struct u32_option parent = p->regions.at[r].parent;
    return parent.some && lists_enabled(p, parent.value);
}

// Whether a region around `r` is a window's list.
static bool delivered_windowed(const struct plan *p, uint32_t r) {
    for (struct u32_option at = delivered_around(p, r); at.some; at = delivered_around(p, at.value))
        if (delivered_window(p, at.value))
            return true;
    return false;
}

static void delivered_count_parent(uint32_t *children, struct u32_option parent) {
    if (parent.some)
        children[parent.value]++;
}

// delivered.rs:24-46
struct u32_u32_pair_list delivered_regions(const struct plan *p) {
    struct u32_u32_pair_list out = {};
    struct u32_list retained = delivered_kept(p);
    if (lists_uses_window(p)) {
        for (uint32_t id = 0; id < p->regions.count; id++) {
            const struct regions_row *row = &p->regions.at[id];
            if (row->kind == REGION_KIND_EACH && row->parent.some && lists_enabled(p, row->parent.value))
                PUSH(&retained, id);
        }
    }
    SORT(&retained, u32_order);
    DEDUP(&retained, u32_order);
    EACH (region, retained) {
        const struct regions_row *row = &p->regions.at[*region];
        struct u32_option resource = delivered_resource(plan_code_at(p, row->subject));
        if (!resource.some)
            continue;
        bool fed = false;
        if (resource.value < p->resources.count) {
            const struct resources_row *r = &p->resources.at[resource.value];
            fed = r->each.len == 0 && !plan_pagination(p, resource.value)
                  && plan_type(p, r->ty)->kind == TYPE_KIND_LIST
                  && plan_fetch_named(p, plan_str(p, r->source));
        }
        if (fed && delivered_own(plan_code_at(p, row->key)))
            PUSH(&out, ((struct u32_u32_pair){*region, resource.value}));
    }
    return out;
}

// delivered.rs:55-62
struct u32_option delivered_sole(const struct plan *p) {
    struct bool_list skip = plan_component_regions(p);
    uint32_t root = 0, outers = 0;
    for (uint32_t r = 0; r < p->regions.count; r++) {
        if (p->regions.at[r].arm.some || skip.at[r])
            continue;
        if (outers == 0)
            root = r;
        outers++;
    }
    if (outers != 1)
        return (struct u32_option){};
    EACH (u, p->component_uses)
        if (!u->arm.some)
            return (struct u32_option){};
    if (p->regions.at[root].kind != REGION_KIND_EACH)
        return (struct u32_option){};
    return (struct u32_option){true, root};
}

// delivered.rs:80-173
struct u32_list delivered_kept(const struct plan *p) {
    struct u32_option root = delivered_sole(p);
    struct u32_list panels = {};
    if (columns_needs_columns(p))
        panels = tabs_panel_sites(p);
    struct bool_list skip = plan_component_regions(p);
    bool own =
        root.some ? !delivered_reached(p, panels, root.value) : (panels.count == 0 && !lists_uses_window(p));
    if (!own)
        return (struct u32_list){};
    if (root.some && p->regions.count == 1) {
        struct u32_list only = {};
        PUSH(&only, root.value);
        return only;
    }

    uint32_t *children = allocate(p->nodes.count * sizeof *children);
    for (uint32_t i = 0; i < p->nodes.count; i++)
        delivered_count_parent(children, p->nodes.at[i].parent);
    for (uint32_t i = 0; i < p->component_uses.count; i++)
        delivered_count_parent(children, p->component_uses.at[i].parent);
    for (uint32_t i = 0; i < p->component_slots.count; i++)
        delivered_count_parent(children, p->component_slots.at[i].parent);
    for (uint32_t i = 0; i < p->regions.count; i++)
        delivered_count_parent(children, p->regions.at[i].parent);

    // The regions before this one, by the node or else the arm that holds each directly.
    bool *in_node = allocate(p->nodes.count * sizeof *in_node);
    bool *in_arm = allocate(p->arms.count * sizeof *in_arm);
    bool *kept = allocate(p->regions.count * sizeof *kept);
    for (uint32_t r = 0; r < p->regions.count; r++) {
        if ((root.some && root.value == r) || !delivered_keyed(p, r) || delivered_reached(p, panels, r))
            continue;
        // From the region through the conditions around it to the node that holds its rows.
        struct u32_option at = {true, r};
        bool first = true, held = false;
        while (at.some) {
            const struct regions_row *here = &p->regions.at[at.value];
            if (here->parent.some) {
                first = first && !in_node[here->parent.value];
                held = true;
                break;
            }
            first = first && (!here->arm.some || !in_arm[here->arm.value]);
            struct u32_option next = delivered_around(p, at.value);
            at = next.some && delivered_choice(p, skip, next.value) ? next : (struct u32_option){};
        }
        const struct regions_row *row = &p->regions.at[r];
        bool sole = row->parent.some && children[row->parent.value] == 1;
        bool keep = false;
        if (held) {
            if (delivered_windowed(p, r))
                keep = sole && lists_windows_section(p, r);
            else if (panels.count == 0)
                keep = first || (!root.some && !beside_in_row(p, r));
            else
                keep = sole;
        }
        kept[r] = keep;
        // A condition with such a region in each arm always renders one.
        const struct regions_row *at_row = row;
        for (;;) {
            if (at_row->parent.some) {
                in_node[at_row->parent.value] = true;
                break;
            }
            if (!at_row->arm.some)
                break;
            in_arm[at_row->arm.value] = true;
            at_row = &p->regions.at[plan_arm(p, at_row->arm.value)->region];
            bool all = true;
            for (uint32_t i = 0; i < at_row->arms.len; i++)
                all = all && in_arm[at_row->arms.start + i];
            if (at_row->arms.len < 2 || !all)
                break;
        }
    }

    struct u32_list out = {};
    if (root.some)
        PUSH(&out, root.value);
    for (uint32_t r = 0; r < p->regions.count; r++) {
        bool nested = kept[r];
        for (struct u32_option at = delivered_around(p, r); nested && at.some;
             at = delivered_around(p, at.value))
            nested = (root.some && root.value == at.value) || kept[at.value]
                     || delivered_choice(p, skip, at.value);
        if (nested)
            PUSH(&out, r);
    }
    return out;
}

// delivered.rs:198-213
struct vm_admission delivered_admitted(const struct plan *p, const struct core_plan_links *links,
                                       struct vm_admission a) {
    // The program's select has every bit, so the delivered bit is on.
    if (links->property_mask & DELIVERED && links->product.some && p->regions.count && a.missing.count == 0
        && links->regions.some && !(links->regions.value.interval)(p).some)
        vm_admission_count(&a, TEXT("regions.delivered-unlinked"), 1, false);
    return a;
}

// delivered.rs:217-228
struct region_links delivered_delivering(struct region_links links,
                                         bool (*occurrences)(struct any, const struct plan *, uint32_t,
                                                             struct core_eval_scope *, struct template_kept *,
                                                             struct occurrences *out, struct trap *error)) {
    if (links.kept.some)
        links.kept.value.occurrences = occurrences;
    return links;
}

// delivered.rs:244-253
bool delivered_tabs(struct any program, const struct plan *p, uint32_t region, struct core_eval_scope *scope,
                    struct template_kept *kept, struct u32_option (*from)(const struct plan *, uint32_t),
                    struct occurrences *out, struct trap *error) {
    struct forest *forest = nullptr;
    if (!tabs_forest(program, &forest, error))
        return false;
    return forest_delivered(forest, region, p, scope, kept, from, out, error);
}

// delivered.rs:263-277
struct delivered_landing_option delivered_landing_of(const struct plan_value *source) {
    if (source->kind != PLAN_VALUE_RECORD)
        return (struct delivered_landing_option){};
    const struct plan_value_list *landing = &source->record;
    if (landing->count < 4)
        return (struct delivered_landing_option){};
    const struct plan_value *reply = &landing->at[0], *held = &landing->at[2], *resource = &landing->at[3];
    if (reply->kind != PLAN_VALUE_LIST || held->kind != PLAN_VALUE_LIST
        || resource->kind != PLAN_VALUE_NUMBER)
        return (struct delivered_landing_option){};
    return (struct delivered_landing_option){
        true, {.reply = reply->list, .held = held->list, .resource = resource->number}};
}

// delivered.rs:287-289
// The source of a landing: after those of the plan's mutations, before the derives'. No
// instruction reads it.
static size_t state_state_landing_source(struct state_state *self, const struct plan *plan) {
    return data_mutation_cell(self->mutation_start, plan->mutations.count, false);
}

// delivered.rs:290-292
const struct plan_value *state_state_landing(struct state_state *self, const struct plan *plan) {
    return &self->graph.slots.at[state_state_landing_source(self, plan)].value;
}

// delivered.rs:293-296
static void state_state_set_landing(struct state_state *self, const struct plan *plan,
                                    struct plan_value landing) {
    self->graph.slots.at[state_state_landing_source(self, plan)].value = landing;
}

// delivered.rs:298-302
void state_state_rest(struct state_state *self, const struct plan *plan) {
    if (state_state_landing(self, plan)->kind == PLAN_VALUE_RECORD)
        state_state_set_landing(self, plan, DELIVERED_NAMED);
}

// delivered.rs:305-318
bool state_state_lands(struct state_state *self, const struct plan *plan,
                       struct core_data_target_option target,
                       const struct plan_value_core_data_failure_result *answer) {
    if (!target.some || target.value.kind != CORE_DATA_TARGET_RESOURCE || !answer->ok
        || answer->value.kind != PLAN_VALUE_LIST)
        return false;
    size_t index = target.value.resource;
    size_t cell = core_data_cell(plan, index, RESOURCE_PART_VALUE);
    const struct plan_value *held = &self->graph.slots.at[cell].value;
    if (held->kind != PLAN_VALUE_LIST)
        return false;
    struct delivered_landing_option landing = delivered_landing_of(state_state_landing(self, plan));
    return landing.some && landing.value.resource == (double)index
           && items_same(landing.value.held, held->list)
           && items_same(landing.value.reply, answer->value.list);
}

// delivered.rs:324-330
size_t delivered_mutations(bool data, uint32_t select, const struct plan *p) {
    if (!data)
        return 0;
    return p->mutations.count + ((select & DELIVERED) ? 1 : 0);
}

// delivered.rs:332-336
void delivered_named(struct state_state *state, const struct plan *plan, uint32_t mask) {
    if (mask & DELIVERED)
        state_state_set_landing(state, plan, DELIVERED_NAMED);
}

// delivered.rs:379-396
bool delivered_stage_reply(struct staging *staging, struct core_turn *turn, size_t resource,
                           struct plan_value_core_data_failure_result answer, struct core_fault *error) {
    struct delivered_landing_option landing =
        delivered_landing_of(state_state_landing(staging->state, staging->plan));
    bool has_list = false;
    struct plan_value_list list = {};
    if (landing.some && items_same(landing.value.reply, landing.value.held)) {
        answer = (struct plan_value_core_data_failure_result){
            .ok = true, .value = {.kind = PLAN_VALUE_LIST, .list = landing.value.reply}};
    } else if (landing.some) {
        answer = (struct plan_value_core_data_failure_result){.ok = true, .value = {.kind = PLAN_VALUE_UNIT}};
        has_list = true;
        list = landing.value.reply;
    }
    if (!staging_reply(staging, turn, resource, answer, error))
        return false;
    size_t cell = core_data_cell(staging->plan, resource, RESOURCE_PART_VALUE);
    struct plan_value *place = size_plan_value_map_get(staging->candidate.changes, cell);
    if (has_list && place)
        *place = (struct plan_value){.kind = PLAN_VALUE_LIST, .list = list};
    return true;
}

// delivered.rs:401-418
const struct plan_value *state_session_held(bool data, uint32_t select, struct state_session *self,
                                            struct core_data_target target) {
    (void)data;
    switch (target.kind) {
    case CORE_DATA_TARGET_RESOURCE:
        if ((select & PAGINATED) && plan_pagination(self->plan, target.resource))
            return nullptr;
        return state_session_resource_value(self, target.resource);
    case CORE_DATA_TARGET_MEMBER: {
        struct state_state *state = mounted_state_as_ref(&self->state);
        if (!state || !state->data)
            return nullptr;
        return state->data->member_value(state->data->self, target.member.family, target.member.id);
    }
    default:
        return nullptr;
    }
}

// delivered.rs:428-437
const struct plan_value *state_session_decoded(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return nullptr;
    const struct plan_value *landing = state_state_landing(state, self->plan);
    return landing->kind == PLAN_VALUE_RECORD ? landing : nullptr;
}

static struct plan_value_core_data_failure_result delivered_unspecified(void) {
    return (struct plan_value_core_data_failure_result){.ok = false,
                                                        .error = core_data_failure_unspecified()};
}

// delivered.rs:446-470
struct plan_value_core_data_failure_result state_session_http_answer(struct state_session *self,
                                                                     struct core_data_capability cap,
                                                                     struct u8_list body) {
    struct core_data_target_option target = state_session_work_target(self, cap);
    if (!target.some)
        return delivered_unspecified();
    const struct plan_value *held = state_session_held(true, UINT32_MAX, self, target.value);
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->data)
        return delivered_unspecified();
    struct book *data = state->data;
    const struct plan_value *landing = state_state_landing(state, self->plan);
    // The ask: the held list with its resource, when the landing waits for an answer.
    struct plan_value *ask = nullptr;
    if (target.value.kind == CORE_DATA_TARGET_RESOURCE && held && held->kind == PLAN_VALUE_LIST
        && ((landing->kind == PLAN_VALUE_BOOL && landing->bool_) || landing->kind == PLAN_VALUE_RECORD)) {
        struct plan_value_list items = {};
        PUSH(&items, ((struct plan_value){.kind = PLAN_VALUE_LIST, .list = held->list}));
        PUSH(&items,
             ((struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = (double)target.value.resource}));
        ask = NEW(struct plan_value);
        *ask = (struct plan_value){.kind = PLAN_VALUE_RECORD, .record = items};
    }
    struct plan_value_core_data_failure_result decoded =
        data->decode(data->self, self->plan, target.value, body, ask ? ask : held);
    if (!decoded.ok || !ask)
        return decoded;
    struct delivered_landing_option answer = delivered_landing_of(&decoded.value);
    if (!answer.some)
        return delivered_unspecified();
    struct plan_value reply = {.kind = PLAN_VALUE_LIST, .list = answer.value.reply};
    state_state_set_landing(state, self->plan, decoded.value);
    return (struct plan_value_core_data_failure_result){.ok = true, .value = reply};
}

// delivered.rs:476-490
struct size_bool_pair state_session_show(bool data, uint32_t select, struct state_session *self,
                                         struct core_data_capability cap,
                                         struct plan_value_core_data_failure_result *answer) {
    (void)data;
    bool landed = false;
    if (select & DELIVERED) {
        struct core_data_target_option target = state_session_work_target(self, cap);
        struct state_state *state = mounted_state_as_mut(&self->state);
        if (state) {
            if (state_state_lands(state, self->plan, target, answer)) {
                *answer = (struct plan_value_core_data_failure_result){
                    .ok = false, .error = core_data_failure_unspecified()};
                landed = true;
            } else {
                state_state_rest(state, self->plan);
            }
        }
    }
    return (struct size_bool_pair){core_session_outcomes(&self->core).count, landed};
}

// delivered.rs:531-544
struct instances_context_plan_value_option state_state_mutation_context(struct state_state *self,
                                                                        size_t index) {
    if (!self->data)
        return (struct instances_context_plan_value_option){};
    struct resource_rows rows = self->data->resources(self->data->self);
    if (!rows.owners)
        return (struct instances_context_plan_value_option){};
    struct slice address = {};
    bool found = false;
    EACH (observer, rows.owners->entries(self->data))
        if (observer->first == index) {
            address = observer->second;
            found = true;
            break;
        }
    if (!found)
        return (struct instances_context_plan_value_option){};
    EACH (live, timers_instance_lives(self, nullptr)) {
        struct instances_context_plan_value_option context =
            instances_instances_plan_value_mounted_context(*live, address);
        if (context.some)
            return context;
    }
    return (struct instances_context_plan_value_option){};
}
