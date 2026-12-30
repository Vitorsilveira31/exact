// contract/lower/src/var_tokens/scoped.rs
#include "../lower.h"

// The calls of `text`, each read with a fresh quote state, as `calls(text, false, &mut None)`.
static struct var_tokens_found_list scoped_calls(struct slice text) {
    struct scalar_option quote = {};
    return var_tokens_calls(text, false, &quote);
}

// Visit each `var(` name of `s`, then the calls in its fallbacks, the last found first.
static void scoped_scan(void (*visit)(void *context, struct slice), void *context, struct slice s) {
    struct var_tokens_found_list pending = scoped_calls(s);
    while (pending.count) {
        struct var_tokens_found call = *POP(&pending);
        if (call.kind != VAR_TOKENS_FOUND_CALL)
            continue;
        visit(context, call.call.name);
        if (call.call.fallback.some)
            EXTEND(&pending, scoped_calls(call.call.fallback.value));
    }
}

static void scoped_add_name(void *context, struct slice name) {
    struct slice_list *names = context;
    PUSH(names, name);
}

// Where the names that a `--` property's value reads are recorded: under the property's name.
struct scoped_dependency {
    struct slice_slice_list_map *map;
    struct slice name;
};

static void scoped_add_dependency(void *context, struct slice reference) {
    struct scoped_dependency *dependency = context;
    struct slice_list *list = slice_slice_list_map_entry(dependency->map, dependency->name, nullptr);
    PUSH(list, reference);
}

static void scoped_style_references(struct slice_list *pending, struct style_decl_list styles) {
    EACH (style, styles)
        EACH (a, style->attrs)
            scoped_references(&a->value, scoped_add_name, pending);
}

// The attributes of an element, an inherited style block or a component use.
static bool scoped_node_attrs(const struct ast_node *node, struct ast_attr_list *attrs) {
    if (node->kind == AST_NODE_ELEMENT)
        *attrs = node->element.attrs;
    else if (node->kind == AST_NODE_WITH_STYLE)
        *attrs = node->with_style.attrs;
    else if (node->kind == AST_NODE_USE)
        *attrs = node->use.args;
    else
        return false;
    return true;
}

static bool scoped_used_name(void *context, struct slice name) {
    const struct properties *p = context;
    return slice_set_has(p->used, name);
}

static bool scoped_reads_used(struct properties *p, const struct expr *e) {
    return scoped_reference(e, scoped_used_name, p).some;
}

// Whether one attribute of a node reads a used property, is a `class` of a class-reading style, or
// is a `--` row of a slot's component.
static bool scoped_placed_attr(struct properties *p, bool classes, bool slot, const struct ast_attr *a) {
    struct slice name = {};
    return scoped_reads_used(p, &a->value) || (classes && slice_is(a->name, "class"))
           || (slot && slice_strip_prefix(a->name, TEXT("--"), &name) && slice_set_has(p->used, name));
}

static bool scoped_always(void *context, struct slice name) {
    (void)context;
    (void)name;
    return true;
}

static bool scoped_not_host_property(void *context, struct slice name) {
    (void)context;
    return !var_tokens_host_property(name);
}

// A property takes a name directly only when the name is bound at depth zero: an item, index or
// binding of an enclosing region frame is not taken.
static bool scoped_direct_ok(struct ref r) {
    return !((r.kind == REF_ITEM && r.item >= 1) || (r.kind == REF_INDEX && r.index >= 1)
             || (r.kind == REF_BOUND && r.bound >= 1));
}

static struct scoped_property scoped_bound(struct expr value, struct types_ty ty) {
    return (struct scoped_property){.kind = SCOPED_PROPERTY_BOUND, .bound = {value, ty}};
}

static struct scoped_property scoped_pending_property(const struct expr *value,
                                                      const struct types_scope *scope, struct u32_option arm,
                                                      uint32_t instance, uint16_t locals) {
    struct scoped_pending *pending = NEW(struct scoped_pending);
    *pending = (struct scoped_pending){.value = expr_clone(value),
                                       .scope = types_scope_clone(scope),
                                       .arm = arm,
                                       .instance = instance,
                                       .locals = locals};
    return (struct scoped_property){.kind = SCOPED_PROPERTY_PENDING, .pending = pending};
}

// The first name that `matches` accepts.
struct scoped_first {
    bool (*matches)(void *context, struct slice name);
    void *context;
    struct slice_option found;
};

static void scoped_first_match(void *context, struct slice name) {
    struct scoped_first *first = context;
    if (first->matches(first->context, name) && !first->found.some)
        first->found = (struct slice_option){true, name};
}

static void scoped_declare_component(struct var_tokens_tokens *self, const struct ast_component *c) {
    EACH (np, ast_node_walk(c->view)) {
        const struct ast_node *node = *np;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        EACH (a, node->element.attrs) {
            if (!dataset_custom(node->element.tag, a->name))
                continue;
            bool fresh = false;
            struct slice_syntax_span_pair *entry = slice_slice_syntax_span_pair_map_entry(
                &self->properties, slice_range(a->name, 2, a->name.length), &fresh);
            if (fresh)
                *entry = (struct slice_syntax_span_pair){ast_component_declared_name(c), a->span};
        }
    }
}

// Index all source units before rewriting any row. An imported component
// can supply the property that shadows a design token in its caller.
// scoped.rs:14-26
void var_tokens_tokens_declare_elements(struct var_tokens_tokens *self, const struct ast_file *file) {
    EACH (c, file->components)
        scoped_declare_component(self, c);
    if (file->members.some)
        scoped_declare_component(self, &file->members.value);
}

// scoped.rs:29-54
void scoped_references(const struct expr *e, void (*visit)(void *context, struct slice), void *context) {
    EACH (slot, expr_walk(e)) {
        const struct expr *part = *slot;
        if (part->kind == EXPR_STR) {
            scoped_scan(visit, context, part->str.text);
        } else if (part->kind == EXPR_TEMPLATE) {
            EACH (p, part->template.parts)
                if (p->kind == TEMPLATE_PART_TEXT)
                    scoped_scan(visit, context, p->text);
        }
    }
}

// The first property that `e` names and `matches` accepts.
// scoped.rs:57-65
struct slice_option scoped_reference(const struct expr *e, bool (*matches)(void *context, struct slice),
                                     void *context) {
    struct scoped_first first = {matches, context, {}};
    scoped_references(e, scoped_first_match, &first);
    return first.found;
}

// scoped.rs:92-141
struct properties properties_new(const struct ast_file *file) {
    struct properties p = {};
    struct var_tokens_tokens tokens = {};
    var_tokens_tokens_declare_elements(&tokens, file);
    p.declarations = tokens.properties;
    if (!p.declarations.count)
        return p;
    struct slice_slice_list_map dependencies = {};
    struct slice_list pending = {};
    scoped_style_references(&pending, file->styles);
    scoped_style_references(&pending, file->decorations);
    scoped_style_references(&pending, file->atoms);
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (vnext) {
        EACH (entry, vnext->prop_defaults)
            scoped_references(&entry->value, scoped_add_name, &pending);
    }
    EACH (c, file->components) {
        EACH (np, ast_node_walk(c->view)) {
            const struct ast_node *node = *np;
            struct ast_attr_list attrs = {};
            if (!scoped_node_attrs(node, &attrs))
                continue;
            bool use = node->kind == AST_NODE_USE;
            EACH (a, attrs) {
                struct slice name = {};
                if (slice_strip_prefix(a->name, TEXT("--"), &name)) {
                    struct scoped_dependency dependency = {&dependencies, name};
                    scoped_references(&a->value, scoped_add_dependency, &dependency);
                } else if (tags_style(a->name) || use) {
                    scoped_references(&a->value, scoped_add_name, &pending);
                }
            }
        }
    }
    while (pending.count) {
        struct slice name = *POP(&pending);
        if (slice_set_add(&p.references, name)
            && slice_slice_syntax_span_pair_map_has(p.declarations, name)) {
            struct slice_list deps = {};
            slice_slice_list_map_remove(&dependencies, name, &deps);
            EXTEND(&pending, deps);
            slice_set_add(&p.used, name);
        }
    }
    return p;
}

// A body compiled away from its caller cannot see a declaration around its use.
// scoped.rs:145-182
struct slice_set scoped_placed(const struct ast_file *file) {
    struct properties p = properties_new(file);
    if (!p.used.count)
        return (struct slice_set){};
    struct slice_set placed = {};
    // A prop can pass the reference on to another component.
    EACH (id, bindings_holders(file, p.used)) {
        if (*id < file->components.count)
            slice_set_add(&placed, file->components.at[*id].name);
    }
    bool classes = false;
    EACH (style, file->styles)
        EACH (a, style->attrs)
            classes = classes || scoped_reads_used(&p, &a->value);
    EACH (c, file->components) {
        bool slot = components_frames_has_children_slot(c);
        EACH (np, ast_node_walk(c->view)) {
            const struct ast_node *node = *np;
            if (node->kind != AST_NODE_ELEMENT && node->kind != AST_NODE_WITH_STYLE)
                continue;
            struct ast_attr_list attrs =
                node->kind == AST_NODE_ELEMENT ? node->element.attrs : node->with_style.attrs;
            bool holds = false;
            EACH (a, attrs)
                holds = holds || scoped_placed_attr(&p, classes, slot, a);
            if (holds) {
                slice_set_add(&placed, c->name);
                break;
            }
        }
    }
    return placed;
}

// scoped.rs:185-253
bool lower_lowerer_property_scope(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs,
                                  const struct types_scope *scope, struct u32_option arm, uint16_t locals,
                                  struct types_scope **out, struct lower_error *error) {
    *out = nullptr;
    if (!self->sharing.properties.declarations.count)
        return true;
    struct slice_scoped_property_map frame = {};
    struct slice_ref_types_ty_triple_list names = {};
    EACH (a, attrs) {
        if (!dataset_custom(tag, a->name))
            continue;
        struct slice name = slice_range(a->name, 2, a->name.length);
        struct syntax_span span = expr_span(&a->value);
        if (!slice_set_has(self->sharing.properties.used, name))
            continue;
        if (a->value.kind != EXPR_STR && scoped_reference(&a->value, scoped_not_host_property, nullptr).some)
            return error_err(
                TEXT("lower-attr-value"),
                format("A style row reads `--{}`. Write its `var()` reference in a string literal, "
                       "not in a computed value.",
                       name),
                span, error);
        size_t depth = self->sharing.properties.stack.count;
        struct slice key = format("$css{}_{}", depth, name);
        struct scoped_property entry = {};
        if (a->value.kind == EXPR_STR || a->value.kind == EXPR_NUMBER || a->value.kind == EXPR_NONE) {
            entry = scoped_bound(expr_clone(&a->value), (struct types_ty){.kind = TYPES_TY_UNKNOWN});
        } else {
            struct ref_types_ty_ref_pair_option direct = {};
            if (a->value.kind == EXPR_IDENT)
                direct = types_scope_lookup(scope, a->value.ident.name);
            if (direct.some && scoped_direct_ok(direct.value.first)) {
                struct types_ty ty = types_ty_clone(direct.value.second);
                PUSH(&names, {key, direct.value.first, ty});
                entry = scoped_bound((struct expr){.kind = EXPR_IDENT, .ident = {key, span}}, ty);
            } else {
                entry = scoped_pending_property(&a->value, scope, arm, self->sharing.instance, locals);
            }
        }
        slice_scoped_property_map_put(&frame, name, entry);
    }
    if (!frame.count)
        return true;
    PUSH(&self->sharing.properties.stack, frame);
    struct types_scope *inner = NEW(struct types_scope);
    *inner = types_scope_clone(scope);
    types_scope_push(inner, names);
    *out = inner;
    return true;
}

// A child's state starts after the root derives. Compute a value that reads one where a row reads it.
// scoped.rs:257-279
void lower_lowerer_unsettle_late_properties(struct lower_lowerer *self) {
    struct u32_list settled = TAKE(&self->sharing.properties.settled);
    EACH (row, settled) {
        const struct plan *plan = plan_builder_plan(&self->b);
        struct u32_list pending = {};
        PUSH(&pending, *row);
        struct u32_set seen = {};
        bool late = false;
        while (pending.count) {
            uint32_t id = *POP(&pending);
            if (!u32_set_add(&seen, id))
                continue;
            struct u8_list code = plan_code_at(plan, plan_derive(plan, id)->body);
            EACH (r, bytecode_instructions(code)) {
                if (!r->ok)
                    continue;
                const struct bytecode_instruction *i = &r->value;
                if (i->op == OPCODE_LOAD_SLOT)
                    late = late || plan->slots.at[i->args.at[0]].late;
                else if (i->op == OPCODE_LOAD_DERIVE)
                    PUSH(&pending, (uint32_t)i->args.at[0]);
            }
        }
        if (late)
            plan_builder_set_derive_unsettled(&self->b, *row, (struct u32_option){});
    }
}

// scoped.rs:281-283
void lower_lowerer_pop_properties(struct lower_lowerer *self) {
    POP(&self->sharing.properties.stack);
}

// scoped.rs:285-327
bool lower_lowerer_resolve_properties(struct lower_lowerer *self, struct slice tag,
                                      struct ast_attr_list *attrs, const struct types_scope *scope,
                                      struct types_scope **out, struct lower_error *error) {
    *out = nullptr;
    if (!self->sharing.properties.used.count)
        return true;
    size_t end = self->sharing.properties.stack.count;
    struct scoped_resolver resolver = {.lower = self};
    // `Cow::to_mut` of the attributes: the list is copied before its first change.
    bool owned = false;
    for (uint32_t i = 0; i < attrs->count; i++) {
        if (dataset_custom(tag, attrs->at[i].name)) {
            if (resolver.lower->cx.web_target && end > 0) {
                struct expr_types_ty_pair_option found = {};
                TRY(scoped_resolver_property(&resolver, end - 1,
                                             slice_range(attrs->at[i].name, 2, attrs->at[i].name.length),
                                             &found, error));
                if (found.some && found.value.first.kind == EXPR_IDENT) {
                    struct lower_error_option refused = dataset_refused(&attrs->at[i]);
                    if (refused.some) {
                        *error = refused.value;
                        return false;
                    }
                    if (!owned) {
                        *attrs = ast_attr_list_clone(*attrs);
                        owned = true;
                    }
                    attrs->at[i].value = found.value.first;
                }
            }
        } else if (tags_style(attrs->at[i].name)
                   && scoped_reference(&attrs->at[i].value, scoped_always, nullptr).some) {
            resolver.budget = 16 * 1024 * 1024;
            if (!owned) {
                *attrs = ast_attr_list_clone(*attrs);
                owned = true;
            }
            TRY(scoped_resolver_expr(&resolver, &attrs->at[i].value, end, error));
        }
    }
    if (!resolver.names.count)
        return true;
    struct types_scope *inner = NEW(struct types_scope);
    *inner = types_scope_clone(scope);
    types_scope_push(inner, resolver.names);
    *out = inner;
    return true;
}
