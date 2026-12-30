// contract/lower/src/params/rewrite.rs
#include "../lower.h"

// The names a component's params have: its identity, and each param's name.
struct rewrite_names {
    struct slice identity;
    struct slice_list declared;
};

struct rewrite_component_cx {
    struct rewrite_names names;
    struct slice name;
    struct slice_syntax_span_pair_list bad;
    struct lower_error_list scope;
};

struct rewrite_style_cx {
    struct rewrite_names names;
    struct slice_syntax_span_pair_list bad;
};

static struct slice_list rewrite_param_words(struct slice text);
static void rewrite_component(struct ast_component *c, struct lower_error_list *errors);

// The text that Rust's derived `Debug` writes for a component.
void ast_component_debug(struct builder *b, const struct ast_component *x);

static void rewrite_reached_text(void *context, struct slice *text, struct rewrite_at at) {
    if (!at.value || at.quoted)
        PUSH((struct slice_syntax_span_pair_list *)context, ((struct slice_syntax_span_pair){*text, at.span}));
}
static void rewrite_reached_expr(void *context, struct expr *e, bool row) {
    rewrite_texts(e, row, rewrite_reached_text, context);
}

// rewrite.rs:500-544
struct lower_error_list rewrite_reached(struct lower_cx *cx, const struct ast_component *root,
                                        struct param_token_list params) {
    // A refusal, which the design server's build, stopped at the design's
    // retention, never says (`StopMode::RetentionOnly`).
    struct lower_error_list out = {};
    if (!params.count || lower_cx_stops_at_retention(cx))
        return out;
    struct slice_syntax_span_pair_list found = {};
    struct ast_node_list list = ast_node_list_clone(root->view);
    rewrite_everything(&list, rewrite_reached_expr, &found);
    // A whole token, not a prefix: `…Button.color` is not `…Button.colorActive`.
    EACH (place, found)
        EACH (p, params)
            if (slice_list_has(rewrite_param_words(place->first), p->token))
                PUSH(&out, ((struct lower_error){
                               TEXT("forma-param-scope"),
                               format("param `{}` reaches a place no row takes its value from (a text's content, an "
                                      "attribute that is no row, a function's argument or a condition), through an "
                                      "argument that passed it: pass it only to a prop the component writes a row's "
                                      "value with",
                                      p->full),
                               place->second,
                           }));
    // What the expansion lifted out of the view (states, derives, actions).
    struct ast_component rest = *root;
    rest.view = (struct ast_node_list){};
    rest.params = (struct syntax_params_params){};
    struct builder text = {};
    ast_component_debug(&text, &rest);
    struct slice_list words = rewrite_param_words(built(&text));
    EACH (p, params)
        if (slice_list_has(words, p->token))
            PUSH(&out, ((struct lower_error){
                           TEXT("forma-param-scope"),
                           format("param `{}` reaches a state, a derive or an action, through an argument that passed "
                                  "it: pass it only to a prop the component writes a row's value with",
                                  p->full),
                           p->param.span,
                       }));
    return out;
}

// rewrite.rs:547-550
// The param tokens `text` writes, each a whole word.
static struct slice_list rewrite_param_words(struct slice text) {
    struct slice_list out = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        // A byte of a multi-byte character is no word byte, as the character is not ASCII.
        uint32_t code = i < text.length ? (unsigned char)text.at[i] : 0;
        bool word = is_ascii_alphanumeric(code) || code == '.' || code == '-' || code == '_';
        if (i < text.length && word)
            continue;
        struct slice part = slice_range(text, start, i);
        if (slice_starts(part, PARAMS_PREFIX))
            PUSH(&out, part);
        start = i + 1;
    }
    return out;
}

// rewrite.rs:553-561
struct lower_error rewrite_scoped(struct syntax_span span, struct slice name, struct slice place,
                                  struct slice fix) {
    return (struct lower_error){
        TEXT("forma-param-scope"),
        format("`param.{}` in {}: a param is named in its own component's rows; {}", name, place, fix),
        span,
    };
}

// rewrite.rs:565-576
static void rewrite_named_text(void *context, struct slice *text, struct rewrite_at at) {
    struct slice_syntax_span_pair_list *out = context;
    if (at.quoted)
        return;
    struct size_size_slice_triple_list hits = rewrite_found(*text, at.glued, at.quote).first;
    EACH (hit, hits)
        PUSH(out, {hit->third, at.span});
}

// rewrite.rs:563-578
struct slice_syntax_span_pair_list rewrite_named_in(struct expr *e) {
    struct slice_syntax_span_pair_list out = {};
    rewrite_texts(e, false, rewrite_named_text, &out);
    return out;
}

// The entry of `owners` for the style `name`, or null.
static const struct slice_size_list_pair *rewrite_owner_of(struct slice_size_list_pair_list owners,
                                                           struct slice name) {
    for (uint32_t i = 0; i < owners.count; i++)
        if (slice_equal(owners.at[i].first, name))
            return &owners.at[i];
    return nullptr;
}

// rewrite.rs:750 and 596: the identity of a component, `params.identity` or its name.
static struct slice rewrite_identity(const struct ast_component *c) {
    return c->params.identity.some ? c->params.identity.value : c->name;
}

// rewrite.rs:751-757: the identity and the declared names of a component's params.
static struct rewrite_names rewrite_names_of(const struct ast_component *c) {
    struct rewrite_names names = {rewrite_identity(c), {}};
    EACH (p, c->params.list)
        PUSH(&names.declared, p->name);
    return names;
}

// rewrite.rs:752-757 (`named`): a declared param's token name, or none for a name no param declares.
static struct slice_option rewrite_declared_token(void *context, struct slice name) {
    const struct rewrite_names *names = context;
    if (!slice_list_has(names->declared, name))
        return (struct slice_option){};
    return (struct slice_option){true, params_token_name(names->identity, name)};
}

// rewrite.rs:604-614
static void rewrite_style_text(void *context, struct slice *text, struct rewrite_at at) {
    struct rewrite_style_cx *cx = context;
    if (at.quoted)
        return;
    struct slice_list found = {};
    *text = rewrite_written(*text, at, rewrite_declared_token, &cx->names, &found);
    EACH (n, found)
        PUSH(&cx->bad, {*n, at.span});
}

// rewrite.rs:584-643
struct lower_error_list rewrite(struct ast_file *file) {
    struct lower_error_list errors = {};
    // A `style` one component alone applies is that component's (LLP 1139
    // D3): its `param.*` are its params. One any other applies, or none, is
    // no one's, as a `keyframes` is.
    struct slice_size_list_pair_list owners = rewrite_owners(file);
    EACH (s, file->styles) {
        const struct slice_size_list_pair *pair = rewrite_owner_of(owners, s->name);
        const struct ast_component *owner = nullptr;
        if (pair && pair->second.count == 1)
            owner = &file->components.at[pair->second.at[0]];
        if (owner) {
            struct rewrite_style_cx cx = {rewrite_names_of(owner), {}};
            EACH (a, s->attrs)
                rewrite_texts(&a->value, true, rewrite_style_text, &cx);
            EACH (b, cx.bad)
                PUSH(&errors, {TEXT("forma-param-unknown"),
                               format("`param.{}` in the style `{}`, which `{}` alone applies: `{}` declares "
                                      "no param `{}`",
                                      b->first, s->name, owner->name, owner->name, b->first),
                               b->second});
            continue;
        }
        EACH (a, s->attrs)
            EACH (n, rewrite_named_in(&a->value))
                PUSH(&errors,
                     rewrite_scoped(
                         n->second, n->first, format("the style `{}`", s->name),
                         TEXT("a style is shared by every component that applies it: write the row on the "
                              "component's element, or apply the style from one component alone, whose "
                              "params it then reads")));
    }
    EACH (k, file->keyframes)
        EACH (f, k->frames)
            EACH (a, f->attrs)
                EACH (n, rewrite_named_in(&a->value))
                    PUSH(&errors,
                         rewrite_scoped(
                             n->second, n->first, format("the keyframes `{}`", k->name),
                             TEXT("keyframes are shared by every animation that names them: write the "
                                  "value as a token's")));
    // A members block's states and derives too, before it joins its
    // component (LLP 1091.002).
    EACH (c, file->components)
        rewrite_component(c, &errors);
    if (file->members.some)
        rewrite_component(&file->members.value, &errors);
    return errors;
}

// rewrite.rs:660-677
struct owned_list rewrite_owned(const struct ast_file *file) {
    struct owned_list out = {};
    struct slice_size_list_pair_list owners = rewrite_owners(file);
    EACH (s, file->styles) {
        const struct slice_size_list_pair *pair = rewrite_owner_of(owners, s->name);
        if (!pair || pair->second.count != 1)
            continue;
        const struct ast_component *c = &file->components.at[pair->second.at[0]];
        struct ast_attr_list attrs = ast_attr_list_clone(s->attrs);
        bool names = false;
        for (uint32_t k = 0; k < attrs.count && !names; k++)
            names = rewrite_named_in(&attrs.at[k].value).count > 0;
        if (names)
            PUSH(&out, {s->span, s->name, c->span, c->name});
    }
    return out;
}

// rewrite.rs:682-703
struct lower_error_list rewrite_escaped(const struct ast_file *file, struct owned_list owned) {
    struct lower_error_list errors = {};
    struct slice_size_list_pair_list owners = rewrite_owners(file);
    EACH (o, owned) {
        const struct style_decl *s = nullptr;
        for (uint32_t k = 0; k < file->styles.count && !s; k++)
            if (syntax_span_equal(file->styles.at[k].span, o->style))
                s = &file->styles.at[k];
        if (!s)
            continue;
        const struct slice_size_list_pair *pair = rewrite_owner_of(owners, s->name);
        if (!pair)
            continue;
        for (uint32_t k = 0; k < pair->second.count; k++) {
            const struct ast_component *c = &file->components.at[pair->second.at[k]];
            if (!syntax_span_equal(c->span, o->owner))
                PUSH(
                    &errors,
                    {TEXT("forma-param-scope"),
                     format(
                         "the style `{}` names `{}`'s params, the one component in its file that applies it, "
                         "but `{}` applies it too: a style is shared by every component that applies it; "
                         "write the rows on `{}`'s element, or apply the style from it alone",
                         o->name, o->owner_name, c->name, o->owner_name),
                     o->style});
        }
    }
    return errors;
}

// rewrite.rs:705-747 (`classes`): the style names a view's `class` attributes name, in order.
static void rewrite_classes(struct ast_node_list nodes, struct slice_list *out) {
    EACH (n, nodes) {
        switch (n->kind) {
        case AST_NODE_ELEMENT: {
            struct ast_attr *class_attr = nullptr;
            for (uint32_t k = 0; k < n->element.attrs.count && !class_attr; k++)
                if (slice_is(n->element.attrs.at[k].name, "class"))
                    class_attr = &n->element.attrs.at[k];
            if (class_attr)
                EACH (name, class_style_names(&class_attr->value))
                    PUSH(out, name->first);
            rewrite_classes(n->element.children, out);
            break;
        }
        case AST_NODE_USE:
            rewrite_classes(n->use.children, out);
            break;
        case AST_NODE_EACH:
            rewrite_classes(n->each.body, out);
            break;
        default:
            EACH (list, ast_node_child_lists(n))
                rewrite_classes(*list, out);
            break;
        }
    }
}

// rewrite.rs:705-747
struct slice_size_list_pair_list rewrite_owners(const struct ast_file *file) {
    struct slice_size_list_pair_list out = {};
    for (size_t i = 0; i < file->components.count; i++) {
        struct slice_list named = {};
        rewrite_classes(file->components.at[i].view, &named);
        EACH (n, named) {
            struct slice_size_list_pair *entry = nullptr;
            for (uint32_t k = 0; k < out.count && !entry; k++)
                if (slice_equal(out.at[k].first, *n))
                    entry = &out.at[k];
            if (!entry) {
                struct slice_size_list_pair fresh = {*n, {}};
                PUSH(&fresh.second, i);
                PUSH(&out, fresh);
                continue;
            }
            bool listed = false;
            for (uint32_t k = 0; k < entry->second.count && !listed; k++)
                listed = entry->second.at[k] == i;
            if (!listed)
                PUSH(&entry->second, i);
        }
    }
    return out;
}

// rewrite.rs:760-774
static void rewrite_component_text(void *context, struct slice *text, struct rewrite_at at) {
    struct rewrite_component_cx *cx = context;
    // Part of a quoted name: left as written.
    if (at.quoted)
        return;
    if (at.value) {
        struct slice_list found = {};
        *text = rewrite_written(*text, at, rewrite_declared_token, &cx->names, &found);
        EACH (n, found)
            PUSH(&cx->bad, {*n, at.span});
        return;
    }
    EACH (hit, rewrite_found(*text, at.glued, at.quote).first)
        PUSH(&cx->scope,
             rewrite_scoped(
                 at.span, hit->third, format("a computation in a row of `{}`", cx->name),
                 TEXT("a param is a row's value, written as a string, a template, a `?:` branch, "
                      "a `match` arm or a `+`; what a function, a condition or a comparison computes "
                      "from it is data its value never reaches")));
}

static void rewrite_component_expr(void *context, struct expr *e, bool value) {
    rewrite_texts(e, value, rewrite_component_text, context);
}

// rewrite.rs:775-780: a state's, a derive's or an action's value is the runtime's.
static void rewrite_value_scopes(struct ast_binding_list bindings, struct lower_error_list *scope) {
    EACH (b, bindings)
        EACH (n, rewrite_named_in(&b->expr))
            PUSH(scope, rewrite_scoped(
                            n->second, n->first, format("the value of `{}`", b->name),
                            TEXT("a state's or derive's value is data, read at run time: name the param in "
                                 "the row that draws it")));
}

// rewrite.rs:749-809
static void rewrite_component(struct ast_component *c, struct lower_error_list *errors) {
    struct rewrite_component_cx cx = {.names = rewrite_names_of(c), .name = c->name};
    rewrite_view(&c->view, rewrite_component_expr, &cx);
    rewrite_value_scopes(c->states, &cx.scope);
    rewrite_value_scopes(c->derives, &cx.scope);
    EACH (p, c->params.list) {
        struct slice_list found = {};
        p->default_ = rewrite_written(p->default_, REWRITE_PLAIN, rewrite_declared_token, &cx.names, &found);
        EACH (n, found)
            PUSH(&cx.bad, {*n, p->default_span});
        EACH (a, p->attrs) {
            if (slice_is(a->name, "options") && a->value.kind == PARAM_VALUE_STR) {
                struct slice_list option_found = {};
                a->value.str = rewrite_written(a->value.str, REWRITE_PLAIN, rewrite_declared_token, &cx.names,
                                               &option_found);
                EACH (n, option_found)
                    PUSH(&cx.bad, {*n, a->span});
            }
        }
    }
    EACH (b, cx.bad) {
        struct slice suffix = {};
        if (cx.names.declared.count)
            suffix = format(" (its params: {})", slice_join(cx.names.declared, TEXT(", ")));
        PUSH(errors,
             {TEXT("forma-param-unknown"),
              format("`param.{}`: `{}` declares no param `{}`{}", b->first, c->name, b->first, suffix),
              b->second});
    }
    EXTEND(errors, cx.scope);
}

static void rewrite_read_text(void *context, struct slice *text, struct rewrite_at at) {
    struct slice_list *out = context;
    if (at.value && !at.quoted)
        EXTEND(out, rewrite_param_words(*text));
}

static void rewrite_read_expr(void *context, struct expr *e, bool value) {
    rewrite_texts(e, value, rewrite_read_text, context);
}

// rewrite.rs:812-826
struct slice_list rewrite_read(struct ast_component *c) {
    struct slice_list out = {};
    rewrite_view(&c->view, rewrite_read_expr, &out);
    return out;
}

static void rewrite_unused_text(void *context, struct slice *text, struct rewrite_at at) {
    struct slice_list *out = context;
    if (!at.quoted)
        EXTEND(out, rewrite_param_words(*text));
}

// rewrite.rs:831-891
struct lower_error_list rewrite_unused(const struct ast_file *file) {
    struct lower_error_list errors = {};
    struct slice_size_list_pair_list owners = rewrite_owners(file);
    for (size_t i = 0; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (!c->params.list.count)
            continue;
        struct slice identity = rewrite_identity(c);
        struct ast_component copy = ast_component_clone(c);
        struct slice_list reached = rewrite_read(&copy);
        // And the rows of each style it alone applies (LLP 1139 D3).
        EACH (style, file->styles) {
            const struct slice_size_list_pair *pair = rewrite_owner_of(owners, style->name);
            if (!pair || pair->second.count != 1 || pair->second.at[0] != i)
                continue;
            EACH (a, style->attrs) {
                struct expr value = expr_clone(&a->value);
                rewrite_texts(&value, true, rewrite_unused_text, &reached);
            }
        }
        for (;;) {
            struct slice_list more = {};
            EACH (p, c->params.list) {
                if (!slice_list_has(reached, params_token_name(identity, p->name)))
                    continue;
                EACH (w, rewrite_param_words(p->default_))
                    if (!slice_list_has(reached, *w))
                        PUSH(&more, *w);
            }
            if (!more.count)
                break;
            EXTEND(&reached, more);
        }
        EACH (p, c->params.list)
            if (!slice_list_has(reached, params_token_name(identity, p->name)))
                PUSH(&errors,
                     {TEXT("forma-param-unused"),
                      format(
                          "param `{}` is read by no row of `{}`, directly or through another of its params: "
                          "read it in a row or a state part's row (`param.{}`), or remove it",
                          params_full_name(identity, p->name), c->name, p->name),
                      p->span});
    }
    return errors;
}
