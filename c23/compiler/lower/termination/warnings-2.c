// contract/lower/src/termination/warnings.rs
#include "../lower.h"

#define ROUTED TEXT("@route_res:")

// One derive that a body reads more than once: its id, its readings and the cost of the readings after the first.
struct reread_read {
    uint32_t id;
    uint64_t times;
    uint64_t cost;
};
LIST(reread_read_list, struct reread_read);

static uint64_t reread_saturating_mul(uint64_t a, uint64_t b) {
    return a != 0 && b > UINT64_MAX / a ? UINT64_MAX : a * b;
}

static uint64_t reread_total(struct reread_read_list reads) {
    uint64_t sum = 0;
    EACH (read, reads)
        sum += read->cost;
    return sum;
}

// The derives that one body reads more than once, with the cost of the readings after the first.
static struct reread_read_list reread_again(const struct plan *plan, struct plan_code body,
                                            struct u32_u64_map derives) {
    struct u32_u64_map reads = {};
    size_t branch = 0;
    struct bytecode_instruction_bytecode_decode_error_result_list steps =
        bytecode_instructions(plan_code(plan, body));
    EACH (item, steps) {
        if (!item->ok)
            continue;
        const struct bytecode_instruction *step = &item->value;
        switch (step->op) {
        // The steps up to the target run for some values or items only.
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_JUMP_IF_NONE:
        case OPCODE_MAP:
        case OPCODE_FILTER:
            if (step->args.at[0] > branch)
                branch = step->args.at[0];
            break;
        case OPCODE_LOAD_DERIVE:
            if (step->pc < branch)
                break;
            {
                uint32_t id = (uint32_t)step->args.at[0];
                const struct derives_row *derive = plan_derive(plan, id);
                // A `match` reads its subject under a name of the compiler's.
                bool ours = slice_starts(plan_str(plan, derive->name), TEXT("__match"));
                if (derive->unsettled && !ours) {
                    uint64_t *times = u32_u64_map_entry(&reads, id, NULL);
                    *times += 1;
                }
            }
            break;
        default:
            break;
        }
    }
    struct reread_read_list costs = {};
    EACH (entry, reads) {
        const uint64_t *cost = u32_u64_map_get(derives, entry->key);
        if (!cost || *cost == 0 || entry->value <= 1)
            continue;
        struct reread_read row = {entry->key, entry->value, reread_saturating_mul(*cost, entry->value - 1)};
        PUSH(&costs, row);
    }
    return costs;
}

// warnings.rs:392-441
struct slice warnings_reread_note(const struct plan *plan, struct termination_site site, uint64_t steps,
                                  struct u32_u64_map derives) {
    struct plan_code_list bodies = {};
    switch (site.kind) {
    case TERMINATION_SITE_DERIVE: {
        struct plan_code body = plan_derive(plan, site.derive)->body;
        PUSH(&bodies, body);
        break;
    }
    case TERMINATION_SITE_ACTION: {
        struct plan_code body = plan_action(plan, site.action)->body;
        PUSH(&bodies, body);
        break;
    }
    case TERMINATION_SITE_RENDER_NODE: {
        struct u32_list bindings = bindings_range_iter(plan_node(plan, site.render_node).bindings);
        EACH (binding, bindings) {
            struct plan_code expr = plan_binding(plan, *binding).expr;
            PUSH(&bodies, expr);
        }
        break;
    }
    default:
        break;
    }
    // Among equal totals the last body wins, as `max_by_key` does.
    struct reread_read_list reads = {};
    uint64_t saved = 0;
    bool found = false;
    EACH (body, bodies) {
        struct reread_read_list candidate = reread_again(plan, *body, derives);
        uint64_t total = reread_total(candidate);
        if (!found || total >= saved) {
            reads = candidate;
            saved = total;
            found = true;
        }
    }
    if (!found)
        return (struct slice){};
    if (saved == 0 || (saved < steps / 2 && (steps > saved ? steps - saved : 0) > LIST_STEP_LIMIT))
        return (struct slice){};
    struct slice_list names = {};
    EACH (entry, reads) {
        struct slice read = format("{} {} times", warnings_called(plan, entry->id), entry->times);
        PUSH(&names, read);
    }
    struct slice joined = slice_join(names, TEXT(" and "));
    return format(" It reads {}, and each reading is charged in full. Pass each value once, as an argument "
                  "of a `fn` that does the rest.",
                  joined);
}

// warnings.rs:443-476
struct slice_list warnings_suggestions(struct remedies remedies, struct u64_option rows) {
    struct slice list_cap = TEXT(" Cap each list before iterating, for example `items.slice(0, 100)`.");
    if (rows.some && rows.value < 30)
        list_cap = TEXT(" Cap each list before iterating, for example `items.slice(0, 10)`.");
    else if (rows.some && rows.value < 100)
        list_cap = TEXT(" Cap each list before iterating, for example `items.slice(0, 30)`.");
    struct slice_list out = {};
    if (remedies_contains(remedies, REMEDY_RANGE))
        PUSH(&out, TEXT(" Cap a range count with `range(min(count, 1))`."));
    if (remedies_contains(remedies, REMEDY_SPLIT))
        PUSH(&out,
             TEXT(" `split` and `graphemes` can make a piece of each character, so give the text an end, "
                  "for example `text.slice(0, 1024).split(separator)`."));
    if (remedies_contains(remedies, REMEDY_SPLIT256))
        PUSH(&out,
             TEXT(" `split` and `graphemes` can make a piece of each character, so give the text an end, "
                  "for example `text.slice(0, 256).split(separator)`."));
    if (remedies_contains(remedies, REMEDY_SPLIT64))
        PUSH(&out,
             TEXT(" `split` and `graphemes` can make a piece of each character, so give the text an end, "
                  "for example `text.slice(0, 64).split(separator)`."));
    if (remedies_contains(remedies, REMEDY_FLAT))
        PUSH(&out, TEXT(" Before flattening, cap the outer list and each inner list with "
                        "`lists.slice(0, 1).map(items => items.slice(0, 1)).flat()`."));
    if (remedies_contains(remedies, REMEDY_LIST))
        PUSH(&out, list_cap);
    return out;
}

// warnings.rs:478-484
void warnings_remedies(struct builder *message, struct remedies remedies, struct u64_option rows) {
    struct slice_list caps = warnings_suggestions(remedies, rows);
    if (caps.count > 1)
        put(message, TEXT(" Apply these caps together."));
    EACH (cap, caps)
        put(message, *cap);
}

// warnings.rs:486-491
bool warnings_is_state(struct termination_input input) {
    switch (input.kind) {
    case TERMINATION_INPUT_SLOT:
    case TERMINATION_INPUT_CARRIED_STATE:
    case TERMINATION_INPUT_PERSISTED_STATE:
    case TERMINATION_INPUT_LATE_STATE:
        return true;
    default:
        return false;
    }
}

// warnings.rs:493-495
bool warnings_bound_has_state_input(const struct termination_bound *bound) {
    struct visits visits = {};
    struct termination_input_list inputs = warnings_inputs(bound, &visits);
    EACH (input, inputs) {
        if (warnings_is_state(*input))
            return true;
    }
    return false;
}

// warnings.rs:497-500
bool warnings_unbounded_rows(const struct plan *plan, const struct site_bound *estimate) {
    bool each_region = estimate->site.kind == TERMINATION_SITE_RENDER_REGION
                       && plan_region(plan, estimate->site.render_region)->kind == REGION_KIND_EACH;
    bool capped =
        estimate->instances.kind == TERMINATION_BOUND_AT_MOST && estimate->instances.at_most < UINT64_MAX;
    return each_region && !capped;
}

// warnings.rs:509-544
struct slice_bool_pair warnings_names_read(struct warnings_names *self, const struct plan *plan,
                                           const struct termination_bound *bound, struct visits *visits) {
    switch (bound->kind) {
    case TERMINATION_BOUND_FROM_INPUT: {
        struct slice text = warnings_names_input(&self->inputs, plan, bound->from_input, visits);
        return (struct slice_bool_pair){text,
                                        bound->from_input.kind == TERMINATION_INPUT_ANALYSIS_INCOMPLETE};
    }
    case TERMINATION_BOUND_FROM_INPUTS: {
        size_t root = inputs_root(&bound->from_inputs);
        bool fresh = false;
        struct slice_bool_pair *cause = size_slice_bool_pair_map_entry(&self->causes, root, &fresh);
        if (fresh) {
            struct builder names = {};
            bool incomplete = false;
            struct termination_input_list values = inputs_values_counted(&bound->from_inputs, visits);
            EACH (input, values) {
                if (names.length)
                    put(&names, TEXT(", "));
                incomplete |= input->kind == TERMINATION_INPUT_ANALYSIS_INCOMPLETE;
                put(&names, warnings_names_input(&self->inputs, plan, *input, visits));
            }
            visits_count(visits, names.length);
            cause->first = built(&names);
            cause->second = incomplete;
        }
        return *cause;
    }
    case TERMINATION_BOUND_AT_MOST:
        break;
    }
    UNREACHABLE("a numeric bound has no named inputs");
}

// warnings.rs:546-557
struct slice warnings_names_input(struct termination_input_slice_map *inputs, const struct plan *plan,
                                  struct termination_input input, struct visits *visits) {
    bool fresh = false;
    struct slice *text = termination_input_slice_map_entry(inputs, input, &fresh);
    if (fresh) {
        *text = warnings_format_input(plan, input);
        visits_count(visits, 1 + text->length);
    }
    return *text;
}

// warnings.rs:563-568
struct slice warnings_authored(const struct plan *plan, struct str_id name) {
    struct slice text = plan_str(plan, name);
    struct slice rest;
    if (slice_strip_prefix(text, ROUTED, &rest))
        text = rest;
    uint32_t end = slice_find(text, TEXT("#"), 0);
    if (end == NONE) {
        uint32_t at = slice_rfind(text, TEXT("@c"));
        if (at != NONE && at > 0)
            end = at;
    }
    return slice_to(text, end == NONE ? text.length : end);
}

// warnings.rs:572-588
struct slice warnings_called(const struct plan *plan, uint32_t derive) {
    struct str_id id = plan_derive(plan, derive)->name;
    struct slice name = warnings_authored(plan, id);
    struct slice rest;
    if (slice_strip_prefix(name, TEXT("__let_"), &rest) || slice_strip_prefix(name, TEXT("__arm_"), &rest))
        return format("`{}`", rest);
    if (slice_strip_prefix(name, TEXT("@argument:"), &rest))
        return format("argument `{}`", rest);
    // A component that is compiled once is before the name: `Card::title`.
    if (plan_component_prop(plan, derive).some) {
        struct slice last = name;
        if (slice_rsplit_once(name, TEXT("::"), NULL, &rest))
            last = rest;
        return format("argument `{}`", last);
    }
    if (slice_starts(plan_str(plan, id), ROUTED))
        return format("resource `{}`", name);
    return format("derive `{}`", name);
}

// warnings.rs:591-595
struct syntax_span_option warnings_first_use(const struct plan *plan, const struct sites *mapped,
                                             uint32_t derive) {
    struct u32_u32_pair_option prop = plan_component_prop(plan, derive);
    if (!prop.some)
        return (struct syntax_span_option){};
    uint32_t def = prop.value.first;
    for (uint32_t at = 0; at < plan->component_uses.count; at++) {
        if (plan->component_uses.at[at].def != def)
            continue;
        if (at < mapped->component_uses.count)
            return (struct syntax_span_option){true, mapped->component_uses.at[at].first};
        return (struct syntax_span_option){};
    }
    return (struct syntax_span_option){};
}

// warnings.rs:597-689
struct slice_syntax_span_pair warnings_name(const struct plan *plan, const struct types_checked *checked,
                                            const struct sites *mapped, struct termination_site site) {
    const struct ast_component *root = checked ? &checked->expanded.root : NULL;
    struct slice name = {};
    struct syntax_span_option span = {};
    switch (site.kind) {
    case TERMINATION_SITE_ACTION: {
        uint32_t id = site.action;
        name = format("action `{}`", warnings_authored(plan, plan_action(plan, id)->name));
        if (mapped && id < mapped->actions.count)
            span = (struct syntax_span_option){true, mapped->actions.at[id].span};
        else if (root && id < root->actions.count)
            span = (struct syntax_span_option){true, root->actions.at[id].span};
        break;
    }
    case TERMINATION_SITE_DERIVE: {
        uint32_t id = site.derive;
        name = warnings_called(plan, id);
        if (mapped)
            span = warnings_first_use(plan, mapped, id);
        if (!span.some && mapped && id < mapped->derives.count)
            span = (struct syntax_span_option){true, mapped->derives.at[id].span};
        if (!span.some && root && id < root->derives.count)
            span = (struct syntax_span_option){true, root->derives.at[id].span};
        break;
    }
    case TERMINATION_SITE_STATE: {
        uint32_t id = site.state;
        name = format("initializer of state `{}`", warnings_authored(plan, plan_slot(plan, id)->name));
        if (mapped && id < mapped->slots.count)
            span = (struct syntax_span_option){true, mapped->slots.at[id].span};
        else if (root && id < root->states.count)
            span = (struct syntax_span_option){true, root->states.at[id].span};
        break;
    }
    case TERMINATION_SITE_HANDLER: {
        uint32_t node = site.handler.first;
        uint32_t id = site.handler.second;
        name = format("handler `{}`", event_kind_name(plan_handler(plan, id)->event));
        if (mapped && node < mapped->nodes.count)
            span = (struct syntax_span_option){true, mapped->nodes.at[node].span};
        break;
    }
    case TERMINATION_SITE_TIMER: {
        uint32_t id = site.timer;
        name = format("timer `{}`", warnings_authored(plan, plan_timer(plan, id)->name));
        if (mapped && id < mapped->timers.count)
            span = (struct syntax_span_option){true, mapped->timers.at[id]};
        else if (root && id < root->tasks.count)
            span = (struct syntax_span_option){true, root->tasks.at[id].span};
        break;
    }
    case TERMINATION_SITE_SEQUENCE: {
        uint32_t id = site.sequence;
        name = format("sequence `{}`", warnings_authored(plan, plan_sequence(plan, id)->name));
        if (mapped && id < mapped->sequences.count)
            span = (struct syntax_span_option){true, mapped->sequences.at[id]};
        else if (root && id < root->sequences.count)
            span = (struct syntax_span_option){true, root->sequences.at[id].span};
        break;
    }
    case TERMINATION_SITE_RESOURCE: {
        uint32_t id = site.resource;
        name = format("resource `{}`", warnings_authored(plan, plan_resource(plan, id)->name));
        if (mapped && id < mapped->resources.count)
            span = (struct syntax_span_option){true, mapped->resources.at[id].span};
        else if (root && id < root->resources.count)
            span = (struct syntax_span_option){true, root->resources.at[id].span};
        break;
    }
    case TERMINATION_SITE_RENDER_REGION: {
        uint32_t id = site.render_region;
        switch (plan_region(plan, id)->kind) {
        case REGION_KIND_EACH:
            name = TEXT("render loop");
            break;
        case REGION_KIND_WHEN:
            name = TEXT("render condition");
            break;
        case REGION_KIND_MATCH:
            name = TEXT("render match");
            break;
        }
        if (mapped && id < mapped->region_spans.count)
            span = (struct syntax_span_option){true, mapped->region_spans.at[id].first};
        break;
    }
    case TERMINATION_SITE_RENDER_NODE: {
        uint32_t id = site.render_node;
        name = TEXT("render node");
        if (mapped && id < mapped->nodes.count)
            span = (struct syntax_span_option){true, mapped->nodes.at[id].span};
        break;
    }
    }
    if (plan->snapshot_entry.length)
        name = format("{} in entry `{}`", name, plan->snapshot_entry);
    if (!span.some && root)
        span = (struct syntax_span_option){true, root->span};
    return (struct slice_syntax_span_pair){name, span.some ? span.value : (struct syntax_span){}};
}

// warnings.rs:691-739
struct slice warnings_format_input(const struct plan *plan, struct termination_input input) {
    switch (input.kind) {
    case TERMINATION_INPUT_REPLY:
        return format("The reply to `{}`", warnings_authored(plan, plan_resource(plan, input.reply)->name));
    case TERMINATION_INPUT_MUTATION:
        return format("The mutation reply to `{}`",
                      warnings_authored(plan, plan_mutation(plan, input.mutation)->name));
    case TERMINATION_INPUT_SLOT:
        return format("State `{}`", warnings_authored(plan, plan_slot(plan, input.slot)->name));
    case TERMINATION_INPUT_SNAPSHOT:
        return format("Snapshot input `{}`", warnings_authored(plan, plan_slot(plan, input.snapshot)->name));
    case TERMINATION_INPUT_PERSISTED_STATE:
        return format("Restored state `{}`",
                      warnings_authored(plan, plan_slot(plan, input.persisted_state)->name));
    case TERMINATION_INPUT_CARRIED_STATE:
        return format("Carried state `{}`",
                      warnings_authored(plan, plan_slot(plan, input.carried_state)->name));
    case TERMINATION_INPUT_LATE_STATE:
        return format("Late state `{}`", warnings_authored(plan, plan_slot(plan, input.late_state)->name));
    case TERMINATION_INPUT_LOCALE:
        return format("The host locale `{}`", warnings_authored(plan, plan_slot(plan, input.locale)->name));
    case TERMINATION_INPUT_PARAMETER: {
        const struct actions_row *row = plan_action(plan, input.parameter.first);
        struct slice action = warnings_authored(plan, row->name);
        struct u32_list params = params_range_iter(row->params);
        uint16_t index = input.parameter.second;
        // The compiler passes what a nested action reads around it.
        if (index < params.count) {
            uint32_t param = params.at[index];
            if (slice_starts(plan_str(plan, plan_param(plan, param)->name), TEXT("@capture")))
                return format("A value that action `{}` reads", action);
            return format("Input `{}` to action `{}`", warnings_authored(plan, plan_param(plan, param)->name),
                          action);
        }
        return format("Input {} to action `{}`", (uint32_t)index + 1, action);
    }
    case TERMINATION_INPUT_ROUTE:
        return TEXT("The URL or navigation state");
    case TERMINATION_INPUT_ROUTE_STACK:
        return TEXT("The number of retained navigation visits");
    case TERMINATION_INPUT_ROUTE_PARAMETER:
        if (input.route_parameter.some)
            return format("The route parameter `{}`", plan_str(plan, input.route_parameter.value));
        return TEXT("A route parameter");
    case TERMINATION_INPUT_QUERY:
        if (input.query.some)
            return format("The URL query parameter `{}`", plan_str(plan, input.query.value));
        return TEXT("The URL query");
    case TERMINATION_INPUT_CLOCK:
        return TEXT("The clock");
    case TERMINATION_INPUT_GEOMETRY:
        return TEXT("The presented view's geometry");
    case TERMINATION_INPUT_SHARED_FILES:
        return TEXT("Files shared with the app");
    case TERMINATION_INPUT_ROW:
        if (input.row.some)
            return format("The item or index from render region {}", input.row.value);
        return TEXT("The enclosing render row's item or index");
    case TERMINATION_INPUT_ANALYSIS_SNAPSHOT_LIMIT:
    case TERMINATION_INPUT_ANALYSIS_CALLBACK_LIMIT:
    case TERMINATION_INPUT_ANALYSIS_INCOMPLETE:
        return warnings_analysis_note(input).value;
    case TERMINATION_INPUT_PLAN_VALUE:
        return TEXT("A value computed by the plan");
    }
    UNREACHABLE("every input has a description");
}

// warnings.rs:741-750
struct slice_option warnings_analysis_note(struct termination_input input) {
    switch (input.kind) {
    case TERMINATION_INPUT_ANALYSIS_SNAPSHOT_LIMIT:
        return (struct slice_option){true, TEXT("The analysis reached its 256-value branch snapshot limit")};
    case TERMINATION_INPUT_ANALYSIS_CALLBACK_LIMIT:
        return (struct slice_option){true, TEXT("The analysis reached its callback nesting limit")};
    case TERMINATION_INPUT_ANALYSIS_INCOMPLETE:
        return (struct slice_option){true, TEXT("The analysis could not interpret 1 affected body site")};
    default:
        return (struct slice_option){};
    }
}
