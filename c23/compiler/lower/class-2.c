// contract/lower/src/class.rs
#include "lower.h"

// class.rs:360-366
struct slice class_arm(const struct expr *leaf) {
    switch (leaf->kind) {
    case EXPR_IDENT:
        return leaf->ident.name;
    case EXPR_NONE:
        return CLASS_NONE;
    default:
        UNREACHABLE("validated class arm");
    }
}

// class.rs:371-382
struct expr class_project(const struct expr *tree, struct expr (*value_in)(void *context, struct slice),
                          void *context) {
    if (tree->kind != EXPR_TERNARY)
        return value_in(context, class_arm(tree));
    struct expr yes = class_project(tree->ternary.yes, value_in, context);
    struct expr no = class_project(tree->ternary.no, value_in, context);
    if (yes.kind == EXPR_STR && no.kind == EXPR_STR && slice_equal(yes.str.text, no.str.text))
        return yes;
    if (yes.kind == EXPR_NUMBER && no.kind == EXPR_NUMBER && yes.number.value == no.number.value)
        return yes;
    if (yes.kind == EXPR_NONE && no.kind == EXPR_NONE)
        return yes;
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(tree->ternary.condition)), BOX(yes),
                                                   BOX(no), tree->ternary.span}};
}

// class.rs:385-400
bool class_choice(const struct expr *tree, struct selection_choice (*leaf)(void *context, struct slice),
                  void *context, struct syntax_span class, struct selection_choice *out,
                  struct lower_error *error) {
    if (tree->kind != EXPR_TERNARY) {
        *out = leaf(context, class_arm(tree));
        return true;
    }
    struct selection_choice yes, no;
    TRY(class_choice(tree->ternary.yes, leaf, context, class, &yes, error));
    TRY(class_choice(tree->ternary.no, leaf, context, class, &no, error));
    return selection_choice_choose(
        expr_clone(tree->ternary.condition), yes, no, (struct slice_option){},
        (struct syntax_span_syntax_span_pair_option){true, {class, expr_span(tree)}}, out, error);
}

// The expression a row takes unwritten: the last entry for it, as `rfind` finds it.
static const struct expr *class_unwritten(struct generated_style_id_expr_pair_list unwritten,
                                          enum generated_style_id row) {
    EACH_BACK (pair, unwritten)
        if (pair->first == row)
            return &pair->second;
    return nullptr;
}

static bool class_same_value(const struct expr *a, const struct expr *b) {
    if (!a || !b)
        return a == b;
    return expr_equal(a, b);
}

// class.rs:407-418
struct expr_option class_absent(const struct ast_attr *a, struct generated_style_id_expr_pair_list unwritten,
                                struct syntax_span span) {
    if (state_of(a->name).some)
        return (struct expr_option){true, {EXPR_NONE, .none = span}};
    struct generated_style_id_list rows = anatomy_rows_of(a);
    const struct expr *first = rows.count ? class_unwritten(unwritten, rows.at[0]) : nullptr;
    for (uint32_t i = 1; i < rows.count; i++)
        if (!class_same_value(class_unwritten(unwritten, rows.at[i]), first))
            return (struct expr_option){};
    return (struct expr_option){true, first ? expr_clone(first) : (struct expr){EXPR_NONE, .none = span}};
}

static bool class_same_layer(const struct ast_attr *a, const struct ast_attr *b) {
    struct slice_slice_pair_option x = state_of(a->name), y = state_of(b->name);
    if (!x.some || !y.some)
        return x.some == y.some;
    return slice_equal(x.value.first, y.value.first);
}

static bool class_has_row(struct generated_style_id_list rows, enum generated_style_id row) {
    EACH (r, rows)
        if (*r == row)
            return true;
    return false;
}

static bool class_rows_overlap(struct generated_style_id_list rows, struct generated_style_id_list others) {
    EACH (r, others)
        if (class_has_row(rows, *r))
            return true;
    return false;
}

// class.rs:422-440
struct ast_attr_list class_by_row(struct ast_attr_list style, struct ast_attr_ref_list all,
                                  struct generated_style_id_expr_pair_list unwritten) {
    struct ast_attr_list out = {};
    EACH (a, style) {
        struct generated_style_id_list ids = anatomy_rows_of(a);
        bool shared = false;
        EACH (o, all)
            if (!slice_equal((*o)->name, a->name) && class_same_layer(*o, a)
                && class_rows_overlap(anatomy_rows_of(*o), ids))
                shared = true;
        bool mixed = !class_absent(a, unwritten, a->span).some;
        if (shared || mixed) {
            struct ast_attr_list_option longhands = class_longhands(a, false);
            if (longhands.some) {
                EXTEND(&out, longhands.value);
                continue;
            }
        }
        PUSH(&out, ast_attr_clone(a));
    }
    return out;
}

// class.rs:447-495
static bool class_literal(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
    case EXPR_NUMBER:
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        return class_literal(e->ternary.yes) && class_literal(e->ternary.no);
    default:
        return false;
    }
}

struct ast_attr_list_option class_longhands(const struct ast_attr *a, bool computed_side) {
    struct slice_slice_pair_option state = state_of(a->name);
    struct slice name = state.some ? state.value.second : a->name;
    struct generated_style_id_list ids = anatomy_rows_of(a);
    struct attr_target_option target = valued_attr_valued(name, &a->value);
    if (!target.some)
        return (struct ast_attr_list_option){};
    struct lower_error error = {};
    struct expr_list values = {};
    if (target.value.kind == ATTR_TARGET_STYLES && target.value.styles.count == 1) {
        PUSH(&values, expr_clone(&a->value));
    } else if (target.value.kind == ATTR_TARGET_STYLES && values_four_sided(target.value.styles)) {
        struct expr_list_option sides = {};
        if (!shorthands_sides(name, &a->value, &sides, &error))
            return (struct ast_attr_list_option){};
        if (sides.some) {
            values = sides.value;
        } else if (computed_side || class_literal(&a->value)) {
            for (uint32_t i = 0; i < target.value.styles.count; i++)
                PUSH(&values, expr_clone(&a->value));
        } else {
            return (struct ast_attr_list_option){};
        }
    } else if (target.value.kind == ATTR_TARGET_SHORTHAND && !slice_is(name, "font")) {
        for (uint32_t i = 0; i < ids.count; i++) {
            struct expr value;
            if (!shorthands_component(&a->value, name, i, &value, &error))
                return (struct ast_attr_list_option){};
            PUSH(&values, value);
        }
    } else if (target.value.kind == ATTR_TARGET_FLEX) {
        for (uint32_t i = 0; i < ids.count; i++) {
            struct expr value;
            if (!values_flex_component(&a->value, i, &value, &error))
                return (struct ast_attr_list_option){};
            PUSH(&values, value);
        }
    } else {
        return (struct ast_attr_list_option){};
    }
    struct ast_attr_list out = {};
    for (uint32_t i = 0; i < ids.count && i < values.count; i++) {
        const struct slice_slice_attr_target_triple *entry = nullptr;
        EACH (e, STYLE_NAMES)
            if (e->third.kind == ATTR_TARGET_STYLES && e->third.styles.count == 1
                && e->third.styles.at[0] == ids.at[i]) {
                entry = e;
                break;
            }
        if (!entry)
            return (struct ast_attr_list_option){};
        struct ast_attr attr = *a;
        attr.name = state.some ? state_attr(format(":{}", state.value.first), entry->first) : entry->first;
        attr.value = values.at[i];
        PUSH(&out, attr);
    }
    return (struct ast_attr_list_option){true, out};
}

// class.rs:498-556
static bool class_positioned(const struct ast_attr *a) {
    return slice_is(a->name, "position")
           && !(a->value.kind == EXPR_STR && slice_in(a->value.str.text, "static", "relative", "sticky"));
}

static bool class_relevant(const struct ast_attr *a) {
    return class_positioned(a) || slice_in(a->name, "-exact-exit-animation", "-exact-layout-transition");
}

static bool class_any_relevant(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (class_relevant(a))
            return true;
    return false;
}

static bool class_any_named(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

// The class's rows hold a relevant row that `attrs` does not write itself.
static bool class_holds_class(struct lower_lowerer *self, struct ast_attr_list attrs) {
    const struct ast_attr *class = nullptr;
    EACH (a, attrs)
        if (slice_is(a->name, "class")) {
            class = a;
            break;
        }
    if (!class)
        return false;
    if (class->value.kind == EXPR_IDENT) {
        const struct ast_attr_list *rows = slice_ast_attr_list_map_get(self->styles, class->value.ident.name);
        if (!rows)
            return false;
        EACH (row, *rows)
            if (class_relevant(row) && !class_any_named(attrs, row->name))
                return true;
        return false;
    }
    struct slice_ast_attr_list_pair_option found = {};
    struct lower_error error = {};
    if (!lower_lowerer_class_rows(self, attrs, &found, &error) || !found.some)
        return false;
    return class_any_relevant(found.value.second);
}

// A use of a declared component holds an absolute box when its lowered view does, which the
// declaration says (LLP 1074 T1). Without a declaration it holds one.
static bool class_use_holds(struct lower_lowerer *self, struct slice name) {
    EACH (e, self->components.defs)
        if (slice_equal(e->key.first, name))
            return lower_lowerer_may_hold_absolute(self, e->value.component->view);
    return true;
}

bool lower_lowerer_may_hold_absolute(struct lower_lowerer *self, struct ast_node_list nodes) {
    EACH (node, nodes) {
        switch (node->kind) {
        case AST_NODE_ELEMENT:
            if (class_any_relevant(node->element.attrs) || class_holds_class(self, node->element.attrs)
                || !tags_tag(node->element.tag).some || slice_is(node->element.tag, "canvas")
                || lower_lowerer_may_hold_absolute(self, node->element.children))
                return true;
            break;
        case AST_NODE_USE:
            if (class_use_holds(self, node->use.name)
                || lower_lowerer_may_hold_absolute(self, node->use.children))
                return true;
            break;
        case AST_NODE_CHILDREN:
            return true;
        default:
            EACH (list, ast_node_child_lists(node))
                if (lower_lowerer_may_hold_absolute(self, *list))
                    return true;
            break;
        }
    }
    return false;
}

// class.rs:561-603
struct class_dedup_key {
    uint8_t kind;
    uint16_t id;
};

static int class_dedup_order(const void *a, const void *b) {
    const struct class_dedup_key *x = a, *y = b;
    if (x->kind != y->kind)
        return x->kind < y->kind ? -1 : 1;
    if (x->id != y->id)
        return x->id < y->id ? -1 : 1;
    return 0;
}

MAP(class_dedup_positions, struct class_dedup_key, uint32_t, class_dedup_order);

struct u16_set class_dedup_bindings(struct bindings_row_list *bindings,
                                    struct sites_origin_list_option *origins, bool track_competing) {
    struct u16_set competing = {};
    if (bindings->count <= 1)
        return competing;
    uint32_t unique = 0;
    struct class_dedup_positions seen = {};
    for (uint32_t index = 0; index < bindings->count; index++) {
        enum binding_kind kind = bindings->at[index].kind;
        uint16_t id = bindings->at[index].id;
        bool has_previous = false;
        uint32_t previous = 0;
        if (bindings->count <= 24) {
            for (uint32_t i = 0; i < unique; i++)
                if (bindings->at[i].kind == kind && bindings->at[i].id == id) {
                    has_previous = true;
                    previous = i;
                    break;
                }
        } else {
            bool fresh = false;
            uint32_t *position =
                class_dedup_positions_entry(&seen, (struct class_dedup_key){(uint8_t)kind, id}, &fresh);
            if (fresh)
                *position = unique;
            has_previous = *position < unique;
            previous = *position;
        }
        uint32_t target;
        if (has_previous) {
            if (track_competing && kind == BINDING_KIND_STYLE)
                u16_set_add(&competing, id);
            target = previous;
        } else {
            target = unique++;
        }
        if (target != index) {
            SWAP(&bindings->at[target], &bindings->at[index]);
            if (origins->some)
                SWAP(&origins->value.at[target], &origins->value.at[index]);
        }
    }
    bindings->count = unique;
    if (origins->some)
        origins->value.count = unique;
    return competing;
}
