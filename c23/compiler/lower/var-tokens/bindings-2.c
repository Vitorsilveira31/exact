// contract/lower/src/var_tokens/bindings.rs
#include "../lower.h"

static void bindings_extra_reads(const struct ast_component *c, size_t id, struct bindings_reads *reads);
static void bindings_specialize(struct expr *e, size_t id, struct slice_list *bound,
                                struct bindings_name_slice_slice_map_map changes);
static void bindings_specialize_view(struct ast_node_list *nodes, size_t id, struct slice_list *bound,
                                     struct bindings_name_slice_slice_map_map changes);
static struct bindings_reads bindings_scoped_reads(struct ast_file *file, struct slice_set declared,
                                                   struct slice_set read);

static size_t bindings_component_count(const struct ast_file *file) {
    return file->components.count + file->members.some;
}

// Components are numbered in order, and the members block comes last.
static struct ast_component *bindings_component_at(struct ast_file *file, size_t id) {
    return id < file->components.count ? &file->components.at[id] : &file->members.value;
}

// The names a binder binds, its list and then its index.
static struct slice_list bindings_binds_names(struct binds binds) {
    struct slice_list names = COPY(binds.names);
    if (binds.index.some)
        PUSH(&names, binds.index.value);
    return names;
}

// A visitor of one component's expressions, with the name each one is bound to.
struct bindings_local_visit {
    void (*visit)(void *context, size_t, struct bindings_name_option, struct expr *);
    void *context;
    size_t id;
};

static void bindings_local_one(void *context, struct slice_option name, struct expr *e) {
    const struct bindings_local_visit *self = context;
    struct bindings_name_option key = {};
    if (name.some) {
        key.some = true;
        key.value = (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {self->id, name.value}};
    }
    self->visit(self->context, self->id, key, e);
}

// bindings.rs:346-369
void bindings(struct ast_file *file,
              void (*visit)(void *context, size_t, struct bindings_name_option, struct expr *),
              void *context) {
    EACH (f, file->fns)
        visit(context, SIZE_MAX,
              (struct bindings_name_option){true, {BINDINGS_NAME_FUNCTION, .function = f->name}}, &f->body);
    size_t count = bindings_component_count(file);
    for (size_t id = 0; id < count; id++) {
        struct ast_component *c = bindings_component_at(file, id);
        struct bindings_local_visit local = {visit, context, id};
        EACH (b, c->states)
            bindings_local_one(&local, (struct slice_option){true, b->name}, &b->expr);
        EACH (b, c->derives)
            bindings_local_one(&local, (struct slice_option){true, b->name}, &b->expr);
        EACH (a, c->actions)
            var_tokens_bindings_statements(&a->body, bindings_local_one, &local);
    }
}

// bindings.rs:371-386
static void bindings_extra_read_one(void *context, struct bindings_name source, bool result) {
    (void)result;
    bindings_reads_record(context, source, nullptr, nullptr);
}

static void bindings_extra_read(struct bindings_reads *reads, const struct expr *e, size_t id) {
    struct slice_list bound = {};
    bindings_references(e, id, &bound, nullptr, bindings_extra_read_one, reads);
}

static void bindings_extra_reads(const struct ast_component *c, size_t id, struct bindings_reads *reads) {
    struct ast_binding_ref_list providers = ast_component_provider_bindings(c);
    EACH (b, providers)
        bindings_extra_read(reads, &(*b)->expr, id);
    EACH (r, c->resources) {
        EACH (e, r->args)
            bindings_extra_read(reads, e, id);
        if (r->gate.some)
            bindings_extra_read(reads, &r->gate.value, id);
    }
    EACH (p, c->states)
        if (ast_component_persists(c, p->name))
            bindings_name_set_add(&reads->plain,
                                  (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {id, p->name}});
}

// bindings.rs:392-439
static struct expr bindings_css_read(struct syntax_span span) {
    return (struct expr){EXPR_IDENT, .ident = {TEXT("$css"), span}};
}

static struct expr bindings_text(struct slice text, struct syntax_span span) {
    return (struct expr){EXPR_STR, .str = {text, span}};
}

static void bindings_specialize(struct expr *e, size_t id, struct slice_list *bound,
                                struct bindings_name_slice_slice_map_map changes) {
    struct bindings_name key = {};
    bool keyed = false;
    if (e->kind == EXPR_IDENT && !slice_list_has(*bound, e->ident.name)) {
        key = (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {id, e->ident.name}};
        keyed = true;
    } else if (e->kind == EXPR_CALL) {
        key = (struct bindings_name){BINDINGS_NAME_FUNCTION, .function = e->call.name};
        keyed = true;
    }
    struct slice_slice_map *values = keyed ? bindings_name_slice_slice_map_map_get(changes, key) : nullptr;
    if (values) {
        struct syntax_span span = expr_span(e);
        struct expr body = bindings_css_read(span);
        EACH (entry, *values) {
            struct expr test = {EXPR_BINARY, .binary = {.op = BIN_OP_EQ,
                                                        .left = BOX(bindings_css_read(span)),
                                                        .right = BOX(bindings_text(entry->key, span)),
                                                        .span = span}};
            body = (struct expr){EXPR_TERNARY, .ternary = {.condition = BOX(test),
                                                           .yes = BOX(bindings_text(entry->value, span)),
                                                           .no = BOX(body),
                                                           .span = span}};
        }
        struct expr value = REPLACE(e, (struct expr){EXPR_NONE, .none = span});
        *e = (struct expr){
            EXPR_LET, .let = {.name = TEXT("$css"), .value = BOX(value), .body = BOX(body), .span = span}};
        return;
    }
    struct expr_ref_list operands = expr_operands(e);
    struct expr_mut_binds_pair_list children = expr_scoped_operands_mut(e);
    uint32_t count = children.count < operands.count ? children.count : operands.count;
    for (uint32_t i = 0; i < count; i++) {
        if (!bindings_result_operand(e, i))
            continue;
        struct expr_mut_binds_pair *child = &children.at[i];
        uint32_t depth = bound->count;
        EXTEND(bound, bindings_binds_names(child->second));
        bindings_specialize(child->first, id, bound, changes);
        bound->count = depth;
    }
}

// bindings.rs:441-455
static void bindings_specialize_view(struct ast_node_list *nodes, size_t id, struct slice_list *bound,
                                     struct bindings_name_slice_slice_map_map changes) {
    EACH (n, *nodes) {
        struct ast_attr_list *attrs = nullptr;
        if (n->kind == AST_NODE_ELEMENT)
            attrs = &n->element.attrs;
        else if (n->kind == AST_NODE_WITH_STYLE)
            attrs = &n->with_style.attrs;
        if (attrs) {
            EACH (a, *attrs)
                if (tags_style(a->name))
                    bindings_specialize(&a->value, id, bound, changes);
        }
        struct ast_node_list_mut_binds_pair_list children = ast_node_scoped_child_lists_mut(n);
        EACH (child, children) {
            uint32_t depth = bound->count;
            EXTEND(bound, bindings_binds_names(child->second));
            bindings_specialize_view(child->first, id, bound, changes);
            bound->count = depth;
        }
    }
}

// bindings.rs:458-484
// Follow each element property reference through props, bindings and binders.
static void bindings_pass_one(void *context, size_t id, struct bindings_name_option key, struct expr *e) {
    if (!key.some)
        return;
    struct slice_list bound = {};
    bindings_reads_pass(context, key.value, e, id, &bound);
}

static struct bindings_reads bindings_scoped_reads(struct ast_file *file, struct slice_set declared,
                                                   struct slice_set read) {
    size_t count = bindings_component_count(file);
    struct slice_size_map components = {};
    for (size_t id = 0; id < count; id++)
        slice_size_map_put(&components, bindings_component_at(file, id)->name, id);
    struct bindings_reads reads = {};
    reads.scoped = (struct scoped_option){true, {components, declared, read}};
    for (size_t id = 0; id < count; id++) {
        const struct ast_component *c = bindings_component_at(file, id);
        EACH (p, c->props) {
            const struct expr *value = ast_file_prop_default(file, c->name, p->name);
            if (value) {
                struct slice_list bound = {};
                bindings_reads_pass(&reads,
                                    (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {id, p->name}},
                                    value, id, &bound);
            }
        }
        struct slice_list bound = {};
        bindings_view(c->view, id, &bound, &reads);
    }
    bindings(file, bindings_pass_one, &reads);
    bindings_reads_propagate(&reads);
    return reads;
}

// bindings.rs:487-494
struct size_set bindings_holders(const struct ast_file *file, struct slice_set properties) {
    struct ast_file copy = ast_file_clone(file);
    struct bindings_reads reads = bindings_scoped_reads(&copy, properties, properties);
    struct size_set held = {};
    EACH (entry, reads.variables)
        if (entry->key.kind == BINDINGS_NAME_LOCAL)
            size_set_add(&held, entry->key.local.first);
    return held;
}

// bindings.rs:498-557
struct bindings_input_check {
    const struct bindings_reads *reads;
    struct slice_list names;
    struct rewritten *out;
};

struct bindings_input_held {
    const struct bindings_reads *reads;
    struct slice_option held;
};

static void bindings_input_held_one(void *context, struct bindings_name key, bool result) {
    struct bindings_input_held *self = context;
    if (self->held.some || !result)
        return;
    struct slice *name = bindings_name_slice_map_get(self->reads->variables, key);
    if (name)
        self->held = (struct slice_option){true, *name};
}

static void bindings_input_check_one(const struct bindings_input_check *self,
                                     const struct bindings_name *target, const struct expr *e, size_t id,
                                     bool stored) {
    const struct ast_attr *row = bindings_name_ast_attr_map_get(self->reads->style, *target);
    if (!row)
        return;
    struct bindings_input_held held = {self->reads, {}};
    if (self->reads->scoped.some)
        held.held = scoped_literal(&self->reads->scoped.value, e);
    if (stored) {
        struct slice_list bound = {};
        bindings_references(e, id, &bound, bindings_carries, bindings_input_held_one, &held);
    }
    if (!held.held.some)
        return;
    struct slice name = held.held.value;
    struct slice place = {};
    if (id < self->names.count)
        place = format(" in `{}`", self->names.at[id]);
    struct lower_error error = {
        TEXT("lower-attr-value"),
        format("`{}` receives `var(--{})` from a stored value{}, which has no element to read `--{}` from. "
               "Write "
               "`var(--{})` in the style row or pass it as a component argument.",
               row->name, name, place, name, name),
        expr_span(e),
    };
    PUSH(&self->out->refused, error);
}

struct bindings_input_visit {
    struct bindings_input_check check;
    struct bindings_name_set states;
};

static void bindings_input_visit_one(void *context, size_t id, struct bindings_name_option key,
                                     struct expr *e) {
    const struct bindings_input_visit *self = context;
    if (key.some)
        bindings_input_check_one(&self->check, &key.value, e, id,
                                 bindings_name_set_has(self->states, key.value));
}

void bindings_check_scoped_inputs(struct ast_file *file, const struct var_tokens_tokens *tokens,
                                  struct rewritten *out) {
    if (!tokens->properties.count)
        return;
    struct slice_set declared = {};
    EACH (entry, tokens->properties)
        slice_set_add(&declared, entry->key);
    struct bindings_reads reads = bindings_scoped_reads(file, declared, properties_new(file).used);
    if (!reads.style.count)
        return;
    size_t count = bindings_component_count(file);
    struct bindings_input_visit visit = {};
    visit.check = (struct bindings_input_check){&reads, {}, out};
    for (size_t id = 0; id < count; id++) {
        PUSH(&visit.check.names, ast_component_declared_name(bindings_component_at(file, id)));
        const struct ast_component *c = bindings_component_at(file, id);
        EACH (s, c->states)
            bindings_name_set_add(&visit.states,
                                  (struct bindings_name){BINDINGS_NAME_LOCAL, .local = {id, s->name}});
    }
    for (size_t id = 0; id < count; id++) {
        const struct ast_component *c = bindings_component_at(file, id);
        EACH (ref, ast_node_walk(c->view)) {
            const struct ast_node *node = *ref;
            if (node->kind == AST_NODE_USE)
                continue;
            struct ast_node_list_binds_pair_list children = ast_node_scoped_child_lists(node);
            struct expr_ref_list exprs = ast_node_exprs(node);
            EACH (child, children) {
                EACH (name, bindings_binds_names(child->second)) {
                    struct bindings_name target = {BINDINGS_NAME_LOCAL, .local = {id, *name}};
                    EACH (e, exprs)
                        bindings_input_check_one(&visit.check, &target, *e, id, true);
                }
            }
        }
    }
    bindings(file, bindings_input_visit_one, &visit);
}

// bindings.rs:559-651
static bool rewrite_any_span(void *context, struct syntax_span span) {
    (void)context;
    (void)span;
    return true;
}

static void rewrite_declare_one(void *context, size_t id, struct bindings_name_option key, struct expr *e) {
    (void)id;
    struct bindings_reads *reads = context;
    if (key.some && var_tokens_mentions(e, rewrite_any_span, nullptr))
        bindings_name_slice_map_put(&reads->variables, key.value, (struct slice){});
}

struct rewrite_source {
    struct bindings_reads *reads;
    struct bindings_name_option key;
};

static void rewrite_source_one(void *context, struct bindings_name source, bool result) {
    const struct rewrite_source *self = context;
    const struct bindings_name *binding = self->key.some && result ? &self->key.value : nullptr;
    bindings_reads_record(self->reads, source, binding, nullptr);
}

static void rewrite_reads_one(void *context, size_t id, struct bindings_name_option key, struct expr *e) {
    struct rewrite_source source = {context, key};
    struct slice_list bound = {};
    bindings_references(e, id, &bound, bindings_result_operand, rewrite_source_one, &source);
}

struct rewrite_values {
    const struct bindings_reads *reads;
    const struct var_tokens_tokens *tokens;
    struct rewritten *out;
    struct bindings_name_slice_slice_map_map *changes;
};

static void rewrite_values_one(void *context, size_t id, struct bindings_name_option key, struct expr *e) {
    (void)id;
    const struct rewrite_values *self = context;
    if (!key.some)
        return;
    const struct bindings_name *k = &key.value;
    const struct ast_attr *attr = bindings_name_ast_attr_map_get(self->reads->style, *k);
    if (!attr)
        return;
    if (!var_tokens_mentions(e, rewrite_any_span, nullptr))
        return;
    struct expr next = expr_clone(e);
    struct var_tokens_why_slice_syntax_span_triple_option failed = {};
    var_tokens_value(&next, self->tokens, VAR_TOKENS_MODE_ROW, self->out, &failed);
    if (failed.some) {
        struct lower_error error = var_tokens_refusal(attr, failed.value.first, failed.value.second,
                                                      failed.value.third, self->tokens);
        PUSH(&self->out->refused, error);
    } else if (!bindings_name_set_has(self->reads->plain, *k)) {
        *e = next;
    } else {
        struct expr_ref_list raw = expr_walk(e);
        struct expr_ref_list css = expr_walk(&next);
        uint32_t count = raw.count < css.count ? raw.count : css.count;
        for (uint32_t i = 0; i < count; i++) {
            const struct expr *a = raw.at[i];
            const struct expr *b = css.at[i];
            if (a->kind == EXPR_STR && b->kind == EXPR_STR && !slice_equal(a->str.text, b->str.text)) {
                struct slice_slice_map *values =
                    bindings_name_slice_slice_map_map_entry(self->changes, *k, nullptr);
                slice_slice_map_put(values, a->str.text, b->str.text);
            }
        }
    }
}

struct rewrite_specialize {
    const struct bindings_reads *reads;
    struct bindings_name_slice_slice_map_map changes;
};

static void rewrite_specialize_one(void *context, size_t id, struct bindings_name_option key,
                                   struct expr *e) {
    const struct rewrite_specialize *self = context;
    if (key.some && bindings_name_ast_attr_map_has(self->reads->style, key.value)
        && !bindings_name_set_has(self->reads->plain, key.value)) {
        struct slice_list bound = {};
        bindings_specialize(e, id, &bound, self->changes);
    }
}

void bindings_rewrite(struct ast_file *file, const struct var_tokens_tokens *tokens, struct rewritten *out) {
    struct bindings_reads reads = {};
    bindings(file, rewrite_declare_one, &reads);
    if (!reads.variables.count)
        return;
    bindings(file, rewrite_reads_one, &reads);
    size_t count = bindings_component_count(file);
    for (size_t id = 0; id < count; id++) {
        const struct ast_component *c = bindings_component_at(file, id);
        struct slice_list bound = {};
        bindings_view(c->view, id, &bound, &reads);
        bindings_extra_reads(c, id, &reads);
    }
    bindings_reads_propagate(&reads);

    struct bindings_name_slice_slice_map_map changes = {};
    struct rewrite_values values = {&reads, tokens, out, &changes};
    bindings(file, rewrite_values_one, &values);
    if (!changes.count)
        return;

    struct bindings_name_list queue = {};
    EACH (entry, changes)
        PUSH(&queue, entry->key);
    while (queue.count) {
        struct bindings_name key = *POP(&queue);
        struct bindings_name_list *users = bindings_name_bindings_name_list_map_get(reads.users, key);
        if (!users)
            continue;
        EACH (user, *users) {
            if (bindings_name_set_has(reads.plain, *user)
                && bindings_name_ast_attr_map_has(reads.style, *user)) {
                struct slice_slice_map incoming =
                    slice_slice_map_clone(*bindings_name_slice_slice_map_map_get(changes, key));
                struct slice_slice_map *target =
                    bindings_name_slice_slice_map_map_entry(&changes, *user, nullptr);
                uint32_t before = target->count;
                EACH (entry, incoming)
                    slice_slice_map_put(target, entry->key, entry->value);
                if (target->count != before)
                    PUSH(&queue, *user);
            }
        }
    }

    struct rewrite_specialize specialize = {&reads, changes};
    bindings(file, rewrite_specialize_one, &specialize);
    for (size_t id = 0; id < count; id++) {
        struct ast_component *c = bindings_component_at(file, id);
        struct slice_list bound = {};
        bindings_specialize_view(&c->view, id, &bound, changes);
    }
}
