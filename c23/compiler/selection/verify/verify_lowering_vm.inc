// Adapted from exact2 43fa35766d0a78e28d834a45e3a04f98bc108853,
// c23/compiler/selection/contract-validate-vm.inc; oracle: contract/validate/src/lib.rs.
static struct cv_vm_state cv_vm_copy(const struct cv_vm_state *st) {
    struct cv_vm_state out = *st;
    out.stack = (struct cv_u32_list){};
    for (uint32_t i = 0; i < st->stack.count; i++)
        cv_u32_push(&out.stack, st->stack.at[i]);
    out.locals = (struct cv_u32_list){};
    for (uint32_t i = 0; i < st->locals.count; i++)
        cv_u32_push(&out.locals, st->locals.at[i]);
    out.writes = cv_slot_copy(&st->writes);
    out.effects = cv_effect_copy(&st->effects);
    return out;
}

static void cv_u32_clear(struct cv_u32_list *list) { list->count = 0; }

static bool cv_u32_pop(struct cv_vm_state *st, uint32_t *out, struct slice *error) {
    if (!st->stack.count) {
        *error = TEXT("underflow");
        return false;
    }
    *out = st->stack.at[--st->stack.count];
    return true;
}

static bool cv_u32_pop_n(struct cv_vm_state *st, uint32_t n, struct cv_u32_list *out,
                         struct slice *error) {
    if (st->stack.count < n) {
        *error = TEXT("underflow");
        return false;
    }
    uint32_t at = st->stack.count - n;
    *out = (struct cv_u32_list){};
    for (uint32_t i = at; i < st->stack.count; i++)
        cv_u32_push(out, st->stack.at[i]);
    st->stack.count = at;
    return true;
}

static bool cv_pc_index(const struct cv_vm_instr_list *ins, size_t pc, uint32_t *out) {
    for (uint32_t i = 0; i < ins->count; i++)
        if (ins->at[i].pc == pc) {
            *out = i;
            return true;
        }
    return false;
}

static bool cv_exec_range(struct cv_arena *arena, const struct plan *plan,
                          const struct cv_vm_instr_list *ins, const struct cv_slot_map *declared,
                          uint32_t start, uint32_t end, uint32_t pc, struct cv_vm_state *st,
                          struct slice *error) {
    uint32_t i = start;
    while (i < end) {
        const struct cv_vm_instr *in = &ins->at[i];
        switch (in->kind) {
        case CV_VM_PUSH_NODE:
            cv_u32_push(&st->stack, cv_mk_node(arena, in->node));
            break;
        case CV_VM_SOME: {
            uint32_t v;
            if (!cv_u32_pop(st, &v, error))
                return false;
            cv_u32_push(&st->stack, cv_mk1(arena, CV_SOME, 0, v));
            break;
        }
        case CV_VM_LOAD_SLOT: {
            uint32_t v;
            uint32_t *written = cv_slot_get(&st->writes, (uint32_t)in->a);
            v = written ? *written : cv_mk_u32(arena, CV_SLOT, (uint32_t)in->a);
            cv_u32_push(&st->stack, v);
            break;
        }
        case CV_VM_FIELD: {
            uint32_t v;
            if (!cv_u32_pop(st, &v, error))
                return false;
            cv_u32_push(&st->stack, cv_mk1(arena, CV_FIELD, (uint32_t)in->a, v));
            break;
        }
        case CV_VM_RECORD: {
            uint32_t arity = plan->types.at[in->a].fields.len;
            struct cv_u32_list xs = {};
            if (!cv_u32_pop_n(st, arity, &xs, error))
                return false;
            cv_u32_push(&st->stack,
                        cv_mk_children(arena, CV_RECORD, (uint32_t)in->a, xs.at, xs.count));
            break;
        }
        case CV_VM_LIST: {
            struct cv_u32_list xs = {};
            if (!cv_u32_pop_n(st, (uint32_t)in->a, &xs, error))
                return false;
            cv_u32_push(&st->stack, cv_mk_children(arena, CV_LIST, 0, xs.at, xs.count));
            break;
        }
        case CV_VM_BIN: {
            uint32_t b, a;
            if (!cv_u32_pop(st, &b, error) || !cv_u32_pop(st, &a, error))
                return false;
            cv_u32_push(&st->stack, cv_mk2(arena, CV_BINARY, (uint32_t)in->a, a, b));
            break;
        }
        case CV_VM_CONCAT: {
            uint32_t b, a;
            if (!cv_u32_pop(st, &b, error) || !cv_u32_pop(st, &a, error))
                return false;
            cv_u32_push(&st->stack, cv_mk2(arena, CV_CONCAT, 0, a, b));
            break;
        }
        case CV_VM_UN: {
            uint32_t a;
            if (!cv_u32_pop(st, &a, error))
                return false;
            cv_u32_push(&st->stack, cv_mk1(arena, CV_UNARY, (uint32_t)in->a, a));
            break;
        }
        case CV_VM_CALL: {
            struct cv_u32_list args = {};
            if (!cv_u32_pop_n(st, (uint32_t)in->arity, &args, error))
                return false;
            cv_u32_push(&st->stack,
                        cv_mk_children(arena, CV_STDLIB, (uint32_t)in->a, args.at, args.count));
            break;
        }
        case CV_VM_STORE_SLOT: {
            uint32_t v;
            if (!cv_u32_pop(st, &v, error))
                return false;
            if (!cv_slot_get(declared, (uint32_t)in->a))
                st->allowlist_ok = false;
            cv_slot_put(&st->writes, (uint32_t)in->a, v);
            break;
        }
        case CV_VM_COMMAND: {
            struct cv_u32_list vs = {};
            if (!cv_u32_pop_n(st, (uint32_t)in->a, &vs, error))
                return false;
            cv_effect_push(&st->effects, (struct cv_effect){.pc = pc, .kind = CV_EFFECT_COMMAND,
                                                            .name = in->slice, .args = vs});
            break;
        }
        case CV_VM_SEND: {
            struct cv_u32_list vs = {};
            if (!cv_u32_pop_n(st, (uint32_t)in->b, &vs, error))
                return false;
            cv_effect_push(&st->effects, (struct cv_effect){.pc = pc, .kind = CV_EFFECT_SEND,
                                                            .mutation = (uint32_t)in->a,
                                                            .name = in->slice, .args = vs});
            break;
        }
        case CV_VM_REFRESH:
            cv_effect_push(&st->effects, (struct cv_effect){.pc = pc, .kind = CV_EFFECT_REFRESH,
                                                            .mutation = (uint32_t)in->a});
            break;
        case CV_VM_POP: {
            uint32_t ignored;
            if (!cv_u32_pop(st, &ignored, error))
                return false;
            break;
        }
        case CV_VM_BIND_LOCAL: {
            uint32_t v;
            if (!cv_u32_pop(st, &v, error))
                return false;
            cv_u32_push(&st->locals, v);
            break;
        }
        case CV_VM_LOAD_LOCAL: {
            if (in->a >= st->locals.count) {
                *error = TEXT("bad local");
                return false;
            }
            cv_u32_push(&st->stack, st->locals.at[in->a]);
            break;
        }
        case CV_VM_DROP_LOCAL:
            if (!st->locals.count) {
                *error = TEXT("drop local");
                return false;
            }
            st->locals.count--;
            break;
        case CV_VM_RETURN:
            return true;
        case CV_VM_JUMP: {
            uint32_t target;
            if (!cv_pc_index(ins, (size_t)in->a, &target)) {
                *error = TEXT("bad jump");
                return false;
            }
            if (target <= i) {
                *error = TEXT("backward jump outside Stage 2");
                return false;
            }
            i = target;
            continue;
        }
        case CV_VM_JIF: {
            uint32_t cond;
            if (!cv_u32_pop(st, &cond, error))
                return false;
            uint32_t else_idx;
            if (!cv_pc_index(ins, (size_t)in->a, &else_idx)) {
                *error = TEXT("bad jif");
                return false;
            }
            if (else_idx <= i || else_idx > end) {
                *error = TEXT("non-structured branch");
                return false;
            }
            uint32_t then_end = else_idx, join_idx = else_idx;
            if (else_idx > i + 1 && ins->at[else_idx - 1].kind == CV_VM_JUMP) {
                uint32_t jidx;
                if (!cv_pc_index(ins, (size_t)ins->at[else_idx - 1].a, &jidx)) {
                    *error = TEXT("bad join");
                    return false;
                }
                if (jidx < else_idx || jidx > end) {
                    *error = TEXT("non-structured join");
                    return false;
                }
                then_end = else_idx - 1;
                join_idx = jidx;
            }
            struct cv_vm_state st_t = cv_vm_copy(st), st_e = cv_vm_copy(st);
            cv_u32_clear(&st_t.stack);
            st_t.stack = (struct cv_u32_list){};
            st_e.stack = (struct cv_u32_list){};
            st_t.stack = cv_vm_copy(st).stack;
            st_e.stack = cv_vm_copy(st).stack;
            st_t.effects = (struct cv_effect_list){};
            st_e.effects = (struct cv_effect_list){};
            uint32_t tc = cv_mk_and(arena, pc, cond);
            uint32_t nc = cv_mk_not(arena, cond);
            uint32_t ec = cv_mk_and(arena, pc, nc);
            if (!cv_exec_range(arena, plan, ins, declared, i + 1, then_end, tc, &st_t, error))
                return false;
            if (!cv_exec_range(arena, plan, ins, declared, else_idx, join_idx, ec, &st_e, error))
                return false;
            if (st_t.stack.count != st_e.stack.count) {
                *error = TEXT("stack height mismatch");
                return false;
            }
            if (st_t.locals.count != st_e.locals.count) {
                *error = TEXT("local bindings differ at branch join");
                return false;
            }
            for (uint32_t k = 0; k < st_t.locals.count; k++)
                if (st_t.locals.at[k] != st_e.locals.at[k]) {
                    *error = TEXT("local bindings differ at branch join");
                    return false;
                }
            st->locals = st_t.locals;
            st->stack = (struct cv_u32_list){};
            for (uint32_t k = 0; k < st_t.stack.count; k++)
                cv_u32_push(&st->stack,
                            cv_mk_ternary(arena, cond, st_t.stack.at[k], st_e.stack.at[k]));
            st->writes = cv_merge_writes(arena, cond, &st->writes, &st_t.writes, &st_e.writes);
            for (uint32_t k = 0; k < st_t.effects.count; k++)
                cv_effect_push(&st->effects, st_t.effects.at[k]);
            for (uint32_t k = 0; k < st_e.effects.count; k++)
                cv_effect_push(&st->effects, st_e.effects.at[k]);
            st->allowlist_ok = st->allowlist_ok && st_t.allowlist_ok && st_e.allowlist_ok;
            i = join_idx;
            continue;
        }
        }
        i++;
    }
    return true;
}

static bool cv_eval_vm(struct cv_arena *arena, const struct plan *plan, struct plan_code code,
                       const struct cv_slot_map *declared, struct cv_body *out,
                       struct slice *error) {
    struct cv_vm_instr_list ins = {};
    if (!cv_decode(error, plan, code, &ins))
        return false;
    struct cv_vm_state st = {.allowlist_ok = true};
    uint32_t t = cv_mk_bool(arena, true);
    if (!cv_exec_range(arena, plan, &ins, declared, 0, ins.count, t, &st, error))
        return false;
    uint32_t return_val;
    if (!cv_u32_pop(&st, &return_val, error))
        return_val = cv_mk_leaf(arena, CV_UNIT);
    *out = (struct cv_body){.return_val = return_val, .writes = st.writes,
                            .effects = st.effects, .allowlist_ok = st.allowlist_ok,
                            .instructions = ins.count, .dag_nodes = arena->created};
    return true;
}

// ---- Comparison and reporting -------------------------------------------------------

static struct slice cv_node_debug(const struct cv_arena *arena, uint32_t id) {
    const struct cv_node *node = &arena->nodes[id];
    struct builder b = {};
    switch (node->kind) {
    case CV_NUMBER:
        put_format(&b, "Number({})", node->number);
        break;
    case CV_STR:
        put_format(&b, "Str({:?})", node->str);
        break;
    case CV_BOOL:
        put_format(&b, "Bool({})", node->boolean ? TEXT("true") : TEXT("false"));
        break;
    case CV_NONE: put(&b, TEXT("None")); break;
    case CV_UNIT: put(&b, TEXT("Unit")); break;
    case CV_SLOT: put_format(&b, "Slot({})", (uint64_t)node->a); break;
    case CV_PARAM: put_format(&b, "Param({})", (uint64_t)node->a); break;
    case CV_DERIVE: put_format(&b, "Derive({})", (uint64_t)node->a); break;
    case CV_RESOURCE: put_format(&b, "Resource({})", (uint64_t)node->a); break;
    case CV_SOME:
        put_format(&b, "Some(NodeId({}))", (uint64_t)node->children[0]);
        break;
    case CV_UNARY:
        put_format(&b, "Unary({}, NodeId({}))", (uint64_t)node->a,
                   (uint64_t)node->children[0]);
        break;
    case CV_BINARY:
        put_format(&b, "Binary({}, NodeId({}), NodeId({}))", (uint64_t)node->a,
                   (uint64_t)node->children[0], (uint64_t)node->children[1]);
        break;
    case CV_CONCAT:
        put_format(&b, "Concat(NodeId({}), NodeId({}))", (uint64_t)node->children[0],
                   (uint64_t)node->children[1]);
        break;
    case CV_TERNARY:
        put_format(&b, "Ternary(NodeId({}), NodeId({}), NodeId({}))", (uint64_t)node->children[0],
                   (uint64_t)node->children[1], (uint64_t)node->children[2]);
        break;
    case CV_STDLIB:
        put_format(&b, "StdlibCall({}, [", (uint64_t)node->a);
        for (uint32_t i = 0; i < node->count; i++)
            put_format(&b, "{}{}", i ? TEXT(", ") : TEXT(""), format("NodeId({})",
                                                                      (uint64_t)node->children[i]));
        put(&b, TEXT("])"));
        break;
    case CV_LIST:
        put(&b, TEXT("List(["));
        for (uint32_t i = 0; i < node->count; i++)
            put_format(&b, "{}{}", i ? TEXT(", ") : TEXT(""),
                       format("NodeId({})", (uint64_t)node->children[i]));
        put(&b, TEXT("])"));
        break;
    case CV_RECORD:
        put_format(&b, "Record({}, [", (uint64_t)node->a);
        for (uint32_t i = 0; i < node->count; i++)
            put_format(&b, "{}{}", i ? TEXT(", ") : TEXT(""),
                       format("NodeId({})", (uint64_t)node->children[i]));
        put(&b, TEXT("])"));
        break;
    case CV_FIELD:
        put_format(&b, "Field(NodeId({}), {})", (uint64_t)node->children[0], (uint64_t)node->a);
        break;
    }
    return built(&b);
}

static struct slice cv_writes_debug(const struct cv_arena *arena, const struct cv_slot_map *map) {
    struct builder b = {};
    put_byte(&b, '{');
    for (uint32_t i = 0; i < map->count; i++) {
        if (i)
            put(&b, TEXT(", "));
        put_format(&b, "{}: NodeId({})", (uint64_t)map->at[i].slot, (uint64_t)map->at[i].node);
        (void)arena;
    }
    put_byte(&b, '}');
    return built(&b);
}

static struct slice cv_effects_debug(const struct cv_arena *arena, const struct cv_effect_list *list) {
    struct builder b = {};
    put_byte(&b, '[');
    for (uint32_t i = 0; i < list->count; i++) {
        const struct cv_effect *effect = &list->at[i];
        if (i)
            put(&b, TEXT(", "));
        put_format(&b, "(NodeId({}), ", (uint64_t)effect->pc);
        if (effect->kind == CV_EFFECT_SEND) {
            put_format(&b, "Send({}, {:?}, [", (uint64_t)effect->mutation, effect->name);
        } else if (effect->kind == CV_EFFECT_COMMAND) {
            put_format(&b, "Command({:?}, [", effect->name);
        } else {
            put_format(&b, "Refresh({})", (uint64_t)effect->mutation);
        }
        if (effect->kind != CV_EFFECT_REFRESH) {
            for (uint32_t j = 0; j < effect->args.count; j++)
                put_format(&b, "{}{}", j ? TEXT(", ") : TEXT(""),
                           format("NodeId({})", (uint64_t)effect->args.at[j]));
            put_byte(&b, ']');
        }
        put_byte(&b, ')');
        (void)arena;
    }
    put_byte(&b, ']');
    return built(&b);
}

static bool cv_structurally_equal(const struct cv_arena *arena, const struct cv_body *a,
                                  const struct cv_body *b, const struct cv_slot_map *declared,
                                  struct slice *detail) {
    if (!b->allowlist_ok) {
        *detail = TEXT("VM body wrote slot outside declared action write allowlist");
        return false;
    }
    if (a->return_val != b->return_val) {
        *detail = format("return mismatch: {} vs {}", cv_node_debug(arena, a->return_val),
                         cv_node_debug(arena, b->return_val));
        return false;
    }
    if (!cv_slot_maps_equal(&a->writes, &b->writes)) {
        *detail = format("write mismatch: {} vs {}", cv_writes_debug(arena, &a->writes),
                         cv_writes_debug(arena, &b->writes));
        return false;
    }
    for (uint32_t i = 0; i < b->writes.count; i++)
        if (!cv_slot_get(declared, b->writes.at[i].slot)) {
            *detail = format("slot {} missing from declared write table",
                             (uint64_t)b->writes.at[i].slot);
            return false;
        }
    bool effects_equal = a->effects.count == b->effects.count;
    for (uint32_t i = 0; effects_equal && i < a->effects.count; i++) {
        const struct cv_effect *x = &a->effects.at[i], *y = &b->effects.at[i];
        if (x->pc != y->pc || x->kind != y->kind || x->mutation != y->mutation
            || !slice_equal(x->name, y->name) || x->args.count != y->args.count)
            effects_equal = false;
        for (uint32_t j = 0; effects_equal && j < x->args.count; j++)
            if (x->args.at[j] != y->args.at[j])
                effects_equal = false;
    }
    if (!effects_equal) {
        *detail = format("effect mismatch: {} vs {}", cv_effects_debug(arena, &a->effects),
                         cv_effects_debug(arena, &b->effects));
        return false;
    }
    return true;
}

enum cv_verdict_kind {
    CV_VERDICT_VALIDATED, CV_VERDICT_MISMATCH, CV_VERDICT_UNKNOWN, CV_VERDICT_SKIPPED
};

struct cv_verdict {
    enum cv_verdict_kind kind;
    struct slice body;
    struct slice detail;
};

static struct cv_verdict cv_compare(const struct cv_arena *arena, struct slice body,
                                    bool ast_ok, struct cv_body ast, struct slice ast_err,
                                    bool vm_ok, struct cv_body vm, struct slice vm_err,
                                    const struct cv_slot_map *declared) {
    if (ast_ok && vm_ok) {
        struct slice detail = {};
        if (cv_structurally_equal(arena, &ast, &vm, declared, &detail))
            return (struct cv_verdict){CV_VERDICT_VALIDATED, body, {}};
        return (struct cv_verdict){CV_VERDICT_MISMATCH, body, detail};
    }
    return (struct cv_verdict){CV_VERDICT_UNKNOWN, body, ast_ok ? vm_err : ast_err};
}

static struct cv_verdict cv_check_derive(const struct cv_plan_idx *px, const struct ast_binding *binding) {
    const struct plan *plan = px->plan;
    uint32_t did;
    if (!cv_lookup_derives(plan, binding->name, &did)) {
        return (struct cv_verdict){CV_VERDICT_SKIPPED, {}, {}};
    }
    struct cv_arena arena = {};
    struct cv_ctx ctx = {.px = px};
    uint32_t id = 0;
    struct slice ast_err = {};
    bool ast_ok = cv_eval_expr(&arena, &ctx, &binding->expr, &id, &ast_err);
    struct cv_body ast = {.return_val = id, .allowlist_ok = true, .dag_nodes = arena.created};
    struct cv_body vm = {};
    struct slice vm_err = {};
    struct cv_slot_map empty = {};
    bool vm_ok = ast_ok && cv_eval_vm(&arena, plan, plan->derives.at[did].body, &empty, &vm, &vm_err);
    if (!ast_ok)
        vm_ok = false;
    return cv_compare(&arena, format("derive {}", binding->name), ast_ok, ast, ast_err, vm_ok, vm,
                      vm_err, &empty);
}

static struct cv_verdict cv_check_action(const struct cv_plan_idx *px, const struct ast_action *action) {
    const struct plan *plan = px->plan;
    const struct actions_row *row = nullptr;
    for (uint32_t i = 0; i < plan->actions.count; i++)
        if (slice_equal(plan_str(plan, plan->actions.at[i].name), action->name)) {
            row = &plan->actions.at[i];
            break;
        }
    if (!row)
        return (struct cv_verdict){CV_VERDICT_SKIPPED, {}, {}};
    struct cv_slot_map declared = {};
    for (uint32_t i = 0; i < row->writes.len; i++)
        cv_slot_put(&declared, plan_write(plan, row->writes.start + i)->slot, 0);
    struct cv_arena arena = {};
    struct cv_ctx ctx = {.px = px};
    for (uint32_t i = 0; i < action->params.count; i++)
        cv_named_put(&ctx.params, action->params.at[i].name, i);
    for (uint32_t i = 0; i < row->params.len; i++)
        cv_u32_push(&ctx.param_types, plan_param(plan, row->params.start + i)->ty);
    uint32_t cond = cv_mk_bool(&arena, true);
    struct cv_effect_list effects = {};
    struct slice ast_err = {};
    bool ast_ok = cv_eval_stmts(&arena, &ctx, action->body, cond, &effects, &ast_err);
    uint32_t unit = cv_mk_leaf(&arena, CV_UNIT);
    struct cv_body ast = {.return_val = unit, .writes = ctx.slot_vals, .effects = effects,
                          .allowlist_ok = true, .dag_nodes = arena.created};
    struct cv_body vm = {};
    struct slice vm_err = {};
    bool vm_ok = ast_ok && cv_eval_vm(&arena, plan, row->body, &declared, &vm, &vm_err);
    if (!ast_ok)
        vm_ok = false;
    return cv_compare(&arena, format("action {}", action->name), ast_ok, ast, ast_err, vm_ok, vm,
                      vm_err, &declared);
}

struct verify_lowering_report verify_lowering_validate(const struct ast_file *file,
                                                       const struct expanded *expanded,
                                                       const struct plan *plan) {
    struct verify_lowering_report report = {};
    if (!file || !expanded || !plan)
        return report;
    struct cv_plan_idx px = {.file = file, .plan = plan, .platform = HOSTLESS_KEYBOARD};
    EACH (binding, expanded->root.derives) {
        struct cv_verdict verdict = cv_check_derive(&px, binding);
        if (verdict.kind == CV_VERDICT_VALIDATED) {
            report.validated++;
        } else if (verdict.kind == CV_VERDICT_MISMATCH) {
            PUSH(&report.mismatches, format("mismatch `{}`: {}", verdict.body, verdict.detail));
        } else if (verdict.kind == CV_VERDICT_UNKNOWN) {
            report.unknown++;
            PUSH(&report.unknowns, format("unknown `{}`: {}", verdict.body, verdict.detail));
        }
    }
    EACH (action, expanded->root.actions) {
        struct cv_verdict verdict = cv_check_action(&px, action);
        if (verdict.kind == CV_VERDICT_VALIDATED) {
            report.validated++;
        } else if (verdict.kind == CV_VERDICT_MISMATCH) {
            PUSH(&report.mismatches, format("mismatch `{}`: {}", verdict.body, verdict.detail));
        } else if (verdict.kind == CV_VERDICT_UNKNOWN) {
            report.unknown++;
            PUSH(&report.unknowns, format("unknown `{}`: {}", verdict.body, verdict.detail));
        }
    }
    return report;
}
