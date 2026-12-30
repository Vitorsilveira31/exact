// contract/lower/src/list_actions.rs
#include "lower.h"

// list_actions.rs:30-47
void invocation_start(struct invocation self, struct asm_ *asm_) {
    asm__load_param(asm_, 0);
    asm__field(asm_, 0);
    asm__call(asm_, STDLIB_FIRST);
    asm__simple(asm_, OPCODE_UNWRAP);
    asm__load_param(asm_, 1);
    if (!self.mutation.some) {
        // Both Apple hosts clamp requests before the start to the closed
        // position. Alternate -0.25 and 0 so another synchronous press
        // moves the row again without an intervening pending frame. In a
        // right-to-left row -0.25 lies past the start, too little to see.
        asm__number(asm_, -0.25);
        asm__load_slot(asm_, self.target);
        asm__field(asm_, 2);
        asm__simple(asm_, OPCODE_SUB);
    }
    asm__record(asm_, self.ty);
    asm__store_slot(asm_, self.target);
}

// The index of the mutation `name`, which the lowerer's table always has.
static size_t mutation_index(const struct lower_lowerer *self, struct slice name) {
    return *slice_size_map_get(self->mutation_names, name);
}

// Whether an effect other than a send writes `target`.
static bool written_by_other_effect(struct effect_list effects, struct slice target) {
    EACH (e, effects)
        if (!e->send && slice_equal(e->target, target))
            return true;
    return false;
}

// Whether an action other than `index` writes `target`, by a send or otherwise.
static bool written_by_other_action(const struct lower_lowerer *self, size_t index, struct slice target) {
    for (size_t i = 0; i < self->root->actions.count; i++) {
        if (i == index)
            continue;
        struct effect_list effects = ast_action_effects(&self->root->actions.at[i]);
        EACH (e, effects)
            if (slice_equal(e->target, target))
                return true;
    }
    return false;
}

// list_actions.rs:51-128
bool lower_lowerer_declare_list_action(struct lower_lowerer *self, size_t index, struct u32_list *writes,
                                       struct invocation *out, struct lower_error *error) {
    const struct ast_action *action = &self->root->actions.at[index];
    struct effect_list effects = ast_action_effects(action);
    const struct effect *send = nullptr;
    bool more_sends = false;
    EACH (e, effects)
        if (e->send) {
            if (send) {
                more_sends = true;
                break;
            }
            send = e;
        }
    bool invalid = false;
    if (send) {
        const struct stmt *last = LAST(action->body);
        invalid =
            more_sends || !last || last->kind != STMT_SEND
            || self->root->mutations.at[mutation_index(self, send->target)].mode != AST_MUTATION_MODE_NEWEST
            || written_by_other_effect(effects, send->target)
            || written_by_other_action(self, index, send->target);
    }
    if (invalid || lower_lowerer_has_local_effect(self, action->body))
        return error_err(
            TEXT("lower-handler-type"),
            format("`{}` takes a `ListActionEvent`. Write one terminal `send` directly at the end of this "
                   "action. Give it its own mutation. Omit `queue`, `parallel`, local effects and other "
                   "writes to that mutation, or use a synchronous confirmation action.",
                   action->name),
            action->span, error);
    struct u32_option mutation = {};
    if (send)
        mutation = (struct u32_option){true, self->mutations.at[mutation_index(self, send->target)]};
    bool sync = !mutation.some;
    // A synchronous turn has no outstanding work. Its last target can be
    // shared across all confirmations, including two on the same row.
    if (sync)
        EACH (a, self->list_actions.actions)
            if (!a->value.mutation.some) {
                PUSH(writes, a->value.target);
                *out = a->value;
                return true;
            }
    struct slice record = sync ? TEXT("@list/confirmation") : TEXT("@list");
    uint32_t ty;
    uint32_t *known = slice_u32_map_get(self->ty_ids, record);
    if (known) {
        ty = *known;
    } else {
        uint32_t key, number;
        TRY(lower_lowerer_ty_id(self, &(struct types_ty){TYPES_TY_STRING}, &key, error));
        TRY(lower_lowerer_ty_id(self, &(struct types_ty){TYPES_TY_NUMBER}, &number, error));
        struct slice_u32_pair_list fields = {};
        PUSH(&fields, {TEXT("key"), key});
        PUSH(&fields, {TEXT("list"), number});
        if (sync)
            PUSH(&fields, {TEXT("offset"), number});
        ty = plan_builder_record(&self->b, record, fields);
        slice_u32_map_put(&self->ty_ids, record, ty);
    }
    struct asm_ init = asm__new();
    asm__str(&init, plan_builder_str(&self->b, TEXT("")));
    asm__number(&init, -1.);
    if (sync)
        asm__number(&init, 0.);
    asm__record(&init, ty);
    struct plan_code empty = plan_builder_code(&self->b, init);
    struct slice name = sync ? TEXT("@list") : format("@list/{}", action->name);
    uint32_t target = plan_builder_slot(&self->b, name, ty, empty);
    if (self->sites) {
        if (!self->sites->list_action.some)
            self->sites->list_action = (struct syntax_span_option){true, action->span};
        struct sites_declared declared = sites_declared_clone(&self->sites->actions.at[index]);
        declared.name = name;
        PUSH(&self->sites->slots, declared);
    }
    PUSH(writes, target);
    *out = (struct invocation){target, ty, mutation};
    return true;
}

// list_actions.rs:130-153
bool lower_lowerer_list_event(struct lower_lowerer *self, struct slice tag, size_t ai,
                              struct syntax_span span, const struct types_scope *scope, uint16_t locals,
                              struct plan_code_list *out, struct lower_error *error) {
    if (!self->list_actions.row.some || !slice_is(tag, "button")
        || !u32_invocation_map_has(self->list_actions.actions, self->actions.at[ai]))
        return error_err(
            TEXT("lower-handler-type"),
            TEXT("Use a `ListActionEvent` on a button in a keyed list row. Outside the row, pass the key "
                 "explicitly to an action taking a string."),
            span, error);
    uint32_t list = self->list_actions.row.value.first;
    struct expr key = self->list_actions.row.value.second;
    struct asm_ asm_ = asm__new();
    struct types_ty ty;
    TRY(expr_compile(self, &asm_, &key, scope, &locals, &ty, error));
    if (!types_ty_is_string(&ty))
        return error_err(
            TEXT("lower-handler-type"),
            TEXT("A `ListActionEvent` needs string keys. Use a string key or pass the row key to a button "
                 "action explicitly."),
            span, error);
    asm__list(&asm_, 1);
    asm__record(&asm_, *slice_u32_map_get(self->ty_ids, TEXT("ListActionEvent")));
    struct plan_code code = plan_builder_code(&self->b, asm_);
    struct plan_value number = {PLAN_VALUE_NUMBER, .number = (double)list};
    struct plan_code constant = plan_builder_constant(&self->b, &number);
    *out = LIST_OF(struct plan_code_list, code, constant);
    return true;
}

// The last attribute named `name`, as `rfind` gives it.
static const struct ast_attr *list_last_attr(struct ast_attr_list attrs, const char *name) {
    EACH_BACK (a, attrs)
        if (slice_is(a->name, name))
            return a;
    return nullptr;
}

// list_actions.rs:155-159
struct ast_attr_ref_invocation_pair_option lower_lowerer_invocation(struct lower_lowerer *self,
                                                                    struct ast_attr_list attrs) {
    const struct ast_attr *press = list_last_attr(attrs, "press");
    if (!press)
        return (struct ast_attr_ref_invocation_pair_option){};
    struct slice_expr_list_size_types_ty_list_tuple target = {};
    struct lower_error ignored = {};
    if (!lower_lowerer_handler_target(self, press, &target, &ignored))
        return (struct ast_attr_ref_invocation_pair_option){};
    struct invocation *found =
        u32_invocation_map_get(self->list_actions.actions, self->actions.at[target.third]);
    if (!found)
        return (struct ast_attr_ref_invocation_pair_option){};
    return (struct ast_attr_ref_invocation_pair_option){true, {press, *found}};
}

// list_actions.rs:161-182
bool lower_lowerer_targeted(struct lower_lowerer *self, struct asm_ *asm_, struct invocation invocation,
                            double list, const struct expr *key, const struct types_scope *scope,
                            uint16_t locals, struct lower_error *error) {
    struct label other = asm__label(asm_);
    struct label end = asm__label(asm_);
    asm__load_slot(asm_, invocation.target);
    asm__field(asm_, 1);
    asm__number(asm_, list);
    asm__simple(asm_, OPCODE_EQ);
    asm__jump_if_false(asm_, other);
    asm__load_slot(asm_, invocation.target);
    asm__field(asm_, 0);
    struct types_ty ty;
    TRY(expr_compile(self, asm_, key, scope, &locals, &ty, error));
    asm__simple(asm_, OPCODE_EQ);
    asm__jump(asm_, end);
    asm__place(asm_, other);
    asm__bool(asm_, false);
    asm__place(asm_, end);
    return true;
}

// list_actions.rs:185-214
// Fold the same predicate into both input acceptance and :disabled.
struct ast_attr_list_option lower_lowerer_list_disabled(struct lower_lowerer *self,
                                                        struct ast_attr_list attrs) {
    if (!self->list_actions.row.some)
        return (struct ast_attr_list_option){};
    struct ast_attr_ref_invocation_pair_option found = lower_lowerer_invocation(self, attrs);
    if (!found.some)
        return (struct ast_attr_list_option){};
    const struct ast_attr *press = found.value.first;
    struct invocation invocation = found.value.second;
    if (!invocation.mutation.some)
        return (struct ast_attr_list_option){};
    struct syntax_span span = press->span;
    // A second send would retire the first request, even on another row.
    // A row variable can shadow the mutation name, so keep its resolved ID.
    struct expr mutation_number = {EXPR_NUMBER, .number = {(double)invocation.mutation.value, span}};
    struct expr pending = {EXPR_CALL,
                           .call = {LIST_ACTIONS_PENDING, LIST_OF(struct expr_list, mutation_number), span}};
    struct ast_attr_list rows = ast_attr_list_clone(attrs);
    struct ast_attr *disabled = nullptr;
    EACH_BACK (a, rows)
        if (slice_is(a->name, "disabled")) {
            disabled = a;
            break;
        }
    if (disabled) {
        struct expr or_expr = {EXPR_BINARY,
                               .binary = {BIN_OP_OR, BOX(pending), BOX(expr_clone(&disabled->value)), span}};
        disabled->value = or_expr;
    } else {
        PUSH(&rows, ((struct ast_attr){
                        .name = TEXT("disabled"), .value = pending, .written = IMPLIED, .span = span}));
    }
    return (struct ast_attr_list_option){true, rows};
}

struct list_action_key {
    bool sync;
    uint32_t target;
};

static int list_action_key_order(const void *a, const void *b) {
    const struct list_action_key *x = a, *y = b;
    if (x->sync != y->sync)
        return x->sync ? 1 : -1;
    return (x->target > y->target) - (x->target < y->target);
}
MAP(list_action_map, struct list_action_key, struct invocation, list_action_key_order);
LIST(list_binding_stack, const struct ast_node *);

// list_actions.rs:216-298
bool lower_lowerer_list_binding(struct lower_lowerer *self, struct ast_attr_list attrs,
                                struct ast_node_list children, const struct types_scope *scope,
                                uint16_t locals, struct bindings_row_option *out, struct lower_error *error) {
    *out = (struct bindings_row_option){};
    if (!self->list_actions.row.some)
        return true;
    uint32_t list = self->list_actions.row.value.first;
    struct expr key = self->list_actions.row.value.second;
    const struct ast_attr *content = list_last_attr(attrs, "swipeContent");
    if (!content || swipe_rows_closes_on_press(attrs))
        return true;
    struct list_action_map actions = {};
    struct list_binding_stack stack = {};
    EACH (child, children)
        PUSH(&stack, child);
    while (stack.count) {
        const struct ast_node *node = *POP(&stack);
        if (node->kind == AST_NODE_EACH)
            continue;
        if (node->kind == AST_NODE_ELEMENT) {
            if (slice_is(node->element.tag, "scroll") || slice_is(node->element.tag, "list")
                || swipe_rows_content_matcher(&content->value, node->element.attrs))
                continue;
            if (slice_is(node->element.tag, "button")) {
                struct ast_attr_ref_invocation_pair_option found =
                    lower_lowerer_invocation(self, node->element.attrs);
                if (found.some) {
                    // Check a synchronous confirmation last so a settled
                    // write cannot hide its next close request.
                    struct invocation action = found.value.second;
                    struct list_action_key k = {!action.mutation.some, action.target};
                    list_action_map_put(&actions, k, action);
                }
            }
        }
        EACH (kid, ast_node_children(node))
            PUSH(&stack, *kid);
    }
    if (actions.count == 0)
        return true;
    const struct ast_attr *scroll_left = list_last_attr(attrs, "scrollLeft");
    if (scroll_left)
        return error_err(
            TEXT("lower-handler-type"),
            TEXT("Omit `scrollLeft` on a swipe row with a `ListActionEvent`. Its action closes the row "
                 "when it finishes."),
            scroll_left->span, error);
    bool generated = false;
    EACH (a, attrs)
        generated |= slice_is(a->name, "swipeTrailing") && !a->written;
    struct asm_ asm_ = asm__new();
    struct label pending = asm__label(&asm_);
    struct label end = asm__label(&asm_);
    bool mutates = false;
    EACH (e, actions)
        mutates |= e->value.mutation.some;
    // The generated row tells UIKit to leave Delete revealed on release.
    if (generated && mutates) {
        asm__number(&asm_, 0.);
        asm__simple(&asm_, OPCODE_SOME);
    } else {
        asm__simple(&asm_, OPCODE_NONE);
    }
    // Keep the settled request on the stack until every matching action
    // has been checked. A pending write always takes precedence.
    EACH (e, actions) {
        struct invocation action = e->value;
        struct label next = asm__label(&asm_);
        TRY(lower_lowerer_targeted(self, &asm_, action, (double)list, &key, scope, locals, error));
        asm__jump_if_false(&asm_, next);
        if (action.mutation.some) {
            lower_lowerer_mutation_read(self, &asm_, action.mutation.value, OPCODE_PENDING_MUTATION);
            asm__simple(&asm_, OPCODE_NOT);
            asm__jump_if_false(&asm_, pending);
            asm__simple(&asm_, OPCODE_POP);
            asm__number(&asm_, 0.);
        } else {
            asm__simple(&asm_, OPCODE_POP);
            asm__load_slot(&asm_, action.target);
            asm__field(&asm_, 2);
        }
        asm__simple(&asm_, OPCODE_SOME);
        asm__place(&asm_, next);
    }
    asm__jump(&asm_, end);
    asm__place(&asm_, pending);
    asm__simple(&asm_, OPCODE_POP);
    asm__simple(&asm_, OPCODE_NONE);
    asm__place(&asm_, end);
    struct plan_code code = plan_builder_code(&self->b, asm_);
    *out = (struct bindings_row_option){true, lower_prop_row(GENERATED_PROP_ID_SCROLL_LEFT, code, IMPLIED)};
    return true;
}
