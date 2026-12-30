// contract/syntax/src/scope/dials.rs
#include "../syntax.h"

static void dials_runtime_dial_declare_setter(const struct dials_runtime_dial *self,
                                              struct ast_component *root);

static struct expr dial_ident(struct slice name, struct syntax_span span) {
    return (struct expr){EXPR_IDENT, .ident = {name, span}};
}

static struct expr dial_binary(enum bin_op op, struct expr left, struct expr right, struct syntax_span span) {
    return (struct expr){EXPR_BINARY, .binary = {op, BOX(left), BOX(right), span}};
}

static struct expr dial_let(struct slice name, struct expr value, struct expr body, struct syntax_span span) {
    return (struct expr){EXPR_LET, .let = {name, BOX(value), BOX(body), span}};
}

// `if v op at { at } else { otherwise }`, where `v` is the value being rounded.
static struct expr dial_bound(enum bin_op op, struct slice v, double at, struct expr otherwise,
                              struct syntax_span span) {
    return (struct expr){EXPR_TERNARY,
                         .ternary = {BOX(dial_binary(op, dial_ident(v, span), dials_number(at, span), span)),
                                     BOX(dials_number(at, span)), BOX(otherwise), span}};
}

static struct type_expr dial_number_type(struct syntax_span span) {
    return (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("number"), span}};
}

// dials.rs:323-361
// `value` clamped to the range and rounded to a step as a range input does. The checker's value of step `k`
// is `low + k * step` too.
struct expr dials_runtime_dial_rounded(const struct dials_runtime_dial *self, struct expr value,
                                       struct syntax_span span) {
    // `@` begins no authored name, so nothing here is captured.
    struct slice v = TEXT("@dial.value"), q = TEXT("@dial.steps");
    struct expr clamped = dial_bound(BIN_OP_LT, v, self->low,
                                     dial_bound(BIN_OP_GT, v, self->high, dial_ident(v, span), span), span);
    struct expr from_low = dial_binary(BIN_OP_SUB, clamped, dials_number(self->low, span), span);
    struct expr steps =
        dial_binary(BIN_OP_ADD, dial_binary(BIN_OP_DIV, from_low, dials_number(self->step, span), span),
                    dials_number(0.5, span), span);
    // `q` is not negative, so this is its floor.
    struct expr whole =
        dial_binary(BIN_OP_SUB, dial_ident(q, span),
                    dial_binary(BIN_OP_REM, dial_ident(q, span), dials_number(1., span), span), span);
    struct expr on_step =
        dial_binary(BIN_OP_ADD, dials_number(self->low, span),
                    dial_binary(BIN_OP_MUL, whole, dials_number(self->step, span), span), span);
    return dial_let(v, value, dial_let(q, steps, on_step, span), span);
}

// dials.rs:365-401
struct ast_action dials_runtime_dial_setter(const struct dials_runtime_dial *self) {
    struct syntax_span span = self->span;
    // Neither comparison holds for a value that is not a number, which so changes nothing.
    struct expr at_least =
        dial_binary(BIN_OP_GE, dial_ident(TEXT("value"), span), dials_number(self->low, span), span);
    struct expr below =
        dial_binary(BIN_OP_LT, dial_ident(TEXT("value"), span), dials_number(self->low, span), span);
    struct expr cond = dial_binary(BIN_OP_OR, at_least, below, span);
    struct stmt store = {STMT_ASSIGN,
                         .assign = {dials_dial_slot(self->name),
                                    dials_runtime_dial_rounded(self, dial_ident(TEXT("value"), span), span),
                                    span}};
    struct stmt guard = {STMT_IF, .if_ = {cond, LIST_OF(struct stmt_list, store), {}, span}};
    struct syntax_ast_param value = {TEXT("value"), {true, dial_number_type(span)}, span};
    return (struct ast_action){
        .name = dials_dial_write(self->name),
        .params = LIST_OF(struct syntax_ast_param_list, value),
        .body = LIST_OF(struct stmt_list, guard),
        .span = span,
    };
}

// dials.rs:403-409
struct ast_binding dials_runtime_dial_binding(const struct dials_runtime_dial *self, struct slice name,
                                              struct expr expr) {
    return (struct ast_binding){.name = name, .expr = expr, .span = self->span};
}

// dials.rs:412-424
// The slot and the derive, which a root and a preview's root declare.
void dials_runtime_dial_declare(const struct dials_runtime_dial *self, struct ast_component *root) {
    struct slice slot = dials_dial_slot(self->name);
    struct expr read = dials_runtime_dial_rounded(self, dial_ident(slot, self->span), self->span);
    struct expr initial = dials_number(self->initial, self->span);
    if (self->persist)
        PUSH(&root->persist, {slot, self->span});
    PUSH(&root->states, dials_runtime_dial_binding(self, slot, initial));
    PUSH(&root->derives, dials_runtime_dial_binding(self, dials_dial_read(self->name), read));
}

// dials.rs:427-429
// The root's action, when something sets the dial.
static void dials_runtime_dial_declare_setter(const struct dials_runtime_dial *self,
                                              struct ast_component *root) {
    PUSH(&root->actions, dials_runtime_dial_setter(self));
}

// dials.rs:432-435
// `name` of the root for the components that inject it.
void dials_runtime_dial_provide(const struct dials_runtime_dial *self, struct ast_component *root,
                                struct slice name) {
    PUSH(&root->provides, dials_runtime_dial_binding(self, name, dial_ident(name, self->span)));
}

// Whether a child of the file other than its root reads (or writes, when `write`) dial `i`.
static bool dials_any_child_uses(const struct ast_file *file, struct slice_dials_uses_map uses, size_t i,
                                 bool write) {
    for (uint32_t k = 1; k < file->components.count; k++) {
        const struct dials_uses *found = slice_dials_uses_map_get(uses, file->components.at[k].name);
        if (found && size_set_has(write ? found->write : found->read, i))
            return true;
    }
    return false;
}

// Whether any component writes dial `i`.
static bool dials_any_writes(struct slice_dials_uses_map uses, size_t i) {
    EACH (entry, uses)
        if (size_set_has(entry->value.write, i))
            return true;
    return false;
}

// dials.rs:440-508
// Rewrite the two words in `file`, whose root is its first component. The refusals are in the order of the walk.
bool dials_expand_dials(struct ast_file *file, struct dials dials, struct syntax_error_list *error) {
    struct dials_words words = {.dials = dials, .place = DIALS_PLACE_FIXED};
    dials_functions(file, &words);
    struct syntax_scope_scope scope = syntax_scope_scope_default();
    struct rewriter rewriter = rewriter_new(&scope, nullptr);
    rewriter.dials = &words;
    struct syntax_error never = {};
    if (!scope_walk(file, rewriter, &never))
        UNREACHABLE("an empty scope refuses nothing");
    if (words.refused.count) {
        *error = words.refused;
        return false;
    }
    for (uint32_t k = 1; k < file->components.count; k++) {
        struct ast_component *c = &file->components.at[k];
        const struct dials_uses *found = slice_dials_uses_map_get(words.uses, c->name);
        if (!found)
            continue;
        EACH (i, found->read) {
            const struct dials_runtime_dial *dial = &words.dials.runtime.at[*i];
            PUSH(&c->injects,
                 {dials_dial_read(dial->name), {true, dial_number_type(dial->span)}, dial->span});
        }
        EACH (i, found->write) {
            const struct dials_runtime_dial *dial = &words.dials.runtime.at[*i];
            struct type_expr value = dial_number_type(dial->span);
            struct type_expr action = {TYPE_EXPR_ACTION,
                                       .action = {{true, LIST_OF(struct type_expr_list, value)}, dial->span}};
            PUSH(&c->injects, {dials_dial_write(dial->name), {true, action}, dial->span});
        }
    }
    if (!file->components.count)
        return true;
    struct ast_component *root = &file->components.at[0];
    for (size_t i = 0; i < words.dials.runtime.count; i++) {
        const struct dials_runtime_dial *dial = &words.dials.runtime.at[i];
        dials_runtime_dial_declare(dial, root);
        if (dials_any_child_uses(file, words.uses, i, false))
            dials_runtime_dial_provide(dial, root, dials_dial_read(dial->name));
        if (dials_any_writes(words.uses, i))
            dials_runtime_dial_declare_setter(dial, root);
        if (dials_any_child_uses(file, words.uses, i, true))
            dials_runtime_dial_provide(dial, root, dials_dial_write(dial->name));
    }
    if (words.initial)
        dependencies_order_states(root);
    return true;
}

// dials.rs:512-571
// Give each `fn` that reads a dial, itself or through another, a parameter for it. The walk of the file then adds
// the arguments.
void dials_functions(struct ast_file *file, struct dials_words *words) {
    dials_words_at(words, DIALS_PLACE_FUNCTION);
    struct slice_slice_set_map calls = {};
    EACH (f, file->fns) {
        struct size_set reads = {};
        struct slice_set called = {};
        EACH (ep, expr_walk(&f->body)) {
            const struct expr *e = *ep;
            if (e->kind != EXPR_CALL)
                continue;
            slice_set_add(&called, e->call.name);
            if (!slice_equal(e->call.name, TEXT("dial")) || e->call.args.count != 1
                || e->call.args.at[0].kind != EXPR_STR || dials_words_own(words, e->call.name, e->call.span))
                continue;
            struct slice dial = e->call.args.at[0].str.text;
            struct size_option index = {};
            for (size_t i = 0; i < words->dials.runtime.count; i++) {
                if (slice_equal(words->dials.runtime.at[i].name, dial)) {
                    index = (struct size_option){true, i};
                    break;
                }
            }
            if (!index.some && words->dials.unreadable)
                index = dials_words_find(words, dial, e->call.span);
            if (index.some)
                size_set_add(&reads, index.value);
        }
        slice_slice_set_map_put(&calls, f->name, called);
        slice_size_set_map_put(&words->functions, f->name, reads);
    }
    // A `fn` reads what the `fn`s it calls read.
    bool grew = true;
    while (grew) {
        grew = false;
        EACH (call, calls) {
            struct size_set through = {};
            EACH (callee, call->value) {
                const struct size_set *callee_reads = slice_size_set_map_get(words->functions, *callee);
                if (callee_reads)
                    EACH (i, *callee_reads)
                        size_set_add(&through, *i);
            }
            struct size_set *reads = slice_size_set_map_get(words->functions, call->key);
            uint32_t before = reads->count;
            EACH (i, through)
                size_set_add(reads, *i);
            grew |= reads->count > before;
        }
    }
    struct slice_size_set_map kept = {};
    EACH (entry, words->functions)
        if (entry->value.count)
            slice_size_set_map_put(&kept, entry->key, entry->value);
    words->functions = kept;
    EACH (f, file->fns) {
        const struct size_set *reads = slice_size_set_map_get(words->functions, f->name);
        if (!reads)
            continue;
        slice_size_map_put(&words->parameters, f->name, f->params.count);
        EACH (i, *reads)
            PUSH(&f->params, {dials_dial_read(words->dials.runtime.at[*i].name),
                              {true, dial_number_type(f->span)},
                              f->span});
    }
}
