// contract/analyze/src/sends.rs
#include "analyze.h"

// `BTreeSet::is_disjoint`.
static bool sets_disjoint(struct slice_set a, struct slice_set b) {
    EACH (item, a)
        if (slice_set_has(b, *item))
            return false;
    return true;
}

// `Vec::contains` of a guard, by `PartialEq`.
static bool guard_has(struct tested_slice_set_pair_list guard, const struct tested_slice_set_pair *fact) {
    EACH (other, guard)
        if (tested_slice_set_pair_equal(other, fact))
            return true;
    return false;
}

// The text before the first `.` of a path, or the whole path.
static struct slice sends_head(struct slice path) {
    struct slice head, rest;
    return slice_split_once(path, TEXT("."), &head, &rest) ? head : path;
}

// sends.rs:38-43
// Two guards no one evaluation can satisfy both of.
bool sends_exclusive(struct tested_slice_set_pair_list a, struct tested_slice_set_pair_list b) {
    EACH (name, a)
        EACH (other, b)
            if (tested_equal(&name->first, &other->first) && sets_disjoint(name->second, other->second))
                return true;
    return false;
}

// sends.rs:47-53
static struct slice_option sends_path(const struct expr *e) {
    if (e->kind == EXPR_IDENT)
        return (struct slice_option){true, e->ident.name};
    if (e->kind != EXPR_MEMBER)
        return (struct slice_option){};
    struct slice_option inner = sends_path(e->member.base);
    if (!inner.some)
        return (struct slice_option){};
    return (struct slice_option){true, format("{}.{}", inner.value, e->member.field)};
}

// sends.rs:54-61
static struct slice_option sends_literal(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return (struct slice_option){true, format("{:?}", e->str.text)};
    case EXPR_NUMBER:
        return (struct slice_option){true, format("{}", e->number.value)};
    case EXPR_BOOL:
        return (struct slice_option){true, format("{}", e->bool_.value)};
    default:
        return (struct slice_option){};
    }
}

// sends.rs:63-82
// `name ∈ literals`, from `==` and `or`. The fact has no binder.
static bool sends_one_of(const struct expr *e, struct tested_slice_set_pair *out) {
    if (e->kind != EXPR_BINARY)
        return false;
    if (e->binary.op == BIN_OP_EQ) {
        struct slice_option p = sends_path(e->binary.left);
        struct slice_option l = sends_literal(e->binary.right);
        if (!p.some || !l.some) {
            p = sends_path(e->binary.right);
            l = sends_literal(e->binary.left);
        }
        if (!p.some || !l.some)
            return false;
        *out = (struct tested_slice_set_pair){.first = {.path = p.value}};
        slice_set_add(&out->second, l.value);
        return true;
    }
    if (e->binary.op == BIN_OP_OR) {
        struct tested_slice_set_pair a = {}, b = {};
        if (!sends_one_of(e->binary.left, &a) || !sends_one_of(e->binary.right, &b))
            return false;
        if (!slice_equal(a.first.path, b.first.path))
            return false;
        EACH (literal, b.second)
            slice_set_add(&a.second, *literal);
        *out = a;
        return true;
    }
    return false;
}

// sends.rs:46-92
// What `cond` being true says of the names it tests.
struct tested_slice_set_pair_list sends_facts(const struct expr *cond) {
    struct tested_slice_set_pair_list out = {};
    if (cond->kind == EXPR_BINARY && cond->binary.op == BIN_OP_AND) {
        EXTEND(&out, sends_facts(cond->binary.left));
        EXTEND(&out, sends_facts(cond->binary.right));
        return out;
    }
    struct tested_slice_set_pair fact;
    if (sends_one_of(cond, &fact))
        PUSH(&out, fact);
    return out;
}

// sends.rs:94-104
struct tested_slice_set_pair_list sends_scoped_facts(const struct expr *cond,
                                                     struct slice_syntax_span_pair_list binders) {
    struct tested_slice_set_pair_list guard = sends_facts(cond);
    EACH (fact, guard) {
        struct slice head = sends_head(fact->first.path);
        fact->first.binder = (struct syntax_span_option){};
        EACH_BACK (binder, binders)
            if (slice_equal(head, binder->first)) {
                fact->first.binder = (struct syntax_span_option){true, binder->second};
                break;
            }
    }
    return guard;
}

// Forgets the facts of one guard that `name` may change. A fact bound to a match binder stays.
static void forget_guard(struct slice name, struct tested_slice_set_pair_list *guard) {
    RETAIN(fact, guard, fact->first.binder.some || !slice_equal(sends_head(fact->first.path), name));
}

// sends.rs:115-121
// Assignments and sends target slots, even inside a same-named match binding.
void sends_forget(struct slice name, struct tested_slice_set_pair_list *guard,
                  struct tested_slice_set_pair_list_mut_list earlier) {
    forget_guard(name, guard);
    EACH (g, earlier)
        forget_guard(name, *g);
}

// sends.rs:124-128
// Forget facts whose unbound discriminator may change.
void sends_forget_where(struct tested_slice_set_pair_list *guard,
                        bool (*changes)(void *context, struct slice), void *context) {
    RETAIN(fact, guard, fact->first.binder.some || !changes(context, sends_head(fact->first.path)));
}

// sends.rs:130-136
void sends_changed(
    struct slice name, struct tested_slice_set_pair_list *guard,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map
        *sent) {
    struct tested_slice_set_pair_list_mut_list earlier = {};
    EACH (entry, *sent)
        EACH (sent_send, entry->value)
            PUSH(&earlier, &sent_send->second);
    sends_forget(name, guard, earlier);
}

// sends.rs:140-149
// Where a send or an assignment is made, for a refusal: in the action's
// own body, or in the call it is made through.
struct slice sends_made_in(struct slice action, struct slice_syntax_span_pair_option frame,
                           struct syntax_span at) {
    if (!frame.some)
        return format("in `{}` at line {}", action, at.line);
    return format("in `{}` (called at line {})", calls_shown(frame.value.first), frame.value.second.line);
}

// sends.rs:165-195
// Every name `stmts` assigns, on any path, through calls too.
void sends_assigned(struct stmt_list stmts, struct slice_set *into) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_ASSIGN:
            slice_set_add(into, stmt->assign.target);
            break;
        case STMT_CALL:
            sends_assigned(stmt->call.body, into);
            break;
        case STMT_IF:
            sends_assigned(stmt->if_.then, into);
            sends_assigned(stmt->if_.otherwise, into);
            break;
        case STMT_MATCH:
            sends_assigned(stmt->match.some.second, into);
            sends_assigned(stmt->match.none, into);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                sends_assigned(arm->body, into);
            break;
        case STMT_LET:
        case STMT_COMMAND:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// sends.rs:203-277
// A send: a refusal when an earlier send to the same target can run with it.
static void walk_send(
    struct sends_walk *self, const struct stmt *stmt, struct tested_slice_set_pair_list *guard,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map
        *sent) {
    struct slice target = stmt->send.target;
    struct syntax_span span = stmt->send.span;
    const struct mutation_decl *mutation = nullptr;
    EACH (m, self->c->mutations)
        if (slice_equal(m->name, target)) {
            mutation = m;
            break;
        }
    // @ref LLP 1092 D2, LLP 1161.000 D2 — a queue's sends
    // each wait their turn, a parallel one's run together:
    // none forgets another's reply.
    if (mutation && mutation->mode != AST_MUTATION_MODE_NEWEST)
        return;
    auto earlier =
        slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_entry(
            sent, target, nullptr);
    struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple *prior = nullptr;
    EACH (candidate, *earlier)
        if (!sends_exclusive(candidate->second, *guard)) {
            prior = candidate;
            break;
        }
    if (prior) {
        struct slice action = calls_shown(self->action);
        bool assigns = slice_set_has(self->assigns, target);
        // The fix names `queue` (LLP 1092 D6) unless the
        // action also assigns the slot: a reply it means to
        // drop, which a queue would land anyway (D4).
        struct slice fix = assigns ? TEXT("send once, or use a mutation per request")
                                   : format("send once, use a mutation per request, or declare `mutation {} "
                                            "… queue` to run both in order",
                                            target);
        struct slice reaches = format("`{}`", target);
        if (mutation && mutation->then.some)
            reaches = format("`then {}`", mutation->then.value.first);
        struct slice message;
        // Through a call, the refusal names the calls (LLP
        // 1089 D6): neither body shows both sends.
        // A send in an arm: say why both can run.
        if (prior->fourth || self->arms > 0) {
            bool same_frame = !prior->third.some && !self->frame.some;
            struct slice both = same_frame
                                    ? format("at lines {} and {}", prior->first.line, span.line)
                                    : format("{} and {}", sends_made_in(action, prior->third, prior->first),
                                             sends_made_in(action, self->frame, span));
            struct slice armed_fix =
                assigns
                    ? TEXT("send once, make the sends arms of one `if … else if`, or use a mutation per "
                           "request")
                    : format(
                          "send once, make the sends arms of one `if … else if`, use a mutation per request, "
                          "or declare `mutation {} … queue` to run both in order",
                          target);
            message = format(
                "`{}` sends `{}` twice on one path, {}: every `if` is read as one that can run, "
                "unless the two sends are arms of one `if`/`else` or `match`, or sit in `if`s testing "
                "one unchanged name against different literals. Only the last send's reply reaches {}: {}",
                action, target, both, reaches, armed_fix);
        } else if (!prior->third.some && !self->frame.some) {
            struct slice capital_fix =
                format("{}{}", slice_ascii_upper(slice_to(fix, 1)), slice_from(fix, 1));
            message = format("`{}` sends `{}` twice; only the last send's reply reaches {}. {}", action,
                             target, reaches, capital_fix);
        } else {
            message = format(
                "`{}` sends `{}` twice on one path: {} and {}. Only the last send's reply reaches {}: {}",
                action, target, sends_made_in(action, prior->third, prior->first),
                sends_made_in(action, self->frame, span), reaches, fix);
        }
        struct analyze_related related = {prior->first, format("`{}` is sent here first", target)};
        PUSH(&self->errors, ((struct analyze_error){TEXT("analyze-send-twice"), message, span,
                                                    LIST_OF(struct analyze_related_list, related)}));
    }
    PUSH(earlier, ((struct syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple){
                      span, tested_slice_set_pair_list_clone(*guard), self->frame, self->arms > 0}));
    sends_changed(target, guard, sent);
}

// sends.rs:200-353
// The block's statements on every path, from `guard` and what was sent
// before it; `guard` leaves holding what still holds after the block.
void sends_walk_block(
    struct sends_walk *self, struct stmt_list stmts, struct tested_slice_set_pair_list *guard,
    struct slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map
        *sent) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_SEND:
            walk_send(self, stmt, guard, sent);
            break;
        case STMT_CALL: {
            struct slice_syntax_span_pair_option outer = self->frame;
            self->frame = (struct slice_syntax_span_pair_option){true, {stmt->call.action, stmt->call.span}};
            sends_walk_block(self, stmt->call.body, guard, sent);
            self->frame = outer;
            break;
        }
        case STMT_ASSIGN:
            sends_changed(stmt->assign.target, guard, sent);
            break;
        case STMT_IF: {
            struct tested_slice_set_pair_list inner = tested_slice_set_pair_list_clone(*guard);
            EXTEND(&inner, sends_scoped_facts(&stmt->if_.cond, self->binders));
            auto other =
                slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_clone(
                    *sent);
            struct tested_slice_set_pair_list outer = tested_slice_set_pair_list_clone(*guard);
            self->arms++;
            sends_walk_block(self, stmt->if_.then, &inner, sent);
            sends_walk_block(self, stmt->if_.otherwise, &outer, &other);
            self->arms--;
            sends_merge(sent, other);
            // What an arm changed no longer holds after the branch.
            RETAIN(fact, guard, guard_has(inner, fact) && guard_has(outer, fact));
            break;
        }
        case STMT_MATCH: {
            auto other =
                slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_clone(
                    *sent);
            struct tested_slice_set_pair_list a = tested_slice_set_pair_list_clone(*guard);
            struct tested_slice_set_pair_list b = tested_slice_set_pair_list_clone(*guard);
            self->arms++;
            PUSH(&self->binders, ((struct slice_syntax_span_pair){stmt->match.some.first, stmt->match.span}));
            sends_walk_block(self, stmt->match.some.second, &a, sent);
            self->binders.count--;
            sends_walk_block(self, stmt->match.none, &b, &other);
            self->arms--;
            sends_merge(sent, other);
            RETAIN(fact, guard, guard_has(a, fact) && guard_has(b, fact));
            break;
        }
        case STMT_MATCH_ARMS: {
            auto base_sent =
                slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_clone(
                    *sent);
            struct tested_slice_set_pair_list common_guard = tested_slice_set_pair_list_clone(*guard);
            struct stmt_match_arm_list arms = stmt->match_arms.arms;
            self->arms++;
            for (uint32_t idx = 0; idx < arms.count; idx++) {
                const struct stmt_match_arm *arm = &arms.at[idx];
                struct tested_slice_set_pair_list arm_guard = tested_slice_set_pair_list_clone(*guard);
                auto arm_sent =
                    idx == 0
                        ? TAKE(sent)
                        : slice_syntax_span_tested_slice_set_pair_list_slice_syntax_span_pair_option_bool_tuple_list_map_clone(
                              base_sent);
                uint32_t bnd = self->binders.count;
                EACH (name, match_pattern_bindings(&arm->pattern))
                    if (!slice_is(*name, "_"))
                        PUSH(&self->binders, ((struct slice_syntax_span_pair){*name, arm->span}));
                sends_walk_block(self, arm->body, &arm_guard, &arm_sent);
                self->binders.count = bnd;
                if (idx == 0) {
                    *sent = arm_sent;
                    common_guard = arm_guard;
                } else {
                    sends_merge(sent, arm_sent);
                    RETAIN(fact, &common_guard, guard_has(arm_guard, fact));
                }
            }
            self->arms--;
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
