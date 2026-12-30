// contract/syntax/src/inline/calls.rs
#include "../syntax.h"

static bool calls_own(const struct ast_component *c, struct slice name);

// calls.rs:56-84
void cost_charge(struct cost *self, struct stmt_list body, void (*visit)(void *context, const struct stmt *),
                 void *context) {
    self->statements += body.count;
    EACH (stmt, body) {
        switch (stmt->kind) {
        case STMT_IF:
            cost_charge(self, stmt->if_.then, visit, context);
            cost_charge(self, stmt->if_.otherwise, visit, context);
            break;
        case STMT_MATCH:
            cost_charge(self, stmt->match.some.second, visit, context);
            cost_charge(self, stmt->match.none, visit, context);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                cost_charge(self, arm->body, visit, context);
            break;
        case STMT_CALL:
            if (stmt->call.body.count) {
                uint32_t args = stmt->call.args.count, body_count = stmt->call.body.count;
                uint32_t bindings = args < body_count ? args : body_count;
                self->bindings += bindings;
                cost_charge(self, SUBLIST(stmt->call.body, bindings, body_count), visit, context);
            } else {
                visit(context, stmt);
            }
            break;
        case STMT_COMMAND:
            visit(context, stmt);
            break;
        default:
            break;
        }
    }
}

// calls.rs:89-101
static void straight_line_into(struct stmt_list body, struct stmt_ref_list *out) {
    EACH (stmt, body) {
        if (stmt->kind == STMT_CALL)
            straight_line_into(stmt->call.body, out);
        else
            PUSH(out, stmt);
    }
}

struct stmt_ref_list calls_straight_line(struct stmt_list body) {
    struct stmt_ref_list out = {};
    straight_line_into(body, &out);
    return out;
}

// calls.rs:104-114
struct expr_ref_expr_list_pair_option calls_self_update(struct slice target, const struct expr *expr,
                                                        bool (*is_slot)(void *context, struct slice),
                                                        void *context) {
    if (expr->kind != EXPR_RECORD_UPDATE)
        return (struct expr_ref_expr_list_pair_option){};
    const struct expr *base = expr->record_update.base;
    if (base->kind != EXPR_IDENT || !slice_equal(base->ident.name, target)
        || !is_slot(context, base->ident.name))
        return (struct expr_ref_expr_list_pair_option){};
    return (struct expr_ref_expr_list_pair_option){true, {base, expr->record_update.fields}};
}

// One arm of a field choice: the edit that the arm's last statement makes, with the arm's
// `let`s wrapped around its value.
static struct stmt_option field_choice_arm(struct stmt_list body,
                                           bool (*is_slot)(void *context, struct slice), void *context) {
    struct stmt_ref_list steps = calls_straight_line(body);
    struct stmt_ref_list locals = {};
    for (uint32_t i = 0; i < steps.count; i++) {
        const struct stmt *step = steps.at[i];
        if (step->kind == STMT_LET && locals.count < MAX_TREE_DEPTH) {
            PUSH(&locals, step);
            continue;
        }
        if (step->kind != STMT_ASSIGN || i + 1 != steps.count)
            return (struct stmt_option){};
        struct expr_ref_expr_list_pair_option update =
            calls_self_update(step->assign.target, &step->assign.expr, is_slot, context);
        if (!update.some || update.value.second.count != 1
            || update.value.second.at[0].kind != EXPR_NAMED_ARG)
            return (struct stmt_option){};
        struct expr named = update.value.second.at[0];
        struct expr *value = BOX(expr_clone(named.named_arg.value));
        for (uint32_t j = locals.count; j-- > 0;) {
            const struct stmt *local = locals.at[j];
            struct expr wrapped = {EXPR_LET, .let = {local->let.name, BOX(expr_clone(&local->let.expr)),
                                                     value, local->let.span}};
            value = BOX(wrapped);
        }
        struct expr field = {EXPR_NAMED_ARG,
                             .named_arg = {named.named_arg.name, value, named.named_arg.span}};
        struct expr record = {EXPR_RECORD_UPDATE, .record_update = {BOX(expr_clone(update.value.first)),
                                                                    LIST_OF(struct expr_list, field),
                                                                    expr_span(&step->assign.expr)}};
        return (struct stmt_option){
            true, {.kind = STMT_ASSIGN, .assign = {step->assign.target, record, step->assign.span}}};
    }
    return (struct stmt_option){};
}

// calls.rs:118-183
struct stmt_option calls_field_choice(const struct stmt *stmt, bool (*is_slot)(void *context, struct slice),
                                      void *context) {
    if (stmt->kind != STMT_IF || !stmt->if_.then.count || !stmt->if_.otherwise.count)
        return (struct stmt_option){};
    struct stmt_option yes = field_choice_arm(stmt->if_.then, is_slot, context);
    if (!yes.some)
        return (struct stmt_option){};
    struct stmt_option no = field_choice_arm(stmt->if_.otherwise, is_slot, context);
    if (!no.some)
        return (struct stmt_option){};
    struct stmt *yes_edit = &yes.value, *no_edit = &no.value;
    struct expr *yes_field = &yes_edit->assign.expr.record_update.fields.at[0];
    struct expr *no_field = &no_edit->assign.expr.record_update.fields.at[0];
    if (!slice_equal(yes_edit->assign.target, no_edit->assign.target)
        || !slice_equal(yes_field->named_arg.name, no_field->named_arg.name))
        return (struct stmt_option){};
    struct expr choice = {EXPR_TERNARY,
                          .ternary = {BOX(expr_clone(&stmt->if_.cond)), yes_field->named_arg.value,
                                      no_field->named_arg.value, stmt->if_.span}};
    struct expr field = {EXPR_NAMED_ARG,
                         .named_arg = {yes_field->named_arg.name, BOX(choice), yes_field->named_arg.span}};
    struct expr record = {EXPR_RECORD_UPDATE, .record_update = {yes_edit->assign.expr.record_update.base,
                                                                LIST_OF(struct expr_list, field),
                                                                yes_edit->assign.expr.record_update.span}};
    return (struct stmt_option){
        true, {.kind = STMT_ASSIGN, .assign = {yes_edit->assign.target, record, stmt->if_.span}}};
}

// calls.rs:217-227
struct slice ambiguous_message(const struct ambiguous *self) {
    struct slice rename = TEXT("Rename the inject and the `provide` that fills it");
    if (slice_is(self->what, "action"))
        rename = TEXT("Rename the action and update its bindings");
    else if (slice_is(self->what, "action prop"))
        rename = TEXT("Rename the prop and update its bindings");
    return format("`{}()` names both a host command and {} `{}.{}`. {}. Call the renamed {} to invoke it; "
                  "keep `{}()` to invoke the host command",
                  self->name, self->what, self->owner, self->name, rename, self->what, self->name);
}

// Whether `p` is an action prop or inject named `name`, the way `ambiguous` reads one.
static bool ambiguous_is_action_param(const struct syntax_ast_param *p, struct slice name,
                                      struct ast_shape_decl_list shapes) {
    if (!slice_equal(p->name, name) || !p->ty.some)
        return false;
    const struct type_expr *ty = &p->ty.value;
    if (ty->kind == TYPE_EXPR_ACTION && ty->action.params.some)
        return true;
    if (!inline_is_action(ty))
        return false;
    EACH (s, shapes)
        if (slice_is(s->name, "action"))
            return false;
    return true;
}

// How `name` is declared in `c`: as an action, an action prop or an injected action.
static bool ambiguous_declared(const struct ast_component *c, struct slice name,
                               struct ast_shape_decl_list shapes, struct slice *what,
                               struct syntax_span *declared) {
    EACH (a, c->actions)
        if (slice_equal(a->name, name)) {
            *what = TEXT("action");
            *declared = a->span;
            return true;
        }
    EACH (p, c->props)
        if (ambiguous_is_action_param(p, name, shapes)) {
            *what = TEXT("action prop");
            *declared = p->span;
            return true;
        }
    EACH (p, c->injects)
        if (ambiguous_is_action_param(p, name, shapes)) {
            *what = TEXT("injected action");
            *declared = p->span;
            return true;
        }
    return false;
}

static void ambiguous_walk(struct stmt_list body, const struct ast_component *c,
                           struct ast_shape_decl_list shapes, struct ambiguous_list *out) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_COMMAND:
            if (slice_list_has(HOST_COMMANDS, s->command.name)) {
                struct slice what = {};
                struct syntax_span declared = {};
                if (ambiguous_declared(c, s->command.name, shapes, &what, &declared)) {
                    struct ambiguous found = {s->command.span, s->command.name, what, c->name, declared};
                    PUSH(out, found);
                }
            }
            break;
        case STMT_IF:
            ambiguous_walk(s->if_.then, c, shapes, out);
            ambiguous_walk(s->if_.otherwise, c, shapes, out);
            break;
        case STMT_MATCH:
            ambiguous_walk(s->match.some.second, c, shapes, out);
            ambiguous_walk(s->match.none, c, shapes, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms)
                ambiguous_walk(arm->body, c, shapes, out);
            break;
        case STMT_CALL:
            ambiguous_walk(s->call.body, c, shapes, out);
            break;
        default:
            break;
        }
    }
}

// calls.rs:232-295
struct ambiguous_list calls_ambiguous(const struct ast_file *file) {
    struct ambiguous_list out = {};
    EACH (c, file->components)
        EACH (a, c->actions)
            ambiguous_walk(a->body, c, file->shapes, &out);
    return out;
}

// calls.rs:298-300
// Whether a statement `name(…)` in `c`'s actions calls one of them.
static bool calls_own(const struct ast_component *c, struct slice name) {
    if (slice_list_has(HOST_COMMANDS, name))
        return false;
    EACH (a, c->actions)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// calls.rs:304-317
bool inline_calls_any_call(struct stmt_list body, bool (*want)(void *context, const struct stmt *),
                           void *context) {
    EACH (s, body) {
        if (want(context, s))
            return true;
        switch (s->kind) {
        case STMT_IF:
            if (inline_calls_any_call(s->if_.then, want, context)
                || inline_calls_any_call(s->if_.otherwise, want, context))
                return true;
            break;
        case STMT_MATCH:
            if (inline_calls_any_call(s->match.some.second, want, context)
                || inline_calls_any_call(s->match.none, want, context))
                return true;
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms)
                if (inline_calls_any_call(arm->body, want, context))
                    return true;
            break;
        case STMT_CALL:
            if (inline_calls_any_call(s->call.body, want, context))
                return true;
            break;
        default:
            break;
        }
    }
    return false;
}

// calls.rs:321-344
static bool joins_any_slot(void *context, struct slice name) {
    (void)context;
    (void)name;
    return true;
}

static bool joins_walk(struct stmt_list body, struct syntax_span_option call,
                       struct slice_syntax_span_map *first);

static bool joins_arm(struct stmt_list body, struct syntax_span_option call) {
    struct slice_syntax_span_map fresh = {};
    return joins_walk(body, call, &fresh);
}

static bool joins_walk(struct stmt_list body, struct syntax_span_option call,
                       struct slice_syntax_span_map *first) {
    EACH (stmt, body) {
        switch (stmt->kind) {
        case STMT_CALL: {
            struct syntax_span_option inner =
                call.some ? call : (struct syntax_span_option){true, stmt->call.span};
            if (joins_walk(stmt->call.body, inner, first))
                return true;
            break;
        }
        case STMT_ASSIGN:
            if (call.some
                && calls_self_update(stmt->assign.target, &stmt->assign.expr, joins_any_slot, nullptr).some) {
                bool fresh = false;
                struct syntax_span *seen = slice_syntax_span_map_entry(first, stmt->assign.target, &fresh);
                if (fresh)
                    *seen = call.value;
                if (!syntax_span_equal(*seen, call.value))
                    return true;
            }
            break;
        case STMT_IF:
            if (calls_field_choice(stmt, joins_any_slot, nullptr).some) {
                if (joins_walk(stmt->if_.then, call, first))
                    return true;
            } else if (joins_arm(stmt->if_.then, call) || joins_arm(stmt->if_.otherwise, call)) {
                return true;
            }
            break;
        case STMT_MATCH:
            if (joins_arm(stmt->match.some.second, call) || joins_arm(stmt->match.none, call))
                return true;
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                if (joins_arm(arm->body, call))
                    return true;
            break;
        default:
            break;
        }
    }
    return false;
}

bool calls_joins_record_edits(const struct ast_action *action) {
    struct slice_syntax_span_map first = {};
    return joins_walk(action->body, (struct syntax_span_option){}, &first);
}

// Whether any statement of `c`'s actions calls one of its own actions.
static bool calls_own_command(void *context, const struct stmt *s) {
    const struct ast_component *c = context;
    return s->kind == STMT_COMMAND && calls_own(c, s->command.name);
}

static bool calls_has_own(const struct ast_component *c) {
    EACH (a, c->actions)
        if (inline_calls_any_call(a->body, calls_own_command, (void *)c))
            return true;
    return false;
}

// calls.rs:348-370
struct ast_file_syntax_error_list_pair calls_expand_file(const struct ast_file *file) {
    struct ast_file out = *file;
    bool owned = false;
    struct syntax_error_list errors = {};
    struct slice_set records = {};
    bool have_records = false;
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        if (!calls_has_own(c))
            continue;
        if (!have_records) {
            records = inline_record_constructors(file);
            have_records = true;
        }
        struct calls_cx cx = {};
        struct syntax_error error = {};
        if (!calls_cx_checked(c->actions, true, file, records, &cx, &error))
            return (struct ast_file_syntax_error_list_pair){*file, LIST_OF(struct syntax_error_list, error)};
        EACH (pair, calls_cx_expand(&cx)) {
            if (!owned) {
                out = ast_file_clone(file);
                owned = true;
            }
            out.components.at[ci].actions.at[pair->first].body = pair->second;
        }
        EXTEND(&errors, cx.errors);
    }
    calls_dedup(&errors);
    return (struct ast_file_syntax_error_list_pair){out, errors};
}

// calls.rs:374-400
static bool calls_marked_stmt(void *context, const struct stmt *s) {
    (void)context;
    return s->kind == STMT_CALL && slice_starts(s->call.action, CALLS_MARK);
}

static bool calls_any_marked(struct ast_action_list actions) {
    EACH (a, actions)
        if (inline_calls_any_call(a->body, calls_marked_stmt, nullptr))
            return true;
    return false;
}

void calls_resolve(struct ast_action_list *actions, struct slice_set records, const struct ast_file *file,
                   struct slice_expr_inline_owner_pair_map *curried_args, struct syntax_error_list *errors) {
    if (!calls_any_marked(*actions)) {
        *curried_args = (struct slice_expr_inline_owner_pair_map){};
        return;
    }
    struct calls_cx cx = {};
    struct syntax_error error = {};
    if (!calls_cx_checked(*actions, false, file, records, &cx, &error)) {
        PUSH(errors, error);
        return;
    }
    struct size_stmt_list_pair_list bodies = calls_cx_expand(&cx);
    struct slice_expr_inline_owner_pair_map kept = {};
    EACH (entry, *curried_args)
        if (slice_set_has(cx.curried_args, entry->key))
            slice_expr_inline_owner_pair_map_put(&kept, entry->key, entry->value);
    *curried_args = kept;
    calls_dedup(&cx.errors);
    EXTEND(errors, cx.errors);
    EACH (body, bodies)
        actions->at[body->first].body = body->second;
}
