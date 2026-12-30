// engine/core-plan/src/state/data.rs
#include "../core-plan.h"

// The Debug form of a fault, which is its variant's name. A demand cell is defined only with the
// faults of the edges and the phases, and none of those is a layout refusal.
static struct slice data_fault_debug(struct core_fault fault) {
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
    if (fault.kind == CORE_FAULT_LAYOUT_REFUSED)
        UNREACHABLE("the Debug form of a layout refusal");
    return NAMES[fault.kind];
}

// A `Value::Bool`.
static struct plan_value bool_value(bool value) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value};
}

// Adds one source to the graph, or gives the Debug form of its fault.
static bool data_source(struct state_state *state, struct core_session *core, struct plan_value value,
                        struct slice *error) {
    uint32_t id;
    struct core_fault fault = {};
    if (bindings_bindings_plan_value_unit_destination_source(&state->graph, core, value, &id, &fault))
        return true;
    *error = data_fault_debug(fault);
    return false;
}

// data.rs:19-22
struct plan_value data_baked_decode(struct state_state *state, size_t index) {
    if (!state->plan)
        UNREACHABLE("mounted plan");
    const struct plan *plan = state->plan;
    struct plan_value value = {};
    struct plan_error error = {};
    if (!plan_value_from_bytes(plan_bytes(plan, plan->resources.at[index].initial), &value, &error))
        UNREACHABLE("validated at mount");
    return value;
}

// data.rs:24-29
// Only an expression read pins a second decode (LLP 1027 D11).
const struct plan_value *data_baked_read(struct data_baked *self, struct state_state *state, size_t index,
                                         bool expression) {
    if (expression)
        self->kept = true;
    if (!self->decoded.some)
        self->decoded = (struct plan_value_option){true, data_baked_decode(state, index)};
    return &self->decoded.value;
}

// data.rs:31-41
bool data_baked_matches(struct data_baked *self, struct state_state *state, size_t index,
                        const struct plan_value *value) {
    struct plan_value decoded = {};
    const struct plan_value *base = &decoded;
    if (self->decoded.some)
        base = &self->decoded.value;
    else
        decoded = data_baked_decode(state, index);
    return core_eval_equivalent(base, value);
}

// data.rs:63-67
struct data_baked *state_state_released_baked(struct state_state *self, size_t i) {
    struct data_baked *baked = size_data_baked_map_get(self->baked, i);
    if (baked && self->graph.slots.at[baked->cell].value.kind == PLAN_VALUE_UNIT)
        return baked;
    return nullptr;
}

// data.rs:70-75
// An equal write, including a revert in the same turn, keeps the cell empty.
struct plan_value state_state_resource_write(struct state_state *self, size_t i, struct plan_value value) {
    struct data_baked *baked = state_state_released_baked(self, i);
    if (baked && data_baked_matches(baked, self, i, &value))
        return (struct plan_value){.kind = PLAN_VALUE_UNIT};
    return value;
}

// data.rs:77-83
const struct plan_value *state_state_resource_cell(struct state_state *self, size_t i) {
    struct data_baked *baked = state_state_released_baked(self, i);
    if (baked)
        return data_baked_read(baked, self, i, false);
    size_t index = self->data->cell(self->data->self, i, RESOURCE_PART_VALUE);
    return &self->graph.slots.at[index].value;
}

// data.rs:86-104
struct root_reads_option data_root_reads(const struct bindings_bindings_plan_value_unit_destination *graph,
                                         const struct bindings_candidate_plan_value *candidate,
                                         size_t index) {
    if (index >= graph->bindings.count)
        return (struct root_reads_option){};
    const struct bindings_binding_unit_destination *binding = &graph->bindings.at[index];
    struct size_size_pair_option derive = {};
    switch (binding->target.kind) {
    case DESTINATION_DERIVE:
        derive = (struct size_size_pair_option){true,
                                                {binding->target.derive.first, binding->target.derive.third}};
        break;
    case DESTINATION_RESOURCE:
        break;
    default:
        return (struct root_reads_option){};
    }
    struct size_set cells = binding->reads;
    if (candidate)
        cells = bindings_candidate_plan_value_reads(candidate, graph, index);
    size_t clock = bindings_bindings_plan_value_unit_destination_clock_source(graph);
    bool after_alias = derive.some && graph->slots.count < clock && size_set_has(cells, clock - 1);
    return (struct root_reads_option){true, {.cells = cells, .derive = derive, .after_alias = after_alias}};
}

// The failure readers' rows, gathered from the code of every row.
struct failure_readers_scan {
    const struct plan *plan;
    struct size_set readers;
};

static void failure_reader_step(void *context, struct bytecode_instruction step) {
    struct failure_readers_scan *scan = context;
    if (step.op == OPCODE_FAILURE_RESOURCE)
        size_set_add(&scan->readers, step.args.at[0]);
}

static void failure_reader_row(void *context, struct plan_code row) {
    struct failure_readers_scan *scan = context;
    struct code_scan walk = {};
    code_scan_walk(&walk, plan_code_at(scan->plan, row), failure_reader_step, scan);
}

// data.rs:106-116
struct size_list state_data_failure_readers(const struct plan *plan) {
    struct failure_readers_scan scan = {plan, {}};
    plan_each_code(plan, failure_reader_row, &scan);
    struct size_list out = {};
    EACH (reader, scan.readers)
        PUSH(&out, *reader);
    return out;
}

// data.rs:120-124
// Failure readers occupy the last resource cells before the mutation rows.
struct size_option state_state_failure_cell(struct state_state *self, size_t index) {
    if (!self->data)
        return (struct size_option){};
    struct size_list readers = self->data->failure_readers(self->data->self);
    // The readers are sorted and distinct, so a binary search finds the one that is `index`.
    size_t lo = 0, hi = readers.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (readers.at[mid] == index)
            return (struct size_option){true, self->mutation_start - readers.count + mid};
        if (readers.at[mid] < index)
            lo = mid + 1;
        else
            hi = mid;
    }
    return (struct size_option){};
}

// data.rs:127-163
bool data_sources(struct state_state *state, struct core_session *core, size_t pages, size_t mutations,
                  struct slice *error) {
    if (state->data) {
        struct resource_rows rows = state->data->resources(state->data->self);
        // Each resource has a stand-in, then its Pending, Failed and Current flags.
        EACH (stand_in, resource_rows_stand_ins(&rows)) {
            TRY(data_source(state, core, plan_value_clone(*stand_in), error));
            for (int flag = 0; flag < 3; flag++)
                TRY(data_source(state, core, bool_value(false), error));
        }
        // SELECT is u32::MAX in this program, so every page has its paginated cells.
        for (size_t page = 0; page < pages; page++) {
            for (size_t cell = 1; cell < PAGE_CELLS; cell++)
                TRY(data_source(state, core, bool_value(false), error));
            TRY(data_source(state, core, PLAN_VALUE_NONE, error));
        }
        struct size_list readers = state->data->failure_readers(state->data->self);
        for (uint32_t i = 0; i < readers.count; i++)
            TRY(data_source(state, core, PLAN_VALUE_NONE, error));
    }
    for (size_t i = 0; i < mutations; i++) {
        TRY(data_source(state, core, bool_value(false), error));
        TRY(data_source(state, core, PLAN_VALUE_NONE, error));
    }
    return true;
}

// data.rs:165-167
size_t data_mutation_cell(size_t start, size_t index, bool failed) {
    return start + index * 2 + failed;
}

// The number of leading rows whose resource is below `resource`, as partition_point gives it.
static size_t visit_rows_before(struct visit_inputs_row_list rows, size_t resource) {
    size_t lo = 0, hi = rows.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (rows.at[mid].resource < resource)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// Asks the book about `resource` with the scope, and the answer that another resource showed.
static bool data_ask_book(const struct plan *plan, struct state_state *state, size_t resource,
                          struct core_eval_scope *scope, enum demand demand,
                          const struct core_data_question *prior, struct core_data_question_option *out,
                          struct trap *error) {
    struct plan_value_option answer = {};
    if (state->geometry)
        answer = geometry_samples_answer(state->geometry, resource);
    return state->data->ask(state->data->self, resource, plan, state->run, scope, demand, prior, answer, out,
                            error);
}

// data.rs:169-209
bool state_data_ask(const struct plan *plan, struct state_state *state, size_t resource,
                    struct core_eval_scope *scope, enum demand demand, const struct core_data_question *prior,
                    struct visits_edits_option edits, struct core_data_question_option *out,
                    struct trap *error) {
    if (!state->data || !state->run) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {}};
        return false;
    }
    if (state->visit_inputs) {
        size_t start = visit_rows_before(plan->visit_inputs, resource);
        struct visit_inputs_row_list rest = SUBLIST(plan->visit_inputs, start, plan->visit_inputs.count);
        size_t count = visit_rows_before(rest, resource + 1);
        if (count > 0) {
            struct visit_inputs_row_list rows = SUBLIST(rest, 0, count);
            struct core_eval_scope *frame =
                state->visit_inputs(plan, rows, scope, edits, &state->bodies, state->run);
            return data_ask_book(plan, state, resource, frame, demand, prior, out, error);
        }
    }
    return data_ask_book(plan, state, resource, scope, demand, prior, out, error);
}

// The answer that another resource holds for a shared answer, and the resource's cell.
struct take_answers_context {
    const struct plan *plan;
    struct state_state *state;
};

static struct plan_value_option take_answer_value(void *context, size_t peer) {
    struct take_answers_context *c = context;
    size_t failed_cell = core_data_cell(c->plan, peer, RESOURCE_PART_FAILED);
    const struct plan_value *failed = &c->state->graph.slots.at[failed_cell].value;
    if (failed->kind == PLAN_VALUE_BOOL && failed->bool_)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_clone(state_state_resource_cell(c->state, peer))};
}

// data.rs:213-220
// Start a changed question from the answer that another resource showed before this turn.
void data_take_answers(const struct plan *plan, struct state_state *state, size_t resource,
                       struct core_data_question *question) {
    if (!state->data)
        return;
    struct take_answers_context context = {plan, state};
    struct resource_rows rows = state->data->resources(state->data->self);
    resource_rows_take_answers(&rows, plan, resource, question, take_answer_value, &context);
}

// data.rs:222-228
// SELECT is u32::MAX in this program, so the paginated flags are always read.
struct plan_value_x5_option data_tail_flags(const struct core_data_question *question) {
    return core_data_question_page_flags(question);
}

// data.rs:230-291
bool data_boot_question(const struct plan *plan, struct state_state *state,
                        struct size_plan_value_map changes, struct size_core_data_question_map *questions,
                        size_t resource, struct slice *error) {
    struct image scope = image_new(UINT32_MAX, state, changes);
    scope.questions = (struct size_core_data_question_map_option){true, *questions};
    struct core_eval_scope view = image_as_core_eval_scope(UINT32_MAX, &scope);
    struct core_data_question_option question = {};
    struct trap trap_error = {};
    bool asked = state_data_ask(plan, state, resource, &view, DEMAND_OBSERVE, nullptr,
                                (struct visits_edits_option){}, &question, &trap_error);
    *questions = scope.questions.value;
    if (!asked) {
        struct builder message = {};
        put_format(&message, "resource {}: ", resource);
        trap_debug(&message, &trap_error);
        *error = built(&message);
        return false;
    }
    struct size_set reads = scope.reads;
    if (question.some) {
        const struct core_data_question *q = &question.value;
        const struct plan_value *value = nullptr;
        switch (q->kind) {
        case CORE_DATA_QUESTION_SAMPLE:
            value = &q->sample;
            break;
        case CORE_DATA_QUESTION_BAKED:
            value = &q->baked.value;
            break;
        case CORE_DATA_QUESTION_UNMOUNT:
            value = &q->unmount;
            break;
        default:
            break;
        }
        if (value)
            state->graph.slots.at[core_data_cell(plan, resource, RESOURCE_PART_VALUE)].value =
                plan_value_clone(value);
        struct book *data = state->data;
        state->graph.slots.at[core_data_cell(plan, resource, RESOURCE_PART_PENDING)].value =
            bool_value(core_data_question_pending(q));
        state->graph.slots.at[core_data_cell(plan, resource, RESOURCE_PART_FAILED)].value =
            bool_value(core_data_question_failed(q));
        state->graph.slots.at[core_data_cell(plan, resource, RESOURCE_PART_CURRENT)].value =
            bool_value(data->question_current(data->self, resource, q));
        struct plan_value_x5_option flags = data_tail_flags(q);
        if (flags.some) {
            size_t start = data->cell(data->self, resource, RESOURCE_PART_HAS_MORE);
            for (uint32_t offset = 0; offset < 5; offset++)
                state->graph.slots.at[start + offset].value = flags.value.at[offset];
        }
        struct size_option failure_slot = state_state_failure_cell(state, resource);
        if (failure_slot.some)
            state->graph.slots.at[failure_slot.value].value =
                core_data_failure_option(data->cause(data->self, resource, q));
        if (state->route_guards.count
            && (q->kind == CORE_DATA_QUESTION_SAMPLE || q->kind == CORE_DATA_QUESTION_BAKED
                || q->kind == CORE_DATA_QUESTION_REJECTED))
            size_set_add(&state->settled.resources, resource);
        size_core_data_question_map_put(questions, resource, *q);
    }
    struct book *data = state->data;
    data->bind(data->self, resource, state->graph.bindings.count);
    bindings_bindings_plan_value_unit_destination_subscribe(
        &state->graph, (struct bindings_binding_unit_destination){
                           .target = {.kind = DESTINATION_RESOURCE, .resource = resource}, .reads = reads});
    return true;
}

// data.rs:306-320
bool staging_stage(struct staging *self, struct core_turn *turn, size_t index, struct plan_value value,
                   struct core_fault *error) {
    return bindings_candidate_plan_value_stage(&self->candidate, &self->state->graph, turn, index, value,
                                               &self->affected, core_eval_equivalent, error);
}

// data.rs:323-332
// Ask again for each visit's resources that read one of these slots.
bool staging_ask_visits(struct staging *self, bool (*edited)(void *context, uint32_t), void *context,
                        struct core_fault *error) {
    EACH (input, self->plan->visit_inputs) {
        if (!input->initial_only && edited(context, input->slot)) {
            if (!self->state->data) {
                *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                return false;
            }
            size_t resource = input->resource;
            size_set_add(&self->affected, self->state->data->binding(self->state->data->self, resource));
        }
    }
    return true;
}

// The value of a failure option: `Failure::option`, the value that a failure flag holds.
static struct plan_value failure_value(struct core_data_failure_option failure) {
    return core_data_failure_option(failure.some ? &failure.value : nullptr);
}

// Whether a mutation of `index` is observed by this turn.
static bool mutation_is_observed(struct size_slice_pair_list observing, size_t index) {
    EACH (pair, observing)
        if (pair->first == index)
            return true;
    return false;
}

// The equality of values that the instance layer asks for, with no context.
static bool equal_values_no_context(void *context, const struct plan_value *a, const struct plan_value *b) {
    (void)context;
    return core_eval_equivalent(a, b);
}

// data.rs:334-374
bool staging_mutations(struct staging *self, struct core_turn *turn, const struct mutation_effects *mutations,
                       struct size_slice_pair_list observing,
                       const struct instances_context_plan_value *context,
                       struct slice_u32_plan_value_map_map *locals, struct core_fault *error) {
    EACH (flag, mutations->flags) {
        size_t index = flag->first;
        struct plan_value pending = bool_value(flag->second);
        EACH (key, mutations->keys)
            if (key->first == index) {
                pending = plan_value_clone(&key->second);
                break;
            }
        size_t id = data_declaration(self->state->data->self, index);
        struct u32_x2_option status = plan_mutation_status(self->plan, id);
        if (status.some) {
            uint32_t busy = status.value.at[0];
            uint32_t failed_status = status.value.at[1];
            struct instances_context_plan_value_option found =
                state_state_mutation_context(self->state, index);
            const struct instances_context_plan_value *owner = found.some ? &found.value : nullptr;
            if (!owner && mutation_is_observed(observing, index))
                owner = context;
            if (!owner)
                continue;
            TRY(instances_context_plan_value_stage(owner, locals, busy, pending, equal_values_no_context,
                                                   nullptr, error));
            TRY(instances_context_plan_value_stage(owner, locals, failed_status, failure_value(flag->third),
                                                   equal_values_no_context, nullptr, error));
            continue;
        }
        TRY(staging_stage(self, turn, data_mutation_cell(self->state->mutation_start, index, false), pending,
                          error));
        TRY(staging_stage(self, turn, data_mutation_cell(self->state->mutation_start, index, true),
                          failure_value(flag->third), error));
    }
    return true;
}
