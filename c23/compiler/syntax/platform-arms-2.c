// contract/syntax/src/platform_arms.rs
#include "syntax.h"

static struct fact_option platform_fact_is(bool holds) {
    return (struct fact_option){true, {.kind = FACT_IS, .is = holds}};
}

static bool platform_settled_as(struct bool_option option, bool value) {
    return option.some && option.value == value;
}

static bool platform_untyped(const struct expr *e) {
    return e->kind == EXPR_NONE || (e->kind == EXPR_LIST && e->list.items.count == 0);
}

// A value with `none` or `[]` keeps both alternatives, because the other one settles its type.
static bool platform_has_untyped(const struct expr *e) {
    EACH (sub, expr_walk(e))
        if (platform_untyped(*sub))
            return true;
    return false;
}

// An inject is settled when it has no default, so every use provides it, or when the root provides it.
static bool platform_settled(const struct ast_file *file, const struct ast_component *component,
                             const struct ast_component *root, struct slice name) {
    if (!ast_file_prop_default(file, component->name, name))
        return true;
    if (!root)
        return false;
    EACH (binding, root->provides)
        if (slice_equal(binding->name, name))
            return true;
    return false;
}

// Copies a map shared with the caller the first time it changes, as `Cow::to_mut` does.
static void platform_own(struct slice_fact_map *facts, bool *owned) {
    if (!*owned)
        *facts = slice_fact_map_clone(*facts);
    *owned = true;
}

// platform_arms.rs:347-386
struct slice_fact_map platform_known_to(const struct platform *self,
                                        struct ast_file_ref_ast_component_ref_pair arg1,
                                        struct ast_file_ref_ast_component_ref_pair_list all,
                                        struct slice_fact_map injected) {
    const struct ast_file *file = arg1.first;
    const struct ast_component *component = arg1.second;
    struct slice_list names = {};
    EACH (param, component->injects)
        PUSH(&names, param->name);
    EACH (r, component->resources)
        PUSH(&names, r->name);
    EACH (derive, component->derives)
        PUSH(&names, derive->name);
    SORT(&names, slice_order);
    for (uint32_t i = 1; i < names.count; i++)
        if (slice_equal(names.at[i - 1], names.at[i]))
            return (struct slice_fact_map){};
    const struct ast_component *root = platform_arms_root(all);
    struct slice_fact_map facts = {};
    EACH (param, component->injects) {
        if (!platform_settled(file, component, root, param->name))
            continue;
        struct fact *found = slice_fact_map_get(injected, param->name);
        if (found)
            slice_fact_map_put(&facts, param->name, *found);
    }
    EACH (r, component->resources)
        if (slice_equal(r->source, PAGE) && inline_reads_device(r))
            slice_fact_map_put(&facts, r->name, (struct fact){.kind = FACT_PAGE});
    // A derive can read one that is written below it.
    for (;;) {
        uint32_t known = facts.count;
        EACH (derive, component->derives) {
            struct fact_option fact = platform_fact(self, &derive->expr, facts);
            if (fact.some)
                slice_fact_map_put(&facts, derive->name, fact.value);
        }
        if (facts.count == known)
            return facts;
    }
}

// platform_arms.rs:393-420
struct fact_option platform_fact(const struct platform *self, const struct expr *expr,
                                 struct slice_fact_map facts) {
    switch (expr->kind) {
    case EXPR_IDENT: {
        struct fact *found = slice_fact_map_get(facts, expr->ident.name);
        return found ? (struct fact_option){true, *found} : (struct fact_option){};
    }
    case EXPR_MEMBER: {
        if (!slice_is(expr->member.field, "platform"))
            return (struct fact_option){};
        struct fact_option page = platform_fact(self, expr->member.base, facts);
        if (!page.some || page.value.kind != FACT_PAGE)
            return (struct fact_option){};
        return (struct fact_option){true, {.kind = FACT_PLATFORM}};
    }
    case EXPR_UNARY: {
        if (expr->unary.op != UN_OP_NOT)
            return (struct fact_option){};
        struct fact_option of = platform_fact(self, expr->unary.operand, facts);
        if (!of.some || of.value.kind != FACT_IS)
            return (struct fact_option){};
        return platform_fact_is(!of.value.is);
    }
    case EXPR_BINARY: {
        enum bin_op op = expr->binary.op;
        const struct expr *left = expr->binary.left;
        const struct expr *right = expr->binary.right;
        // The right operand counts only where it runs. An undecided left operand always runs.
        if (op == BIN_OP_AND || op == BIN_OP_OR) {
            struct fact_option first = platform_fact(self, left, facts);
            if (!first.some || first.value.kind != FACT_IS)
                return (struct fact_option){};
            if (first.value.is == (op == BIN_OP_OR))
                return platform_fact_is(first.value.is);
            return platform_fact(self, right, facts);
        }
        if (op != BIN_OP_EQ && op != BIN_OP_NE)
            return (struct fact_option){};
        const struct slice *name;
        const struct expr *read;
        if (left->kind == EXPR_STR) {
            name = &left->str.text;
            read = right;
        } else if (right->kind == EXPR_STR) {
            name = &right->str.text;
            read = left;
        } else {
            return (struct fact_option){};
        }
        if (!platform_names(self, *name))
            return (struct fact_option){};
        struct fact_option subject = platform_fact(self, read, facts);
        if (!subject.some || subject.value.kind != FACT_PLATFORM)
            return (struct fact_option){};
        return platform_fact_is(slice_equal(*name, self->name) == (op == BIN_OP_EQ));
    }
    default:
        return (struct fact_option){};
    }
}

// platform_arms.rs:424-440
struct bool_option platform_settles(const struct platform *self, const struct expr *cond,
                                    struct slice_fact_map facts) {
    if (cond->kind == EXPR_UNARY && cond->unary.op == UN_OP_NOT) {
        struct bool_option of = platform_settles(self, cond->unary.operand, facts);
        return of.some ? (struct bool_option){true, !of.value} : (struct bool_option){};
    }
    if (cond->kind == EXPR_BINARY && (cond->binary.op == BIN_OP_AND || cond->binary.op == BIN_OP_OR)) {
        bool decides = cond->binary.op == BIN_OP_OR;
        struct bool_option left = platform_settles(self, cond->binary.left, facts);
        struct bool_option right = platform_settles(self, cond->binary.right, facts);
        if (platform_settled_as(left, decides) || platform_settled_as(right, decides))
            return (struct bool_option){true, decides};
        if (platform_settled_as(left, !decides) && platform_settled_as(right, !decides))
            return (struct bool_option){true, !decides};
        return (struct bool_option){};
    }
    struct fact_option fact = platform_fact(self, cond, facts);
    if (!fact.some || fact.value.kind != FACT_IS)
        return (struct bool_option){};
    return (struct bool_option){true, fact.value.is};
}

// platform_arms.rs:443-457
struct size_option platform_arm(const struct platform *self, const struct expr *subject,
                                struct match_pattern_ref_list patterns, struct slice_fact_map facts) {
    struct fact_option decided = platform_fact(self, subject, facts);
    if (!decided.some || decided.value.kind != FACT_PLATFORM)
        return (struct size_option){};
    for (uint32_t i = 0; i < patterns.count; i++) {
        const struct match_pattern *pattern = patterns.at[i];
        bool holds = false;
        switch (pattern->kind) {
        case MATCH_PATTERN_STR_LITS:
            EACH (name, pattern->str_lits)
                holds |= slice_equal(*name, self->name);
            break;
        case MATCH_PATTERN_WILDCARD:
            holds = true;
            break;
        case MATCH_PATTERN_VARIANT:
            break;
        }
        if (holds)
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

// platform_arms.rs:462-525
bool platform_run(const struct platform *self, struct stmt_list *body, struct slice_fact_map facts) {
    bool changed = false, owned = false;
    uint32_t at = 0;
    while (at < body->count) {
        bool last = at + 1 == body->count;
        struct stmt_list_option arm = {};
        struct stmt *stmt = &body->at[at];
        if (stmt->kind == STMT_IF) {
            struct fact_option cond = platform_fact(self, &stmt->if_.cond, facts);
            if (cond.some && cond.value.kind == FACT_IS) {
                struct stmt_list *taken = cond.value.is ? &stmt->if_.then : &stmt->if_.otherwise;
                arm = (struct stmt_list_option){true, TAKE(taken)};
            } else {
                struct bool_option holds = platform_settles(self, &stmt->if_.cond, facts);
                if (holds.some) {
                    struct stmt_list *never = holds.value ? &stmt->if_.otherwise : &stmt->if_.then;
                    changed |= never->count > 0;
                    never->count = 0;
                }
            }
        } else if (stmt->kind == STMT_MATCH_ARMS) {
            struct match_pattern_ref_list patterns = {};
            EACH (match_arm, stmt->match_arms.arms)
                PUSH(&patterns, &match_arm->pattern);
            struct size_option chosen = platform_arm(self, &stmt->match_arms.subject, patterns, facts);
            if (chosen.some) {
                struct stmt_list *taken = &stmt->match_arms.arms.at[chosen.value].body;
                arm = (struct stmt_list_option){true, TAKE(taken)};
            }
        }
        if (arm.some) {
            changed = true;
            struct syntax_span span = stmt_span(stmt);
            // Its locals end with it.
            bool has_local = false;
            EACH (inner, arm.value)
                has_local |= inner->kind == STMT_LET;
            if (!last && has_local) {
                body->at[at] = (struct stmt){.kind = STMT_IF,
                                             .if_ = {.cond = {.kind = EXPR_BOOL, .bool_ = {true, span}},
                                                     .then = arm.value,
                                                     .span = span}};
            } else {
                REMOVE(body, at, 1);
                for (uint32_t k = 0; k < arm.value.count; k++)
                    INSERT(body, at + k, arm.value.at[k]);
                continue;
            }
        }
        struct stmt *now = &body->at[at];
        EACH (exprs, stmt_exprs_mut(now))
            changed |= platform_choose(self, *exprs, facts, false);
        EACH (pair, stmt_scoped_blocks_mut(now))
            changed |= platform_run(self, pair->first, platform_arms_visible(facts, pair->second));
        if (now->kind == STMT_LET) {
            struct fact_option fact = platform_fact(self, &now->let.expr, facts);
            if (fact.some) {
                platform_own(&facts, &owned);
                slice_fact_map_put(&facts, now->let.name, fact.value);
            } else if (slice_fact_map_has(facts, now->let.name)) {
                platform_own(&facts, &owned);
                slice_fact_map_remove(&facts, now->let.name, NULL);
            }
        }
        at++;
    }
    return changed;
}

// platform_arms.rs:530-592
bool platform_select(const struct platform *self, struct ast_node_list *nodes, struct slice_fact_map facts) {
    bool changed = false;
    uint32_t at = 0;
    while (at < nodes->count) {
        struct ast_node *node = &nodes->at[at];
        struct ast_node_list_option arm = {};
        if (node->kind == AST_NODE_WHEN) {
            struct fact_option cond = platform_fact(self, &node->when.cond, facts);
            if (cond.some && cond.value.kind == FACT_IS) {
                struct ast_node_list *taken = cond.value.is ? &node->when.then : &node->when.otherwise;
                arm = (struct ast_node_list_option){true, TAKE(taken)};
            } else {
                struct bool_option holds = platform_settles(self, &node->when.cond, facts);
                if (holds.some) {
                    struct ast_node_list *never = holds.value ? &node->when.otherwise : &node->when.then;
                    changed |= never->count > 0;
                    never->count = 0;
                }
            }
        } else if (node->kind == AST_NODE_MATCH_ARMS) {
            struct match_pattern_ref_list patterns = {};
            EACH (match_arm, node->match_arms.arms)
                PUSH(&patterns, &match_arm->pattern);
            struct size_option chosen = platform_arm(self, &node->match_arms.subject, patterns, facts);
            if (chosen.some) {
                struct ast_node_list *taken = &node->match_arms.arms.at[chosen.value].body;
                arm = (struct ast_node_list_option){true, TAKE(taken)};
            }
        }
        if (arm.some) {
            REMOVE(nodes, at, 1);
            for (uint32_t k = 0; k < arm.value.count; k++)
                INSERT(nodes, at + k, arm.value.at[k]);
            changed = true;
            continue;
        }
        bool element = node->kind == AST_NODE_ELEMENT;
        struct expr_list texts = {};
        struct ast_attr_list attrs = {};
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            texts = node->element.positional;
            attrs = node->element.attrs;
            break;
        case AST_NODE_USE:
            attrs = node->use.args;
            break;
        case AST_NODE_WITH_STYLE:
            attrs = node->with_style.attrs;
            break;
        case AST_NODE_SECTION:
            attrs = node->section.attrs;
            break;
        default:
            break;
        }
        EACH (text, texts)
            changed |= platform_choose(self, text, facts, false);
        EACH (attr, attrs) {
            bool styled =
                element && (slice_is(attr->name, "class") || slice_equal(attr->name, STYLE_LIST_ATTR));
            if (attr->value.kind == EXPR_LIST && slice_equal(attr->name, STYLE_LIST_ATTR)) {
                EACH (style, attr->value.list.items)
                    changed |= platform_choose(self, style, facts, styled);
            } else {
                changed |= platform_choose(self, &attr->value, facts, styled);
            }
        }
        EACH (pair, ast_node_scoped_child_lists_mut(node))
            changed |= platform_select(self, pair->first, platform_arms_visible(facts, pair->second));
        at++;
    }
    return changed;
}

// platform_arms.rs:597-619
bool platform_choose(const struct platform *self, struct expr *expr, struct slice_fact_map facts,
                     bool style) {
    bool changed = false;
    while (expr->kind == EXPR_TERNARY) {
        struct fact_option cond = platform_fact(self, expr->ternary.condition, facts);
        if (!cond.some || cond.value.kind != FACT_IS)
            break;
        struct expr *value = cond.value.is ? expr->ternary.yes : expr->ternary.no;
        if (!style && platform_has_untyped(value))
            break;
        struct syntax_span span = expr->ternary.span;
        *expr = REPLACE(value, (struct expr){.kind = EXPR_NONE, .none = span});
        changed = true;
    }
    EACH (operand, expr_scoped_operands_mut(expr))
        changed |=
            platform_choose(self, operand->first, platform_arms_visible(facts, operand->second), false);
    return changed;
}
