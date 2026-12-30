// contract/analyze/src/rereads.rs
#include "analyze.h"

static bool rereads_later_read(struct stmt_list stmts, struct slice_set *written,
                               struct slice_ast_binding_ref_map derives);
static void rereads_check_component_rereads(
    const struct ast_file *file, const struct ast_component *c,
    struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair arg2);

// The calls of a write or read as their names, joined with arrows.
static struct slice rereads_chain(struct slice_syntax_span_pair_list calls) {
    struct slice_list names = {};
    EACH (c, calls)
        PUSH(&names, format("`{}`", calls_shown(c->first)));
    return slice_join(names, TEXT(" → "));
}

static struct slice_option rereads_last_name(struct slice_syntax_span_pair_list calls) {
    return calls.count ? (struct slice_option){true, calls.at[calls.count - 1].first}
                       : (struct slice_option){};
}

// Adds the calls that no related location names yet, in the order `wrote` then `reads` lists them.
static void rereads_note_called(struct analyze_related_list *related,
                                struct slice_syntax_span_pair_list calls) {
    EACH (c, calls) {
        bool seen = false;
        EACH (r, *related)
            if (syntax_span_equal(r->span, c->second))
                seen = true;
        if (!seen)
            PUSH(related, {c->second, format("called action `{}`", calls_shown(c->first))});
    }
}

// The calls of a write or read that the author wrote. A last call that names a dialog's generated
// set action is not the author's, so it is left out.
static struct slice_syntax_span_pair_list rereads_authored(struct slice_syntax_span_pair_list calls) {
    if (calls.count && slice_contains(calls.at[calls.count - 1].first, BOUND_DIALOG_SET))
        calls.count--;
    return calls;
}

// rereads.rs:379-527
void rereads_walk_report(struct rereads_walk *self, struct slice slot, struct syntax_span at,
                         const struct rereads_write *w, struct slice_list path) {
    struct syntax_span_list calls = {};
    EACH (c, w->calls)
        PUSH(&calls, c->second);
    EACH (c, self->calls)
        PUSH(&calls, c->second);
    struct syntax_span_list_set *seen = syntax_span_syntax_span_pair_syntax_span_list_set_map_entry(
        self->paths, (struct syntax_span_syntax_span_pair){at, w->span}, nullptr);
    if (!syntax_span_list_set_add(seen, calls) || seen->count > 1)
        return;

    struct slice name;
    if (slice_strip_prefix(slot, DIAL_SLOT, &name)) {
        struct slice read = dials_dial_read(name);
        struct syntax_span set = w->calls.count ? w->calls.at[w->calls.count - 1].second : w->span;
        struct slice holder = calls_shown(self->action);
        struct analyze_error error = {
            .id = TEXT("analyze-read-after-assign"),
            .span = at,
            // The action that stores the value has the span of the dial's line.
            .related = LIST_OF(struct analyze_related_list, {w->span, format("`{}` is declared here", name)},
                               {set, format("`{}` is set here", name)}),
            .message = format(
                "`{}` is read here after `setDial` sets it at line {}. Every read sees the value from "
                "before the action. For the new value, read what you gave `setDial`. For the old value, "
                "write `let was = {}` at the start of `{}` and read `was` here.",
                read, set.line, read, holder),
        };
        PUSH(self->out, error);
        return;
    }

    bool combining = self->updating.some && slice_equal(self->updating.value, slot);
    slot = calls_shown(slot);
    struct slice_syntax_span_pair_list wrote = rereads_authored(w->calls);
    struct slice_syntax_span_pair_list reads = rereads_authored(self->calls);
    if (wrote.count < w->calls.count
        && slice_option_equal(rereads_last_name(w->calls), rereads_last_name(self->calls))) {
        struct analyze_error error = {
            .id = TEXT("analyze-read-after-assign"),
            .span = at,
            .related = LIST_OF(struct analyze_related_list, {w->span, format("`{}` is assigned here", slot)}),
            .message =
                format("`{}` opens a dialog, so an action can assign it once, and line {} assigns it first. "
                       "Choose the item with `let next = …` and write `{} = next` once.",
                       slot, w->span.line, slot),
        };
        PUSH(self->out, error);
        return;
    }

    struct slice_list via_items = {};
    EACH (r, reads)
        PUSH(&via_items, format("action `{}`", calls_shown(r->first)));
    EACH (p, path)
        PUSH(&via_items, format("derive `{}`", *p));
    struct slice via = via_items.count ? format(" through {}", slice_join(via_items, TEXT(" → "))) : TEXT("");

    struct analyze_related_list related = {};
    PUSH(&related, {w->span, format("`{}` is assigned here", slot)});
    rereads_note_called(&related, wrote);
    rereads_note_called(&related, reads);

    // The innermost action that reaches both the write and the read holds the binding.
    uint32_t common = 0;
    while (common < wrote.count && common < reads.count
           && slice_syntax_span_pair_equal(&wrote.at[common], &reads.at[common]))
        common++;
    struct slice_syntax_span_pair_list writer = SUBLIST(wrote, common, wrote.count);
    struct slice reader = rereads_chain(SUBLIST(reads, common, reads.count));
    struct slice holder = calls_shown(common ? reads.at[common - 1].first : self->action);
    struct slice assigner = calls_shown(wrote.count ? wrote.at[wrote.count - 1].first : self->action);

    // A child derive is shown under its component, which its own actions leave out.
    struct slice_option derive = {};
    if (path.count) {
        struct slice before, after;
        derive.some = true;
        derive.value = slice_rsplit_once(path.at[0], TEXT("."), &before, &after) ? after : path.at[0];
    }

    struct slice value = w->fields.some ? format("{} with {{ … }}", slot) : TEXT("…");
    // A `let` beside a write in a branch is out of scope after the branch.
    bool branched = true;
    EACH (b, self->blocks)
        if (b->at == w->block.at && b->count == w->block.count)
            branched = false;
    struct slice above = TEXT("");
    if (branched) {
        value = format("COND ? {} : {}", value, slot);
        above = TEXT(" above the branch");
    }

    struct slice bind =
        writer.count
            ? format("write `let next = {}` in `{}` before it calls `{}`, pass `next` to {} for `{} = next`",
                     value, holder, calls_shown(writer.at[0].first), rereads_chain(writer), slot)
            : format("write `let next = {}` and `{} = next` in `{}`{}", value, slot, holder, above);
    bool no_reader = reader.length == 0;
    struct slice pass = no_reader ? TEXT(", and") : format(", pass `next` to {} as an argument and", reader);
    struct slice next = no_reader ? TEXT("`next`") : TEXT("the argument");
    struct slice read =
        derive.some ? format("compute `{}` from {}", derive.value, next) : format("read {}", next);
    struct slice old =
        no_reader ? TEXT(" and read `was`") : TEXT(", pass `was` the same way and read the argument");
    struct slice hint = w->fields.some && combining
                            ? TEXT(" To combine field edits, list them in a single `with`.")
                            : TEXT("");

    struct analyze_error error = {
        .id = TEXT("analyze-read-after-assign"),
        .span = at,
        .related = related,
        .message = format(
            "`{}` is read here{} after action `{}` assigns it at line {}. Every read sees the value from "
            "before the action. For the new value, {}{} {} here. For the old value, write `let was = {}` "
            "at the start of `{}`{} here.{}",
            slot, via, assigner, w->span.line, bind, pass, read, derive.some ? derive.value : slot, holder,
            old, hint),
    };
    PUSH(self->out, error);
}

// rereads.rs:530-542
void rereads_merge(struct slice_rereads_write_list_map *into, struct slice_rereads_write_list_map from) {
    EACH (e, from) {
        struct rereads_write_list *have = slice_rereads_write_list_map_entry(into, e->key, nullptr);
        EACH (w, e->value) {
            bool seen = false;
            EACH (x, *have)
                if (syntax_span_equal(x->span, w->span)
                    && tested_slice_set_pair_list_equal(x->guard, w->guard)
                    && slice_syntax_span_pair_list_equal(x->calls, w->calls))
                    seen = true;
            if (!seen)
                PUSH(have, *w);
        }
    }
}

// rereads.rs:547-608: the inner `expr` and `block` functions of `provenance`.
static void rereads_provenance_expr(const struct expr *e, struct syntax_span stmt,
                                    const struct ast_component *c,
                                    struct syntax_span_syntax_span_pair_syntax_span_map *uses) {
    if (e->kind == EXPR_IDENT) {
        EACH (d, c->derives)
            if (slice_equal(d->name, e->ident.name)) {
                syntax_span_syntax_span_pair_syntax_span_map_put(
                    uses, (struct syntax_span_syntax_span_pair){stmt, expr_span(&d->expr)}, e->ident.span);
                break;
            }
    }
    EACH (op, expr_scoped_operands(e))
        rereads_provenance_expr(op->first, stmt, c, uses);
}

static void rereads_provenance_block(struct stmt_list stmts, const struct ast_component *c,
                                     struct syntax_span_syntax_span_pair_syntax_span_map *uses) {
    EACH (s, stmts) {
        struct syntax_span span = stmt_span(s);
        switch (s->kind) {
        case STMT_LET:
            rereads_provenance_expr(&s->let.expr, span, c, uses);
            break;
        case STMT_ASSIGN:
            rereads_provenance_expr(&s->assign.expr, span, c, uses);
            break;
        case STMT_SEND:
        case STMT_COMMAND: {
            struct expr_list args = s->kind == STMT_SEND ? s->send.args : s->command.args;
            EACH (e, args)
                rereads_provenance_expr(e, span, c, uses);
            const struct expr *key = stmt_send_key(s);
            if (key)
                rereads_provenance_expr(key, span, c, uses);
            break;
        }
        case STMT_IF:
            rereads_provenance_expr(&s->if_.cond, span, c, uses);
            rereads_provenance_block(s->if_.then, c, uses);
            rereads_provenance_block(s->if_.otherwise, c, uses);
            break;
        case STMT_MATCH:
            rereads_provenance_expr(&s->match.subject, span, c, uses);
            rereads_provenance_block(s->match.some.second, c, uses);
            rereads_provenance_block(s->match.none, c, uses);
            break;
        case STMT_MATCH_ARMS:
            rereads_provenance_expr(&s->match_arms.subject, span, c, uses);
            if (s->match_arms.outcome && s->match_arms.outcome->gate)
                rereads_provenance_expr(s->match_arms.outcome->gate, span, c, uses);
            EACH (arm, s->match_arms.arms)
                rereads_provenance_block(arm->body, c, uses);
            break;
        case STMT_CALL:
            rereads_provenance_block(s->call.body, c, uses);
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// rereads.rs:546-625
struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair rereads_provenance(
    const struct ast_file *file) {
    struct syntax_span_slice_map origins = {};
    struct syntax_span_syntax_span_pair_syntax_span_map uses = {};
    // The first component is the root, which is not a child.
    for (uint32_t i = 1; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (!c->derives.count)
            continue;
        EACH (d, c->derives)
            syntax_span_slice_map_put(&origins, expr_span(&d->expr), format("{}.{}", c->name, d->name));
        EACH (a, c->actions)
            rereads_provenance_block(a->body, c, &uses);
    }
    return (struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair){origins, uses};
}

static bool rereads_relevant(const struct expr *e, struct slice_set written,
                             struct slice_ast_binding_ref_map derives) {
    return e->kind == EXPR_IDENT
           && (slice_set_has(written, e->ident.name)
               || slice_ast_binding_ref_map_has(derives, e->ident.name));
}

// Whether `e` reads a name of `written` or a derive. Nothing is read before the first write.
static bool rereads_reads(const struct expr *e, bool prior, struct slice_set written,
                          struct slice_ast_binding_ref_map derives) {
    if (!prior)
        return false;
    EACH (x, expr_walk(e))
        if (rereads_relevant(*x, written, derives))
            return true;
    return false;
}

// rereads.rs:629-672
// A later read can name a written slot or reach it through a derive. Count shadowed names, the
// current target and sibling arms conservatively.
static bool rereads_later_read(struct stmt_list stmts, struct slice_set *written,
                               struct slice_ast_binding_ref_map derives) {
    EACH (s, stmts) {
        bool prior = written->count > 0;
        if (s->kind == STMT_ASSIGN)
            slice_set_add(written, s->assign.target);
        switch (s->kind) {
        case STMT_ASSIGN:
            if (rereads_reads(&s->assign.expr, prior, *written, derives))
                return true;
            break;
        case STMT_LET:
            if (rereads_reads(&s->let.expr, prior, *written, derives))
                return true;
            break;
        case STMT_COMMAND:
        case STMT_SEND: {
            struct expr_list args = s->kind == STMT_SEND ? s->send.args : s->command.args;
            EACH (arg, args)
                if (rereads_reads(arg, prior, *written, derives))
                    return true;
            const struct expr *key = stmt_send_key(s);
            if (key && rereads_reads(key, prior, *written, derives))
                return true;
            break;
        }
        case STMT_IF:
            if (rereads_reads(&s->if_.cond, prior, *written, derives)
                || rereads_later_read(s->if_.then, written, derives)
                || rereads_later_read(s->if_.otherwise, written, derives))
                return true;
            break;
        case STMT_MATCH:
            if (prior || rereads_later_read(s->match.some.second, written, derives)
                || rereads_later_read(s->match.none, written, derives))
                return true;
            break;
        case STMT_MATCH_ARMS:
            if (prior)
                return true;
            EACH (arm, s->match_arms.arms)
                if (rereads_later_read(arm->body, written, derives))
                    return true;
            break;
        case STMT_CALL:
            if (rereads_later_read(s->call.body, written, derives))
                return true;
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
    return false;
}

// rereads.rs:676-714: the inner `expr` function of `dependencies`.
static void rereads_dependencies_expr(const struct expr *e, struct slice_ast_binding_ref_map derives,
                                      struct slice_set slots, struct slice_slice_set_map *memo,
                                      struct slice_set *out) {
    if (e->kind == EXPR_IDENT) {
        const struct ast_binding **d = slice_ast_binding_ref_map_get(derives, e->ident.name);
        if (d) {
            if (!slice_slice_set_map_has(*memo, e->ident.name)) {
                // Cycles are already refused by the type pass.
                slice_slice_set_map_put(memo, (*d)->name, (struct slice_set){});
                struct slice_set closure = {};
                rereads_dependencies_expr(&(*d)->expr, derives, slots, memo, &closure);
                slice_slice_set_map_put(memo, (*d)->name, closure);
            }
            struct slice_set *got = slice_slice_set_map_get(*memo, e->ident.name);
            EACH (x, *got)
                slice_set_add(out, *x);
        } else if (slice_set_has(slots, e->ident.name)) {
            slice_set_add(out, e->ident.name);
        }
    }
    EACH (op, expr_scoped_operands(e))
        rereads_dependencies_expr(op->first, derives, slots, memo, out);
}

// rereads.rs:676-714
struct slice_slice_set_map rereads_dependencies(struct slice_ast_binding_ref_map derives,
                                                struct slice_set slots) {
    struct slice_slice_set_map memo = {};
    EACH (entry, derives) {
        const struct ast_binding *d = entry->value;
        if (!slice_slice_set_map_has(memo, d->name)) {
            struct slice_set closure = {};
            rereads_dependencies_expr(&d->expr, derives, slots, &memo, &closure);
            slice_slice_set_map_put(&memo, d->name, closure);
        }
    }
    return memo;
}

// rereads.rs:716-723
struct analyze_error_list rereads_check(const struct ast_file *file, const struct expanded *expanded) {
    return rereads_check_with(file, expanded);
}

// rereads.rs:725-744
struct analyze_error_list rereads_check_with(const struct ast_file *file, const struct expanded *expanded) {
    struct analyze_error_list out = {};
    struct syntax_span_syntax_span_pair_syntax_span_list_set_map paths = {};
    rereads_check_component_rereads(
        file, &expanded->root,
        (struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair){
            &out, &paths});
    EACH (e, out) {
        // Every error's assignment has an entry in `paths`: the report inserted it.
        struct syntax_span_list_set *reaching = syntax_span_syntax_span_pair_syntax_span_list_set_map_get(
            paths, (struct syntax_span_syntax_span_pair){e->span, e->related.at[0].span});
        uint32_t others = reaching->count - 1;
        if (others > 0) {
            struct slice s = others == 1 ? TEXT("") : TEXT("s");
            e->message =
                format("{} The same assignment reaches this read on {} other path{} through actions.",
                       e->message, others, s);
        }
    }
    return out;
}

// The action can read a written slot or a derive after an assignment: only those are walked.
static bool rereads_candidate(const struct ast_action *a, struct slice_ast_binding_ref_map derives) {
    struct slice_set written = {};
    return rereads_later_read(a->body, &written, derives);
}

// rereads.rs:746-795
static void rereads_check_component_rereads(
    const struct ast_file *file, const struct ast_component *c,
    struct analyze_error_list_mut_syntax_span_syntax_span_pair_syntax_span_list_set_map_mut_pair arg2) {
    struct slice_ast_binding_ref_map derives = {};
    EACH (d, c->derives)
        slice_ast_binding_ref_map_put(&derives, d->name, d);
    bool candidate = false;
    EACH (a, c->actions)
        if (rereads_candidate(a, derives)) {
            candidate = true;
            break;
        }
    if (!candidate)
        return;

    struct slice_set slots = {};
    EACH (s, c->states)
        slice_set_add(&slots, s->name);
    EACH (m, c->mutations)
        slice_set_add(&slots, m->name);
    struct slice_slice_set_map deps = rereads_dependencies(derives, slots);
    struct syntax_span_slice_map_syntax_span_syntax_span_pair_syntax_span_map_pair provenance =
        rereads_provenance(file);
    EACH (a, c->actions) {
        if (!rereads_candidate(a, derives))
            continue;
        struct rereads_walk walk = {
            .derives = derives,
            .dependencies = deps,
            .slots = slots,
            .action = a->name,
            .statement = a->span,
            .origins = provenance.first,
            .uses = provenance.second,
            .out = arg2.first,
            .paths = arg2.second,
        };
        struct tested_slice_set_pair_list guard = {};
        struct slice_rereads_write_list_map written = {};
        struct slice_list bound = {};
        EACH (p, a->params)
            PUSH(&bound, p->name);
        rereads_walk_block(&walk, a->body, &guard, &written, &bound);
    }
}
