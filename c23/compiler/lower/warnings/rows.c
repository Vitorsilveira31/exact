// contract/lower/src/warnings/rows.rs
#include "../lower.h"

static const struct slice WALKS_1[] = {
    TEXT("filter"), TEXT("map"),    TEXT("includes"), TEXT("indexOf"),
    TEXT("join"),   TEXT("concat"), TEXT("slice"),    TEXT("sortBy"),
};
const struct slice_list WALKS = {(void *)WALKS_1, 8, 0};
static const struct slice ROWS_PLAIN_1[] = {
    TEXT("view"),
    TEXT("box"),
    TEXT("column"),
    TEXT("row"),
    TEXT("hr"),
    TEXT("main"),
    TEXT("header"),
    TEXT("nav"),
    TEXT("section"),
    TEXT("footer"),
    TEXT("article"),
    TEXT("aside"),
    TEXT("time"),
    TEXT("text"),
    TEXT("span"),
    TEXT("p"),
    TEXT("h1"),
    TEXT("h2"),
    TEXT("h3"),
    TEXT("h4"),
    TEXT("h5"),
    TEXT("h6"),
    TEXT("strong"),
    TEXT("em"),
    TEXT("b"),
    TEXT("i"),
    TEXT("u"),
    TEXT("s"),
    TEXT("small"),
    TEXT("code"),
    TEXT("mark"),
    TEXT("sub"),
    TEXT("sup"),
    TEXT("br"),
    TEXT("image"),
    TEXT("img"),
    TEXT("figure"),
    TEXT("figcaption"),
    TEXT("svg"),
    TEXT("g"),
    TEXT("path"),
    TEXT("polyline"),
    TEXT("polygon"),
    TEXT("circle"),
    TEXT("ellipse"),
    TEXT("line"),
    TEXT("rect"),
    TEXT("defs"),
    TEXT("linearGradient"),
    TEXT("radialGradient"),
    TEXT("stop"),
    TEXT("clipPath"),
    TEXT("tspan"),
};
const struct slice_list ROWS_PLAIN = {(void *)ROWS_PLAIN_1, 53, 0};

static bool rows_holding_attr(struct slice name);

// `a * b`, or the largest number when that does not fit.
static uint64_t rows_saturating_mul(uint64_t a, uint64_t b) {
    if (b && a > UINT64_MAX / b)
        return UINT64_MAX;
    return a * b;
}

// The type of `e`, or unknown when it cannot be inferred.
static struct types_ty rows_type_of(const struct expr *e, const struct types_scope *scope,
                                    const struct types_shapes *shapes) {
    struct type_error error = {};
    struct types_ty ty = {TYPES_TY_UNKNOWN};
    if (!inference_infer(e, scope, shapes, &ty, &error))
        return (struct types_ty){TYPES_TY_UNKNOWN};
    return ty;
}

// rows.rs:37-45
struct slice_slice_pair_option rows_path(const struct expr *e) {
    if (e->kind == EXPR_IDENT)
        return (struct slice_slice_pair_option){true, {e->ident.name, e->ident.name}};
    if (e->kind == EXPR_MEMBER) {
        struct slice_slice_pair_option inner = rows_path(e->member.base);
        if (!inner.some)
            return (struct slice_slice_pair_option){};
        struct slice path = format("{}.{}", inner.value.first, e->member.field);
        return (struct slice_slice_pair_option){true, {path, inner.value.second}};
    }
    return (struct slice_slice_pair_option){};
}

// rows.rs:49-57
bool rows_data(struct slice root, const struct types_scope *scope) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, root);
    if (!found.some)
        return false;
    enum ref_kind kind = found.value.first.kind;
    return kind == REF_SLOT || kind == REF_DERIVE || kind == REF_RESOURCE || kind == REF_PROP;
}

// rows.rs:60-66
struct types_ty_u64_option_pair_option rows_list(const struct expr *e, const struct types_scope *scope,
                                                 const struct types_shapes *shapes) {
    struct types_ty ty = rows_type_of(e, scope, shapes);
    if (ty.kind == TYPES_TY_LIST)
        return (struct types_ty_u64_option_pair_option){true, {*ty.list, {}}};
    if (ty.kind == TYPES_TY_BOUNDED_LIST)
        return (struct types_ty_u64_option_pair_option){
            true, {*ty.bounded_list.item, {true, ty.bounded_list.maximum}}};
    return (struct types_ty_u64_option_pair_option){};
}

// rows.rs:81-100
void lower_rows_rows_warn(struct lower_rows_rows *self, struct slice outer, struct slice inner,
                          struct slice how, struct u64_option most, struct syntax_span span) {
    struct u64_option steps = {};
    if (self->drawn.some && most.some)
        steps = (struct u64_option){true, rows_saturating_mul(self->drawn.value, most.value)};
    if (steps.some && steps.value <= FEW)
        return;
    struct u32_u32_u32_u32_tuple key = {span.source_id, span.line, span.col, span.end_col};
    if (!u32_u32_u32_u32_tuple_set_add(&self->seen, key))
        return;
    struct slice here = steps.some ? format("up to {} steps here, ", steps.value) : (struct slice){};
    struct lower_error error = {
        TEXT("lower-row-lookup"),
        format("each row of `{}` searches `{}` ({}), so an update walks every row times every item ({}"
               "1,000 × 1,000 is about 100 ms on a Mac): join it in the data module, giving each row the "
               "field it reads",
               outer, inner, how, here),
        span,
    };
    PUSH(&self->out, error);
}

// rows.rs:103-123
void lower_rows_rows_expr(struct lower_rows_rows *self, const struct expr *e, const struct types_scope *scope,
                          struct slice outer) {
    if (e->kind == EXPR_CALL) {
        struct slice name = e->call.name;
        struct slice_slice_pair_option first = {};
        if (e->call.args.count)
            first = rows_path(&e->call.args.at[0]);
        if (slice_list_has(WALKS, name) && first.some) {
            struct types_ty_u64_option_pair_option table =
                rows_list(&e->call.args.at[0], scope, self->shapes);
            if (table.some && table.value.first.kind == TYPES_TY_RECORD
                && rows_data(first.value.second, scope) && !slice_equal(first.value.first, outer)) {
                struct slice how = idioms_is_method(name) ? format("`.{}`", name) : format("`{}(…)`", name);
                lower_rows_rows_warn(self, outer, first.value.first, how, table.value.second, e->call.span);
            }
        }
    }
    struct expr_ref_list operands = expr_operands(e);
    EACH (x, operands)
        lower_rows_rows_expr(self, *x, scope, outer);
}

// rows.rs:126-274
void lower_rows_rows_nodes(struct lower_rows_rows *self, struct ast_node_list nodes,
                           const struct types_scope *scope, struct slice_option outer) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            if (outer.some) {
                EACH (e, node->element.positional)
                    lower_rows_rows_expr(self, e, scope, outer.value);
                EACH (a, node->element.attrs)
                    lower_rows_rows_expr(self, &a->value, scope, outer.value);
            }
            lower_rows_rows_nodes(self, node->element.children, scope, outer);
            break;
        case AST_NODE_WHEN:
            if (outer.some)
                lower_rows_rows_expr(self, &node->when.cond, scope, outer.value);
            lower_rows_rows_nodes(self, node->when.then, scope, outer);
            lower_rows_rows_nodes(self, node->when.otherwise, scope, outer);
            break;
        case AST_NODE_EACH: {
            struct types_ty_u64_option_pair_option rows = rows_list(&node->each.list, scope, self->shapes);
            struct types_ty item = rows.some ? rows.value.first : (struct types_ty){TYPES_TY_UNKNOWN};
            struct u64_option most = rows.some ? rows.value.second : (struct u64_option){};
            bool records = item.kind == TYPES_TY_RECORD && slice_set_has(self->declared, item.record);
            struct slice_slice_pair_option listed = rows_path(&node->each.list);
            if (listed.some && !rows_data(listed.value.second, scope))
                listed.some = false;
            if (outer.some && listed.some && records && !slice_equal(listed.value.first, outer.value))
                lower_rows_rows_warn(self, outer.value, listed.value.first, TEXT("a nested `for`"), most,
                                     node->each.span);
            struct types_scope inner = types_scope_clone(scope);
            types_scope_push_each(&inner, node->each.var, node->each.index, item);
            struct slice_option body_outer = outer;
            if (listed.some && records)
                body_outer = (struct slice_option){true, listed.value.first};
            struct u64_option around = self->drawn;
            self->drawn = (struct u64_option){};
            if (around.some && most.some)
                self->drawn = (struct u64_option){true, rows_saturating_mul(around.value, most.value)};
            lower_rows_rows_nodes(self, node->each.body, &inner, body_outer);
            self->drawn = around;
            break;
        }
        case AST_NODE_MATCH: {
            if (outer.some)
                lower_rows_rows_expr(self, &node->match.subject, scope, outer.value);
            struct types_ty subject = rows_type_of(&node->match.subject, scope, self->shapes);
            struct types_ty bound =
                subject.kind == TYPES_TY_OPTION ? *subject.option : (struct types_ty){TYPES_TY_UNKNOWN};
            struct types_scope inner = types_scope_clone(scope);
            struct slice_ref_types_ty_triple some = {
                node->match.some.first, {.kind = REF_BOUND, .bound = 0}, bound};
            types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){true, some});
            lower_rows_rows_nodes(self, node->match.some.second, &inner, outer);
            struct types_scope none_scope = types_scope_clone(scope);
            types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
            lower_rows_rows_nodes(self, node->match.none, &none_scope, outer);
            break;
        }
        case AST_NODE_MATCH_ARMS:
            if (outer.some) {
                lower_rows_rows_expr(self, &node->match_arms.subject, scope, outer.value);
                if (node->match_arms.outcome && node->match_arms.outcome->gate)
                    lower_rows_rows_expr(self, node->match_arms.outcome->gate, scope, outer.value);
            }
            EACH (arm, node->match_arms.arms) {
                struct types_scope inner = types_scope_clone(scope);
                types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){});
                struct slice_list names = match_pattern_bindings(&arm->pattern);
                struct slice_ref_types_ty_triple_list binds = {};
                uint32_t index = 0;
                EACH (name, names) {
                    if (slice_is(*name, "_"))
                        continue;
                    struct slice_ref_types_ty_triple bind = {
                        *name, {.kind = REF_LOCAL, .local = index}, (struct types_ty){TYPES_TY_UNKNOWN}};
                    PUSH(&binds, bind);
                    index++;
                }
                if (binds.count)
                    types_scope_push(&inner, binds);
                lower_rows_rows_nodes(self, arm->body, &inner, outer);
            }
            break;
        case AST_NODE_LET: {
            if (outer.some)
                lower_rows_rows_expr(self, &node->let.value, scope, outer.value);
            struct types_ty ty = rows_type_of(&node->let.value, scope, self->shapes);
            struct types_scope inner = types_scope_clone(scope);
            struct slice_ref_types_ty_triple_list names = {};
            struct slice_ref_types_ty_triple bind = {node->let.name, {.kind = REF_LOCAL, .local = 0}, ty};
            PUSH(&names, bind);
            types_scope_push(&inner, names);
            lower_rows_rows_nodes(self, node->let.body, &inner, outer);
            break;
        }
        case AST_NODE_WITH_STYLE:
            if (outer.some)
                EACH (a, node->with_style.attrs)
                    lower_rows_rows_expr(self, &a->value, scope, outer.value);
            lower_rows_rows_nodes(self, node->with_style.body, scope, outer);
            break;
        case AST_NODE_SECTION:
            if (outer.some) {
                EACH (a, node->section.attrs)
                    lower_rows_rows_expr(self, &a->value, scope, outer.value);
                if (node->section.when.some)
                    lower_rows_rows_expr(self, &node->section.when.value, scope, outer.value);
            }
            lower_rows_rows_nodes(self, node->section.body, scope, outer);
            break;
        case AST_NODE_USE:
            if (outer.some)
                EACH (a, node->use.args)
                    lower_rows_rows_expr(self, &a->value, scope, outer.value);
            lower_rows_rows_nodes(self, node->use.children, scope, outer);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
}

// rows.rs:279-302
struct lower_error_list rows_row_lookup(const struct types_checked *checked) {
    const struct ast_component *root = &checked->expanded.root;
    struct lower_error_list keys = rows_key_position(checked);
    const struct component_types *types = FIRST(checked->types.components);
    if (!types)
        return keys;
    struct lower_rows_rows rows = {};
    rows.shapes = &checked->types.shapes;
    EACH (shape, checked->file->shapes)
        slice_set_add(&rows.declared, shape->name);
    rows.drawn = (struct u64_option){true, 1};
    struct types_scope scope = types_component_scope(&checked->types, root, types);
    lower_rows_rows_nodes(&rows, root->view, &scope, (struct slice_option){});
    EXTEND(&rows.out, own_list(checked));
    EXTEND(&rows.out, keys);
    return rows.out;
}

// rows.rs:306-313
bool rows_reads(const struct expr *e, struct slice name) {
    if (e->kind == EXPR_IDENT)
        return slice_equal(e->ident.name, name);
    struct expr_ref_binds_pair_list operands = expr_scoped_operands(e);
    EACH (operand, operands) {
        if (!binds_contains(operand->second, name) && rows_reads(operand->first, name))
            return true;
    }
    return false;
}

// rows.rs:322-328
struct lower_error_list rows_key_position(const struct types_checked *checked) {
    struct rows_held held = rows_held_new(checked);
    struct lower_error_list out = {};
    rows_held_walk(&held, checked->expanded.root.view, &out);
    return out;
}

// rows.rs:402-424
// An attribute that gives its element something to keep: a handler, a Tab stop, editing, motion
// (CSS's, and Exact's `-exact-` motion rows such as `-exact-layout-transition` and
// `-exact-symbol-effect`), a scroll offset.
static bool rows_holding_attr(struct slice name) {
    struct slice_slice_pair_option state = state_of(name);
    if (state.some)
        name = state.value.second;
    struct slice rest = {};
    if (slice_strip_prefix(name, TEXT("-exact-"), &rest))
        name = rest;
    if (event_kind_from_name(name).some)
        return true;
    struct attr_target_option target = tags_attr(name);
    if (target.some && target.value.kind == ATTR_TARGET_HANDLER)
        return true;
    return slice_in(name, "tabindex", "contenteditable", "autofocus", "popover", "overflow", "overflow-x",
                    "overflow-y")
           || slice_contains(name, TEXT("transition")) || slice_contains(name, TEXT("animation"))
           || slice_ends(name, TEXT("effect")) || slice_starts(name, TEXT("scroll-snap"));
}

// rows.rs:427-439
struct rows_held rows_held_new(const struct types_checked *checked) {
    struct rows_held held = {};
    EACH (owner, checked->expanded.owners) {
        if (owner->kind == INLINE_OWNER_ARM)
            u32_set_add(&held.owning, owner->arm.tag);
    }
    EACH (style, checked->file->styles) {
        for (uint32_t i = 0; i < style->attrs.count; i++) {
            if (rows_holding_attr(style->attrs.at[i].name)) {
                slice_set_add(&held.styles, style->name);
                break;
            }
        }
    }
    return held;
}

// Whether a region node holds: it owns state, or one of its lists holds.
static bool rows_held_nested(const struct rows_held *self, uint32_t tag, const struct ast_node *node) {
    if (u32_set_has(self->owning, tag))
        return true;
    struct ast_node_list_list lists = ast_node_child_lists(node);
    EACH (child, lists) {
        if (rows_held_holds(self, *child))
            return true;
    }
    return false;
}

// rows.rs:442-469
bool rows_held_holds(const struct rows_held *self, struct ast_node_list nodes) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            if (!slice_list_has(ROWS_PLAIN, node->element.tag))
                return true;
            EACH (a, node->element.attrs) {
                if (rows_holding_attr(a->name)
                    || (slice_is(a->name, "class") && rows_held_class_holds(self, &a->value)))
                    return true;
            }
            if (rows_held_holds(self, node->element.children))
                return true;
            break;
        case AST_NODE_WHEN:
            if (rows_held_nested(self, node->when.tag, node))
                return true;
            break;
        case AST_NODE_EACH:
            if (rows_held_nested(self, node->each.tag, node))
                return true;
            break;
        case AST_NODE_MATCH:
            if (rows_held_nested(self, node->match.tag, node))
                return true;
            break;
        case AST_NODE_MATCH_ARMS:
            if (rows_held_nested(self, node->match_arms.tag, node))
                return true;
            break;
        case AST_NODE_LET:
            if (rows_held_holds(self, node->let.body))
                return true;
            break;
        case AST_NODE_WITH_STYLE:
            if (rows_held_holds(self, node->with_style.body))
                return true;
            break;
        case AST_NODE_SECTION:
            if (rows_held_holds(self, node->section.body))
                return true;
            break;
        case AST_NODE_USE:
        case AST_NODE_CHILDREN:
            return true;
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
    return false;
}

// rows.rs:472-479
bool rows_held_class_holds(const struct rows_held *self, const struct expr *value) {
    switch (value->kind) {
    case EXPR_IDENT:
        return slice_set_has(self->styles, value->ident.name);
    case EXPR_NONE:
        return false;
    case EXPR_TERNARY:
        return rows_held_class_holds(self, value->ternary.yes)
               || rows_held_class_holds(self, value->ternary.no);
    default:
        return self->styles.count > 0;
    }
}

// rows.rs:481-515
void rows_held_walk(const struct rows_held *self, struct ast_node_list nodes, struct lower_error_list *out) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            rows_held_walk(self, node->element.children, out);
            break;
        case AST_NODE_USE:
            rows_held_walk(self, node->use.children, out);
            break;
        case AST_NODE_EACH: {
            if (node->each.index.some && rows_reads(&node->each.key, node->each.index.value)
                && (u32_set_has(self->owning, node->each.tag) || rows_held_holds(self, node->each.body))) {
                struct slice i = calls_shown(node->each.index.value);
                struct lower_error error = {
                    TEXT("lower-key-position"),
                    format(
                        "this key reads `{}`, the row's position: after a row is inserted or removed before "
                        "others, their keys name other records, so what a row holds (its state, a field's "
                        "focus "
                        "or text, its motion) follows the position; key by something the record keeps, such "
                        "as "
                        "its id",
                        i),
                    expr_span(&node->each.key),
                };
                PUSH(out, error);
            }
            rows_held_walk(self, node->each.body, out);
            break;
        }
        default: {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (child, lists)
                rows_held_walk(self, *child, out);
            break;
        }
        }
    }
}
