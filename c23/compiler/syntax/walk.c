// contract/syntax/src/walk.rs
// The one traversal of a view, of an expression and of a statement: what is
// directly under each, with the names bound over it. A pass that only descends
// uses these instead of matching every kind, so a new kind is one edit here.
#include "syntax.h"

const struct binds BINDS_NONE = {.names = {}, .index = {}};

struct binds binds_one(struct slice name) {
    return (struct binds){.names = LIST_OF(struct slice_list, name)};
}

struct binds binds_slice(struct slice_list names) {
    return (struct binds){.names = names};
}

struct slice_list binds_iter(struct binds self) {
    if (!self.index.some)
        return self.names;
    struct slice_list names = COPY(self.names);
    PUSH(&names, self.index.value);
    return names;
}

bool binds_contains(struct binds self, struct slice name) {
    return slice_list_has(self.names, name) || (self.index.some && slice_equal(self.index.value, name));
}

bool binds_is_empty(struct binds self) {
    return !self.names.count && !self.index.some;
}

static struct binds item_binds(struct slice var, struct slice_option index) {
    return (struct binds){LIST_OF(struct slice_list, var), index};
}

struct ast_node_list_mut_binds_pair_list ast_node_scoped_child_lists_mut(struct ast_node *self) {
    struct ast_node_list_mut_binds_pair_list lists = {};
    switch (self->kind) {
    case AST_NODE_ELEMENT:
        PUSH(&lists, {&self->element.children, BINDS_NONE});
        break;
    case AST_NODE_USE:
        PUSH(&lists, {&self->use.children, BINDS_NONE});
        break;
    case AST_NODE_WITH_STYLE:
        PUSH(&lists, {&self->with_style.body, BINDS_NONE});
        break;
    case AST_NODE_SECTION:
        PUSH(&lists, {&self->section.body, BINDS_NONE});
        break;
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_HOLE:
    case AST_NODE_SLOT:
        break;
    case AST_NODE_WHEN:
        PUSH(&lists, {&self->when.then, BINDS_NONE});
        PUSH(&lists, {&self->when.otherwise, BINDS_NONE});
        break;
    case AST_NODE_EACH:
        PUSH(&lists, {&self->each.body, item_binds(self->each.var, self->each.index)});
        break;
    case AST_NODE_MATCH:
        PUSH(&lists, {&self->match.some.second, binds_one(self->match.some.first)});
        PUSH(&lists, {&self->match.none, BINDS_NONE});
        break;
    case AST_NODE_LET:
        PUSH(&lists, {&self->let.body, binds_one(self->let.name)});
        break;
    case AST_NODE_MATCH_ARMS:
        EACH (arm, self->match_arms.arms)
            PUSH(&lists, {&arm->body, binds_slice(match_pattern_bindings(&arm->pattern))});
        break;
    }
    return lists;
}

struct ast_node_list_binds_pair_list ast_node_scoped_child_lists(const struct ast_node *self) {
    struct ast_node_list_binds_pair_list lists = {};
    EACH (child, ast_node_scoped_child_lists_mut((struct ast_node *)self))
        PUSH(&lists, {*child->first, child->second});
    return lists;
}

struct ast_node_list_list ast_node_child_lists(const struct ast_node *self) {
    struct ast_node_list_list lists = {};
    EACH (child, ast_node_scoped_child_lists_mut((struct ast_node *)self))
        PUSH(&lists, *child->first);
    return lists;
}

struct ast_node_list_mut_list ast_node_child_lists_mut(struct ast_node *self) {
    struct ast_node_list_mut_list lists = {};
    EACH (child, ast_node_scoped_child_lists_mut(self))
        PUSH(&lists, child->first);
    return lists;
}

struct ast_node_ref_list ast_node_children(const struct ast_node *self) {
    struct ast_node_ref_list children = {};
    EACH (list, ast_node_child_lists(self))
        EACH (child, *list)
            PUSH(&children, child);
    return children;
}

static void push_values(struct expr_ref_list *out, struct ast_attr_list attributes) {
    EACH (attribute, attributes)
        PUSH(out, &attribute->value);
}

struct expr_ref_list ast_node_exprs(const struct ast_node *self) {
    struct expr_ref_list out = {};
    switch (self->kind) {
    case AST_NODE_ELEMENT:
        EACH (value, self->element.positional)
            PUSH(&out, value);
        push_values(&out, self->element.attrs);
        break;
    case AST_NODE_USE:
        push_values(&out, self->use.args);
        break;
    case AST_NODE_WITH_STYLE:
        push_values(&out, self->with_style.attrs);
        break;
    case AST_NODE_SECTION:
        if (self->section.when.some)
            PUSH(&out, &self->section.when.value);
        push_values(&out, self->section.attrs);
        break;
    case AST_NODE_CHILDREN:
    case AST_NODE_EMPTY:
    case AST_NODE_HOLE:
    case AST_NODE_SLOT:
        break;
    case AST_NODE_WHEN:
        PUSH(&out, &self->when.cond);
        break;
    case AST_NODE_EACH:
        PUSH(&out, &self->each.list);
        PUSH(&out, &self->each.key);
        break;
    case AST_NODE_MATCH:
        PUSH(&out, &self->match.subject);
        break;
    case AST_NODE_MATCH_ARMS:
        PUSH(&out, &self->match_arms.subject);
        if (self->match_arms.outcome && self->match_arms.outcome->gate)
            PUSH(&out, self->match_arms.outcome->gate);
        break;
    case AST_NODE_LET:
        PUSH(&out, &self->let.value);
        break;
    }
    return out;
}

static void walk_nodes(struct ast_node_list nodes, struct ast_node_ref_list *out) {
    EACH (node, nodes) {
        PUSH(out, node);
        EACH (child, ast_node_scoped_child_lists_mut(node))
            walk_nodes(*child->first, out);
    }
}

struct ast_node_ref_list ast_node_walk(struct ast_node_list nodes) {
    struct ast_node_ref_list out = {};
    walk_nodes(nodes, &out);
    return out;
}

struct expr_mut_list stmt_exprs_mut(struct stmt *self) {
    struct expr_mut_list out = {};
    struct expr_list args = {};
    switch (self->kind) {
    case STMT_LET:
        PUSH(&out, &self->let.expr);
        break;
    case STMT_ASSIGN:
        PUSH(&out, &self->assign.expr);
        break;
    case STMT_IF:
        PUSH(&out, &self->if_.cond);
        break;
    case STMT_MATCH:
        PUSH(&out, &self->match.subject);
        break;
    case STMT_MATCH_ARMS:
        PUSH(&out, &self->match_arms.subject);
        break;
    case STMT_COMMAND:
        args = self->command.args;
        break;
    case STMT_CALL:
        args = self->call.args;
        break;
    case STMT_SEND:
        args = self->send.args;
        break;
    case STMT_REFRESH:
    case STMT_MORE:
    case STMT_RETRY:
        break;
    }
    EACH (arg, args)
        PUSH(&out, arg);
    if (self->kind == STMT_SEND && self->send.key.some)
        PUSH(&out, &self->send.key.value);
    return out;
}

struct expr_ref_list stmt_exprs(const struct stmt *self) {
    struct expr_ref_list out = {};
    EACH (e, stmt_exprs_mut((struct stmt *)self))
        PUSH(&out, *e);
    return out;
}

struct stmt_list_mut_binds_pair_list stmt_scoped_blocks_mut(struct stmt *self) {
    struct stmt_list_mut_binds_pair_list out = {};
    switch (self->kind) {
    case STMT_IF:
        PUSH(&out, {&self->if_.then, BINDS_NONE});
        PUSH(&out, {&self->if_.otherwise, BINDS_NONE});
        break;
    case STMT_MATCH:
        PUSH(&out, {&self->match.some.second, binds_one(self->match.some.first)});
        PUSH(&out, {&self->match.none, BINDS_NONE});
        break;
    case STMT_MATCH_ARMS:
        EACH (arm, self->match_arms.arms)
            PUSH(&out, {&arm->body, binds_slice(match_pattern_bindings(&arm->pattern))});
        break;
    case STMT_CALL:
        PUSH(&out, {&self->call.body, BINDS_NONE});
        break;
    default:
        break;
    }
    return out;
}

struct stmt_list_list stmt_blocks(const struct stmt *self) {
    struct stmt_list_list out = {};
    EACH (block, stmt_scoped_blocks_mut((struct stmt *)self))
        PUSH(&out, *block->first);
    return out;
}

// The operand after the ones already read, or null. `at` counts the parts read.
static struct expr *next_operand(struct expr *self, size_t *at, struct binds *binds) {
    *binds = BINDS_NONE;
    size_t i = (*at)++;
    struct expr_list items = {};
    struct expr *one = nullptr;
    switch (self->kind) {
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
    case EXPR_IDENT:
        return nullptr;
    case EXPR_TEMPLATE:
        for (; i < self->template.parts.count; i = (*at)++)
            if (self->template.parts.at[i].kind == TEMPLATE_PART_EXPR)
                return &self->template.parts.at[i].expr;
        return nullptr;
    case EXPR_LIST:
        items = self->list.items;
        break;
    case EXPR_CALL:
        items = self->call.args;
        break;
    case EXPR_ENUM_VARIANT:
        items = self->enum_variant.args;
        break;
    case EXPR_RECORD_UPDATE:
        if (!i)
            return self->record_update.base;
        i--;
        items = self->record_update.fields;
        break;
    case EXPR_SOME:
        one = self->some.value;
        break;
    case EXPR_MEMBER:
        one = self->member.base;
        break;
    case EXPR_NAMED_ARG:
        one = self->named_arg.value;
        break;
    case EXPR_UNARY:
        one = self->unary.operand;
        break;
    case EXPR_TYPED:
        one = self->typed.value;
        break;
    case EXPR_OUTCOME_IS:
        one = self->outcome_is.subject;
        break;
    case EXPR_PARSE_ID:
        one = self->parse_id.expr;
        break;
    case EXPR_BINARY:
        return i == 0 ? self->binary.left : i == 1 ? self->binary.right : nullptr;
    case EXPR_TERNARY:
        return i == 0 ? self->ternary.condition : i == 1 ? self->ternary.yes : i == 2 ? self->ternary.no : nullptr;
    case EXPR_MATCH:
        if (i == 1)
            *binds = binds_one(self->match.var);
        return i == 0 ? self->match.subject : i == 1 ? self->match.some : i == 2 ? self->match.none : nullptr;
    case EXPR_ENUM_MATCH: {
        struct expr *gate = self->enum_match.outcome ? self->enum_match.outcome->gate : nullptr;
        if (i == 0)
            return self->enum_match.subject;
        if (i == 1 && gate)
            return gate;
        i -= gate ? 2 : 1;
        if (i >= self->enum_match.arms.count)
            return nullptr;
        struct enum_match_arm *arm = &self->enum_match.arms.at[i];
        *binds = binds_slice(match_pattern_bindings(&arm->pattern));
        return &arm->body;
    }
    case EXPR_ARROW:
        *binds = binds_slice(self->arrow.params);
        one = self->arrow.body;
        break;
    case EXPR_LET:
        if (i == 1)
            *binds = binds_one(self->let.name);
        return i == 0 ? self->let.value : i == 1 ? self->let.body : nullptr;
    }
    if (one)
        return i == 0 ? one : nullptr;
    return i < items.count ? &items.at[i] : nullptr;
}

struct expr_mut_binds_pair_list expr_scoped_operands_mut(struct expr *self) {
    struct expr_mut_binds_pair_list out = {};
    size_t at = 0;
    struct binds binds;
    for (struct expr *e; (e = next_operand(self, &at, &binds));)
        PUSH(&out, {e, binds});
    return out;
}

struct expr_ref_binds_pair_list expr_scoped_operands(const struct expr *self) {
    struct expr_ref_binds_pair_list out = {};
    size_t at = 0;
    struct binds binds;
    for (struct expr *e; (e = next_operand((struct expr *)self, &at, &binds));)
        PUSH(&out, {e, binds});
    return out;
}

struct expr_mut_list expr_operands_mut(struct expr *self) {
    struct expr_mut_list out = {};
    size_t at = 0;
    struct binds binds;
    for (struct expr *e; (e = next_operand(self, &at, &binds));)
        PUSH(&out, e);
    return out;
}

struct expr_ref_list expr_operands(const struct expr *self) {
    struct expr_ref_list out = {};
    size_t at = 0;
    struct binds binds;
    for (struct expr *e; (e = next_operand((struct expr *)self, &at, &binds));)
        PUSH(&out, e);
    return out;
}

static void walk_expr(struct expr *self, struct expr_ref_list *out) {
    PUSH(out, self);
    size_t at = 0;
    struct binds binds;
    for (struct expr *e; (e = next_operand(self, &at, &binds));)
        walk_expr(e, out);
}

struct expr_ref_list expr_walk(const struct expr *self) {
    struct expr_ref_list out = {};
    walk_expr((struct expr *)self, &out);
    return out;
}
