// contract/lower/src/labelled_by.rs
#include "lower.h"

static bool labelled_by_writes_id(const struct ast_file *file, struct slice name);
static bool labelled_by_contains(struct u32_list list, uint32_t at);
static struct u32_list labelled_by_ancestors(const struct expanded *full, uint32_t at);
static bool labelled_by_same_step(struct slice_u32_bool_triple a, struct slice_u32_bool_triple b);
static void labelled_by_collect(struct ast_node_list *nodes, struct labelled_by_found *found, bool in_label,
                                uint32_t inside, struct slice_u32_bool_triple_list place, bool describes,
                                struct labelled_by_calls *calls);

// labelled_by.rs:12-17
bool labelled_by_has_reference(struct ast_node_list nodes, bool describes) {
    EACH (node, ast_node_walk(nodes)) {
        const struct ast_node *n = *node;
        if (n->kind == AST_NODE_ELEMENT
            && (labelled_by_attr(n->element.attrs, TEXT("aria-labelledby"))
                || (describes && labelled_by_attr(n->element.attrs, TEXT("aria-describedby")))))
            return true;
    }
    return false;
}

// labelled_by.rs:20-22
bool labelled_by_describes(struct slice_option platform) {
    return platform.some && (slice_is(platform.value, "ios") || slice_is(platform.value, "macos"));
}

// labelled_by.rs:25-34
struct ast_node_list lower_lowerer_scene_view(struct lower_lowerer *self, struct ast_node_list nodes) {
    bool describes = labelled_by_describes(self->cx.shortcut_platform);
    if (self->cx.native_scene && labelled_by_has_reference(nodes, describes)) {
        struct ast_node_list view = ast_node_list_clone(nodes);
        labelled_by_bind(&view, 0, (struct slice_u32_bool_triple_list){}, describes, nullptr);
        return view;
    }
    return nodes;
}

// labelled_by.rs:38-48
struct slice_set lower_lowerer_labelled_apart(struct lower_lowerer *self, struct slice_set kept,
                                              const struct expanded *full) {
    bool describes = labelled_by_describes(self->cx.shortcut_platform);
    if (kept.count == 0 || !self->cx.native_scene || !labelled_by_has_reference(full->root.view, describes))
        return (struct slice_set){};
    return labelled_by_calls_read(kept, full, describes).apart;
}

// labelled_by.rs:53-57
bool labelled_by_is_hidden(const struct ast_file *file, const struct expanded *full, bool describes) {
    bool written = false;
    EACH (name, full->unexpanded)
        if (labelled_by_writes_id(file, *name)) {
            written = true;
            break;
        }
    if (!written || !labelled_by_has_reference(full->root.view, describes))
        return false;
    return labelled_by_calls_read((struct slice_set){}, full, describes).missing;
}

// labelled_by.rs:60-75
// Whether the component or one that it calls writes an `id`.
static bool labelled_by_writes_id(const struct ast_file *file, struct slice name) {
    struct slice_list called = {};
    PUSH(&called, name);
    for (uint32_t next = 0; next < called.count; next++) {
        struct slice current = called.at[next];
        const struct ast_component *component = nullptr;
        EACH (c, file->components)
            if (slice_equal(c->name, current)) {
                component = c;
                break;
            }
        struct ast_node_list view = component ? component->view : (struct ast_node_list){};
        EACH (node, ast_node_walk(view)) {
            const struct ast_node *n = *node;
            if (n->kind == AST_NODE_ELEMENT && labelled_by_attr(n->element.attrs, TEXT("id")))
                return true;
            if (n->kind == AST_NODE_USE && !slice_list_has(called, n->use.name))
                PUSH(&called, n->use.name);
        }
    }
    return false;
}

// labelled_by.rs:93-104
struct labelled_by_calls labelled_by_calls_read(struct slice_set kept, const struct expanded *full,
                                                bool describes) {
    struct labelled_by_calls calls = {.kept = kept, .full = full};
    struct ast_node_list view = ast_node_list_clone(full->root.view);
    labelled_by_bind(&view, 0, (struct slice_u32_bool_triple_list){}, describes, &calls);
    return calls;
}

// labelled_by.rs:107-122
struct slice_u32_bool_triple_list labelled_by_calls_place(const struct labelled_by_calls *self,
                                                          struct slice_u32_bool_triple_list place,
                                                          uint32_t from, uint32_t to) {
    struct slice_u32_bool_triple_list out = COPY(place);
    if (from == to)
        return out;
    struct u32_list left = labelled_by_ancestors(self->full, from);
    struct u32_list entered = labelled_by_ancestors(self->full, to);
    const struct instance *instances = self->full->instances.at;
    // The calls left on the way out of `from`, then the calls entered on the way down to `to`.
    EACH (at, left) {
        if (labelled_by_contains(entered, *at) || !slice_set_has(self->kept, instances[*at].component))
            continue;
        PUSH(&out, {instances[*at].component, *at, true});
    }
    EACH_BACK (at, entered) {
        if (labelled_by_contains(left, *at) || !slice_set_has(self->kept, instances[*at].component))
            continue;
        PUSH(&out, {instances[*at].component, *at, false});
    }
    return out;
}

// labelled_by.rs:125-133
void labelled_by_calls_join(struct labelled_by_calls *self, struct slice_u32_bool_triple_list title,
                            struct slice_u32_bool_triple_list control) {
    uint32_t common = 0;
    while (common < title.count && common < control.count
           && labelled_by_same_step(title.at[common], control.at[common]))
        common++;
    for (uint32_t i = common; i < title.count; i++)
        slice_set_add(&self->apart, title.at[i].first);
    for (uint32_t i = common; i < control.count; i++)
        slice_set_add(&self->apart, control.at[i].first);
}

// labelled_by.rs:136-142
const struct expr *labelled_by_attr(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs)
        if (slice_equal(a->name, name))
            return &a->value;
    return nullptr;
}

// labelled_by.rs:145-150
const struct expr *labelled_by_untyped(const struct expr *e) {
    while (e->kind == EXPR_TYPED)
        e = e->typed.value;
    return e;
}

// The text that Rust's derived `Debug` writes for an expression.
void expr_debug(struct builder *b, const struct expr *x);

static void labelled_by_no_span(void *, struct syntax_span *span) {
    *span = (struct syntax_span){};
}

// labelled_by.rs:153-162
// An ID as written. A computed one is known by its expression.
struct slice labelled_by_id_of(const struct expr *e) {
    e = labelled_by_untyped(e);
    if (e->kind == EXPR_STR)
        return e->str.text;
    struct expr copy = expr_clone(e);
    expr_visit_spans(&copy, labelled_by_no_span, nullptr);
    struct builder text = {};
    expr_debug(&text, &copy);
    return built(&text);
}

// The IDs and the controls of one level of nodes, and of the nodes under them.
static void labelled_by_collect(struct ast_node_list *nodes, struct labelled_by_found *found, bool in_label,
                                uint32_t inside, struct slice_u32_bool_triple_list place, bool describes,
                                struct labelled_by_calls *calls) {
    EACH (node, *nodes) {
        if (node->kind == AST_NODE_USE) {
            if (!calls) {
                labelled_by_bind(&node->use.children, inside, place, describes, nullptr);
                continue;
            }
            struct slice_u32_bool_triple_list inner = COPY(place);
            if (slice_set_has(calls->kept, node->use.name)) {
                calls->unexpanded++;
                PUSH(&inner, {node->use.name, UINT32_MAX - calls->unexpanded, true});
            }
            labelled_by_collect(&node->use.children, found, in_label, inside, inner, describes, calls);
            continue;
        }
        if (node->kind != AST_NODE_ELEMENT) {
            EACH (body, ast_node_child_lists_mut(node))
                labelled_by_bind(*body, inside, place, describes, calls);
            continue;
        }

        struct slice tag = node->element.tag;
        struct ast_attr_list *attrs = &node->element.attrs;
        struct expr_list *positional = &node->element.positional;
        struct ast_node_list *children = &node->element.children;
        uint32_t instance = node->element.instance;
        struct slice_u32_bool_triple_list here = calls
                                                     ? labelled_by_calls_place(calls, place, inside, instance)
                                                     : (struct slice_u32_bool_triple_list){};
        struct slice_bool_pair_option kind = names_kind(tag, *attrs);

        const struct expr *id_expr = labelled_by_attr(*attrs, TEXT("id"));
        if (id_expr) {
            struct slice id = labelled_by_id_of(id_expr);
            // The text of a `text` element with no kind and no children, with its `aria-label` as fallback.
            struct expr_option text = {};
            struct tag_option t = tags_tag(tag);
            if (!kind.some && children->count == 0 && t.some && t.value.positional.some
                && t.value.positional.value == GENERATED_PROP_ID_TEXT && positional->count) {
                struct expr content = labelled_by_flat(positional->at);
                const struct expr *label = labelled_by_attr(*attrs, TEXT("aria-label"));
                if (label)
                    content = labelled_by_fallback(labelled_by_flat(label), content);
                text = (struct expr_option){true, content};
            }
            // A second element with the same ID leaves the ID with no single title.
            bool fresh = false;
            struct expr_slice_u32_bool_triple_list_pair_option *title =
                slice_expr_slice_u32_bool_triple_list_pair_option_map_entry(&found->titles, id, &fresh);
            if (fresh && text.some)
                *title = (struct expr_slice_u32_bool_triple_list_pair_option){true, {text.value, COPY(here)}};
            else
                *title = (struct expr_slice_u32_bool_triple_list_pair_option){};
        }

        bool named = kind.some && labelled_by_attr(*attrs, TEXT("aria-labelledby")) != nullptr;
        if (named || (describes && labelled_by_attr(*attrs, TEXT("aria-describedby")) != nullptr))
            PUSH(&found->controls, {attrs, named, in_label, COPY(here)});

        bool label = in_label || slice_is(tag, "label");
        labelled_by_collect(children, found, label, instance, here, describes, calls);
    }
}

// labelled_by.rs:177-289
void labelled_by_bind(struct ast_node_list *nodes, uint32_t inside, struct slice_u32_bool_triple_list place,
                      bool describes, struct labelled_by_calls *calls) {
    struct labelled_by_found found = {};
    labelled_by_collect(nodes, &found, false, inside, place, describes, calls);
    EACH (control, found.controls) {
        if (control->second)
            labelled_by_refer(control->first, TEXT("aria-labelledby"), TEXT("aria-label"), control->third,
                              found.titles, control->fourth, calls);
        if (describes)
            labelled_by_refer(control->first, TEXT("aria-describedby"), TEXT("aria-description"), false,
                              found.titles, control->fourth, calls);
    }
}

// The instance `at` and the instances that it sits in, the innermost first.
static struct u32_list labelled_by_ancestors(const struct expanded *full, uint32_t at) {
    struct u32_list out = {};
    for (;;) {
        PUSH(&out, at);
        struct u32_option parent = full->instances.at[at].parent;
        if (!parent.some)
            return out;
        at = parent.value;
    }
}

static bool labelled_by_contains(struct u32_list list, uint32_t at) {
    EACH (item, list)
        if (*item == at)
            return true;
    return false;
}

static bool labelled_by_same_step(struct slice_u32_bool_triple a, struct slice_u32_bool_triple b) {
    return slice_equal(a.first, b.first) && a.second == b.second && a.third == b.third;
}
