// contract/lower/src/var_tokens/bindings.rs
#include "../lower.h"

static bool bindings_reads_feeds_row(const struct bindings_reads *self, struct slice attr);
static void bindings_reads_pass_on(struct bindings_reads *self, const struct ast_node *node, size_t component,
                                   struct slice_list *bound);

// The names a binder binds, its list and then its index.
static struct slice_list binds_names(struct binds binds) {
    struct slice_list names = COPY(binds.names);
    if (binds.index.some)
        PUSH(&names, binds.index.value);
    return names;
}

static bool scoped_declares(void *context, struct slice name) {
    return slice_set_has(((const struct scoped *)context)->declared, name);
}

struct pass_record {
    struct bindings_reads *reads;
    const struct bindings_name *target;
};

static void pass_record_one(void *context, struct bindings_name key, bool result) {
    const struct pass_record *record = context;
    if (result)
        bindings_reads_record(record->reads, key, record->target, nullptr);
}

struct view_record {
    struct bindings_reads *reads;
    const struct ast_attr *style;
};

static void view_record_one(void *context, struct bindings_name key, bool result) {
    const struct view_record *record = context;
    bindings_reads_record(record->reads, key, nullptr, result ? record->style : nullptr);
}

static void view_note(struct bindings_reads *reads, const struct expr *expr, const struct ast_attr *style,
                      bool (*passes)(const struct expr *, size_t), size_t component,
                      struct slice_list *bound) {
    struct view_record record = {reads, style};
    bindings_references(expr, component, bound, style ? passes : nullptr, view_record_one, &record);
}

static void view_attrs(struct bindings_reads *reads, struct ast_attr_list attrs,
                       bool (*passes)(const struct expr *, size_t), size_t component,
                       struct slice_list *bound) {
    EACH (a, attrs) {
        bool style = tags_style(a->name) || bindings_reads_feeds_row(reads, a->name);
        view_note(reads, &a->value, style ? a : nullptr, passes, component, bound);
    }
}

// A value in `published_inputs` is the component it is written in, and the expression.
struct published_source {
    size_t id;
    const struct expr *expr;
};

LIST(published_source_list, struct published_source);
MAP(published_source_map, struct bindings_name, struct published_source_list, bindings_name_order);

static struct published_source_list published_single(size_t id, const struct expr *expr) {
    struct published_source_list list = {};
    PUSH(&list, ((struct published_source){id, expr}));
    return list;
}

static size_t published_component_count(const struct ast_file *file) {
    return file->components.count + file->members.some;
}

// Components are numbered in order, and the members block comes last.
static const struct ast_component *published_component(const struct ast_file *file, size_t id) {
    return id < file->components.count ? &file->components.at[id] : &file->members.value;
}

struct published_follow {
    struct published_source_map *sources;
    struct published_source_list *pending;
};

static void published_follow_one(void *context, struct bindings_name key, bool result) {
    struct published_follow *follow = context;
    (void)result;
    struct published_source_list values = {};
    if (published_source_map_remove(follow->sources, key, &values))
        EXTEND(follow->pending, values);
}

// bindings.rs:36-45
struct slice_option scoped_literal(const struct scoped *self, const struct expr *e) {
    if (e->kind == EXPR_STR || e->kind == EXPR_TEMPLATE)
        return scoped_reference(e, scoped_declares, (void *)self);
    struct expr_ref_list operands = expr_operands(e);
    for (uint32_t i = 0; i < operands.count; i++) {
        if (!bindings_carries(e, i))
            continue;
        struct slice_option found = scoped_literal(self, operands.at[i]);
        if (found.some)
            return found;
    }
    return (struct slice_option){};
}

// bindings.rs:49-60
void bindings_reads_record(struct bindings_reads *self, struct bindings_name source,
                           const struct bindings_name *binding, const struct ast_attr *style) {
    if (binding) {
        bindings_name_set_add(
            bindings_name_bindings_name_set_map_entry(&self->dependencies, *binding, nullptr), source);
    } else if (style) {
        bool fresh;
        struct ast_attr *kept = bindings_name_ast_attr_map_entry(&self->style, source, &fresh);
        if (fresh)
            *kept = ast_attr_clone(style);
    } else {
        bindings_name_set_add(&self->plain, source);
    }
}

// bindings.rs:62-100
void bindings_reads_propagate(struct bindings_reads *self) {
    // A binding is used exclusively for style if every consumer ultimately paints it.
    struct bindings_name_list pending = {};
    EACH (name, self->plain)
        PUSH(&pending, *name);
    while (pending.count) {
        struct bindings_name key = *POP(&pending);
        struct bindings_name_set *deps = bindings_name_bindings_name_set_map_get(self->dependencies, key);
        if (!deps)
            continue;
        EACH (dep, *deps)
            if (bindings_name_set_add(&self->plain, *dep))
                PUSH(&pending, *dep);
    }
    EACH (name, self->style)
        PUSH(&pending, name->key);
    while (pending.count) {
        struct bindings_name key = *POP(&pending);
        struct bindings_name_set *deps = bindings_name_bindings_name_set_map_get(self->dependencies, key);
        if (!deps)
            continue;
        EACH (dep, *deps) {
            if (!bindings_name_ast_attr_map_has(self->style, *dep)) {
                struct ast_attr value = ast_attr_clone(bindings_name_ast_attr_map_get(self->style, key));
                bindings_name_ast_attr_map_put(&self->style, *dep, value);
                PUSH(&pending, *dep);
            }
        }
    }
    EACH (name, self->dependencies)
        EACH (dep, name->value)
            PUSH(bindings_name_bindings_name_list_map_entry(&self->users, *dep, nullptr), name->key);
    EACH (name, self->variables)
        PUSH(&pending, name->key);
    while (pending.count) {
        struct bindings_name key = *POP(&pending);
        struct bindings_name_list *users = bindings_name_bindings_name_list_map_get(self->users, key);
        if (!users)
            continue;
        EACH (user, *users) {
            if (!bindings_name_slice_map_has(self->variables, *user)) {
                struct slice value = *bindings_name_slice_map_get(self->variables, key);
                bindings_name_slice_map_put(&self->variables, *user, value);
                PUSH(&pending, *user);
            }
        }
    }
    RETAIN(name, &self->style, bindings_name_slice_map_has(self->variables, name->key));
}

// bindings.rs:102-104
bool bindings_reads_passes(const struct bindings_reads *self, const struct expr *arg1, size_t arg2) {
    return self->scoped.some ? bindings_carries(arg1, arg2) : bindings_result_operand(arg1, arg2);
}

// bindings.rs:106-110
static bool bindings_reads_feeds_row(const struct bindings_reads *self, struct slice attr) {
    struct slice name;
    if (!self->scoped.some || !slice_strip_prefix(attr, TEXT("--"), &name))
        return false;
    return slice_set_has(self->scoped.value.read, name);
}

// bindings.rs:113-128
void bindings_reads_pass(struct bindings_reads *self, struct bindings_name target, const struct expr *value,
                         size_t component, struct slice_list *bound) {
    if (self->scoped.some) {
        struct slice_option name = scoped_literal(&self->scoped.value, value);
        if (name.some) {
            bool fresh;
            struct slice *kept = bindings_name_slice_map_entry(&self->variables, target, &fresh);
            if (fresh)
                *kept = name.value;
        }
    }
    struct pass_record record = {self, &target};
    bindings_references(value, component, bound, bindings_carries, pass_record_one, &record);
}

// bindings.rs:131-151
// Follow a component's arguments, and the names that a `let`, `for` or `match` binds.
static void bindings_reads_pass_on(struct bindings_reads *self, const struct ast_node *node, size_t component,
                                   struct slice_list *bound) {
    if (!self->scoped.some)
        return;
    const struct scoped *scoped = &self->scoped.value;
    if (node->kind == AST_NODE_USE) {
        size_t *target = slice_size_map_get(scoped->components, node->use.name);
        if (target) {
            size_t id = *target;
            EACH (a, node->use.args)
                bindings_reads_pass(self, (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {id, a->name}},
                                    &a->value, component, bound);
        }
        return;
    }
    struct expr_ref_list exprs = ast_node_exprs(node);
    EACH (child, ast_node_scoped_child_lists(node)) {
        struct slice_list names = binds_names(child->second);
        EACH (name, names)
            EACH (e, exprs)
                bindings_reads_pass(self,
                                    (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {component, *name}},
                                    *e, component, bound);
    }
}

// bindings.rs:154-162
bool bindings_result_operand(const struct expr *parent, size_t index) {
    switch (parent->kind) {
    case EXPR_TYPED:
    case EXPR_TEMPLATE:
        return true;
    case EXPR_BINARY:
        return parent->binary.op == BIN_OP_ADD;
    case EXPR_TERNARY:
    case EXPR_MATCH:
    case EXPR_ENUM_MATCH:
    case EXPR_LET:
        return index > 0;
    default:
        return false;
    }
}

// bindings.rs:165-171
bool bindings_carries(const struct expr *parent, size_t index) {
    switch (parent->kind) {
    case EXPR_TERNARY:
        return index > 0;
    case EXPR_BINARY:
        return parent->binary.op == BIN_OP_ADD;
    default:
        return true;
    }
}

// bindings.rs:173-199
void bindings_references(const struct expr *expr, size_t component, struct slice_list *bound,
                         bool (*result)(const struct expr *, size_t),
                         void (*f)(void *context, struct bindings_name, bool), void *context) {
    if (expr->kind == EXPR_IDENT && !slice_list_has(*bound, expr->ident.name))
        f(context, (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {component, expr->ident.name}},
          result != nullptr);
    else if (expr->kind == EXPR_CALL)
        f(context, (struct bindings_name){BINDINGS_NAME_FUNCTION, .function = expr->call.name},
          result != nullptr);
    struct expr_ref_binds_pair_list operands = expr_scoped_operands(expr);
    for (uint32_t i = 0; i < operands.count; i++) {
        const struct expr_ref_binds_pair *operand = &operands.at[i];
        uint32_t depth = bound->count;
        EXTEND(bound, binds_names(operand->second));
        bindings_references(operand->first, component, bound, result && result(expr, i) ? result : nullptr, f,
                            context);
        bound->count = depth;
    }
}

// bindings.rs:203-254
struct syntax_span_set bindings_published_inputs(const struct ast_file *file) {
    struct published_source_list pending = {};
    for (size_t id = 0; id < published_component_count(file); id++) {
        const struct ast_component *c = published_component(file, id);
        EACH (ref, ast_node_walk(c->view)) {
            const struct ast_node *node = *ref;
            if (node->kind != AST_NODE_ELEMENT)
                continue;
            EACH (a, node->element.attrs)
                if (dataset_custom(node->element.tag, a->name))
                    PUSH(&pending, ((struct published_source){id, &a->value}));
        }
    }
    struct syntax_span_set published = {};
    if (!pending.count)
        return published;

    struct slice_size_map ids = {};
    for (size_t id = 0; id < published_component_count(file); id++)
        slice_size_map_put(&ids, published_component(file, id)->name, id);
    struct published_source_map sources = {};
    EACH (f, file->fns)
        published_source_map_put(&sources,
                                 (struct bindings_name){BINDINGS_NAME_FUNCTION, .function = f->name},
                                 published_single(SIZE_MAX, &f->body));
    for (size_t id = 0; id < published_component_count(file); id++) {
        const struct ast_component *c = published_component(file, id);
        EACH (d, c->derives)
            published_source_map_put(&sources,
                                     (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {id, d->name}},
                                     published_single(id, &d->expr));
        EACH (ref, ast_node_walk(c->view)) {
            const struct ast_node *node = *ref;
            if (node->kind != AST_NODE_USE)
                continue;
            size_t *target = slice_size_map_get(ids, node->use.name);
            if (!target)
                continue;
            size_t callee = *target;
            EACH (a, node->use.args) {
                struct published_source_list *list = published_source_map_entry(
                    &sources, (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {callee, a->name}},
                    nullptr);
                PUSH(list, ((struct published_source){id, &a->value}));
            }
        }
    }

    while (pending.count) {
        struct published_source current = *POP(&pending);
        syntax_span_set_add(&published, expr_span(current.expr));
        struct slice_list bound = {};
        struct published_follow follow = {&sources, &pending};
        bindings_references(current.expr, current.id, &bound, nullptr, published_follow_one, &follow);
    }
    return published;
}

// bindings.rs:256-298
void bindings_view(struct ast_node_list nodes, size_t component, struct slice_list *bound,
                   struct bindings_reads *reads) {
    bool (*passes)(const struct expr *, size_t) =
        reads->scoped.some ? bindings_carries : bindings_result_operand;
    EACH (node, nodes) {
        bindings_reads_pass_on(reads, node, component, bound);
        if (node->kind == AST_NODE_ELEMENT) {
            EACH (e, node->element.positional)
                view_note(reads, e, nullptr, passes, component, bound);
            view_attrs(reads, node->element.attrs, passes, component, bound);
        } else if (node->kind == AST_NODE_WITH_STYLE) {
            view_attrs(reads, node->with_style.attrs, passes, component, bound);
        } else {
            struct expr_ref_list exprs = ast_node_exprs(node);
            EACH (e, exprs)
                view_note(reads, *e, nullptr, passes, component, bound);
        }
        EACH (child, ast_node_scoped_child_lists(node)) {
            uint32_t depth = bound->count;
            if (!reads->scoped.some || node->kind == AST_NODE_USE)
                EXTEND(bound, binds_names(child->second));
            bindings_view(child->first, component, bound, reads);
            bound->count = depth;
        }
    }
}

// bindings.rs:301-344
void var_tokens_bindings_statements(struct stmt_list *items,
                                    void (*f)(void *context, struct slice_option, struct expr *),
                                    void *context) {
    EACH (stmt, *items) {
        if (stmt->kind == STMT_SEND && stmt->send.key.some)
            f(context, (struct slice_option){}, &stmt->send.key.value);
        switch (stmt->kind) {
        case STMT_LET:
            f(context, (struct slice_option){}, &stmt->let.expr);
            break;
        case STMT_ASSIGN:
            f(context, (struct slice_option){true, stmt->assign.target}, &stmt->assign.expr);
            break;
        case STMT_COMMAND:
            EACH (e, stmt->command.args)
                f(context, (struct slice_option){}, e);
            break;
        case STMT_SEND:
            EACH (e, stmt->send.args)
                f(context, (struct slice_option){}, e);
            break;
        case STMT_IF:
            f(context, (struct slice_option){}, &stmt->if_.cond);
            var_tokens_bindings_statements(&stmt->if_.then, f, context);
            var_tokens_bindings_statements(&stmt->if_.otherwise, f, context);
            break;
        case STMT_MATCH:
            f(context, (struct slice_option){}, &stmt->match.subject);
            var_tokens_bindings_statements(&stmt->match.some.second, f, context);
            var_tokens_bindings_statements(&stmt->match.none, f, context);
            break;
        case STMT_MATCH_ARMS:
            f(context, (struct slice_option){}, &stmt->match_arms.subject);
            EACH (arm, stmt->match_arms.arms)
                var_tokens_bindings_statements(&arm->body, f, context);
            break;
        case STMT_CALL:
            var_tokens_bindings_statements(&stmt->call.body, f, context);
            break;
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}
