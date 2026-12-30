// contract/analyze/src/sends.rs
#include "analyze.h"

static bool both_newest_wins(const struct both *self, struct slice name);

// Whether `guard` holds `pair`: Rust's `Vec::contains`.
static bool guard_has(struct tested_slice_set_pair_list guard, const struct tested_slice_set_pair *pair) {
    EACH (g, guard)
        if (tested_slice_set_pair_equal(g, pair))
            return true;
    return false;
}

// sends.rs:359-372
void sends_merge(
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map
        *into,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map
        from) {
    EACH (entry, from) {
        struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list *have =
            slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_entry(
                into, entry->key, nullptr);
        EACH (sent, entry->value) {
            struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple *same =
                nullptr;
            EACH (h, *have)
                if (syntax_span_equal(h->first, sent->first)
                    && tested_slice_set_pair_list_equal(h->second, sent->second)
                    && slice_syntax_span_pair_option_equal(h->third, sent->third)) {
                    same = h;
                    break;
                }
            if (same)
                same->fourth |= sent->fourth;
            else
                PUSH(have, *sent);
        }
    }
}

// sends.rs:375-398
struct analyze_error_list sends_check(const struct ast_component *c) {
    struct analyze_error_list errors = {};
    EACH (a, c->actions) {
        struct slice_set assigns = {};
        sends_assigned(a->body, &assigns);
        struct sends_walk walk = {.c = c, .action = a->name, .assigns = assigns};
        struct tested_slice_set_pair_list guard = {};
        struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map
            sent = {};
        sends_walk_block(&walk, a->body, &guard, &sent);
        // A callee expanded at a call repeats its own refusal there.
        EACH (e, walk.errors) {
            bool seen = false;
            EACH (x, errors)
                seen |= syntax_span_equal(x->span, e->span);
            if (!seen)
                PUSH(&errors, *e);
        }
    }
    return errors;
}

// sends.rs:415-523
void both_block(
    struct both *self, struct stmt_list stmts, struct tested_slice_set_pair_list *guard,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map *sent,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
        *assigned) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_SEND: {
            if (both_newest_wins(self, stmt->send.target)) {
                both_meet(self, stmt->send.target, stmt->send.span, *guard, *assigned, TEXT("sends"),
                          TEXT("assigns"));
                struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list *made =
                    slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_entry(
                        sent, stmt->send.target, nullptr);
                PUSH(made,
                     (struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple){
                         stmt->send.span, tested_slice_set_pair_list_clone(*guard), self->frame});
            }
            sends_moved(stmt->send.target, guard, sent);
            sends_moved(stmt->send.target, guard, assigned);
            break;
        }
        case STMT_ASSIGN: {
            if (both_newest_wins(self, stmt->assign.target)) {
                both_meet(self, stmt->assign.target, stmt->assign.span, *guard, *sent, TEXT("assigns"),
                          TEXT("sends"));
                struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list *made =
                    slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_entry(
                        assigned, stmt->assign.target, nullptr);
                PUSH(made,
                     (struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple){
                         stmt->assign.span, tested_slice_set_pair_list_clone(*guard), self->frame});
            }
            sends_moved(stmt->assign.target, guard, sent);
            sends_moved(stmt->assign.target, guard, assigned);
            break;
        }
        case STMT_CALL: {
            struct slice_syntax_span_pair_option outer =
                REPLACE(&self->frame,
                        (struct slice_syntax_span_pair_option){true, {stmt->call.action, stmt->call.span}});
            both_block(self, stmt->call.body, guard, sent, assigned);
            self->frame = outer;
            break;
        }
        case STMT_IF: {
            struct tested_slice_set_pair_list inner = tested_slice_set_pair_list_clone(*guard);
            EXTEND(&inner, sends_scoped_facts(&stmt->if_.cond, self->binders));
            struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
                other_sent =
                    slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(
                        *sent);
            struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
                other_assigned =
                    slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(
                        *assigned);
            struct tested_slice_set_pair_list outer = tested_slice_set_pair_list_clone(*guard);
            both_block(self, stmt->if_.then, &inner, sent, assigned);
            both_block(self, stmt->if_.otherwise, &outer, &other_sent, &other_assigned);
            sends_union(sent, other_sent);
            sends_union(assigned, other_assigned);
            RETAIN(f, guard, guard_has(inner, f) && guard_has(outer, f));
            break;
        }
        case STMT_MATCH: {
            struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
                other_sent =
                    slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(
                        *sent);
            struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
                other_assigned =
                    slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(
                        *assigned);
            struct tested_slice_set_pair_list a = tested_slice_set_pair_list_clone(*guard);
            struct tested_slice_set_pair_list b = tested_slice_set_pair_list_clone(*guard);
            PUSH(&self->binders, (struct slice_syntax_span_pair){stmt->match.some.first, stmt->match.span});
            both_block(self, stmt->match.some.second, &a, sent, assigned);
            self->binders.count--;
            both_block(self, stmt->match.none, &b, &other_sent, &other_assigned);
            sends_union(sent, other_sent);
            sends_union(assigned, other_assigned);
            RETAIN(f, guard, guard_has(a, f) && guard_has(b, f));
            break;
        }
        case STMT_MATCH_ARMS: {
            struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
                base_sent =
                    slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(
                        *sent);
            struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
                base_assigned =
                    slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(
                        *assigned);
            struct tested_slice_set_pair_list common_guard = tested_slice_set_pair_list_clone(*guard);
            for (uint32_t i = 0; i < stmt->match_arms.arms.count; i++) {
                const struct stmt_match_arm *arm = &stmt->match_arms.arms.at[i];
                struct tested_slice_set_pair_list arm_guard = tested_slice_set_pair_list_clone(*guard);
                typeof_unqual(*sent) arm_sent = {}, arm_assigned = {};
                if (i == 0) {
                    arm_sent = TAKE(sent);
                    arm_assigned = TAKE(assigned);
                } else {
                    arm_sent =
                        slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(
                            base_sent);
                    arm_assigned =
                        slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_clone(
                            base_assigned);
                }
                uint32_t bnd = self->binders.count;
                EACH (b, match_pattern_bindings(&arm->pattern))
                    if (!slice_is(*b, "_"))
                        PUSH(&self->binders, (struct slice_syntax_span_pair){*b, arm->span});
                both_block(self, arm->body, &arm_guard, &arm_sent, &arm_assigned);
                self->binders.count = bnd;
                if (i == 0) {
                    *sent = arm_sent;
                    *assigned = arm_assigned;
                    common_guard = arm_guard;
                } else {
                    sends_union(sent, arm_sent);
                    sends_union(assigned, arm_assigned);
                    RETAIN(f, &common_guard, guard_has(arm_guard, f));
                }
            }
            *guard = common_guard;
            break;
        }
        case STMT_LET:
        case STMT_COMMAND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// sends.rs:526-528
// A newest-wins mutation: an assignment forgets its request in flight.
static bool both_newest_wins(const struct both *self, struct slice name) {
    EACH (m, self->c->mutations)
        if (slice_equal(m->name, name) && m->mode == AST_MUTATION_MODE_NEWEST)
            return true;
    return false;
}

// sends.rs:532-566
void both_meet(
    struct both *self, struct slice target, struct syntax_span at, struct tested_slice_set_pair_list guard,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map earlier,
    struct slice this, struct slice that) {
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list *list =
        slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_get(
            earlier, target);
    if (!list)
        return;
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple *found = nullptr;
    EACH (e, *list)
        if (!sends_exclusive(e->second, guard)) {
            found = e;
            break;
        }
    if (!found)
        return;
    if (!slice_set_add(&self->said, target))
        return;
    struct slice action = calls_shown(self->action);
    struct slice first_where = sends_made_in(action, found->third, found->first);
    struct slice this_where = sends_made_in(action, self->frame, at);
    struct analyze_error error = {
        .id = TEXT("analyze-send-assigned"),
        .message =
            format("`{}` both sends `{}` and assigns it on one path: it {} {} and {} {}. A send is asked "
                   "when the action runs; once the writes land, a request still in flight for a mutation "
                   "the action assigned is forgotten and its reply dropped, and `{}` keeps the assigned "
                   "value, whichever line comes first. To clear an old result before a retry, keep the send "
                   "and hide the result while `pending({})`; to sign out, forget the sign-in mutation here "
                   "and send the logout through a mutation of its own; to dismiss an answer, assign alone",
                   action, target, that, first_where, this, this_where, target, target),
        .span = at,
        .related =
            LIST_OF(struct analyze_related_list,
                    (struct analyze_related){
                        found->first, format("`{}` is {} here", target,
                                             slice_is(that, "sends") ? TEXT("sent") : TEXT("assigned"))}),
    };
    PUSH(&self->out, error);
}

// sends.rs:569-571
void sends_moved(
    struct slice name, struct tested_slice_set_pair_list *guard,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map *made) {
    struct tested_slice_set_pair_list_mut_list guards = {};
    EACH (e, *made)
        EACH (m, e->value)
            PUSH(&guards, &m->second);
    sends_forget(name, guard, guards);
}

// sends.rs:574-584
void sends_union(
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map *into,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map from) {
    EACH (entry, from) {
        struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list *have =
            slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map_entry(
                into, entry->key, nullptr);
        EACH (m, entry->value) {
            struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple *same =
                nullptr;
            EACH (h, *have)
                if (syntax_span_equal(h->first, m->first)
                    && slice_syntax_span_pair_option_equal(h->third, m->third)) {
                    same = h;
                    break;
                }
            if (same)
                RETAIN(f, &same->second, guard_has(m->second, f));
            else
                PUSH(have, *m);
        }
    }
}

// sends.rs:590-614
struct analyze_error_list sends_send_assigned(const struct ast_component *c) {
    struct analyze_error_list out = {};
    EACH (a, c->actions) {
        struct both walk = {.c = c, .action = a->name};
        struct tested_slice_set_pair_list guard = {};
        struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
            sent = {};
        struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_triple_list_map
            assigned = {};
        both_block(&walk, a->body, &guard, &sent, &assigned);
        EACH (e, walk.out) {
            bool seen = false;
            EACH (x, out)
                seen |= syntax_span_equal(x->span, e->span);
            if (!seen)
                PUSH(&out, *e);
        }
    }
    return out;
}
