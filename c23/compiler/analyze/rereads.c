// contract/analyze/src/rereads.rs
#include "analyze.h"

// The closure `|n| self.slots.contains(n) && !bound.contains(&n)` of the calls.
struct rereads_unbound_slot {
    const struct rereads_walk *self;
    const struct slice_list *bound;
};

static bool rereads_is_unbound_slot(void *context, struct slice name) {
    const struct rereads_unbound_slot *c = context;
    return slice_set_has(c->self->slots, name) && !slice_list_has(*c->bound, name);
}

// The closure `changed` of an assignment: a name the write changes, or a derive of it.
struct rereads_changed {
    struct slice target;
    const struct rereads_walk *self;
};

static bool rereads_changes(void *context, struct slice name) {
    const struct rereads_changed *c = context;
    return slice_equal(name, c->target) || slice_ast_binding_ref_map_has(c->self->derives, name);
}

// `conflict` of an assignment: whether an earlier write to the target may conflict with it.
static bool rereads_disjoint(struct slice_set a, struct slice_set b) {
    EACH (name, b)
        if (slice_set_has(a, *name))
            return false;
    return true;
}

static bool rereads_conflicts(const struct rereads_write *w, struct stmt_list block, struct slice_set names,
                              struct tested_slice_set_pair_list guard) {
    bool disjoint = w->block.at == block.at && w->block.count == block.count && w->fields.some
                    && rereads_disjoint(w->fields.value, names);
    return !disjoint && !sends_exclusive(w->guard, guard);
}

// `Vec::push` on the path of a `Cow`: the path is copied before its first change.
static void rereads_path_push(struct slice_list *path, bool *owned, struct slice name) {
    if (!*owned) {
        *path = slice_list_clone(*path);
        *owned = true;
    }
    PUSH(path, name);
}

// `Guard::contains` for one fact.
static bool rereads_guard_has(struct tested_slice_set_pair_list guard,
                              const struct tested_slice_set_pair *fact) {
    EACH (other, guard)
        if (tested_slice_set_pair_equal(other, fact))
            return true;
    return false;
}

// Whether any write is to one of the slots.
static bool rereads_any_write(struct slice_set slots, struct slice_rereads_write_list_map written) {
    EACH (slot, slots) {
        const struct rereads_write_list *ws = slice_rereads_write_list_map_get(written, *slot);
        if (ws && ws->count)
            return true;
    }
    return false;
}

// Whether every write to one of the slots is exclusive with `a` exactly when it is with `b`.
static bool rereads_same_exclusion(struct slice_set slots, struct slice_rereads_write_list_map written,
                                   struct tested_slice_set_pair_list a, struct tested_slice_set_pair_list b) {
    EACH (slot, slots) {
        const struct rereads_write_list *ws = slice_rereads_write_list_map_get(written, *slot);
        if (!ws)
            continue;
        EACH (w, *ws)
            if (sends_exclusive(w->guard, a) != sends_exclusive(w->guard, b))
                return false;
    }
    return true;
}

// The operands of an expression that binds no name itself. Each operand is read with the names bound over it.
static void rereads_walk_operands(struct rereads_walk *self, const struct expr *e,
                                  struct tested_slice_set_pair_list guard,
                                  struct slice_rereads_write_list_map written, struct slice_list *bound,
                                  struct syntax_span_option site, struct slice_list path) {
    EACH (operand, expr_scoped_operands(e)) {
        uint32_t depth = bound->count, bind_depth = self->binders.count;
        struct binds binds = operand->second;
        uint32_t names = binds.names.count + binds.index.some;
        for (uint32_t i = 0; i < names; i++) {
            struct slice name = i < binds.names.count ? binds.names.at[i] : binds.index.value;
            PUSH(bound, name);
            PUSH(&self->binders, ((struct slice_syntax_span_pair){name, expr_span(e)}));
        }
        rereads_walk_reads(self, operand->first, guard, written, bound, site, path, (struct slice_option){});
        bound->count = depth;
        self->binders.count = bind_depth;
    }
}

// rereads.rs:54-62
void rereads_walk_block(struct rereads_walk *self, struct stmt_list stmts,
                        struct tested_slice_set_pair_list *guard,
                        struct slice_rereads_write_list_map *written, struct slice_list *bound) {
    rereads_walk_sequence(self, stmts, stmts, guard, written, bound);
}

// rereads.rs:64-269
void rereads_walk_sequence(struct rereads_walk *self, struct stmt_list block, struct stmt_list stmts,
                           struct tested_slice_set_pair_list *guard,
                           struct slice_rereads_write_list_map *written, struct slice_list *bound) {
    size_t depth = bound->count;
    size_t bind_depth = self->binders.count;
    PUSH(&self->blocks, block);
    EACH (stmt, stmts) {
        self->statement = stmt_span(stmt);
        self->updating = (struct slice_option){};
        self->derived.count = 0;
        switch (stmt->kind) {
        case STMT_LET: {
            rereads_walk_reads(self, &stmt->let.expr, *guard, *written, bound, (struct syntax_span_option){},
                               (struct slice_list){}, (struct slice_option){});
            PUSH(bound, stmt->let.name);
            PUSH(&self->binders, ((struct slice_syntax_span_pair){stmt->let.name, stmt->let.span}));
            break;
        }
        case STMT_ASSIGN: {
            struct slice target = stmt->assign.target;
            const struct expr *expr = &stmt->assign.expr;
            struct rereads_unbound_slot unbound = {self, bound};
            struct slice_set_option fields = {};
            struct expr_ref_expr_list_pair_option update =
                calls_self_update(target, expr, rereads_is_unbound_slot, &unbound);
            if (update.some) {
                const struct expr *base = update.value.first;
                struct expr_list args = update.value.second;
                self->updating = (struct slice_option){true, target};
                struct slice_set names = {};
                EACH (arg, args) {
                    if (arg->kind != EXPR_NAMED_ARG)
                        UNREACHABLE("entered unreachable code");
                    slice_set_add(&names, arg->named_arg.name);
                }
                const struct rereads_write *found = nullptr;
                const struct rereads_write_list *ws = slice_rereads_write_list_map_get(*written, target);
                if (ws) {
                    EACH_BACK (w, *ws) {
                        if (rereads_conflicts(w, block, names, *guard)) {
                            found = w;
                            break;
                        }
                    }
                }
                if (found)
                    rereads_walk_report(self, target, expr_span(base), found, (struct slice_list){});
                EACH (arg, args)
                    rereads_walk_reads(self, arg, *guard, *written, bound, (struct syntax_span_option){},
                                       (struct slice_list){}, (struct slice_option){});
                fields = (struct slice_set_option){true, names};
            } else {
                rereads_walk_reads(self, expr, *guard, *written, bound, (struct syntax_span_option){},
                                   (struct slice_list){}, (struct slice_option){});
            }
            // A bound dialog clears its item, then runs the authored close action,
            // which reads the item from before and can assign the next one.
            if (self->calls.count == 0 && slice_contains(self->action, BOUND_DIALOG_CLOSE))
                continue;
            // Assigning the snapshot value to itself cannot change any read.
            if (expr->kind == EXPR_IDENT && slice_equal(expr->ident.name, target)
                && !slice_list_has(*bound, expr->ident.name))
                continue;
            // Changed discriminators cannot prove exclusion under both rules.
            struct rereads_changed changed = {target, self};
            sends_forget_where(guard, rereads_changes, &changed);
            EACH (entry, *written)
                EACH (w, entry->value)
                    sends_forget_where(&w->guard, rereads_changes, &changed);
            struct rereads_write_list *writes = slice_rereads_write_list_map_entry(written, target, nullptr);
            PUSH(writes, {stmt->assign.span, tested_slice_set_pair_list_clone(*guard),
                          slice_syntax_span_pair_list_clone(self->calls), fields, block});
            break;
        }
        case STMT_COMMAND:
        case STMT_SEND: {
            struct expr_list args = stmt->kind == STMT_SEND ? stmt->send.args : stmt->command.args;
            EACH (arg, args)
                rereads_walk_reads(self, arg, *guard, *written, bound, (struct syntax_span_option){},
                                   (struct slice_list){}, (struct slice_option){});
            const struct expr *key = stmt_send_key(stmt);
            if (key)
                rereads_walk_reads(self, key, *guard, *written, bound, (struct syntax_span_option){},
                                   (struct slice_list){}, (struct slice_option){});
            break;
        }
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        case STMT_CALL: {
            PUSH(&self->calls, {stmt->call.action, stmt->call.span});
            rereads_walk_sequence(self, block, stmt->call.body, guard, written, bound);
            POP(&self->calls);
            break;
        }
        case STMT_IF: {
            // A condition is a read even when a write's guard decides its snapshot result (a chain of phases).
            rereads_walk_reads(self, &stmt->if_.cond, *guard, *written, bound, (struct syntax_span_option){},
                               (struct slice_list){}, (struct slice_option){});
            struct tested_slice_set_pair_list inner = tested_slice_set_pair_list_clone(*guard);
            EXTEND(&inner, sends_scoped_facts(&stmt->if_.cond, self->binders));
            struct slice_rereads_write_list_map other = slice_rereads_write_list_map_clone(*written);
            struct tested_slice_set_pair_list outer = tested_slice_set_pair_list_clone(*guard);
            struct rereads_unbound_slot unbound = {self, bound};
            bool choice = calls_field_choice(stmt, rereads_is_unbound_slot, &unbound).some;
            rereads_walk_sequence(self, choice ? block : stmt->if_.then, stmt->if_.then, &inner, written,
                                  bound);
            rereads_walk_sequence(self, choice ? block : stmt->if_.otherwise, stmt->if_.otherwise, &outer,
                                  &other, bound);
            rereads_merge(written, other);
            RETAIN(fact, guard, rereads_guard_has(inner, fact) && rereads_guard_has(outer, fact));
            break;
        }
        case STMT_MATCH: {
            rereads_walk_reads(self, &stmt->match.subject, *guard, *written, bound,
                               (struct syntax_span_option){}, (struct slice_list){}, (struct slice_option){});
            struct slice_rereads_write_list_map other = slice_rereads_write_list_map_clone(*written);
            struct tested_slice_set_pair_list a = tested_slice_set_pair_list_clone(*guard);
            struct tested_slice_set_pair_list b = tested_slice_set_pair_list_clone(*guard);
            PUSH(&self->binders, ((struct slice_syntax_span_pair){stmt->match.some.first, stmt->match.span}));
            PUSH(bound, stmt->match.some.first);
            rereads_walk_block(self, stmt->match.some.second, &a, written, bound);
            POP(bound);
            POP(&self->binders);
            rereads_walk_block(self, stmt->match.none, &b, &other, bound);
            rereads_merge(written, other);
            RETAIN(fact, guard, rereads_guard_has(a, fact) && rereads_guard_has(b, fact));
            break;
        }
        case STMT_MATCH_ARMS: {
            rereads_walk_reads(self, &stmt->match_arms.subject, *guard, *written, bound,
                               (struct syntax_span_option){}, (struct slice_list){}, (struct slice_option){});
            struct outcome_subject *outcome = stmt->match_arms.outcome;
            if (outcome && outcome->gate)
                rereads_walk_reads(self, outcome->gate, *guard, *written, bound,
                                   (struct syntax_span_option){}, (struct slice_list){},
                                   (struct slice_option){});
            struct slice_rereads_write_list_map base_written = slice_rereads_write_list_map_clone(*written);
            struct tested_slice_set_pair_list common_guard = tested_slice_set_pair_list_clone(*guard);
            for (uint32_t idx = 0; idx < stmt->match_arms.arms.count; idx++) {
                const struct stmt_match_arm *arm = &stmt->match_arms.arms.at[idx];
                struct tested_slice_set_pair_list arm_guard = tested_slice_set_pair_list_clone(*guard);
                struct slice_rereads_write_list_map arm_written =
                    idx == 0 ? TAKE(written) : slice_rereads_write_list_map_clone(base_written);
                size_t bd = bound->count;
                size_t bnd = self->binders.count;
                EACH (name, match_pattern_bindings(&arm->pattern)) {
                    if (slice_is(*name, "_"))
                        continue;
                    PUSH(&self->binders, ((struct slice_syntax_span_pair){*name, arm->span}));
                    PUSH(bound, *name);
                }
                rereads_walk_block(self, arm->body, &arm_guard, &arm_written, bound);
                bound->count = (uint32_t)bd;
                self->binders.count = (uint32_t)bnd;
                if (idx == 0) {
                    *written = arm_written;
                    common_guard = arm_guard;
                } else {
                    rereads_merge(written, arm_written);
                    RETAIN(fact, &common_guard, rereads_guard_has(arm_guard, fact));
                }
            }
            *guard = common_guard;
            break;
        }
        }
    }
    POP(&self->blocks);
    bound->count = (uint32_t)depth;
    self->binders.count = (uint32_t)bind_depth;
}

// rereads.rs:272-377
void rereads_walk_reads(struct rereads_walk *self, const struct expr *e,
                        struct tested_slice_set_pair_list guard, struct slice_rereads_write_list_map written,
                        struct slice_list *bound, struct syntax_span_option site, struct slice_list path,
                        struct slice_option field) {
    if (written.count == 0)
        return;
    bool path_owned = false;
    const struct slice *origin = syntax_span_slice_map_get(self->origins, expr_span(e));
    if (origin && !slice_list_has(path, *origin)) {
        rereads_path_push(&path, &path_owned, *origin);
        if (!site.some) {
            const struct syntax_span *use = syntax_span_syntax_span_pair_syntax_span_map_get(
                self->uses, (struct syntax_span_syntax_span_pair){self->statement, expr_span(e)});
            if (use)
                site = (struct syntax_span_option){true, *use};
        }
        if (!site.some)
            site = (struct syntax_span_option){true, self->statement};
    }
    if (e->kind == EXPR_IDENT && !slice_list_has(*bound, e->ident.name)) {
        const struct slice name = e->ident.name;
        const struct ast_binding *const *found_derive = slice_ast_binding_ref_map_get(self->derives, name);
        if (found_derive) {
            const struct ast_binding *d = *found_derive;
            struct syntax_span_option at =
                site.some ? site : (struct syntax_span_option){true, e->ident.span};
            const struct slice_set *slots = slice_slice_set_map_get(self->dependencies, name);
            // Nested guards can only exclude more writes. Reuse a read when all writes to its dependencies
            // are equally possible.
            if (!rereads_any_write(*slots, written))
                return;
            EACH (earlier, self->derived) {
                if (slice_equal(earlier->first, d->name) && slice_option_equal(earlier->second, field)
                    && syntax_span_option_equal(earlier->third, at)
                    && (tested_slice_set_pair_list_equal(earlier->fourth, guard)
                        || rereads_same_exclusion(*slots, written, earlier->fourth, guard)))
                    return;
            }
            PUSH(&self->derived, {d->name, field, at, tested_slice_set_pair_list_clone(guard)});
            rereads_path_push(&path, &path_owned, d->name);
            struct slice_syntax_span_pair_list binders = TAKE(&self->binders);
            struct slice_list fresh = {};
            rereads_walk_reads(self, &d->expr, guard, written, &fresh, at, path, field);
            self->binders = binders;
        } else if (slice_set_has(self->slots, name)) {
            const struct rereads_write *found = nullptr;
            const struct rereads_write_list *ws = slice_rereads_write_list_map_get(written, name);
            if (ws) {
                EACH_BACK (w, *ws) {
                    bool exclusive_path = sends_exclusive(w->guard, guard);
                    bool other_field =
                        field.some && w->fields.some && !slice_set_has(w->fields.value, field.value);
                    if (!exclusive_path && !other_field) {
                        found = w;
                        break;
                    }
                }
            }
            if (found)
                rereads_walk_report(self, name, site.some ? site.value : e->ident.span, found, path);
        }
    } else if (e->kind == EXPR_MEMBER) {
        rereads_walk_reads(self, e->member.base, guard, written, bound, site, path,
                           (struct slice_option){true, e->member.field});
    } else if (e->kind == EXPR_CALL && slice_equal(e->call.name, TEXT("pending"))) {
        // The status is settled, but its key can read a slot written by this action.
        if (e->call.args.count > 1)
            rereads_walk_reads(self, &e->call.args.at[1], guard, written, bound, site, path,
                               (struct slice_option){});
    } else if (e->kind == EXPR_BINARY && e->binary.op == BIN_OP_AND) {
        rereads_walk_reads(self, e->binary.left, guard, written, bound, site, path, (struct slice_option){});
        struct tested_slice_set_pair_list held = tested_slice_set_pair_list_clone(guard);
        EXTEND(&held, sends_scoped_facts(e->binary.left, self->binders));
        rereads_walk_reads(self, e->binary.right, held, written, bound, site, path, (struct slice_option){});
    } else if (e->kind == EXPR_TERNARY) {
        rereads_walk_reads(self, e->ternary.condition, guard, written, bound, site, path,
                           (struct slice_option){});
        struct tested_slice_set_pair_list held = tested_slice_set_pair_list_clone(guard);
        EXTEND(&held, sends_scoped_facts(e->ternary.condition, self->binders));
        rereads_walk_reads(self, e->ternary.yes, held, written, bound, site, path, field);
        rereads_walk_reads(self, e->ternary.no, guard, written, bound, site, path, field);
    } else {
        rereads_walk_operands(self, e, guard, written, bound, site, path);
    }
}
