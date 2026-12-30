// contract/syntax/src/parser/states.rs
#include "../syntax.h"

static bool parser_state_child(struct parser *self, struct slice state, struct slice owner,
                               struct ast_attr_list *out, struct syntax_error *error);
static void states_ids_in(struct ast_node_list nodes, struct slice_list *ids, struct slice_list *repeated);

// A refusal of a state part or child, with the `syntax-state` id.
static bool state_refuse(struct slice message, struct syntax_span span, struct syntax_error *error) {
    *error = (struct syntax_error){TEXT("syntax-state"), message, span};
    return false;
}

// states.rs:16-27
bool parser_check_property_owner(struct slice name, struct syntax_span span, struct slice owner,
                                 struct syntax_error *error) {
    // The four local inset overrides are typed style rows (LLP 1123 D9).
    struct slice inset = {};
    bool inset_side = slice_strip_prefix(name, TEXT("--exact-safe-area-inset-"), &inset)
                      && slice_in(inset, "top", "right", "bottom", "left");
    if (slice_starts(name, TEXT("--")) && !inset_side) {
        *error = (struct syntax_error){
            TEXT("syntax-expected-attr"),
            format("`{}` cannot be declared in {}. Write it on the element and choose its value there", name,
                   owner),
            span,
        };
        return false;
    }
    return true;
}

// states.rs:30-35
bool parser_at_state(const struct parser *self) {
    const struct token_kind *kind = parser_peek_kind(self);
    return kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, ":")
           && parser_peek2(self)->kind == TOKEN_KIND_IDENT;
}

// The rows of a state part, read one line at a time into `declared`.
struct state_part_block {
    struct slice owner, state, within;
    bool literal;
    struct ast_attr_list declared;
};

static bool state_part_item(void *context, struct parser *p, struct syntax_error *error) {
    struct state_part_block *block = context;
    struct ast_attr_list rows = {};
    if (parser_at_punct(p, TEXT("#"))) {
        TRY(parser_state_child(p, block->state, block->owner, &rows, error));
        if (!p->disabled)
            EXTEND(&block->declared, rows);
        return true;
    }
    // A child or another block in a state: rows only (`name=value`).
    if (parser_at_state(p) || parser_at_part(p)
        || (parser_peek_kind(p)->kind == TOKEN_KIND_IDENT && !parser_at_continuation(p)))
        return parser_err(
            p, TEXT("syntax-state"),
            format("a block in `{}`: a state part holds rows, and `#name:` with the rows of a child, "
                   "never another state or part",
                   block->state),
            error);
    if (block->literal) {
        TRY(parser_literal_line(p, block->within, &rows, error));
    } else {
        struct expr_list positional = {};
        TRY(parser_attr_line(p, &positional, &rows, true, (struct slice_syntax_span_pair_option){}, error));
        TRY(parser_item_end(p, error));
    }
    if (!p->disabled)
        EXTEND(&block->declared, rows);
    return true;
}

// states.rs:39-144
bool parser_state_part(struct parser *self, struct slice owner, bool literal, struct ast_attr_list *attrs,
                       struct syntax_error *error) {
    struct cst_mark_option sm = parser_mark(self);
    struct syntax_span colon = parser_next(self).span;
    struct lexer_token at = parser_next(self);
    if (at.kind.kind != TOKEN_KIND_IDENT)
        UNREACHABLE("at_state saw a name");
    struct slice name = at.kind.ident;
    struct syntax_span span = colon;
    span.end_col = at.span.end_col;
    struct slice state = format(":{}", name);
    if (!slice_list_has(STATE_STATES, name)) {
        struct slice_list names = {};
        EACH (known, STATE_STATES)
            PUSH(&names, format("`:{}`", *known));
        return state_refuse(format("`{}` is not a state Contract has; a state part is one of {}", state,
                                   slice_join(names, TEXT(", "))),
                            span, error);
    }
    if (parser_at_part(self)) {
        TRY(parser_part_in_state(self, owner, literal, attrs, state, error));
        parser_finish(self, sm, SYNTAX_KIND_STATE_BLOCK);
        return true;
    }
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, ":")
        && parser_peek2(self)->kind != TOKEN_KIND_NEWLINE && parser_peek2(self)->kind != TOKEN_KIND_EOF)
        return state_refuse(
            format("`{}` stands alone: a state part names one state, never a combination", state), span,
            error);
    struct slice prefix = format("{} ", state);
    EACH (a, *attrs)
        if (slice_starts(a->name, prefix))
            return state_refuse(format("a second `{}` in {}: write its rows in one block", state, owner),
                                span, error);
    struct slice within = format("{} {}", owner, state);
    struct state_part_block block = {.owner = owner, .state = state, .within = within, .literal = literal};
    TRY(parser_block_or_brace(self, state_part_item, &block, error));
    parser_finish(self, sm, SYNTAX_KIND_STATE_BLOCK);
    if (!block.declared.count) {
        *error = (struct syntax_error){
            TEXT("syntax-empty-block"),
            format("`{}` needs its rows indented under it: `background-color = \"accent.fill-pressed\"`",
                   state),
            span,
        };
        return false;
    }
    EACH (a, block.declared) {
        struct slice before = {}, after = {};
        struct slice property = a->name;
        if (slice_rsplit_once(a->name, TEXT(" "), &before, &after))
            property = after;
        TRY(parser_check_property_owner(property, a->span, within, error));
        struct slice name_in_state = state_attr(state, a->name);
        EACH (b, *attrs)
            if (slice_equal(b->name, name_in_state)) {
                *error = (struct syntax_error){
                    TEXT("syntax-duplicate-attr"),
                    format("`{}` appears twice in `{}` of {}", a->name, state, owner),
                    a->span,
                };
                return false;
            }
        struct ast_attr row = *a;
        row.name = name_in_state;
        PUSH(attrs, row);
    }
    return true;
}

// The rows of a named child's block, read one line at a time into `rows`.
struct state_child_block {
    struct slice child;
    struct ast_attr_list rows;
};

static bool state_child_item(void *context, struct parser *p, struct syntax_error *error) {
    struct state_child_block *block = context;
    if (!parser_at_continuation(p))
        return parser_err(
            p, TEXT("syntax-state"),
            format("a block in `{}`: a named child takes rows only, never a state, a part or another name",
                   block->child),
            error);
    struct expr_list positional = {};
    struct ast_attr_list rows = {};
    TRY(parser_attr_line(p, &positional, &rows, true, (struct slice_syntax_span_pair_option){}, error));
    TRY(parser_item_end(p, error));
    if (!p->disabled)
        EXTEND(&block->rows, rows);
    return true;
}

// states.rs:148-194
// `#name:` in `state`'s block, and the rows that the child with this `id` takes while its parent
// is in the state, under the child's name (`#dot opacity`).
static bool parser_state_child(struct parser *self, struct slice state, struct slice owner,
                               struct ast_attr_list *out, struct syntax_error *error) {
    struct cst_mark_option sm = parser_mark(self);
    struct syntax_span hash = parser_next(self).span;
    struct slice_syntax_span_pair ident = {};
    TRY(parser_ident(self, &ident, error));
    struct slice child = format("#{}", ident.first);
    struct syntax_span refuse_span = hash;
    refuse_span.end_col = ident.second.end_col;
    // An element's owner is its tag. A declaration (`style Row`) and a media block have two words.
    if (slice_contains(owner, TEXT(" ")))
        return state_refuse(
            format("`{}` in {}: a child is named only in an element's own `{}` block, outside `@media`",
                   child, owner, state),
            refuse_span, error);
    if (slice_in(state, ":disabled", ":checked"))
        return state_refuse(
            format("`{}` in `{}`: the app knows this state, so choose the value on the child, as "
                   "`opacity=(on ? 1 : 0.5)`. A name goes in `:active`, `:hover` or `:focus-visible`",
                   child, state),
            refuse_span, error);
    struct state_child_block block = {.child = child};
    TRY(parser_block_or_brace(self, state_child_item, &block, error));
    parser_finish(self, sm, SYNTAX_KIND_STATE_BLOCK);
    if (!block.rows.count)
        return state_refuse(format("`{}` needs its rows indented under it: `opacity=0.8`", child),
                            refuse_span, error);
    EACH (a, block.rows) {
        struct ast_attr row = *a;
        row.name = format("{} {}", child, a->name);
        PUSH(out, row);
    }
    return true;
}

// Whether a child named `name` is in reach: one element under the parent has that id, outside any `for`.
static bool states_child_in_reach(struct slice name, struct slice_list ids, struct slice_list repeated) {
    return slice_list_has(ids, name) && !slice_list_has(repeated, name);
}

// states.rs:198-231
bool states_check_children(struct ast_attr_list attrs, struct ast_node_list children,
                           struct syntax_error *error) {
    bool named = false;
    EACH (a, attrs)
        if (state_child_of(a->name).some) {
            named = true;
            break;
        }
    if (!named)
        return true;
    struct slice_list ids = {}, repeated = {};
    states_ids_in(children, &ids, &repeated);
    EACH (a, attrs) {
        struct slice_option child = state_child_of(a->name);
        if (!child.some || states_child_in_reach(child.value, ids, repeated))
            continue;
        struct slice name = child.value;
        struct slice message;
        if (slice_list_has(repeated, name) && slice_list_has(ids, name))
            message = format(
                "`#{}` is also the name of an element inside a `for`: give one of the two another name",
                name);
        else if (slice_list_has(repeated, name))
            message = format(
                "`#{}` is inside a `for`, which makes many of it: give each row its own state block, on "
                "the element that the `for` repeats",
                name);
        else if (!ids.count)
            message = format(
                "no child is named `{}`, and none has a name: give the child one, as `view#{}`, in this "
                "component",
                name, name);
        else {
            uint32_t kept = 0;
            for (uint32_t i = 0; i < ids.count; i++)
                if (!kept || !slice_equal(ids.at[kept - 1], ids.at[i]))
                    ids.at[kept++] = ids.at[i];
            ids.count = kept;
            struct slice_list shown = {};
            EACH (id, ids)
                PUSH(&shown, format("`#{}`", *id));
            message = format("no child is named `{}`; the names in reach are {}", name,
                             slice_join(shown, TEXT(", ")));
        }
        return state_refuse(message, a->span, error);
    }
    return true;
}

// states.rs:234-252
// The `id`s written as literals under an element, and those that a `for` under it repeats.
static void states_ids_in(struct ast_node_list nodes, struct slice_list *ids, struct slice_list *repeated) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT)
            EACH (a, node->element.attrs)
                if (a->value.kind == EXPR_STR && slice_is(a->name, "id"))
                    PUSH(ids, a->value.str.text);
        EACH (list, ast_node_child_lists(node)) {
            if (node->kind == AST_NODE_EACH) {
                struct slice_list inner = {};
                states_ids_in(*list, &inner, repeated);
                EXTEND(repeated, inner);
            } else {
                states_ids_in(*list, ids, repeated);
            }
        }
    }
}
