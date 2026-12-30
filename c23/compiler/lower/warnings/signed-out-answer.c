// contract/lower/src/warnings/signed_out_answer.rs
#include "../lower.h"

// A clear: the action that sets a part of the state to nothing, and that part with how nothing is
// written.
struct signed_out_clear {
    struct slice action;
    struct slice_slice_pair set;
};
LIST(signed_out_clear_list, struct signed_out_clear);

// A resource that is open to everyone, with the source that serves it.
struct signed_out_open {
    const struct resource_decl *resource;
    const struct source_decl *source;
};
LIST(signed_out_open_list, struct signed_out_open);

// The resources whose answer one message names, and where the first of them is.
struct signed_out_names {
    struct syntax_span span;
    struct slice_list names;
};
MAP(signed_out_found, struct slice, struct signed_out_names, slice_order);

// The routes slot of the file and what one action's statements do to it.
struct signed_out_scan {
    const struct routes_decl *routes;
    bool leaves;
    struct slice_slice_pair_list *sets;
};

// The orders of the clears: the resources of the root that each state is read by.
struct signed_out_order {
    const struct ast_component *root;
    struct slice_expr_ref_map derives;
};

static void signed_out_no_locals(void *, const struct stmt *, struct slice_list) {}

static const struct source_decl *signed_out_source(const struct ast_file *file, struct slice name) {
    EACH (source, file->sources) {
        if (slice_equal(source->name, name))
            return source;
    }
    return nullptr;
}

static bool signed_out_resets(const struct expr *value) {
    struct expr_ref_list walked = expr_walk(value);
    EACH (e, walked) {
        if ((*e)->kind == EXPR_CALL && slice_is((*e)->call.name, "reset"))
            return true;
    }
    return false;
}

static void signed_out_scan_assign(void *context, const struct stmt *s, struct slice_list) {
    struct signed_out_scan *scan = context;
    if (s->kind != STMT_ASSIGN)
        return;
    scan->leaves =
        scan->leaves
        || (slice_equal(s->assign.target, scan->routes->slot) && signed_out_resets(&s->assign.expr));
    signed_out_answer_cleared(s->assign.target, &s->assign.expr, scan->sets);
}

// Whether the state is `path` or one of its fields.
static bool signed_out_holds(struct slice state, struct slice path) {
    struct slice rest = {};
    if (!slice_strip_prefix(state, path, &rest))
        return false;
    return rest.length == 0 || rest.at[0] == '.';
}

// The clears of the fields of a record update or a call's arguments.
static void signed_out_cleared_fields(struct slice state, struct expr_list fields,
                                      struct slice_slice_pair_list *sets) {
    EACH (field, fields) {
        if (field->kind == EXPR_NAMED_ARG)
            signed_out_answer_cleared(format("{}.{}", state, field->named_arg.name), field->named_arg.value,
                                      sets);
    }
}

// Whether one argument of the resource reads the state, also through derives.
static bool signed_out_asked(const struct resource_decl *r, struct slice state,
                             struct slice_expr_ref_map derives) {
    struct slice_set seen = {};
    EACH (arg, r->args) {
        if (signed_out_answer_reads(arg, state, derives, &seen))
            return true;
    }
    return false;
}

// How many resources of the root read the state.
static uint32_t signed_out_asking(const struct signed_out_order *order, struct slice state) {
    uint32_t count = 0;
    EACH (r, order->root->resources) {
        if (signed_out_asked(r, state, order->derives))
            count++;
    }
    return count;
}

// The clears that more resources read come first; equal ones keep their order.
static int signed_out_by_asking(void *context, const void *a, const void *b) {
    const struct signed_out_order *order = context;
    const struct signed_out_clear *x = a, *y = b;
    uint32_t asked_x = signed_out_asking(order, x->set.first),
             asked_y = signed_out_asking(order, y->set.first);
    return asked_x > asked_y ? -1 : asked_x < asked_y;
}

// signed_out_answer.rs:17-79
void signed_out_answer_check(const struct types_checked *checked, struct lower_error_list *out) {
    const struct ast_file *file = checked->file;
    const struct ast_component *root = &checked->expanded.root;
    if (!file->routes.some)
        return;
    const struct routes_decl *routes = &file->routes.value;
    struct signed_out_clear_list clears = {};
    bool resets = false;
    EACH (action, root->actions) {
        struct slice_slice_pair_list sets = {};
        struct signed_out_scan scan = {routes, false, &sets};
        struct slice_list locals = {};
        clock_visit_statements_unit(action->body, &locals, signed_out_no_locals, nullptr,
                                    signed_out_scan_assign, &scan);
        if (scan.leaves) {
            resets = true;
            EACH (set, sets)
                PUSH(&clears, {action->name, *set});
        }
    }
    struct slice_expr_ref_map derives = {};
    EACH (d, root->derives)
        slice_expr_ref_map_put(&derives, d->name, &d->expr);
    struct signed_out_open_list opened = {};
    EACH (r, root->resources) {
        if (r->gate.some || r->each.some || r->pages.some)
            continue;
        const struct source_decl *source = signed_out_source(file, r->source);
        if (source)
            PUSH(&opened, {r, source});
    }
    if (!opened.count)
        return;
    struct signed_out_order order = {root, derives};
    SORT_WITH(&clears, signed_out_by_asking, &order);
    struct signed_out_found found = {};
    EACH (open, opened) {
        const struct resource_decl *r = open->resource;
        const struct signed_out_clear *clear = nullptr;
        EACH (c, clears) {
            if (signed_out_asked(r, c->set.first, derives)) {
                clear = c;
                break;
            }
        }
        struct slice said = {};
        if (clear) {
            struct slice action = launch_authored(clear->action), state = launch_authored(clear->set.first);
            said = format("The request reads `{}`, which `{}` clears. Add `when {} != {}`", state, action,
                          state, clear->set.second);
        } else {
            struct slice_syntax_span_pair_list secrets = fetches_header_secrets(open->source);
            if (!resets || !secrets.count)
                continue;
            said = format(
                "The request sends the secret `{}`. Add a `when` that is false while nobody is signed in",
                secrets.at[0].first);
        }
        bool fresh = false;
        struct signed_out_names *entry = signed_out_found_entry(&found, said, &fresh);
        if (fresh)
            entry->span = r->span;
        PUSH(&entry->names, launch_authored(r->name));
    }
    EACH (entry, found) {
        PUSH(out, ((struct lower_error){
                      .id = TEXT("lower-signed-out-answer"),
                      .message = format(
                          "after a sign-out the next person sees what `{}` loaded for the one who left, "
                          "until a new answer arrives, or for good if that request fails. {}, which "
                          "removes the answer as soon as it is false",
                          slice_join(entry->value.names, TEXT("`, `")), entry->key),
                      .span = entry->value.span,
                  }));
    }
}

// The parts of `state` that `value` sets to nothing, each with how nothing is written.
// signed_out_answer.rs:82-96
void signed_out_answer_cleared(struct slice state, const struct expr *value,
                               struct slice_slice_pair_list *sets) {
    if (value->kind == EXPR_STR && value->str.text.length == 0)
        PUSH(sets, {state, TEXT("\"\"")});
    else if (value->kind == EXPR_NONE)
        PUSH(sets, {state, TEXT("none")});
    else if (value->kind == EXPR_TYPED)
        signed_out_answer_cleared(state, value->typed.value, sets);
    else if (value->kind == EXPR_RECORD_UPDATE)
        signed_out_cleared_fields(state, value->record_update.fields, sets);
    else if (value->kind == EXPR_CALL)
        signed_out_cleared_fields(state, value->call.args, sets);
}

// Whether `e` reads `state` or a record around it, also through derives, each of which is `seen`
// once.
// signed_out_answer.rs:100-123
bool signed_out_answer_reads(const struct expr *e, struct slice state, struct slice_expr_ref_map derives,
                             struct slice_set *seen) {
    if (e->kind == EXPR_IDENT) {
        const struct expr **derive = slice_expr_ref_map_get(derives, e->ident.name);
        if (derive)
            return slice_set_add(seen, e->ident.name)
                   && signed_out_answer_reads(*derive, state, derives, seen);
        return signed_out_holds(state, e->ident.name);
    }
    if (e->kind == EXPR_MEMBER) {
        const struct expr *of = e->member.base;
        if (of->kind == EXPR_IDENT && !slice_expr_ref_map_has(derives, of->ident.name)) {
            struct slice path = format("{}.{}", of->ident.name, e->member.field);
            return signed_out_holds(state, path) || slice_equal(of->ident.name, state);
        }
        return signed_out_answer_reads(of, state, derives, seen);
    }
    EACH (operand, expr_operands(e)) {
        if (signed_out_answer_reads(*operand, state, derives, seen))
            return true;
    }
    return false;
}
