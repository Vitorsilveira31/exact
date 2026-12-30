// contract/lower/src/warnings/screens.rs
#include "../lower.h"

static bool screens_app_names_pages(const struct screens_app *self,
                                    struct expr_ref_ast_node_list_pair_list arms);
static bool screens_app_viewport_only(const struct screens_app *self, const struct expr *cond);
static bool screens_complements(const struct expr *a, const struct expr *b);

// screens.rs:335-341
// Whether a choice's arms compare one state with three pages or more.
static bool screens_app_names_pages(const struct screens_app *self,
                                    struct expr_ref_ast_node_list_pair_list arms) {
    struct slice_slice_set_map pages = {};
    EACH (arm, arms) {
        if (!arm->first)
            continue;
        struct slice_slice_expr_ref_triple_option test = screens_app_page_test(self, arm->first);
        if (test.some)
            slice_set_add(slice_slice_set_map_entry(&pages, test.value.first, nullptr), test.value.second);
    }
    EACH (entry, pages)
        if (entry->value.count >= 3)
            return true;
    return false;
}

// screens.rs:343-346
static bool screens_app_viewport_only(const struct screens_app *self, const struct expr *cond) {
    struct screens_reads reads = screens_app_reads(self, cond);
    return reads.viewport && !reads.data && !reads.unknown && !reads.states.count;
}

// screens.rs:348-364
struct expr_ref_expr_ref_pair_option screens_app_complementary(const struct screens_app *self,
                                                               const struct expr *a, const struct expr *b) {
    if (screens_complements(a, b))
        return (struct expr_ref_expr_ref_pair_option){true, {a, b}};
    if (a->kind == EXPR_BINARY && a->binary.op == BIN_OP_OR && b->kind == EXPR_BINARY
        && b->binary.op == BIN_OP_OR) {
        // Both panes coexist under the same viewport predicate. Different
        // predicates do not establish a split, even if the states oppose.
        for (int i = 0; i < 2; i++) {
            const struct expr *av = i ? a->binary.right : a->binary.left;
            const struct expr *ap = i ? a->binary.left : a->binary.right;
            for (int j = 0; j < 2; j++) {
                const struct expr *bv = j ? b->binary.right : b->binary.left;
                const struct expr *bp = j ? b->binary.left : b->binary.right;
                if (screens_same(av, bv) && screens_complements(ap, bp)
                    && screens_app_viewport_only(self, av))
                    return (struct expr_ref_expr_ref_pair_option){true, {ap, bp}};
            }
        }
    }
    return (struct expr_ref_expr_ref_pair_option){};
}

// screens.rs:368-425
bool screens_app_swaps(const struct screens_app *self, struct expr_ref_ast_node_list_pair_list arms) {
    if (arms.count < 2)
        return false;
    bool named = screens_app_names_pages(self, arms);
    // An arm keyed on a resource or a mutation, and a last `else` after
    // one, is a loading, error or empty view. Viewport reads count here too:
    // only a sibling split has its shared viewport predicate removed first.
    struct slice_set states = {};
    bool data = false;
    struct ast_node_list_list screens = {};
    EACH (arm, arms) {
        bool keyed;
        if (arm->first) {
            struct screens_reads reads = screens_app_reads(self, arm->first);
            keyed = reads.data || reads.viewport;
            data |= keyed;
            if (!keyed)
                EACH (state, reads.states)
                    slice_set_add(&states, *state);
        } else {
            keyed = data;
        }
        struct screens_seen seen = {};
        screens_look(arm->second, &seen);
        if (!keyed && (seen.heading || named) && seen.controls >= 2)
            PUSH(&screens, arm->second);
    }
    if (screens.count < 2 || !states.count)
        return false;
    EACH (state, states)
        if ((!named && ast_component_persists(self->root, *state)) || slice_set_has(self->picked, *state))
            return false;
    // A choice driven solely by the declared router's route name (`top(nav).name`)
    // is URL-addressed routing (P10), not hidden component-state navigation.
    if (self->file->routes.some && states.count == 1
        && slice_set_has(states, self->file->routes.value.slot)) {
        struct slice router = self->file->routes.value.slot;
        bool names_only = true;
        EACH (arm, arms)
            if (arm->first && !screens_app_router_name_only(self, arm->first, router)) {
                names_only = false;
                break;
            }
        if (names_only)
            return false;
    }
    // A press inside a screen moves the swap: the detail's Back, a row.
    EACH (screen, screens) {
        struct expr_ref_list presses = {};
        screens_pressed(*screen, &presses);
        EACH (press, presses) {
            struct slice_set assigned = screens_app_assigns(self, *press);
            EACH (state, states)
                if (slice_set_has(assigned, *state))
                    return true;
        }
    }
    return false;
}

// screens.rs:447-466
void screens_look(struct ast_node_list nodes, struct screens_seen *seen) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct slice tag = node->element.tag;
            struct ast_attr_list attrs = node->element.attrs;
            struct slice_option display = warnings_literal(attrs, TEXT("display"));
            if (slice_is(tag, "dialog") || warnings_has(attrs, TEXT("popover"))
                || (display.some && slice_is(display.value, "none")))
                continue;
            if (slice_list_has(SCREENS_CONTROLS, tag) || warnings_has(attrs, TEXT("press"))) {
                seen->controls++;
                continue;
            }
            if (slice_is(tag, "text")) {
                struct slice_option role = warnings_literal(attrs, TEXT("role"));
                if ((role.some && slice_is(role.value, "heading")) || warnings_has(attrs, TEXT("aria-level")))
                    seen->heading = true;
            }
        }
        EACH (list, ast_node_child_lists(node))
            screens_look(*list, seen);
    }
}

// screens.rs:469-478
const struct ast_node *screens_authored(struct ast_node_list nodes, struct syntax_span span) {
    EACH (node, nodes) {
        if ((node->kind == AST_NODE_WHEN || node->kind == AST_NODE_MATCH)
            && syntax_span_equal(ast_node_span(node), span))
            return node;
        EACH (list, ast_node_child_lists(node)) {
            const struct ast_node *found = screens_authored(*list, span);
            if (found)
                return found;
        }
    }
    return nullptr;
}

// screens.rs:481-485
bool screens_places_children(struct ast_node_list nodes) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_CHILDREN)
            return true;
        EACH (list, ast_node_child_lists(node))
            if (screens_places_children(*list))
                return true;
    }
    return false;
}

// screens.rs:488-503
void screens_pressed(struct ast_node_list nodes, struct expr_ref_list *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct ast_attr_list attrs = node->element.attrs;
            if (slice_is(node->element.tag, "dialog") || warnings_has(attrs, TEXT("popover")))
                continue;
            EACH (attr, attrs)
                if (slice_in(attr->name, "press", "submit"))
                    PUSH(out, &attr->value);
        }
        EACH (list, ast_node_child_lists(node))
            screens_pressed(*list, out);
    }
}

// screens.rs:507-513
bool screens_route_stack(const struct expr *list) {
    if (list->kind == EXPR_CALL)
        return slice_is(list->call.name, "stack");
    if (list->kind == EXPR_MEMBER)
        return slice_in(list->member.field, "stack", "tabs");
    return false;
}

// screens.rs:515-525
struct expr_ref_ast_node_list_pair_option screens_single_when(const struct ast_node *node) {
    if (node->kind == AST_NODE_WHEN && !node->when.otherwise.count)
        return (struct expr_ref_ast_node_list_pair_option){true, {&node->when.cond, node->when.then}};
    return (struct expr_ref_ast_node_list_pair_option){};
}

// screens.rs:527-541
static bool screens_complements(const struct expr *a, const struct expr *b) {
    if ((a->kind == EXPR_UNARY && a->unary.op == UN_OP_NOT && screens_same(a->unary.operand, b))
        || (b->kind == EXPR_UNARY && b->unary.op == UN_OP_NOT && screens_same(a, b->unary.operand)))
        return true;
    if (a->kind != EXPR_BINARY || b->kind != EXPR_BINARY)
        return false;
    bool opposite = (a->binary.op == BIN_OP_EQ && b->binary.op == BIN_OP_NE)
                    || (a->binary.op == BIN_OP_NE && b->binary.op == BIN_OP_EQ);
    return opposite && screens_same(a->binary.left, b->binary.left)
           && screens_same(a->binary.right, b->binary.right);
}

// screens.rs:545-569
bool screens_same(const struct expr *a, const struct expr *b) {
    if (a->kind != b->kind)
        return false;
    switch (a->kind) {
    case EXPR_IDENT:
        return slice_equal(a->ident.name, b->ident.name);
    case EXPR_STR:
        return slice_equal(a->str.text, b->str.text);
    case EXPR_NUMBER:
        return a->number.value == b->number.value;
    case EXPR_BOOL:
        return a->bool_.value == b->bool_.value;
    case EXPR_NONE:
        return true;
    case EXPR_SOME:
        return screens_same(a->some.value, b->some.value);
    case EXPR_LIST:
        if (a->list.items.count != b->list.items.count)
            return false;
        for (uint32_t i = 0; i < a->list.items.count; i++)
            if (!screens_same(&a->list.items.at[i], &b->list.items.at[i]))
                return false;
        return true;
    case EXPR_TERNARY:
        return screens_same(a->ternary.condition, b->ternary.condition)
               && screens_same(a->ternary.yes, b->ternary.yes) && screens_same(a->ternary.no, b->ternary.no);
    case EXPR_MEMBER:
        return slice_equal(a->member.field, b->member.field) && screens_same(a->member.base, b->member.base);
    case EXPR_UNARY:
        return a->unary.op == b->unary.op && screens_same(a->unary.operand, b->unary.operand);
    case EXPR_BINARY:
        return a->binary.op == b->binary.op && screens_same(a->binary.left, b->binary.left)
               && screens_same(a->binary.right, b->binary.right);
    case EXPR_CALL:
        if (!slice_equal(a->call.name, b->call.name) || a->call.args.count != b->call.args.count)
            return false;
        for (uint32_t i = 0; i < a->call.args.count; i++)
            if (!screens_same(&a->call.args.at[i], &b->call.args.at[i]))
                return false;
        return true;
    default:
        // Copies of one inlined derive have the same spans too.
        return expr_equal(a, b);
    }
}

// screens.rs:574-601
struct expr_ref_ast_node_list_pair_list screens_choice(const struct ast_node *node) {
    struct expr_ref_ast_node_list_pair_list arms = {};
    if (node->kind == AST_NODE_WHEN) {
        PUSH(&arms, {&node->when.cond, node->when.then});
        struct ast_node_list otherwise = node->when.otherwise;
        if (otherwise.count == 1 && otherwise.at[0].kind == AST_NODE_WHEN)
            EXTEND(&arms, screens_choice(&otherwise.at[0]));
        else if (otherwise.count)
            PUSH(&arms, {nullptr, otherwise});
    } else if (node->kind == AST_NODE_MATCH) {
        PUSH(&arms, {&node->match.subject, node->match.some.second});
        PUSH(&arms, {&node->match.subject, node->match.none});
    }
    return arms;
}

// screens.rs:604-634
void screens_assigned(struct stmt_list body, struct slice_set *out) {
    EACH (stmt, body) {
        switch (stmt->kind) {
        case STMT_ASSIGN:
            slice_set_add(out, stmt->assign.target);
            break;
        case STMT_IF:
            screens_assigned(stmt->if_.then, out);
            screens_assigned(stmt->if_.otherwise, out);
            break;
        case STMT_MATCH:
            screens_assigned(stmt->match.some.second, out);
            screens_assigned(stmt->match.none, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                screens_assigned(arm->body, out);
            break;
        case STMT_CALL:
            screens_assigned(stmt->call.body, out);
            break;
        case STMT_LET:
        case STMT_COMMAND:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// screens.rs:638-643
void screens_idents(const struct expr *e, struct slice_list *out) {
    EACH (x, expr_walk(e))
        if ((*x)->kind == EXPR_IDENT)
            PUSH(out, (*x)->ident.name);
}
