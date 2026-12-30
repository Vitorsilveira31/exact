// contract/lower/src/warnings/root_replace.rs
#include "../lower.h"

static const struct slice HIDING_1[] = {TEXT("none")};
static const struct slice HIDING_2[] = {TEXT("hidden"), TEXT("collapse")};
static const struct slice HIDING_3[] = {TEXT("none")};
static const struct slice_slice_list_pair HIDING_4[] = {
    {TEXT("display"), {(void *)HIDING_1, 1, 0}},
    {TEXT("visibility"), {(void *)HIDING_2, 2, 0}},
    {TEXT("pointer-events"), {(void *)HIDING_3, 1, 0}},
};
static const struct slice_slice_list_pair_list HIDING = {(void *)HIDING_4, 3, 0};

static bool root_replace_app_binds_router(const struct root_replace_app *self,
                                          const struct ast_action *action);
static bool root_replace_app_only_refused(const struct root_replace_app *self, struct stmt_list body);
static const struct expr *root_replace_keyed_by(struct ast_attr_list attrs);

// The last attribute named `name`, or null.
static const struct ast_attr *root_replace_attr(struct ast_attr_list attrs, struct slice name) {
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_equal(attrs.at[i].name, name))
            return &attrs.at[i];
    return nullptr;
}

// Whether `e` is the value of a `navigate` attribute of `navigation`.
static bool root_replace_navigates(struct ast_attr_list navigation, const struct expr *e) {
    EACH (a, navigation)
        if (&a->value == e && slice_is(a->name, "navigate"))
            return true;
    return false;
}

static bool root_replace_is_action(void *context, struct slice name) {
    const struct root_replace_app *self = context;
    return slice_ast_action_ref_map_has(self->actions, name);
}

static bool root_replace_all_literal(struct expr_list items) {
    EACH (e, items)
        if (!root_replace_literal(e))
            return false;
    return true;
}

// root_replace.rs:514-531
struct ast_attr_list_ast_node_list_pair_option root_replace_app_navigation_root(
    const struct root_replace_app *self) {
    EACH (node, self->root->view) {
        if (node->kind != AST_NODE_ELEMENT || !root_replace_attr(node->element.attrs, TEXT("navigationKey")))
            continue;
        struct ast_attr_list attrs = node->element.attrs;
        const struct expr *key = root_replace_keyed_by(attrs);
        bool top = key && key->kind == EXPR_CALL && slice_is(key->call.name, "top")
                   && key->call.args.count == 1 && root_replace_app_is_slot(self, &key->call.args.at[0]);
        // A link or `press` on the root runs in the same click.
        bool pressed = root_replace_link(node->element.tag, attrs) || root_replace_attr(attrs, TEXT("press"));
        if (top && !root_replace_hidden(node->element.tag, attrs) && !pressed)
            return (struct ast_attr_list_ast_node_list_pair_option){true, {attrs, node->element.children}};
    }
    return (struct ast_attr_list_ast_node_list_pair_option){};
}

// root_replace.rs:539-571
bool root_replace_app_still_at_launch(const struct root_replace_app *self, struct ast_attr_list navigation) {
    const struct ast_component *r = self->root;
    struct expr_ref_list automatic = {};
    root_replace_handlers(r->view, &automatic);
    RETAIN(e, &automatic, !root_replace_navigates(navigation, *e));
    // The names of the tasks, mutations and sequences that continue an action, and the names the
    // automatic handlers mention.
    struct slice_set names = {};
    EACH (t, r->tasks)
        slice_set_add(&names, t->timer.second);
    EACH (m, r->mutations) {
        struct slice_syntax_span_pair_ref_list continuations = mutation_decl_continuations(m);
        EACH (p, continuations)
            slice_set_add(&names, (*p)->first);
    }
    EACH (s, r->sequences)
        if (s->ended.some)
            slice_set_add(&names, s->ended.value.first);
    EACH (e, automatic)
        root_replace_names(*e, &names);
    EACH (a, r->actions)
        if (slice_set_has(names, a->name)
            && (root_replace_app_binds_router(self, a) || !root_replace_app_only_refused(self, a->body)))
            return false;
    return true;
}

// root_replace.rs:576-595
// Whether an action binds the router's name to another value: a parameter, a `let` or a `match`'s
// `case some(…)`, which `nav` in it then reads.
static bool root_replace_app_binds_router(const struct root_replace_app *self,
                                          const struct ast_action *action) {
    EACH (p, action->params)
        if (slice_equal(p->name, self->slot))
            return true;
    struct stmt_ref_list all = {};
    root_replace_every(action->body, &all);
    EACH (sp, all) {
        const struct stmt *s = *sp;
        if (s->kind == STMT_LET && slice_equal(s->let.name, self->slot))
            return true;
        if (s->kind == STMT_MATCH && slice_equal(s->match.some.first, self->slot))
            return true;
        if (s->kind == STMT_MATCH_ARMS)
            EACH (arm, s->match_arms.arms)
                if (slice_list_has(match_pattern_bindings(&arm->pattern), self->slot))
                    return true;
    }
    return false;
}

// root_replace.rs:599-613
// Whether every router write in an action is a `replace` the router refuses while the launched
// route is alone, or a `back`.
static bool root_replace_app_only_refused(const struct root_replace_app *self, struct stmt_list body) {
    struct stmt_ref_list all = {};
    root_replace_every(body, &all);
    EACH (sp, all) {
        const struct stmt *s = *sp;
        if (s->kind != STMT_ASSIGN || !slice_equal(s->assign.target, self->slot))
            continue;
        const struct expr *e = &s->assign.expr;
        if (e->kind != EXPR_CALL)
            return false;
        const struct expr *args = e->call.args.at;
        uint32_t count = e->call.args.count;
        bool ok = false;
        if (slice_is(e->call.name, "replace") && count == 2)
            ok = root_replace_app_is_slot(self, &args[0]) && root_replace_app_elsewhere(self, &args[1]).some;
        else if (slice_is(e->call.name, "back") && count == 1)
            ok = root_replace_app_is_slot(self, &args[0]);
        if (!ok)
            return false;
    }
    return true;
}

// root_replace.rs:615-617
bool root_replace_app_is_slot(const struct root_replace_app *self, const struct expr *e) {
    return e->kind == EXPR_IDENT && slice_equal(e->ident.name, self->slot);
}

// root_replace.rs:620-622
bool root_replace_app_names_action(const struct root_replace_app *self, const struct expr *e) {
    return root_replace_mentions(e, root_replace_is_action, (void *)self);
}

// root_replace.rs:626-639
void root_replace_app_routes(const struct root_replace_app *self, struct ast_node_list nodes,
                             struct expr_ref_list *out) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_EACH)
            continue;
        const struct expr *list = &node->each.list;
        if (list->kind == EXPR_CALL && slice_is(list->call.name, "stack") && list->call.args.count == 1
            && root_replace_app_is_slot(self, &list->call.args.at[0]))
            root_replace_app_choices(self, node->each.body, node->each.var, out);
    }
}

// root_replace.rs:643-673
void root_replace_app_choices(const struct root_replace_app *self, struct ast_node_list nodes,
                              struct slice entry, struct expr_ref_list *out) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_WHEN)
            continue;
        struct slice_option route =
            root_replace_route_named(&node->when.cond, self->slot, (struct slice_option){true, entry});
        if (!route.some)
            continue;
        if (!slice_equal(route.value, self->launched)) {
            root_replace_app_choices(self, node->when.otherwise, entry, out);
            continue;
        }
        struct ast_node_list then = node->when.then;
        if (then.count == 1 && then.at[0].kind == AST_NODE_WHEN && refused_asks_guards(node->when.then))
            then = then.at[0].when.then;
        EACH (child, then) {
            if (child->kind != AST_NODE_ELEMENT)
                continue;
            const struct expr *key = root_replace_keyed_by(child->element.attrs);
            if (key && key->kind == EXPR_IDENT && slice_equal(key->ident.name, entry))
                root_replace_app_buttons(self, (struct ast_node_list){child, 1, 0}, out);
        }
    }
}

// root_replace.rs:677-709
void root_replace_app_buttons(const struct root_replace_app *self, struct ast_node_list nodes,
                              struct expr_ref_list *out) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        struct slice tag = node->element.tag;
        struct ast_attr_list attrs = node->element.attrs;
        // An ancestor's `press` or link, or any other handler, runs in the same gesture.
        bool other = root_replace_link(tag, attrs);
        EACH (a, attrs)
            other = other
                    || ((!slice_is(a->name, "press") || !slice_is(tag, "button"))
                        && root_replace_app_names_action(self, &a->value));
        if (root_replace_hidden(tag, attrs) || other)
            continue;
        const struct ast_attr *press = root_replace_attr(attrs, TEXT("press"));
        if (!press) {
            root_replace_app_buttons(self, node->element.children, out);
            continue;
        }
        const struct ast_attr *disabled = root_replace_attr(attrs, TEXT("disabled"));
        bool enabled = !disabled || (disabled->value.kind == EXPR_BOOL && !disabled->value.bool_.value);
        if (enabled && !root_replace_app_acts(self, node->element.children))
            PUSH(out, &press->value);
    }
}

// root_replace.rs:712-726
bool root_replace_app_acts(const struct root_replace_app *self, struct ast_node_list nodes) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_ELEMENT)
            return true;
        if (root_replace_link(node->element.tag, node->element.attrs))
            return true;
        EACH (a, node->element.attrs)
            if (root_replace_app_names_action(self, &a->value))
                return true;
        if (root_replace_app_acts(self, node->element.children))
            return true;
    }
    return false;
}

// root_replace.rs:730-750
struct slice_option root_replace_app_elsewhere(const struct root_replace_app *self,
                                               const struct expr *location) {
    struct slice url = {};
    if (location->kind == EXPR_STR) {
        url = location->str.text;
    } else if (location->kind == EXPR_CALL && slice_is(location->call.name, "path")) {
        struct expr_list args = location->call.args;
        if (!args.count || args.at[0].kind != EXPR_STR)
            return (struct slice_option){};
        struct slice_list values = {};
        for (uint32_t i = 1; i < args.count; i++) {
            if (args.at[i].kind != EXPR_STR)
                return (struct slice_option){};
            PUSH(&values, args.at[i].str.text);
        }
        struct path_error error = {};
        if (!route_table_path(self->table, args.at[0].str.text, values, &url, &error))
            return (struct slice_option){};
    } else {
        return (struct slice_option){};
    }
    struct match_option found = route_table_matches(self->table, url);
    if (!found.some || slice_equal(found.value.name, self->launched))
        return (struct slice_option){};
    return (struct slice_option){true, found.value.name};
}

// root_replace.rs:754-788
struct slice_syntax_span_pair_option root_replace_app_refused(const struct root_replace_app *self,
                                                              const struct expr *handler) {
    struct slice name = {};
    if (handler->kind == EXPR_IDENT)
        name = handler->ident.name;
    else if (handler->kind == EXPR_CALL && root_replace_all_literal(handler->call.args))
        name = handler->call.name;
    else
        return (struct slice_syntax_span_pair_option){};
    const struct ast_action **found = slice_ast_action_ref_map_get(self->actions, name);
    if (!found)
        return (struct slice_syntax_span_pair_option){};
    const struct ast_action *action = *found;
    if (root_replace_app_binds_router(self, action))
        return (struct slice_syntax_span_pair_option){};
    struct stmt_ref_list statements = {};
    root_replace_every(action->body, &statements);
    struct slice_syntax_span_pair_option replaced = {};
    EACH (sp, statements) {
        const struct stmt *s = *sp;
        if (s->kind == STMT_ASSIGN && slice_equal(s->assign.target, self->slot)) {
            const struct expr *e = &s->assign.expr;
            if (e->kind != EXPR_CALL)
                return (struct slice_syntax_span_pair_option){};
            const struct expr *args = e->call.args.at;
            if (e->call.args.count != 2 || !slice_is(e->call.name, "replace")
                || !root_replace_app_is_slot(self, &args[0]) || replaced.some)
                return (struct slice_syntax_span_pair_option){};
            struct slice_option to = root_replace_app_elsewhere(self, &args[1]);
            if (!to.some)
                return (struct slice_syntax_span_pair_option){};
            replaced = (struct slice_syntax_span_pair_option){true, {to.value, e->call.span}};
            continue;
        }
        if ((s->kind == STMT_ASSIGN && root_replace_literal(&s->assign.expr))
            || (s->kind == STMT_COMMAND && root_replace_all_literal(s->command.args)))
            continue;
        return (struct slice_syntax_span_pair_option){};
    }
    return replaced;
}

// root_replace.rs:790-793
struct slice root_replace_app_message(const struct root_replace_app *self, struct slice to) {
    return format(
        "if the app boots and draws its launch screen, this `replace`, pressed there before anything else "
        "changes the router, is refused and `{}` does not open: a launch at `/` opens `{}` as the only "
        "screen "
        "of its stack, where the router keeps the stack's root route and returns `{}` unchanged (the log "
        "says "
        "\"replace cannot change the tab's root route\"). A screen the person leaves for good, such as a "
        "welcome, is not a route of its own: make the main screen the root route and, while a `persist` flag "
        "is unset, show what `{}` shows inside it (docs/recipes/first-launch.md). To open `{}` over `{}`, "
        "with a Back to it, write `push`",
        to, self->launched, self->slot, self->launched, to, self->launched);
}

// root_replace.rs:797-810
bool root_replace_hidden(struct slice tag, struct ast_attr_list attrs) {
    if (slice_is(tag, "dialog"))
        return true;
    if (root_replace_attr(attrs, TEXT("popover")) || root_replace_attr(attrs, TEXT("hidden"))
        || root_replace_attr(attrs, TEXT("inert")) || root_replace_attr(attrs, TEXT("class")))
        return true;
    const struct ast_attr *opacity = root_replace_attr(attrs, TEXT("opacity"));
    if (opacity && !(opacity->value.kind == EXPR_NUMBER && opacity->value.number.value >= 0.5))
        return true;
    EACH (pair, HIDING) {
        const struct ast_attr *a = root_replace_attr(attrs, pair->first);
        if (a && (a->value.kind != EXPR_STR || slice_list_has(pair->second, a->value.str.text)))
            return true;
    }
    return false;
}

// root_replace.rs:813-815
bool root_replace_link(struct slice tag, struct ast_attr_list attrs) {
    return slice_is(tag, "link") || root_replace_attr(attrs, TEXT("href")) != nullptr;
}

// root_replace.rs:819-848
void root_replace_handlers(struct ast_node_list nodes, struct expr_ref_list *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            bool native = native_is_module_tag(node->element.tag);
            EACH (a, node->element.attrs)
                if (native || !slice_is(a->name, "press"))
                    PUSH(out, &a->value);
            root_replace_handlers(node->element.children, out);
        } else if (node->kind == AST_NODE_USE) {
            EACH (a, node->use.args)
                PUSH(out, &a->value);
            root_replace_handlers(node->use.children, out);
        } else {
            EACH (list, ast_node_child_lists(node))
                root_replace_handlers(*list, out);
        }
    }
}

// root_replace.rs:851-882
void root_replace_every(struct stmt_list body, struct stmt_ref_list *out) {
    EACH (s, body) {
        if (s->kind == STMT_CALL) {
            root_replace_every(s->call.body, out);
            continue;
        }
        PUSH(out, s);
        if (s->kind == STMT_IF) {
            root_replace_every(s->if_.then, out);
            root_replace_every(s->if_.otherwise, out);
        } else if (s->kind == STMT_MATCH) {
            root_replace_every(s->match.some.second, out);
            root_replace_every(s->match.none, out);
        } else if (s->kind == STMT_MATCH_ARMS) {
            EACH (arm, s->match_arms.arms)
                root_replace_every(arm->body, out);
        }
    }
}

// root_replace.rs:885-894
// The `X` of an element's `navigationKey=`${X.id}``.
static const struct expr *root_replace_keyed_by(struct ast_attr_list attrs) {
    const struct ast_attr *key = root_replace_attr(attrs, TEXT("navigationKey"));
    if (!key || key->value.kind != EXPR_TEMPLATE)
        return nullptr;
    struct template_part_list parts = key->value.template.parts;
    if (parts.count != 1 || parts.at[0].kind != TEMPLATE_PART_EXPR)
        return nullptr;
    const struct expr *member = &parts.at[0].expr;
    if (member->kind != EXPR_MEMBER || !slice_is(member->member.field, "id"))
        return nullptr;
    return member->member.base;
}

// root_replace.rs:897-902
bool root_replace_mentions(const struct expr *e, bool (*is)(void *context, struct slice), void *context) {
    if ((e->kind == EXPR_IDENT && is(context, e->ident.name))
        || (e->kind == EXPR_CALL && is(context, e->call.name)))
        return true;
    struct expr_ref_list operands = expr_operands(e);
    EACH (x, operands)
        if (root_replace_mentions(*x, is, context))
            return true;
    return false;
}

// root_replace.rs:906-913
void root_replace_names(const struct expr *e, struct slice_set *out) {
    if (e->kind == EXPR_IDENT)
        slice_set_add(out, e->ident.name);
    else if (e->kind == EXPR_CALL)
        slice_set_add(out, e->call.name);
    struct expr_ref_list operands = expr_operands(e);
    EACH (x, operands)
        root_replace_names(*x, out);
}

// root_replace.rs:916-925
bool root_replace_literal(const struct expr *e) {
    if (e->kind == EXPR_STR || e->kind == EXPR_NUMBER || e->kind == EXPR_BOOL || e->kind == EXPR_NONE)
        return true;
    if (e->kind == EXPR_LIST)
        return root_replace_all_literal(e->list.items);
    if (e->kind == EXPR_NAMED_ARG)
        return root_replace_literal(e->named_arg.value);
    if (e->kind == EXPR_TYPED)
        return root_replace_literal(e->typed.value);
    if (e->kind == EXPR_SOME)
        return root_replace_literal(e->some.value);
    return false;
}
