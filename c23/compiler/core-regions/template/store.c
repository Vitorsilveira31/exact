// engine/core-regions/src/template/store.rs
#include "../core-regions.h"

const struct trap DEPTH_TRAP = {.kind = TRAP_CONSTRAINT,
                                .constraint = TEXT("regions.depth. Reduce nesting to 128 levels.")};

static struct exec_body_option store_direct_op(const struct plan *p, struct u8_list bytes);

// Little-endian bytes as an unsigned number, the first byte least significant.
static uint64_t le_bytes(const uint8_t *at, uint32_t count) {
    uint64_t value = 0;
    for (uint32_t i = count; i-- > 0;)
        value = value << 8 | at[i];
    return value;
}

// The number of entries of a sorted list whose arm is below `arm`, or at most `arm` when `inclusive`.
static uint32_t initializers_before(const struct u32_u32_pair_list *list, uint32_t arm, bool inclusive) {
    uint32_t low = 0, high = list->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        uint32_t at = list->at[middle].first;
        if (inclusive ? at <= arm : at < arm)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// A single-load expression of a body, given its opcode and the id it loads.
static bool direct_load(const struct plan *p, enum opcode op, uint32_t id, struct direct_op *out) {
    if (op == OPCODE_LOAD_SLOT && id < p->slots.count) {
        *out = (struct direct_op){.kind = DIRECT_OP_SLOT, .slot = id};
        return true;
    }
    if (op == OPCODE_LOAD_DERIVE) {
        if (id >= p->derives.count)
            return false;
        if (!p->derives.at[id].unsettled) {
            *out = (struct direct_op){.kind = DIRECT_OP_DERIVE, .derive = id};
            return true;
        }
        if (plan_component_prop(p, id).some) {
            *out = (struct direct_op){.kind = DIRECT_OP_PROP, .prop = id};
            return true;
        }
    }
    if (id >= p->resources.count || op == OPCODE_FAILURE_MORE_RESOURCE)
        return false;
    struct resource_part_option part = resource_part_from_opcode(op);
    if (!part.some)
        return false;
    *out = (struct direct_op){.kind = DIRECT_OP_RESOURCE, .resource = {id, part.value}};
    return true;
}

struct bindings_check {
    const struct plan *p;
    struct component_scope_list scopes;
    bool (*check_node)(void *context, const struct nodes_row *, struct slice *error);
    void *check_node_context;
    bool (*check_field)(void *context, struct bindings_row, struct slice *error);
    void *check_field_context;
};

static struct u32_range check_bindings_arms(void *context, uint32_t region) {
    const struct bindings_check *c = context;
    const struct regions_row *r = &c->p->regions.at[region];
    return (struct u32_range){r->arms.start, r->arms.start + r->arms.len};
}

static struct u32_option_u32_option_pair check_bindings_use_arms(void *context, uint32_t use) {
    const struct bindings_check *c = context;
    const struct component_uses_row *call = &c->p->component_uses.at[use];
    return (struct u32_option_u32_option_pair){
        {true, plan_component_def(c->p, call->def)->arm},
        c->scopes.at[use].slot_arm,
    };
}

static struct slice check_bindings_depth(void *context) {
    (void)context;
    return TEXT("regions.depth");
}

static bool check_bindings_visit(void *context, uint32_t id, struct slice *error) {
    const struct bindings_check *c = context;
    struct nodes_row node = plan_node(c->p, id);
    if (!c->check_node(c->check_node_context, &node, error))
        return false;
    for (uint32_t k = 0; k < node.bindings.len; k++) {
        if (!c->check_field(c->check_field_context, plan_binding(c->p, node.bindings.start + k), error))
            return false;
    }
    return true;
}

// store.rs:20-54
// Admission and lowering must reach the same nodes, including unmounted fills.
bool store_check_bindings(const struct plan *p, const struct topology *tree,
                          struct component_scope_list scopes,
                          bool (*check_node)(void *context, const struct nodes_row *, struct slice *error),
                          void *check_node_context,
                          bool (*check_field)(void *context, struct bindings_row, struct slice *error),
                          void *check_field_context, struct slice *error) {
    struct bindings_check c = {p, scopes, check_node, check_node_context, check_field, check_field_context};
    return topology_visit_nodes_with_uses(tree, check_bindings_arms, &c, check_bindings_use_arms, &c,
                                          check_bindings_depth, &c, check_bindings_visit, &c, error);
}

// store.rs:57-68
bool forest_check_arm(struct forest *self, const struct plan *p, uint32_t arm, struct trap *error) {
    if (forest_checked(self, arm))
        return true;
    struct slice reason;
    if (!forest_validate_bodies(self, p, (struct schedule_group){SCHEDULE_GROUP_ARM, .arm = arm}, &reason)) {
        struct trap trap = slice_is(reason, "regions.depth")
                               ? DEPTH_TRAP
                               : (struct trap){.kind = TRAP_ARM_BINDINGS, .arm_bindings = reason};
        *error =
            trap_at(trap, (struct read_site){.kind = READ_SITE_REGION, .region = p->arms.at[arm].region});
        return false;
    }
    return true;
}

// The bodies of one pass that were validated already, by digest: each digest chains the entries that
// share it, and `heads` holds the index plus one of the latest one (zero when none).
struct seen_body {
    uint64_t digest;
    struct plan_code code;
    uint32_t next;
};
LIST(seen_body_list, struct seen_body);

struct validated_bodies {
    struct seen_body_list entries;
    struct u64_u32_map heads;
};

static bool validated_has(const struct validated_bodies *seen, const struct plan *p, uint64_t digest,
                          struct u8_list bytes) {
    uint32_t *head = u64_u32_map_get(seen->heads, digest);
    for (uint32_t i = head ? *head : 0; i; i = seen->entries.at[i - 1].next) {
        if (u8_list_equal(plan_code_at(p, seen->entries.at[i - 1].code), bytes))
            return true;
    }
    return false;
}

static void validated_add(struct validated_bodies *seen, uint64_t digest, struct plan_code code) {
    uint32_t *head = u64_u32_map_entry(&seen->heads, digest, nullptr);
    PUSH(&seen->entries, ((struct seen_body){digest, code, *head}));
    *head = seen->entries.count;
}

struct validate_context {
    const struct plan *p;
    bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error);
    struct validated_bodies seen;
};

static bool validate_body(void *context, struct plan_code code, struct u32_option arms, struct slice *error) {
    (void)arms;
    struct validate_context *c = context;
    struct u8_list bytes = plan_code_at(c->p, code);
    uint64_t digest = mounted_body_hash(bytes);
    if (validated_has(&c->seen, c->p, digest, bytes))
        return true;
    struct core_eval_step_list steps;
    if (!c->lower(bytes, &steps, error))
        return false;
    struct opcode_u64_pair_option lit = store_literal(bytes);
    if (lit.some && lit.value.first == OPCODE_STR && steps.count != 2) {
        *error = TEXT("regions.arm-bindings");
        return false;
    }
    validated_add(&c->seen, digest, code);
    return true;
}

// store.rs:72-84
// The selector and key belong to the enclosing group. Stop at each choice
// and slot outlet until the renderer knows which arm or fill to enter.
bool forest_validate_bodies(struct forest *self, const struct plan *p, struct schedule_group group,
                            struct slice *error) {
    struct validate_context context = {.p = p, .lower = self->bodies.lower};
    return forest_check_group(self, p, group, 0, nullptr, validate_body, &context, error);
}

// store.rs:88-174
// Mount validates the arms it enters. Selection also visits the other
// arms and late arguments without marking them as mounted.
bool forest_check_group(struct forest *self, const struct plan *p, struct schedule_group group, size_t depth,
                        struct selectors_deferred *all,
                        bool (*check)(void *context, struct plan_code, struct u32_option,
                                      struct slice *error),
                        void *context, struct slice *error) {
    if (depth > MAX_KEYED_DEPTH) {
        *error = TEXT("regions.depth");
        return false;
    }
    if (group.kind == SCHEDULE_GROUP_ARM) {
        uint32_t arm = group.arm;
        if (!all && forest_checked(self, arm))
            return true;
        EACH (slot, forest_arm_slots(self, arm)) {
            if (!check(context, plan_slot(p, slot->second)->init, (struct u32_option){true, arm}, error))
                return false;
        }
    }
    struct packed_site_list children = topology_children(&self->tree, group);
    EACH (child, children) {
        struct schedule_site site = packed_site_unpack(*child);
        switch (site.kind) {
        case SCHEDULE_SITE_NODE: {
            uint32_t node_id = site.node;
            struct nodes_row node = plan_node(p, node_id);
            for (uint32_t k = 0; k < node.bindings.len; k++) {
                struct bindings_row binding = plan_binding(p, node.bindings.start + k);
                if (all || !(self->unread && self->unread(binding))) {
                    if (!check(context, binding.expr, node.arm, error))
                        return false;
                }
            }
            if (all) {
                if (node.surface.some) {
                    *error = TEXT("surface arguments");
                    return false;
                }
                for (uint32_t h = node.handlers.start; h < node.handlers.start + node.handlers.len; h++) {
                    const struct handlers_row *handler = plan_handler(p, h);
                    for (uint32_t k = 0; k < handler->args.len; k++) {
                        struct plan_code expr = plan_arg(p, handler->args.start + k)->expr;
                        PUSH(&all->args, ((struct plan_code_u32_option_pair){expr, node.arm}));
                    }
                }
            }
            if (!forest_check_group(self, p, (struct schedule_group){SCHEDULE_GROUP_NODE, .node = node_id},
                                    depth + 1, all, check, context, error))
                return false;
            break;
        }
        case SCHEDULE_SITE_BRANCH: {
            const struct regions_row *r = &p->regions.at[site.branch];
            if (!check(context, r->subject, r->arm, error))
                return false;
            if (r->kind == REGION_KIND_EACH
                && !check(context, r->key, (struct u32_option){true, r->arms.start}, error))
                return false;
            if (all) {
                for (uint32_t k = 0; k < r->arms.len; k++) {
                    uint32_t arm = r->arms.start + k;
                    if (forest_checked(self, arm))
                        PUSH(&all->entered, arm);
                    else
                        PUSH(&all->cold, arm);
                }
            }
            break;
        }
        case SCHEDULE_SITE_USE: {
            const struct component_uses_row *call = &p->component_uses.at[site.use];
            for (uint32_t k = 0; k < call->args.len; k++) {
                if (!check(context, plan_arg(p, call->args.start + k)->expr, call->arm, error))
                    return false;
            }
            if (all) {
                const struct component_use_frames_row *frame = plan_use_frame(p, site.use);
                if (frame) {
                    for (uint32_t k = 0; k < frame->action_args.len; k++) {
                        const struct component_use_actions_row *action =
                            plan_component_use_action(p, frame->action_args.start + k);
                        for (uint32_t j = 0; j < action->curried.len; j++) {
                            struct plan_code expr = plan_arg(p, action->curried.start + j)->expr;
                            PUSH(&all->args, ((struct plan_code_u32_option_pair){expr, call->arm}));
                        }
                    }
                }
                // Arguments belong to each call. Check the shared body once.
                if (!u32_set_add(&all->defs, call->def))
                    break;
            }
            struct schedule_group body = {SCHEDULE_GROUP_ARM, .arm = plan_component_def(p, call->def)->arm};
            if (!forest_check_group(self, p, body, depth + 1, all, check, context, error))
                return false;
            break;
        }
        case SCHEDULE_SITE_SLOT:
            if (all) {
                *error = TEXT("caller slot");
                return false;
            }
            break;
        }
    }
    if (group.kind == SCHEDULE_GROUP_ARM && !all)
        arm_flags_mark(&self->arms, group.arm, ARM_FLAGS_CHECKED);
    return true;
}

// store.rs:179-193
// Inspect the literal without allocating a value or a step vector.
struct opcode_u64_pair_option store_literal(struct u8_list bytes) {
    const uint8_t *b = bytes.at;
    struct opcode_u64_pair_option out = {};
    if (bytes.count == 6 && b[0] == OPCODE_STR && b[5] == OPCODE_RETURN)
        out = (struct opcode_u64_pair_option){true, {OPCODE_STR, le_bytes(b + 1, 4)}};
    else if (bytes.count == 10 && b[0] == OPCODE_NUMBER && b[9] == OPCODE_RETURN)
        out = (struct opcode_u64_pair_option){true, {OPCODE_NUMBER, le_bytes(b + 1, 8)}};
    else if (bytes.count == 3 && b[0] == OPCODE_BOOL && b[2] == OPCODE_RETURN)
        out = (struct opcode_u64_pair_option){true, {OPCODE_BOOL, b[1]}};
    else if (bytes.count == 2 && b[0] == OPCODE_UNIT && b[1] == OPCODE_RETURN)
        out = (struct opcode_u64_pair_option){true, {OPCODE_UNIT, 0}};
    else if (bytes.count == 2 && b[0] == OPCODE_NONE && b[1] == OPCODE_RETURN)
        out = (struct opcode_u64_pair_option){true, {OPCODE_NONE, 0}};
    return out;
}

// store.rs:196-206
bool store_eval_literal(const struct plan *p, struct plan_code code, struct plan_value *out,
                        struct trap *error) {
    struct trap bad = {.kind = TRAP_MALFORMED};
    struct opcode_u64_pair_option lit = store_literal(plan_code_at(p, code));
    if (!lit.some) {
        *error = bad;
        return false;
    }
    switch (lit.value.first) {
    case OPCODE_STR:
        if (lit.value.second >= p->strings.count) {
            *error = bad;
            return false;
        }
        *out = plan_value_str(p->strings.at[lit.value.second]);
        return true;
    case OPCODE_NUMBER:
        *out = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = bits_double(lit.value.second)};
        return true;
    case OPCODE_BOOL:
        *out = (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = lit.value.second != 0};
        return true;
    case OPCODE_UNIT:
        *out = (struct plan_value){.kind = PLAN_VALUE_UNIT};
        return true;
    case OPCODE_NONE:
        *out = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        return true;
    default:
        *error = bad;
        return false;
    }
}

// store.rs:221-226
size_t direct_op_len(struct direct_op self) {
    switch (self.kind) {
    case DIRECT_OP_ITEM:
    case DIRECT_OP_INDEX:
    case DIRECT_OP_BOUND:
        return 3;
    default:
        return 5;
    }
}

// store.rs:228-248
bool direct_op_run(struct direct_op self, const struct plan *p, struct core_eval_scope *scope, size_t depth,
                   struct plan_value *out, struct trap *error) {
    switch (self.kind) {
    case DIRECT_OP_ITEM:
        return scope->item(scope->self, self.item, 0, out, error);
    case DIRECT_OP_INDEX:
        return scope->index(scope->self, self.index, 0, out, error);
    case DIRECT_OP_BOUND:
        return scope->bound(scope->self, self.bound, 0, out, error);
    case DIRECT_OP_SLOT: {
        const struct slots_row *slot = plan_slot(p, self.slot);
        if (depth != 0 && slot->owner.some
            && !scope->cut(scope->self, (struct u32_option){true, plan_arm(p, slot->owner.value)->region})
                    .some) {
            *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {.pc = 0, .depth = 0}};
            return false;
        }
        return scope->slot(scope->self, self.slot, 0, out, error);
    }
    case DIRECT_OP_DERIVE:
        return scope->derive(scope->self, self.derive, 0, out, error);
    case DIRECT_OP_PROP:
        return op_direct_derive(p, scope, self.prop, depth, out, error);
    case DIRECT_OP_RESOURCE:
        return scope->resource(scope->self, self.resource.first, self.resource.second, 0, out, error);
    }
    UNREACHABLE("direct op kind");
}

// store.rs:251-279
static struct exec_body_option store_direct_op(const struct plan *p, struct u8_list bytes) {
    if (bytes.count < 2 || bytes.at[bytes.count - 1] != OPCODE_RETURN)
        return (struct exec_body_option){};
    struct opcode_option opcode = opcode_from_wire(bytes.at[0]);
    if (!opcode.some)
        return (struct exec_body_option){};
    const uint8_t *args = bytes.at + 1;
    uint32_t len = bytes.count - 2;
    struct u16_option field = {};
    if (len >= 3 && args[len - 3] == OPCODE_FIELD && (len == 5 || len == 7)) {
        field = (struct u16_option){true, (uint16_t)le_bytes(args + len - 2, 2)};
        len -= 3;
    }
    struct direct_op load = {};
    bool found = true;
    if (len == 2 && opcode.value == OPCODE_LOAD_ITEM)
        load = (struct direct_op){.kind = DIRECT_OP_ITEM, .item = (uint16_t)le_bytes(args, 2)};
    else if (len == 2 && opcode.value == OPCODE_LOAD_INDEX)
        load = (struct direct_op){.kind = DIRECT_OP_INDEX, .index = (uint16_t)le_bytes(args, 2)};
    else if (len == 2 && opcode.value == OPCODE_LOAD_BOUND)
        load = (struct direct_op){.kind = DIRECT_OP_BOUND, .bound = (uint16_t)le_bytes(args, 2)};
    else if (len == 4)
        found = direct_load(p, opcode.value, (uint32_t)le_bytes(args, 4), &load);
    else
        found = false;
    if (!found)
        return (struct exec_body_option){};
    return (struct exec_body_option){true,
                                     {.kind = EXEC_BODY_DIRECT, .direct = {.first = load, .second = field}}};
}

// store.rs:291-296
struct u16_option_option exec_body_direct_item0(const struct exec_body *self) {
    if (self->kind == EXEC_BODY_DIRECT && self->direct.first.kind == DIRECT_OP_ITEM
        && self->direct.first.item == 0)
        return (struct u16_option_option){true, self->direct.second};
    return (struct u16_option_option){};
}

// store.rs:299-305
size_t exec_body_return_pc(const struct exec_body *self) {
    switch (self->kind) {
    case EXEC_BODY_LITERAL:
        return (size_t)self->literal.len - 1;
    case EXEC_BODY_DIRECT:
        return direct_op_len(self->direct.first) + (self->direct.second.some ? 3 : 0);
    case EXEC_BODY_STEPS:
        return self->steps.count ? self->steps.at[self->steps.count - 1].pc : 0;
    }
    UNREACHABLE("exec body kind");
}

// store.rs:308-310
bool exec_body_run(const struct exec_body *self, const struct plan *p, struct core_eval_scope *scope,
                   struct plan_value *out, struct trap *error) {
    return exec_body_run_at_depth(self, p, scope, 0, out, error);
}

// store.rs:312-326
bool exec_body_run_at_depth(const struct exec_body *self, const struct plan *p, struct core_eval_scope *scope,
                            size_t depth, struct plan_value *out, struct trap *error) {
    switch (self->kind) {
    case EXEC_BODY_LITERAL:
        return store_eval_literal(p, self->literal, out, error);
    case EXEC_BODY_DIRECT: {
        if (!self->direct.second.some)
            return direct_op_run(self->direct.first, p, scope, depth, out, error);
        struct plan_value value;
        if (!direct_op_run(self->direct.first, p, scope, depth, &value, error))
            return false;
        return expressions_record_field(&value, self->direct.second.value, direct_op_len(self->direct.first),
                                        out, error);
    }
    case EXEC_BODY_STEPS:
        return core_eval_run_at_depth(self->steps, p, scope, depth, out, error);
    }
    UNREACHABLE("exec body kind");
}

// store.rs:329-339
bool exec_body_run_with(const struct exec_body *self, struct core_eval_scratch *scratch, const struct plan *p,
                        struct core_eval_scope *scope, struct plan_value *out, struct trap *error) {
    if (self->kind == EXEC_BODY_STEPS)
        return core_eval_scratch_run(scratch, self->steps, p, scope, out, error);
    return exec_body_run(self, p, scope, out, error);
}

// store.rs:350-357
struct step_arena step_arena_new(bool (*lower)(struct u8_list, struct core_eval_step_list *out,
                                               struct slice *error)) {
    return (struct step_arena){.lower = lower};
}

// store.rs:359-386
bool step_arena_intern(struct step_arena *self, const struct plan *p, struct plan_code code, uint32_t *out,
                       struct trap *error) {
    struct u8_list bytes = plan_code_at(p, code);
    if (store_literal(bytes).some) {
        *out = LITERAL_BODY;
        return true;
    }
    struct u32_u32_pair key = {code.offset, code.len};
    uint32_t *known = u32_u32_pair_u32_map_get(self->by_span, key);
    if (known) {
        *out = *known;
        return true;
    }
    uint64_t hash = mounted_body_hash(bytes);
    uint32_t *same = u64_u32_map_get(self->by_hash, hash);
    if (same && u8_list_equal(plan_code_at(p, self->bodies.at[*same].first), bytes)) {
        *out = *same;
        u32_u32_pair_u32_map_put(&self->by_span, key, *out);
        return true;
    }
    struct exec_body entry;
    struct exec_body_option direct = store_direct_op(p, bytes);
    if (direct.some) {
        entry = direct.value;
    } else {
        struct core_eval_step_list steps;
        struct slice lower_error;
        if (!self->lower(bytes, &steps, &lower_error)) {
            *error = (struct trap){.kind = TRAP_MALFORMED};
            return false;
        }
        entry = (struct exec_body){.kind = EXEC_BODY_STEPS, .steps = steps};
    }
    uint32_t id = self->bodies.count;
    PUSH(&self->bodies, ((struct plan_code_exec_body_pair){code, entry}));
    u32_u32_pair_u32_map_put(&self->by_span, key, id);
    bool fresh;
    uint32_t *slot = u64_u32_map_entry(&self->by_hash, hash, &fresh);
    if (fresh)
        *slot = id;
    *out = id;
    return true;
}

// store.rs:388-390
const struct exec_body *step_arena_entry(const struct step_arena *self, uint32_t id) {
    return id < self->bodies.count ? &self->bodies.at[id].second : nullptr;
}

// store.rs:392-394
struct exec_body step_arena_exec(const struct step_arena *self, uint32_t id, struct plan_code code) {
    const struct exec_body *body = step_arena_entry(self, id);
    if (body)
        return exec_body_clone(body);
    return (struct exec_body){.kind = EXEC_BODY_LITERAL, .literal = code};
}

// store.rs:396-399
bool step_arena_program(struct step_arena *self, const struct plan *p, struct plan_code code,
                        struct exec_body *out, struct trap *error) {
    uint32_t id;
    if (!step_arena_intern(self, p, code, &id, error))
        return false;
    *out = step_arena_exec(self, id, code);
    return true;
}

// store.rs:403-407
struct u32_u32_pair_list forest_arm_slots(struct forest *self, uint32_t arm) {
    uint32_t start = initializers_before(&self->initializers, arm, false);
    uint32_t end = initializers_before(&self->initializers, arm, true);
    return SUBLIST(self->initializers, start, end);
}

// store.rs:409-425
bool forest_initial_slot(struct forest *self, uint32_t slot, const struct plan *p,
                         struct core_eval_scope *scope, struct plan_value *out, struct trap *error) {
    struct exec_body body;
    if (!step_arena_program(&self->bodies, p, plan_slot(p, slot)->init, &body, error))
        return false;
    struct plan_value value;
    if (!exec_body_run(&body, p, scope, &value, error))
        return false;
    uint32_t ty = plan_slot(p, slot)->ty;
    if (!plan_value_conforms(&value, p, ty)) {
        *error = (struct trap){.kind = TRAP_SLOT_VALUE,
                               .slot_value = {.slot = slot, .typed = plan_value_typed(&value, p, ty)}};
        return false;
    }
    *out = value;
    return true;
}

struct node_context {
    struct forest *self;
    const struct plan *p;
    uint32_t id;
};

static bool ensure_node_fields(void *context, struct properties_field_u32_pair_list *fields,
                               enum layout_kind *out, struct trap *error) {
    const struct node_context *c = context;
    struct slice reason;
    if (c->self->resolver(c->self->resolver_context, c->p, c->id, fields, out, &reason))
        return true;
    *error = (struct trap){.kind = TRAP_MALFORMED};
    return false;
}

static bool ensure_node_lower(void *context, uint32_t binding, uint32_t *out, struct trap *error) {
    const struct node_context *c = context;
    return step_arena_intern(&c->self->bodies, c->p, plan_binding(c->p, binding).expr, out, error);
}

// store.rs:427-433
bool forest_ensure_node(struct forest *self, const struct plan *p, uint32_t id, struct field_run *out,
                        struct trap *error) {
    struct node_context c = {self, p, id};
    return tree_declarations_u32_resolve(&self->nodes, id, ensure_node_fields, &c, ensure_node_lower, &c, out,
                                         error);
}

struct evaluate_context {
    struct forest *self;
    bool (*evaluate)(void *context, struct field_entry_u32, const struct exec_body *,
                     struct plan_value_option *out, struct trap *error);
    void *context;
};

static bool evaluate_entry(void *context, struct field_entry_u32 entry, struct plan_value_option *out,
                           struct trap *error) {
    const struct evaluate_context *c = context;
    return c->evaluate(c->context, entry, step_arena_entry(&c->self->bodies, entry.body), out, error);
}

// store.rs:435-450
bool forest_evaluate_node(struct forest *self, const struct plan *p, uint32_t id, struct slice key,
                          bool (*evaluate)(void *context, struct field_entry_u32, const struct exec_body *,
                                           struct plan_value_option *out, struct trap *error),
                          void *context, struct core_tree_node_plan_value *out, struct trap *error) {
    struct field_run run;
    if (!forest_ensure_node(self, p, id, &run, error))
        return false;
    struct evaluate_context c = {self, evaluate, context};
    return tree_declarations_u32_evaluate(&self->nodes, run, id, key, evaluate_entry, &c, out, error);
}

struct region_context {
    struct forest *self;
    const struct plan *p;
    uint32_t region;
};

static bool region_exec_read(void *context, struct core_regions_region_u32 *out, struct trap *error) {
    const struct region_context *c = context;
    const struct regions_row *r = &c->p->regions.at[c->region];
    struct step_arena *bodies = &c->self->bodies;
    struct core_regions_region_u32 region = {};
    if (!step_arena_intern(bodies, c->p, r->subject, &region.subject, error))
        return false;
    if (r->kind == REGION_KIND_EACH) {
        uint32_t key;
        if (!step_arena_intern(bodies, c->p, r->key, &key, error))
            return false;
        region.key = (struct u32_option){true, key};
    }
    const struct exec_body *subject = step_arena_entry(bodies, region.subject);
    bool slot_or_derive =
        subject && subject->kind == EXEC_BODY_DIRECT && !subject->direct.second.some
        && (subject->direct.first.kind == DIRECT_OP_SLOT || subject->direct.first.kind == DIRECT_OP_DERIVE);
    region.computed = !slot_or_derive;
    *out = region;
    return true;
}

// store.rs:452-479
bool forest_region_exec(struct forest *self, const struct plan *p, uint32_t region,
                        struct core_regions_region *out, struct trap *error) {
    const struct regions_row *r = &p->regions.at[region];
    struct region_context c = {self, p, region};
    const struct core_regions_region_u32 *entry;
    if (!tree_sparse_core_regions_region_u32_get_or_try_insert_trap(&self->regions, region, region_exec_read,
                                                                    &c, &entry, error))
        return false;
    out->subject = step_arena_exec(&self->bodies, entry->subject, r->subject);
    out->key = (struct exec_body_option){};
    if (entry->key.some)
        out->key = (struct exec_body_option){true, step_arena_exec(&self->bodies, entry->key.value, r->key)};
    out->computed = entry->computed;
    return true;
}
