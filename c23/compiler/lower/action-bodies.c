// contract/lower/src/action_bodies.rs
#include "lower.h"

void action_bodies_renumber_syntax_span(struct u32_size_pair_syntax_span_map *calls,
                                               struct u32_option_list ids);
void action_bodies_renumber_syntax_span_syntax_span_list_pair(
    struct u32_size_pair_syntax_span_syntax_span_list_pair_map *calls, struct u32_option_list ids);
static void action_bodies_remap_calls(struct u8_list body, struct u8_list *copy, struct u32_option_list ids);

MAP(action_callers, uint32_t, struct u32_u32_pair_list, u32_order);

// action_bodies.rs:8-24
struct u32_mut_list action_bodies_targets(struct plan *plan) {
    struct u32_mut_list out = {};
    EACH (h, plan->handlers)
        PUSH(&out, &h->action);
    EACH (r, plan->route_results) {
        PUSH(&out, &r->action);
        if (r->receiver.some)
            PUSH(&out, &r->receiver.value);
    }
    EACH (use, plan->component_use_actions)
        PUSH(&out, &use->target);
    EACH (e, plan->module_events)
        PUSH(&out, &e->action);
    EACH (t, plan->timers)
        PUSH(&out, &t->action);
    EACH (tool, plan->tools)
        PUSH(&out, &tool->action);
    EACH (s, plan->sequences)
        if (s->ended.some)
            PUSH(&out, &s->ended.value);
    EACH (m, plan->mutation_failures)
        PUSH(&out, &m->action);
    EACH (m, plan->mutations)
        if (m->then.some)
            PUSH(&out, &m->then.value);
    return out;
}

// action_bodies.rs:27-72
void action_bodies_event_readers(struct plan *plan, struct sites *sites) {
    if (sites->event_fields.count == 0 || plan->component_use_actions.count == 0)
        return;
    struct action_callers callers = {};
    EACH (frame, plan->component_use_frames) {
        const struct component_def_frames_row *def =
            plan_def_frame(plan, plan_component_use(plan, frame->use_id)->def);
        if (!def)
            continue;
        for (uint32_t slot = 0; slot < frame->action_args.len && slot < def->action_props.len; slot++) {
            uint32_t target = plan_component_use_action(plan, frame->action_args.start + slot)->target;
            uint32_t prop = def->action_props.start + slot;
            PUSH(action_callers_entry(&callers, target, nullptr), ((struct u32_u32_pair){prop, slot}));
        }
    }
    struct u32_set actions = {};
    EACH (target, action_bodies_targets(plan))
        u32_set_add(&actions, **target);
    EACH (action, actions) {
        struct bytecode_instruction_bytecode_decode_error_result_list ops =
            bytecode_instructions(plan_code(plan, plan_action(plan, *action)->body));
        EACH (op, ops) {
            if (!op->ok)
                UNREACHABLE("lowered action");
            if (op->value.op == OPCODE_CALL_ACTION_PROP && op->value.args.at[1] != 0) {
                uint32_t prop = (uint32_t)op->value.args.at[0];
                struct u32_u32_pair_option place = plan_component_action_prop(plan, prop);
                if (!place.some)
                    UNREACHABLE("action prop");
                PUSH(action_callers_entry(&callers, prop, nullptr),
                     ((struct u32_u32_pair){*action, place.value.second}));
            }
        }
    }
    EACH (entry, sites->event_fields) {
        struct event_field *read = &entry->value;
        struct u32_list pending = {};
        EACH (read_action, read->actions)
            PUSH(&pending, *read_action);
        while (pending.count) {
            uint32_t id = *POP(&pending);
            struct u32_u32_pair_list *edges = action_callers_get(callers, id);
            if (!edges)
                continue;
            EACH (edge, *edges) {
                if (u32_set_add(&read->actions, edge->first)) {
                    PUSH(&pending, edge->first);
                    u32_u32_set_map_entry(&read->forwarded, edge->first, nullptr);
                }
                struct u32_set *slots = u32_u32_set_map_get(read->forwarded, edge->first);
                if (slots)
                    u32_set_add(slots, edge->second);
            }
        }
    }
}

static bool all_kept(struct bool_list keep) {
    for (uint32_t i = 0; i < keep.count; i++)
        if (!keep.at[i])
            return false;
    return true;
}

// Writes an action index in the high half of a key to its renumbered row, dropping the write when that row is gone.
static bool renumber_write(struct u64_syntax_span_pair *write, struct u32_option_list ids) {
    struct u32_option id = ids.at[write->first >> 32];
    if (!id.some)
        return false;
    write->first = (uint64_t)id.value << 32 | (uint32_t)write->first;
    return true;
}

// action_bodies.rs:76-134
void action_bodies_prune(struct plan *plan, struct sites *sites, struct u32_list instances) {
    bool lifted = false;
    for (uint32_t i = 0; i < instances.count; i++)
        lifted |= instances.at[i] != 0;
    if (!lifted)
        return;
    struct bool_list keep = {};
    for (uint32_t i = 0; i < instances.count; i++)
        PUSH(&keep, instances.at[i] == 0);
    uint32_t actions = plan->actions.count;
    if (keep.count > actions)
        keep.count = actions;
    while (keep.count < actions)
        PUSH(&keep, true);
    EACH (t, action_bodies_targets(plan))
        keep.at[**t] = true;
    EACH (id, plan_result_actions(plan))
        keep.at[*id] = true;
    if (all_kept(keep))
        return;
    uint32_t live = 0;
    struct u32_option_list ids = {};
    for (uint32_t i = 0; i < keep.count; i++) {
        bool used = keep.at[i];
        PUSH(&ids, ((struct u32_option){used, used ? live : 0}));
        live += used;
    }
    EACH (t, action_bodies_targets(plan)) {
        struct u32_option target = ids.at[**t];
        if (!target.some)
            UNREACHABLE("dispatch target");
        **t = target.value;
    }
    uint32_t removed = plan->actions.count - live;
    EACH (frame, plan->component_def_frames)
        frame->action_props.start -= removed;
    RETAIN(action, &plan->actions, keep.at[action - plan->actions.at]);
    if (sites) {
        RETAIN(declared, &sites->actions, keep.at[declared - sites->actions.at]);
        EACH (entry, sites->event_fields) {
            struct u32_set kept = {};
            EACH (id, entry->value.actions)
                if (ids.at[*id].some)
                    u32_set_add(&kept, ids.at[*id].value);
            entry->value.actions = kept;
        }
        RETAIN(write, &sites->writes, renumber_write(write, ids));
        if (sites->commands.some)
            action_bodies_renumber_syntax_span(&sites->commands.value, ids);
        action_bodies_renumber_syntax_span_syntax_span_list_pair(&sites->share_files, ids);
    }
    action_bodies_compact(plan, ids);
}

// action_bodies.rs:136-141
void action_bodies_renumber_syntax_span(struct u32_size_pair_syntax_span_map *calls,
                                               struct u32_option_list ids) {
    struct u32_size_pair_syntax_span_map kept = {};
    EACH (call, *calls) {
        struct u32_option id = ids.at[call->key.first];
        if (id.some)
            u32_size_pair_syntax_span_map_put(&kept, (struct u32_size_pair){id.value, call->key.second},
                                              call->value);
    }
    *calls = kept;
}

// action_bodies.rs:136-141
void action_bodies_renumber_syntax_span_syntax_span_list_pair(
    struct u32_size_pair_syntax_span_syntax_span_list_pair_map *calls, struct u32_option_list ids) {
    struct u32_size_pair_syntax_span_syntax_span_list_pair_map kept = {};
    EACH (call, *calls) {
        struct u32_option id = ids.at[call->key.first];
        if (id.some)
            u32_size_pair_syntax_span_syntax_span_list_pair_map_put(
                &kept, (struct u32_size_pair){id.value, call->key.second}, call->value);
    }
    *calls = kept;
}

// The code ranges that have been copied into the compacted pool, by their old range.
struct compact_code {
    struct u8_list code;
    struct u8_list bytes;
    struct u64_u32_map offsets;
    bool remap;
    struct u32_option_list ids;
};

static bool has_call_action_prop(struct u8_list body) {
    for (uint32_t i = 0; i < body.count; i++)
        if (body.at[i] == OPCODE_CALL_ACTION_PROP)
            return true;
    return false;
}

static void compact_code_range(void *context, struct plan_code *c) {
    struct compact_code *cc = context;
    if (c->len == 0)
        return;
    uint64_t key = (uint64_t)c->offset << 32 | c->len;
    bool fresh;
    uint32_t *offset = u64_u32_map_entry(&cc->offsets, key, &fresh);
    if (fresh) {
        *offset = cc->bytes.count;
        struct u8_list body = {cc->code.at + c->offset, c->len, c->len};
        EXTEND(&cc->bytes, body);
        if (cc->remap && has_call_action_prop(body)) {
            struct u8_list copy = {cc->bytes.at + *offset, body.count, body.count};
            action_bodies_remap_calls(body, &copy, cc->ids);
        }
    }
    c->offset = *offset;
}

// action_bodies.rs:143-181
void action_bodies_compact(struct plan *plan, struct u32_option_list ids) {
    // Parameters and code can be shared with a retained row. Copy each
    // referenced range once, in order of first use.
    struct params_row_list params = TAKE(&plan->params);
    struct writes_row_list writes = TAKE(&plan->writes);
    struct u64_u32_map starts = {};
    EACH (action, plan->actions) {
        struct params_range *p = &action->params;
        uint64_t key = (uint64_t)p->start << 32 | p->len;
        bool fresh;
        uint32_t *start = u64_u32_map_entry(&starts, key, &fresh);
        if (fresh) {
            *start = plan->params.count;
            EXTEND(&plan->params, ((struct params_row_list){params.at + p->start, p->len, p->len}));
        }
        p->start = *start;
        struct writes_range *w = &action->writes;
        uint32_t written = plan->writes.count;
        EXTEND(&plan->writes, ((struct writes_row_list){writes.at + w->start, w->len, w->len}));
        w->start = written;
    }
    struct compact_code cc = {
        .code = TAKE(plan_code_mut(plan)),
        .remap = plan->component_use_actions.count != 0,
        .ids = ids,
    };
    plan_each_code_mut(plan, compact_code_range, &cc);
    plan_replace_code(plan, cc.bytes);
}

// action_bodies.rs:185-193
static void action_bodies_remap_calls(struct u8_list body, struct u8_list *copy, struct u32_option_list ids) {
    EACH (r, bytecode_instructions(body)) {
        if (!r->ok)
            UNREACHABLE("assembled bytecode");
        const struct bytecode_instruction *op = &r->value;
        if (op->op == OPCODE_CALL_ACTION_PROP) {
            struct u32_option id = ids.at[op->args.at[0]];
            if (!id.some)
                UNREACHABLE("retained action prop");
            for (uint32_t i = 0; i < 4; i++)
                copy->at[op->pc + 1 + i] = (uint8_t)(id.value >> (8 * i));
        }
    }
}
