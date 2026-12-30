// contract/lower/src/anatomy/library.rs
#include "../lower.h"

static void library_texts_by_id(struct ast_node_list nodes, struct slice_list *bound,
                                struct slice_expr_ref_slice_list_pair_option_map *out);
static void library_walk_buttons(struct ast_node_list nodes, const struct buttons *cx,
                                 struct slice_list *bound, struct lower_error_list *out);

// A character of a word: an ASCII letter or digit, or one of `-_.`.
static bool library_word_char(uint32_t c) {
    return is_ascii_alphanumeric(c) || c == '-' || c == '_' || c == '.';
}

// Whether `text` has `url(` at `at`, in any case of its letters.
static bool library_url_at(struct slice text, uint32_t at) {
    return text.length - at >= 4 && slice_equal_ignore_case(slice_range(text, at, at + 4), TEXT("url("));
}

// The derive named `name`, or null.
static const struct ast_binding *buttons_derive(const struct buttons *self, struct slice name) {
    EACH (d, self->derives)
        if (slice_equal(d->name, name))
            return d;
    return nullptr;
}

// Whether a prop's type is `bool` or `option<bool>`.
static bool library_bool_type(const struct type_expr *ty) {
    if (ty->kind == TYPE_EXPR_NAMED)
        return slice_is(ty->named.name, "bool");
    return ty->kind == TYPE_EXPR_OPTION && ty->option.item->kind == TYPE_EXPR_NAMED
           && slice_is(ty->option.item->named.name, "bool");
}

// library.rs:427-457
bool library_glues(const struct expr *e, bool start, bool beyond) {
    switch (e->kind) {
    case EXPR_STR: {
        uint32_t edge = start ? slice_first(e->str.text) : slice_last(e->str.text);
        return edge == NONE ? beyond : library_word_char(edge);
    }
    case EXPR_TEMPLATE:
        if (start) {
            EACH_BACK (part, e->template.parts)
                beyond = library_part_glues(part, start, beyond);
        } else {
            EACH (part, e->template.parts)
                beyond = library_part_glues(part, start, beyond);
        }
        return beyond;
    case EXPR_BINARY:
        if (e->binary.op != BIN_OP_ADD)
            return true;
        if (start)
            return library_glues(e->binary.left, true, library_glues(e->binary.right, true, beyond));
        return library_glues(e->binary.right, false, library_glues(e->binary.left, false, beyond));
    case EXPR_TERNARY:
        return library_glues(e->ternary.yes, start, beyond) || library_glues(e->ternary.no, start, beyond);
    case EXPR_MATCH:
        return library_glues(e->match.some, start, beyond) || library_glues(e->match.none, start, beyond);
    case EXPR_LET:
        return library_glues(e->let.body, start, beyond);
    default:
        return true;
    }
}

// library.rs:459-466
bool library_part_glues(const struct template_part *p, bool start, bool beyond) {
    if (p->kind == TEMPLATE_PART_TEXT) {
        struct expr str = {EXPR_STR, .str = {p->text}};
        return library_glues(&str, start, beyond);
    }
    return library_glues(&p->expr, start, beyond);
}

// library.rs:469-487
struct size_slice_pair_list library_word_spans(struct slice text) {
    struct size_slice_pair_list out = {};
    bool open = false;
    uint32_t start = 0, i = 0;
    for (;;) {
        uint32_t at = i;
        bool end = i >= text.length;
        uint32_t c = end ? ' ' : next_code_point(text, &i);
        bool word = library_word_char(c);
        if (word && !open) {
            start = at;
            open = true;
        } else if (!word && open) {
            PUSH(&out, {start, slice_range(text, start, at)});
            open = false;
        }
        if (end)
            break;
    }
    return out;
}

// library.rs:490-502
struct slice_option library_whole(const struct expr *e) {
    if (e->kind != EXPR_TEMPLATE)
        return (struct slice_option){};
    struct builder text = {};
    EACH (part, e->template.parts) {
        if (part->kind != TEMPLATE_PART_TEXT)
            return (struct slice_option){};
        put(&text, part->text);
    }
    return (struct slice_option){true, built(&text)};
}

// library.rs:508-542
struct slice_scalar_option_pair library_unquoted(struct slice text, struct scalar_option open) {
    struct builder out = {};
    uint32_t i = 0;
    while (i < text.length) {
        uint32_t at = i;
        uint32_t c = next_code_point(text, &i);
        if (open.some) {
            if (c == open.value)
                open.some = false;
            put_byte(&out, ' ');
        } else if (c == '\'' || c == '"') {
            open = (struct scalar_option){true, c};
            put_byte(&out, ' ');
        } else if (c == '#') {
            while (i < text.length) {
                uint32_t next = i;
                if (!library_word_char(next_code_point(text, &next)))
                    break;
                i = next;
            }
            put_byte(&out, ' ');
        } else if ((c == 'u' || c == 'U') && library_url_at(text, at)) {
            open = (struct scalar_option){true, ')'};
            put_byte(&out, ' ');
        } else {
            put_code_point(&out, c);
        }
    }
    return (struct slice_scalar_option_pair){built(&out), open};
}

// library.rs:557-565
struct slice_option library_text(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs) {
        if (!slice_equal(a->name, name))
            continue;
        if (a->value.kind != EXPR_STR)
            return (struct slice_option){};
        return (struct slice_option){true, a->value.str.text};
    }
    return (struct slice_option){};
}

// library.rs:569-582
struct slice_list_option library_leaf_texts(struct ast_attr_list attrs, struct slice name) {
    const struct ast_attr *attr = nullptr;
    EACH (a, attrs)
        if (slice_equal(a->name, name)) {
            attr = a;
            break;
        }
    if (!attr)
        return (struct slice_list_option){};
    struct expr_ref_list leaves = {};
    struct slice_expr_ref_pair_list bound = {};
    theme_leaves(&attr->value, &bound, &leaves);
    struct slice_list texts = {};
    EACH (leaf, leaves) {
        const struct expr *l = *leaf;
        if (l->kind == EXPR_STR) {
            PUSH(&texts, l->str.text);
        } else if (l->kind == EXPR_TEMPLATE) {
            struct slice_option text = library_whole(l);
            if (text.some)
                PUSH(&texts, text.value);
        }
    }
    return (struct slice_list_option){texts.count > 0, texts};
}

// library.rs:584-586
bool library_has(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// library.rs:601-647
struct controls library_control(const struct ast_component *c, struct types_ty_list types) {
    struct controls out = {};
    library_walk_controls(c->view, c->name, &out);
    struct slice_list states = {};
    EACH (p, c->props)
        if (p->ty.some && library_bool_type(&p->ty.value) && slice_list_has(LIBRARY_STATES, p->name))
            PUSH(&states, p->name);
    // A derived choice can be the only state a grouped button exposes. A direct alias
    // already reads its original state, which the control may announce by that name.
    LIST(derive_refs, const struct ast_binding *);
    struct derive_refs derived = {};
    for (uint32_t i = 0; i < c->derives.count && i < types.count; i++) {
        const struct types_ty *t = &types.at[i];
        bool is_bool =
            t->kind == TYPES_TY_BOOL || (t->kind == TYPES_TY_OPTION && t->option->kind == TYPES_TY_BOOL);
        if (is_bool && slice_list_has(LIBRARY_STATES, c->derives.at[i].name))
            PUSH(&derived, &c->derives.at[i]);
    }
    EACH (d, derived) {
        const struct ast_binding *b = *d;
        bool reads_derive = false;
        if (b->expr.kind == EXPR_IDENT) {
            EACH (other, derived)
                reads_derive |= slice_equal((*other)->name, b->expr.ident.name);
            if (reads_derive || slice_list_has(states, b->expr.ident.name))
                continue;
        }
        PUSH(&states, b->name);
    }
    struct slice_expr_ref_slice_list_pair_option_map labels = {};
    struct slice_list bound = {};
    library_texts_by_id(c->view, &bound, &labels);
    struct buttons cx = {c->name, states, c->derives, labels};
    library_walk_buttons(c->view, &cx, &bound, &out.refused);
    return out;
}

// library.rs:671-694
// Each `text` of `nodes` with a literal `id`, by that id: its words and the names `bound` around
// it, or `None` for an id two texts take (in two arms, which of them names a button the view
// doesn't settle).
static void library_texts_by_id(struct ast_node_list nodes, struct slice_list *bound,
                                struct slice_expr_ref_slice_list_pair_option_map *out) {
    EACH (n, nodes) {
        if (n->kind == AST_NODE_ELEMENT && slice_is(n->element.tag, "text") && n->element.positional.count) {
            struct slice_option id = library_text(n->element.attrs, TEXT("id"));
            if (id.some) {
                bool seen = slice_expr_ref_slice_list_pair_option_map_has(*out, id.value);
                struct expr_ref_slice_list_pair_option value = {};
                if (!seen)
                    value = (struct expr_ref_slice_list_pair_option){
                        true, {&n->element.positional.at[0], slice_list_clone(*bound)}};
                slice_expr_ref_slice_list_pair_option_map_put(out, id.value, value);
            }
        }
        struct ast_node_list_binds_pair_list lists = ast_node_scoped_child_lists(n);
        EACH (pair, lists) {
            uint32_t mark = bound->count;
            EXTEND(bound, binds_iter(pair->second));
            library_texts_by_id(pair->first, bound, out);
            bound->count = mark;
        }
    }
}

// library.rs:709-723
void buttons_expand(const struct buttons *self, struct slice_list *names) {
    for (uint32_t i = 0; i < names->count; i++) {
        const struct ast_binding *d = buttons_derive(self, names->at[i]);
        if (!d)
            continue;
        struct slice_list read = {};
        struct slice_list no_bound = {};
        anatomy_reads(&d->expr, &no_bound, true, &read);
        EACH (r, read)
            if (!slice_list_has(*names, *r))
                PUSH(names, *r);
    }
}

// library.rs:728-756
void buttons_look_names(const struct buttons *self, const struct expr *e, struct slice_list *bound,
                        struct slice_list *out, struct slice_list *seen) {
    struct slice_list inside = {};
    anatomy_reads(e, bound, false, &inside);
    struct slice_list all = {};
    anatomy_reads(e, bound, true, &all);
    // `seen`: the derives being followed now, a stack (a cycle stops; the
    // same derive met again elsewhere is followed again).
    EACH (name, all) {
        const struct ast_binding *d = buttons_derive(self, *name);
        if (!d)
            continue;
        if (slice_list_has(inside, *name)) {
            struct slice_list through = {};
            PUSH(&through, *name);
            buttons_expand(self, &through);
            EXTEND(out, through);
        } else if (!slice_list_has(*seen, *name)) {
            PUSH(seen, *name);
            struct slice_list fresh = {};
            buttons_look_names(self, &d->expr, &fresh, out, seen);
            POP(seen);
        }
    }
    EXTEND(out, inside);
}

// library.rs:759-764
bool buttons_mentions(const struct buttons *self, const struct expr *e, struct slice state,
                      struct slice_list bound) {
    struct slice_list scratch = slice_list_clone(bound);
    struct slice_list read = {};
    anatomy_reads(e, &scratch, true, &read);
    buttons_expand(self, &read);
    return slice_list_has(read, state);
}

// library.rs:773-800
// Each button of a library view (a `button`, or a node of `role="button"`), named (a non-empty
// `aria-label`, `aria-labelledby`, or a text of its own in every arm), and saying each state of
// `states` its look reads (a `?:` or `match` in a row, a class, or a used component's argument,
// itself or through a derive) through one of `SAID`, a label or a text of its own that reads it.
// `bound`: the names a `for` or `match` around binds, which hide a prop of the same name.
static void library_walk_buttons(struct ast_node_list nodes, const struct buttons *cx,
                                 struct slice_list *bound, struct lower_error_list *out) {
    EACH (n, nodes) {
        if (n->kind == AST_NODE_ELEMENT) {
            bool button = slice_is(n->element.tag, "button");
            if (!button) {
                struct slice_list_option roles = library_leaf_texts(n->element.attrs, TEXT("role"));
                button = roles.some && slice_list_has(roles.value, TEXT("button"));
            }
            if (button)
                library_check_button(n->element.tag, n->element.attrs, n->element.children, cx, *bound,
                                     n->element.span, out);
            library_walk_buttons(n->element.children, cx, bound, out);
        } else {
            struct ast_node_list_binds_pair_list lists = ast_node_scoped_child_lists(n);
            EACH (pair, lists) {
                uint32_t mark = bound->count;
                EXTEND(bound, binds_iter(pair->second));
                library_walk_buttons(pair->first, cx, bound, out);
                bound->count = mark;
            }
        }
    }
}
