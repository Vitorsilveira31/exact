// web/src/address_payloads.rs and visit_writes.rs (LLP 1172.007.000 D5)
#include "address-payloads.h"
#include "events.h"
#include "list-window.h"

static const struct bindings_row *property(const struct plan *plan, const struct nodes_row *node,
                                           enum generated_prop_id prop) {
    for (uint32_t i = 0; i < node->bindings.len; i++) {
        const struct bindings_row *binding = &plan->bindings.at[node->bindings.start + i];
        if (bindings_row_is_prop(*binding, prop))
            return binding;
    }
    return nullptr;
}

static bool control(const struct nodes_row *node) {
    return node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT || node->node_type == GENERATED_NODE_TYPE_CONTROL;
}

static bool credential(struct slice text, bool type, bool sensitive) {
    if (type)
        return slice_is_ignore_case(text, "password");
    EACH (token, slice_split_ascii_whitespace(slice_ascii_lower(text))) {
        if (slice_starts(*token, TEXT("cc-"))
            || slice_in(*token, "one-time-code", "current-password", "new-password"))
            return true;
        if (sensitive && slice_in(*token, "off", "transaction-currency", "transaction-amount"))
            return true;
    }
    return false;
}

// web/src/expr_alternatives.rs. A field can contain a known token even when
// another arm, or the section name before a token, comes from the user.
enum { CHOICES = 64, PROBE_BYTES = 16 << 20 };
struct field_probe {
    const struct plan *plan;
    bool type, sensitive;
    uint64_t spent;
    struct u32_list flags;
};

struct field_leaf {
    struct plan_value value;
    bool known, fragment;
    uint64_t yes, no;
};
LIST(field_leaves, struct field_leaf);

struct field_alternatives {
    struct field_leaves leaves;
    uint64_t condition;
    uint32_t size;
    bool literal, exceeded, negated;
};
LIST(probe_stack, struct field_alternatives);

struct field_branch {
    size_t join;
    struct field_alternatives test, first;
    bool option;
};
LIST(probe_branches, struct field_branch);

struct core_eval_scope pure_assert_scope_as_core_eval_scope(struct pure_assert_scope *self);

static struct field_alternatives single(struct field_leaf leaf) {
    struct field_alternatives result = {.size = 1};
    PUSH(&result.leaves, leaf);
    if (leaf.known && leaf.value.kind == PLAN_VALUE_STR)
        result.size += leaf.value.str.length;
    return result;
}

static bool matches(const struct field_probe *probe, struct field_leaf leaf) {
    if (!leaf.known || leaf.value.kind != PLAN_VALUE_STR)
        return probe->sensitive || leaf.fragment;
    return credential(leaf.value.str, probe->type, probe->sensitive);
}

static struct field_alternatives join(struct field_branch branch, struct field_alternatives second) {
    struct field_alternatives first = branch.first;
    if (branch.test.leaves.count == 1) {
        struct field_leaf test = branch.test.leaves.at[0];
        if (test.known && test.value.kind == PLAN_VALUE_BOOL)
            return test.value.bool_ ? first : second;
        if (test.known && test.value.kind == PLAN_VALUE_OPTION)
            return test.value.option ? first : second;
    }
    struct field_alternatives out = {.literal = first.literal || second.literal,
                                     .size = first.size + second.size + branch.test.size};
    if (first.exceeded || second.exceeded || first.leaves.count + second.leaves.count > CHOICES) {
        out.exceeded = true;
        return out;
    }
    for (unsigned arm = 0; arm < 2; arm++) {
        struct field_leaves items = arm ? second.leaves : first.leaves;
        EACH (leaf, items) {
            struct field_leaf item = *leaf;
            if (arm != branch.test.negated)
                item.no |= branch.test.condition;
            else
                item.yes |= branch.test.condition;
            if (!(item.yes & item.no))
                PUSH(&out.leaves, item);
        }
    }
    return out;
}

static struct field_alternatives item_at(struct field_probe *probe, struct u32_option arm, uint32_t distance) {
    const struct plan *plan = probe->plan;
    while (arm.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        if (distance) {
            distance--;
            arm = region->arm;
            continue;
        }
        struct pure_assert_scope storage = pure_assert_scope_new(plan);
        struct core_eval_scope scope = pure_assert_scope_as_core_eval_scope(&storage);
        struct core_eval_step_list steps = {};
        struct plan_value value;
        struct slice error;
        struct trap trap;
        if (region->kind != REGION_KIND_EACH
            || !steps_lower(plan_code(plan, region->subject), &steps, &error)
            || !core_eval_run(steps, plan, &scope, &value, &trap) || value.kind != PLAN_VALUE_LIST
            || !value.list.count)
            break;
        if (value.list.count > CHOICES)
            return (struct field_alternatives){.exceeded = true};
        struct field_alternatives items = {.size = value.list.count};
        EACH (row, value.list)
            PUSH(&items.leaves, {.value = *row, .known = true});
        return items;
    }
    return single((struct field_leaf){});
}

// Fold only operations on already known values in the compiler's constant scope.
static struct field_leaf fold(struct field_probe *probe, struct bytecode_instruction op,
                              const struct field_leaf *args, uint32_t count) {
    struct field_leaf result = {};
    bool known = true;
    for (uint32_t i = 0; i < count; i++) {
        result.yes |= args[i].yes;
        result.no |= args[i].no;
        known &= args[i].known;
    }
    if (!known) {
        if (op.op == OPCODE_CONCAT)
            result.fragment = matches(probe, args[0]) || matches(probe, args[1]);
        return result;
    }
    uint32_t operand = op.args.at[0];
    struct core_eval_operation_slice_pair_option handler;
    if (op.op == OPCODE_CALL) {
        if (!count || operand == STDLIB_PERFORMANCE_NOW)
            return result;
        handler = calls_resolve_call(operand);
        operand = count;
    } else {
        handler = core_eval_select(op.op);
        if (op.op == OPCODE_NE)
            operand = 1;
    }
    if (!handler.some)
        return result;
    struct pure_assert_scope storage = pure_assert_scope_new(probe->plan);
    struct core_eval_scope scope = pure_assert_scope_as_core_eval_scope(&storage);
    struct fuel fuel = {};
    struct core_eval_frame frame = core_eval_frame_new((struct core_eval_step_list){}, probe->plan, &scope, &fuel);
    struct core_eval_step step = {.pc = op.pc, .operand = operand};
    struct trap trap;
    for (uint32_t i = 0; i < count; i++)
        PUSH(&frame.stack, args[i].value);
    if (handler.value.first.call(&frame, &step, &trap) && frame.stack.count == 1) {
        result.known = true;
        result.value = frame.stack.at[0];
    }
    return result;
}

// Keep choices over the same flag correlated. Stop before constructing a 65th combination.
static struct field_alternatives lift(struct field_probe *probe, struct bytecode_instruction op,
                                      struct field_alternatives *args, uint32_t count) {
    struct field_alternatives result = {.size = 1};
    for (uint32_t i = 0; i < count; i++) {
        result.size += args[i].size;
        result.exceeded |= args[i].exceeded;
        if (op.op == OPCODE_CONCAT)
            result.literal |= args[i].literal;
    }
    if (result.exceeded)
        return result;
    if (!count || count > CHOICES)
        return single((struct field_leaf){});
    if (op.op == OPCODE_NOT) {
        result.condition = args[0].condition;
        result.negated = !args[0].negated;
    }
    struct field_leaf path[CHOICES];
    uint32_t next[CHOICES] = {};
    uint32_t i = 0;
    while (++probe->spent <= PROBE_BYTES) {
        if (i == count) {
            if (result.leaves.count == CHOICES) {
                result.exceeded = true;
                break;
            }
            struct field_leaf leaf = fold(probe, op, path, count);
            PUSH(&result.leaves, leaf);
            if (leaf.known && leaf.value.kind == PLAN_VALUE_STR)
                probe->spent += leaf.value.str.length;
            i--;
        } else if (next[i] == args[i].leaves.count) {
            if (!i)
                break;
            next[i--] = 0;
        } else {
            struct field_leaf leaf = args[i].leaves.at[next[i]++];
            if (i) {
                leaf.yes |= path[i - 1].yes;
                leaf.no |= path[i - 1].no;
            }
            if (!(leaf.yes & leaf.no))
                path[i++] = leaf;
        }
    }
    return result;
}

static uint64_t condition_id(struct field_probe *probe, uint32_t slot) {
    uint32_t i = 0;
    while (i < probe->flags.count && probe->flags.at[i] != slot)
        i++;
    if (i == 64)
        return 0;
    if (i == probe->flags.count)
        PUSH(&probe->flags, slot);
    return UINT64_C(1) << i;
}

static struct field_alternatives investigate(struct field_probe *probe, struct plan_code code,
                                             struct u32_option arm, uint32_t depth) {
    const struct plan *plan = probe->plan;
    struct probe_stack stack = {}, locals = {};
    struct probe_branches branches = {};
    size_t skip = 0;
    if (depth >= MAX_CALL_DEPTH || probe->spent > PROBE_BYTES)
        return single((struct field_leaf){});
    EACH (step, bytecode_instructions(plan_code(plan, code))) {
        if (!step->ok || probe->spent > PROBE_BYTES)
            break;
        struct bytecode_instruction op = step->value;
        if (op.pc < skip)
            continue;
        while (branches.count && LAST(branches)->join == op.pc && stack.count) {
            struct field_alternatives merged = join(*POP(&branches), *LAST(stack));
            *LAST(stack) = merged;
            probe->spent += merged.size;
        }
        uint32_t id = op.args.at[0], arity;
        bool produces;
        if (!address_stack_effect(plan, op, &arity, &produces) || arity > stack.count)
            break;
        struct field_alternatives value = {};
        struct field_alternatives *args = arity ? &stack.at[stack.count - arity] : nullptr;
        switch (op.op) {
        case OPCODE_RETURN:
            if (stack.count == 1 && !branches.count)
                return stack.at[0];
            return single((struct field_leaf){});
        case OPCODE_JUMP_IF_NONE:
        case OPCODE_JUMP_IF_FALSE: {
            if (!stack.count)
                return single((struct field_leaf){});
            struct field_alternatives test = *LAST(stack);
            PUSH(&branches, {.join = SIZE_MAX, .test = test, .option = op.op == OPCODE_JUMP_IF_NONE});
            break;
        }
        case OPCODE_JUMP:
            if (!branches.count || !stack.count)
                return single((struct field_leaf){});
            LAST(branches)->join = id;
            LAST(branches)->first = *POP(&stack);
            if (LAST(branches)->option)
                PUSH(&stack, LAST(branches)->test);
            continue;
        case OPCODE_BIND_LOCAL:
            PUSH(&locals, *args);
            break;
        case OPCODE_DROP_LOCAL:
            if (locals.count)
                locals.count--;
            break;
        case OPCODE_LOAD_LOCAL:
            value = id < locals.count ? locals.at[id] : single((struct field_leaf){});
            break;
        case OPCODE_LOAD_SLOT:
            value = single((struct field_leaf){});
            value.condition = condition_id(probe, id);
            break;
        case OPCODE_LOAD_DERIVE: {
            struct u32_u32_pair_option prop = plan_component_prop(plan, id);
            if (!prop.some) {
                const struct derives_row *derive = plan_derive(plan, id);
                value = investigate(probe, derive->body, derive->owner, depth + 1);
                break;
            }
            EACH (use, plan->component_uses) {
                if (use->def != prop.value.first || prop.value.second >= use->args.len)
                    continue;
                struct plan_code expr = plan_arg(plan, use->args.start + prop.value.second)->expr;
                struct field_alternatives arg = investigate(probe, expr, use->arm, depth + 1);
                value = join((struct field_branch){.first = value}, arg);
                if (value.exceeded)
                    break;
            }
            break;
        }
        case OPCODE_LOAD_ITEM:
            value = item_at(probe, arm, id);
            break;
        case OPCODE_STR: {
            struct slice text = plan_str(plan, (struct str_id){id});
            value = single((struct field_leaf){.value = plan_value_str(text), .known = true});
            value.literal = credential(text, probe->type, probe->sensitive);
            break;
        }
        case OPCODE_BOOL:
            value = single((struct field_leaf){.value = {.kind = PLAN_VALUE_BOOL, .bool_ = id != 0}, .known = true});
            break;
        case OPCODE_NUMBER:
            value = single((struct field_leaf){.value = {.kind = PLAN_VALUE_NUMBER, .number = op.number},
                                               .known = true});
            break;
        case OPCODE_MAP:
        case OPCODE_FILTER:
            skip = id;
            value = single((struct field_leaf){});
            break;
        case OPCODE_FIELD:
        case OPCODE_CONCAT:
        case OPCODE_CALL:
        case OPCODE_NOT:
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_LT:
        case OPCODE_LE:
        case OPCODE_GT:
        case OPCODE_GE:
            value = lift(probe, op, args, arity);
            break;
        default:
            if (produces)
                value = single((struct field_leaf){});
            break;
        }
        stack.count -= arity;
        if (produces) {
            probe->spent += value.size + sizeof value;
            PUSH(&stack, value);
        }
    }
    return single((struct field_leaf){});
}

static bool could_match(const struct plan *plan, struct plan_code code, struct u32_option arm,
                        bool type, bool sensitive) {
    struct field_probe probe = {.plan = plan, .type = type, .sensitive = sensitive};
    struct field_alternatives values = investigate(&probe, code, arm, 0);
    if (probe.spent > PROBE_BYTES)
        return true;
    if (values.exceeded || !values.leaves.count)
        return sensitive || values.literal;
    EACH (leaf, values.leaves)
        if (matches(&probe, *leaf))
            return true;
    return false;
}

static bool field_matches(const struct plan *plan, const struct nodes_row *node, bool sensitive) {
    if (!control(node))
        return false;
    struct slice_option kind = sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE);
    if (sensitive && node->node_type == GENERATED_NODE_TYPE_CONTROL && kind.some
        && slice_in(kind.value, "button", "progress"))
        return false;
    EACH (binding, sites_node_bindings(plan, node)) {
        bool type = bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE);
        if (!type && !bindings_row_is_prop(*binding, GENERATED_PROP_ID_AUTOCOMPLETE))
            continue;
        struct slice_option literal = native_tables_literal_string(plan, binding->expr);
        if (literal.some) {
            if (credential(literal.value, type, sensitive))
                return true;
            continue;
        }
        if (could_match(plan, binding->expr, node->arm, type, sensitive))
            return true;
    }
    return false;
}

bool web_first_sensitive(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (field_matches(plan, node, true))
            return true;
    return false;
}

static bool shown_event(enum event_kind kind) {
    return kind == EVENT_KIND_INPUT || kind == EVENT_KIND_CHANGE
           || kind == EVENT_KIND_COMPOSITIONSTART || kind == EVENT_KIND_COMPOSITIONEND;
}

static bool selection(enum event_kind kind) {
    return kind == EVENT_KIND_BEFOREINPUT || kind == EVENT_KIND_SELECT || kind == EVENT_KIND_SELECTIONCHANGE;
}

static bool carries_text(enum event_kind kind) {
    return web_keyboard_event(kind) || shown_event(kind) || selection(kind) || kind == EVENT_KIND_PASTE;
}

// The action's authored arguments come before the browser's event payload.
static bool takes(const struct plan *plan, const struct handlers_row *handler, uint32_t offset) {
    uint32_t count = plan_action(plan, handler->action)->params.len;
    return handler->args.len < count && offset < count - handler->args.len;
}

static bool has_credential_events(const struct plan *plan) {
    EACH (handler, plan->handlers)
        if (carries_text(handler->event) && takes(plan, handler, 0))
            return true;
    return false;
}

static struct u32_option parent(const struct plan *plan, uint32_t site) {
    const struct nodes_row *node = &plan->nodes.at[site];
    return sites_enclosing_site(plan, node->parent, node->arm);
}

struct web_credentials web_credential_seeds(const struct plan *plan) {
    struct web_credentials seeds = {};
    if (!has_credential_events(plan))
        return seeds;
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        const struct nodes_row *field = &plan->nodes.at[site];
        if (!control(field) || !field_matches(plan, field, false))
            continue;
        for (struct u32_option at = {true, site}; at.some; at = parent(plan, at.value)) {
            const struct nodes_row *node = &plan->nodes.at[at.value];
            for (uint32_t i = 0; i < node->handlers.len; i++) {
                const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
                if (!carries_text(handler->event) || !takes(plan, handler, 0))
                    continue;
                PUSH(&seeds, ((struct web_credential){site, handler->action, handler->args.len}));
                if ((web_keyboard_event(handler->event) || shown_event(handler->event)) && takes(plan, handler, 1))
                    PUSH(&seeds, ((struct web_credential){site, handler->action, handler->args.len + 1}));
            }
        }
    }
    return seeds;
}

static bool connect(struct address_graph *graph, const struct plan *plan, uint32_t site,
                    enum generated_prop_id prop, uint32_t target, struct slice *error) {
    const struct nodes_row *node = &plan->nodes.at[site];
    const struct bindings_row *binding = property(plan, node, prop);
    if (binding) {
        uint32_t value;
        TRY(address_code(graph, binding->expr, 0, address_scope(graph, node->arm), (struct u32_option){},
                         &value, error));
        address_edge(graph, value, target);
    }
    return true;
}

static bool shown(struct address_graph *graph, const struct plan *plan, uint32_t site, struct u32_list options,
                  struct slice *error) {
    const struct nodes_row *field = &plan->nodes.at[site];
    struct slice kind = sites_literal_text(plan, field, GENERATED_PROP_ID_TYPE).value;
    for (struct u32_option at = {true, site}; at.some; at = parent(plan, at.value)) {
        const struct nodes_row *node = &plan->nodes.at[at.value];
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
            if (!shown_event(handler->event) || !takes(plan, handler, 0))
                continue;
            uint32_t primary = address_param(graph, handler->action, handler->args.len);
            if (takes(plan, handler, 1)) {
                uint32_t detail = address_param(graph, handler->action, handler->args.len + 1);
                address_edge(graph, primary, detail);
                TRY(connect(graph, plan, site, GENERATED_PROP_ID_VALUE, detail, error));
                TRY(connect(graph, plan, site, GENERATED_PROP_ID_CHECKED, detail, error));
            }
            bool change = handler->event == EVENT_KIND_CHANGE;
            bool direct = at.value == site && field->node_type == GENERATED_NODE_TYPE_CONTROL
                          && (change || handler->event == EVENT_KIND_INPUT);
            if (direct ? slice_is(kind, "checkbox") : change && slice_in(kind, "checkbox", "switch"))
                TRY(connect(graph, plan, site, GENERATED_PROP_ID_CHECKED, primary, error));
            else if (slice_is(kind, "range")) {
                TRY(connect(graph, plan, site, GENERATED_PROP_ID_VALUE, primary, error));
                TRY(connect(graph, plan, site, GENERATED_PROP_ID_MIN, primary, error));
                TRY(connect(graph, plan, site, GENERATED_PROP_ID_MAX, primary, error));
                TRY(connect(graph, plan, site, GENERATED_PROP_ID_STEP, primary, error));
            } else if (!direct || !slice_in(kind, "file", "select multiple"))
                TRY(connect(graph, plan, site, GENERATED_PROP_ID_VALUE, primary, error));
            EACH (option, options) {
                bool explicit = property(plan, &plan->nodes.at[*option], GENERATED_PROP_ID_VALUE) != nullptr;
                TRY(connect(graph, plan, *option, explicit ? GENERATED_PROP_ID_VALUE : GENERATED_PROP_ID_TEXT,
                            primary, error));
            }
        }
    }
    return true;
}

static bool scroll_key(struct address_graph *graph, const struct plan *plan, uint32_t site,
                       const struct handlers_row *handler, struct slice *error) {
    if (!takes(plan, handler, 2) || !web_list_window(plan, site))
        return true;
    EACH (region, plan->regions) {
        if (!region->parent.some || region->parent.value != site
            || !u32_option_equal(region->arm, plan->nodes.at[site].arm))
            continue;
        struct u32_option arm = {region->arms.len > 0, region->arms.start};
        uint32_t key;
        TRY(address_code(graph, region->key, 0, address_scope(graph, arm), (struct u32_option){}, &key,
                         error));
        address_edge(graph, key, address_param(graph, handler->action, handler->args.len + 2));
        return true;
    }
    *error = TEXT("a windowed scroll record needs its keyed list");
    return false;
}

static bool link(struct address_graph *graph, const struct plan *plan, uint32_t site,
                 struct u32_list navigation, struct slice *error) {
    for (struct u32_option at = {true, site}; at.some; at = parent(plan, at.value)) {
        const struct nodes_row *node = &plan->nodes.at[at.value];
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *owner = plan_handler(plan, node->handlers.start + i);
            if (owner->event != EVENT_KIND_NAVIGATE)
                continue;
            if (!takes(plan, owner, 0))
                return true;
            uint32_t param = address_param(graph, owner->action, owner->args.len);
            return connect(graph, plan, site, GENERATED_PROP_ID_HREF, param, error);
        }
    }
    // Any live navigation handler can claim a link with no enclosing handler.
    EACH (param, navigation)
        TRY(connect(graph, plan, site, GENERATED_PROP_ID_HREF, *param, error));
    return true;
}

bool web_address_attach(struct address_graph *graph, const struct plan *plan, struct slice *error) {
    struct u32_list *options = allocate(sizeof *options * plan->nodes.count);
    struct u32_list navigation = {};
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        const struct nodes_row *node = &plan->nodes.at[site];
        if (slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value, "option")) {
            for (struct u32_option at = parent(plan, site); at.some; at = parent(plan, at.value)) {
                const struct nodes_row *ancestor = &plan->nodes.at[at.value];
                if (slice_is(sites_literal_text(plan, ancestor, GENERATED_PROP_ID_TYPE).value, "select")) {
                    PUSH(&options[at.value], site);
                    break;
                }
            }
        }
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            const struct handlers_row *handler = plan_handler(plan, node->handlers.start + i);
            if (!takes(plan, handler, 0))
                continue;
            uint32_t param = address_param(graph, handler->action, handler->args.len);
            if (handler->event == EVENT_KIND_NAVIGATE)
                PUSH(&navigation, param);
            else if (selection(handler->event)) {
                if (web_selects_source(plan, node))
                    TRY(connect(graph, plan, site, GENERATED_PROP_ID_DATASET, param, error));
                else {
                    TRY(connect(graph, plan, site, GENERATED_PROP_ID_TEXT, param, error));
                    TRY(connect(graph, plan, site, GENERATED_PROP_ID_VALUE, param, error));
                }
            } else if (handler->event == EVENT_KIND_SCROLL)
                TRY(scroll_key(graph, plan, site, handler, error));
        }
    }
    for (uint32_t site = 0; site < plan->nodes.count; site++) {
        const struct nodes_row *node = &plan->nodes.at[site];
        if (control(node))
            TRY(shown(graph, plan, site, options[site], error));
        if (navigation.count && property(plan, node, GENERATED_PROP_ID_HREF))
            TRY(link(graph, plan, site, navigation, error));
    }
    return true;
}
