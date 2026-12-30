// kernel/style/src/style/calc/simplify.rs
#include "../../style.h"

static void simplify_canonical_in_place(struct calc_node *n);
static void simplify_fold_children(struct calc_node_list *children);
static struct calc_node simplify_min_max(struct calc_node_list children, bool max);
static struct calc_node simplify_negate(struct calc_node child);
static int simplify_cmp_ascii_ci(struct slice a, struct slice b);

static const struct calc_unit SIMPLIFY_NUMBER_UNIT = {.kind = CALC_UNIT_NUMBER};

static struct calc_node simplify_value(double v, struct calc_unit unit) {
    return (struct calc_node){.kind = CALC_NODE_VALUE, .value = {.value = v, .unit = unit}};
}

// The first of `children[0..end]` that is a value of `unit`, or null.
static struct calc_node *simplify_first_of_unit(struct calc_node *children, uint32_t end,
                                                struct calc_unit unit) {
    for (uint32_t i = 0; i < end; i++) {
        if (children[i].kind == CALC_NODE_VALUE && calc_unit_equal(children[i].value.unit, unit))
            return &children[i];
    }
    return nullptr;
}

// A clamp's bound is absent, or a value of `unit`.
static bool simplify_unit_or_absent(const struct calc_node_option *bound, struct calc_unit unit) {
    return !bound->some
           || (bound->value.kind == CALC_NODE_VALUE && calc_unit_equal(bound->value.value.unit, unit));
}

static bool simplify_all_values(struct calc_node_list children) {
    EACH (child, children) {
        if (child->kind != CALC_NODE_VALUE)
            return false;
    }
    return true;
}

// The children with every sum among them replaced by that sum's children.
static struct calc_node_list simplify_flatten_sums(struct calc_node_list children) {
    struct calc_node_list flat = {};
    EACH (child, children) {
        if (child->kind == CALC_NODE_SUM)
            EXTEND(&flat, child->sum);
        else
            PUSH(&flat, *child);
    }
    return flat;
}

// The children with every product among them replaced by that product's children.
static struct calc_node_list simplify_flatten_products(struct calc_node_list children) {
    struct calc_node_list flat = {};
    EACH (child, children) {
        if (child->kind == CALC_NODE_PRODUCT)
            EXTEND(&flat, child->product);
        else
            PUSH(&flat, *child);
    }
    return flat;
}

static int simplify_rank(const struct calc_node *n) {
    if (n->kind != CALC_NODE_VALUE)
        return 3;
    if (n->value.unit.kind == CALC_UNIT_NUMBER)
        return 0;
    if (n->value.unit.kind == CALC_UNIT_PERCENT)
        return 1;
    return 2;
}

static struct slice simplify_unit_name(const struct calc_node *n) {
    return n->kind == CALC_NODE_VALUE ? calc_unit_name(n->value.unit) : TEXT("");
}

static int simplify_order(const void *x, const void *y) {
    const struct calc_node *a = x, *b = y;
    int rank = simplify_rank(a) - simplify_rank(b);
    return rank ? rank : simplify_cmp_ascii_ci(simplify_unit_name(a), simplify_unit_name(b));
}

// simplify.rs:11-15
struct calc_node simplify(struct calc_node root) {
    struct calc_node node = simplify_fold(root);
    simplify_canonical_in_place(&node);
    return node;
}

// simplify.rs:17-37
static void simplify_canonical_in_place(struct calc_node *n) {
    switch (n->kind) {
    case CALC_NODE_VALUE:
        if (isnan(n->value.value))
            n->value.value = NAN;
        return;
    case CALC_NODE_ENV:
        return;
    case CALC_NODE_SUM:
        EACH (child, n->sum)
            simplify_canonical_in_place(child);
        return;
    case CALC_NODE_PRODUCT:
        EACH (child, n->product)
            simplify_canonical_in_place(child);
        return;
    case CALC_NODE_MIN:
        EACH (child, n->min)
            simplify_canonical_in_place(child);
        return;
    case CALC_NODE_MAX:
        EACH (child, n->max)
            simplify_canonical_in_place(child);
        return;
    case CALC_NODE_NEGATE:
        simplify_canonical_in_place(n->negate);
        return;
    case CALC_NODE_INVERT:
        simplify_canonical_in_place(n->invert);
        return;
    case CALC_NODE_CLAMP:
        for (uint32_t i = 0; i < 3; i++) {
            if (n->clamp->at[i].some)
                simplify_canonical_in_place(&n->clamp->at[i].value);
        }
        return;
    }
}

// simplify.rs:39-44
static void simplify_fold_children(struct calc_node_list *children) {
    EACH (child, *children)
        *child = simplify_fold(*child);
}

// simplify.rs:46-80
struct calc_node simplify_fold(struct calc_node root) {
    switch (root.kind) {
    case CALC_NODE_VALUE:
    case CALC_NODE_ENV:
        return root;
    case CALC_NODE_MIN:
        simplify_fold_children(&root.min);
        return simplify_min_max(root.min, false);
    case CALC_NODE_MAX:
        simplify_fold_children(&root.max);
        return simplify_min_max(root.max, true);
    case CALC_NODE_CLAMP:
        for (uint32_t i = 0; i < 3; i++) {
            if (root.clamp->at[i].some)
                root.clamp->at[i].value = simplify_fold(root.clamp->at[i].value);
        }
        return simplify_clamp(root.clamp);
    case CALC_NODE_NEGATE:
        return simplify_negate(simplify_fold(*root.negate));
    case CALC_NODE_INVERT: {
        struct calc_node child = simplify_fold(*root.invert);
        // The reciprocal of a number; dividing by zero is an infinity
        if (child.kind == CALC_NODE_VALUE && child.value.unit.kind == CALC_UNIT_NUMBER)
            return simplify_value(1.0 / child.value.value, SIMPLIFY_NUMBER_UNIT);
        if (child.kind == CALC_NODE_INVERT)
            return *child.invert;
        return (struct calc_node){.kind = CALC_NODE_INVERT, .invert = BOX(child)};
    }
    case CALC_NODE_SUM:
        simplify_fold_children(&root.sum);
        return simplify_sum(root.sum);
    case CALC_NODE_PRODUCT:
        simplify_fold_children(&root.product);
        return simplify_product(root.product);
    }
    UNREACHABLE("every calc node kind is folded");
}

// simplify.rs:84-89
struct f64_calc_unit_pair_option simplify_comparable(const struct calc_node *n) {
    if (n->kind == CALC_NODE_VALUE && n->value.unit.kind != CALC_UNIT_PERCENT)
        return (struct f64_calc_unit_pair_option){true, {n->value.value, n->value.unit}};
    return (struct f64_calc_unit_pair_option){};
}

// simplify.rs:93-119
// A Min or Max node: its children of one comparable unit combined into the first of them; one
// child left is the node.
static struct calc_node simplify_min_max(struct calc_node_list children, bool max) {
    uint32_t write = 0;
    for (uint32_t read = 0; read < children.count; read++) {
        struct f64_calc_unit_pair_option c = simplify_comparable(&children.at[read]);
        if (c.some) {
            struct calc_node *into = simplify_first_of_unit(children.at, write, c.value.second);
            if (into) {
                into->value.value = calc_pick(into->value.value, c.value.first, max);
                continue;
            }
        }
        if (write != read)
            SWAP(&children.at[write], &children.at[read]);
        write++;
    }
    children.count = write;
    if (children.count == 1)
        return children.at[0];
    if (max)
        return (struct calc_node){.kind = CALC_NODE_MAX, .max = children};
    return (struct calc_node){.kind = CALC_NODE_MIN, .min = children};
}

// simplify.rs:123-142
struct calc_node simplify_clamp(struct calc_node_option_x3 *c) {
    struct calc_node_option *lo = &c->at[0], *mid = &c->at[1], *hi = &c->at[2];
    struct f64_calc_unit_pair_option m =
        mid->some ? simplify_comparable(&mid->value) : (struct f64_calc_unit_pair_option){};
    if (m.some) {
        struct calc_unit unit = m.value.second;
        double x = m.value.first;
        if (!simplify_unit_or_absent(lo, unit) || !simplify_unit_or_absent(hi, unit))
            return (struct calc_node){.kind = CALC_NODE_CLAMP, .clamp = c};
        if (hi->some) {
            struct f64_calc_unit_pair_option h = simplify_comparable(&hi->value);
            if (h.some)
                x = calc_pick(x, h.value.first, false);
        }
        if (lo->some) {
            struct f64_calc_unit_pair_option l = simplify_comparable(&lo->value);
            if (l.some)
                x = calc_pick(l.value.first, x, true);
        }
        return simplify_value(x, unit);
    }
    return (struct calc_node){.kind = CALC_NODE_CLAMP, .clamp = c};
}

// simplify.rs:146-159
// A Negate node: a value negated, a negation cancelled, a sum's children each negated; else the
// node.
static struct calc_node simplify_negate(struct calc_node child) {
    switch (child.kind) {
    case CALC_NODE_VALUE:
        return simplify_value(-child.value.value, child.value.unit);
    case CALC_NODE_NEGATE:
        return *child.negate;
    case CALC_NODE_SUM:
        EACH (item, child.sum)
            *item = simplify_negate(*item);
        return simplify_sum(child.sum);
    default:
        return (struct calc_node){.kind = CALC_NODE_NEGATE, .negate = BOX(child)};
    }
}

// simplify.rs:164-196
struct calc_node simplify_sum(struct calc_node_list children) {
    children = simplify_flatten_sums(children);
    uint32_t write = 0;
    for (uint32_t read = 0; read < children.count; read++) {
        if (children.at[read].kind == CALC_NODE_VALUE) {
            struct calc_node *into = simplify_first_of_unit(children.at, write, children.at[read].value.unit);
            if (into) {
                into->value.value += children.at[read].value.value;
                continue;
            }
        }
        if (write != read)
            SWAP(&children.at[write], &children.at[read]);
        write++;
    }
    children.count = write;
    if (children.count == 1)
        return children.at[0];
    return (struct calc_node){.kind = CALC_NODE_SUM, .sum = simplify_sort(children)};
}

// simplify.rs:201-246
struct calc_node simplify_product(struct calc_node_list children) {
    struct calc_node_list rest = simplify_flatten_products(children);
    struct f64_option number = {};
    uint32_t kept = 0;
    for (uint32_t i = 0; i < rest.count; i++) {
        if (rest.at[i].kind == CALC_NODE_VALUE && rest.at[i].value.unit.kind == CALC_UNIT_NUMBER) {
            number = (struct f64_option){true, (number.some ? number.value : 1.0) * rest.at[i].value.value};
        } else {
            rest.at[kept++] = rest.at[i];
        }
    }
    rest.count = kept;
    if (number.some && rest.count == 0)
        return simplify_value(number.value, SIMPLIFY_NUMBER_UNIT);
    // A number times a sum whose children are all values
    if (number.some && rest.count == 1 && rest.at[0].kind == CALC_NODE_SUM
        && simplify_all_values(rest.at[0].sum)) {
        struct calc_node_list c = rest.at[0].sum;
        EACH (item, c) {
            if (item->kind == CALC_NODE_VALUE)
                item->value.value *= number.value;
        }
        return simplify_sum(c);
    }
    // Values alone: the type check leaves one unit at most among them
    if (rest.count == 1 && rest.at[0].kind == CALC_NODE_VALUE) {
        double k = number.some ? number.value : 1.0;
        return simplify_value(k * rest.at[0].value.value, rest.at[0].value.unit);
    }
    if (!number.some && rest.count == 1)
        return rest.at[0];
    if (number.some)
        PUSH(&rest, simplify_value(number.value, SIMPLIFY_NUMBER_UNIT));
    return (struct calc_node){.kind = CALC_NODE_PRODUCT, .product = simplify_sort(rest)};
}

static int simplify_lower_ascii(unsigned char c) {
    return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
}

// simplify.rs:249-256
static int simplify_cmp_ascii_ci(struct slice a, struct slice b) {
    for (uint32_t i = 0; i < a.length && i < b.length; i++) {
        int x = simplify_lower_ascii(a.at[i]), y = simplify_lower_ascii(b.at[i]);
        if (x != y)
            return x < y ? -1 : 1;
    }
    return a.length < b.length ? -1 : a.length > b.length;
}

// simplify.rs:260-278
struct calc_node_list simplify_sort(struct calc_node_list children) {
    // A stable sort keeps the others in their order
    SORT(&children, simplify_order);
    return children;
}
