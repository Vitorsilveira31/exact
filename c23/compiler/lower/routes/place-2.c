// contract/lower/src/routes/place.rs
#include "../lower.h"

static bool place_still_on_y(struct slice tag, struct ast_attr_list attrs);

// The last attribute named `name`, or null: the one that counts when a name is written twice.
static const struct ast_attr *place_last_attr(struct ast_attr_list attrs, const char *name) {
    EACH_BACK (a, attrs)
        if (slice_is(a->name, name))
            return a;
    return nullptr;
}

// The value of the last attribute named `name`, or null.
static const struct expr *place_attr_value(struct ast_attr_list attrs, const char *name) {
    const struct ast_attr *attr = place_last_attr(attrs, name);
    return attr ? &attr->value : nullptr;
}

// Whether a `role` may be `word`: a role that is not a literal may be any word.
static bool place_may_be(const struct expr *role, const char *word) {
    if (!role)
        return false;
    return role->kind != EXPR_STR || slice_is(role->str.text, word);
}

// The overflow rows of a box, read for the axis `y`: whether it scrolls there.
static struct bool_option place_overflow_scrolls_y(struct ast_attr_list attrs, struct slice y) {
    struct ast_attr_ref_list rows = {};
    for (uint32_t i = 0; i < attrs.count; i++)
        PUSH(&rows, &attrs.at[i]);
    struct overflow_overflow overflow = overflow_overflow_of(rows, y);
    return overflow_overflow_scrolls_y(&overflow);
}

struct place_name {
    const struct expr *value;
    bool literal_role;
    bool unconditional;
};
LIST(place_name_list, struct place_name);

struct place_tab {
    bool literal_role;
    bool unconditional;
    struct place_name_list controls;
};
LIST(place_tab_list, struct place_tab);

struct place_visit {
    const struct ast_node *node;
    struct size_option in_list;
    bool unconditional;
};
LIST(place_visit_list, struct place_visit);

struct place_el {
    struct slice tag;
    struct ast_attr_list attrs;
    struct ast_node_list children;
};
LIST(place_el_list, struct place_el);

// Pushes `nodes` onto a walk stack so that they pop in source order.
static void place_push_nodes(struct place_visit_list *stack, struct ast_node_list nodes,
                             struct size_option in_list, bool unconditional) {
    for (uint32_t i = nodes.count; i-- > 0;) {
        struct place_visit visit = {&nodes.at[i], in_list, unconditional};
        PUSH(stack, visit);
    }
}

// place.rs:406-417
bool place_covers_sides(const struct ast_attr *attr) {
    struct ignore_option (*policy)(struct slice words);
    if (slice_is(attr->name, "-exact-safe-area-ignore"))
        policy = ignore_parse;
    else if (slice_is(attr->name, "-exact-safe-area"))
        policy = ignore_from_plan;
    else
        return false;
    const struct expr *value = style_syntax_style_input(&attr->value);
    if (value->kind != EXPR_STR)
        return true;
    struct ignore_option ignored = policy(value->str.text);
    return ignored.some && (ignored.value.container & 0b1010) != 0;
}

// place.rs:421-545
struct expr_list_bool_pair place_linked_tabs(struct ast_node_list children) {
    struct place_tab_list lists = {};
    struct place_name_list panels = {};
    struct place_visit_list stack = {};
    place_push_nodes(&stack, children, (struct size_option){}, true);
    struct place_visit *popped;
    while ((popped = POP(&stack))) {
        struct place_visit visit = *popped;
        const struct ast_node *node = visit.node;
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct ast_attr_list attrs = node->element.attrs;
            if (place_attr_value(attrs, "navigationKey"))
                continue;
            const struct expr *role = place_attr_value(attrs, "role");
            bool literal_role = role && role->kind == EXPR_STR;
            if (visit.in_list.some && place_may_be(role, "tab")) {
                const struct expr *controls = place_attr_value(attrs, "aria-controls");
                if (controls) {
                    struct place_name name = {controls, literal_role, visit.unconditional};
                    PUSH(&lists.at[visit.in_list.value].controls, name);
                }
            }
            if (place_may_be(role, "tabpanel")) {
                const struct expr *id = place_attr_value(attrs, "id");
                if (id) {
                    struct place_name panel = {id, literal_role, visit.unconditional};
                    PUSH(&panels, panel);
                }
            }
            struct size_option list = {};
            if (place_may_be(role, "tablist")) {
                list = (struct size_option){true, lists.count};
                struct place_tab tab = {literal_role, visit.unconditional, {}};
                PUSH(&lists, tab);
            }
            place_push_nodes(&stack, node->element.children, list, visit.unconditional);
            break;
        }
        case AST_NODE_WHEN:
            place_push_nodes(&stack, node->when.otherwise, visit.in_list, false);
            place_push_nodes(&stack, node->when.then, visit.in_list, false);
            break;
        case AST_NODE_EACH:
            place_push_nodes(&stack, node->each.body, visit.in_list, false);
            break;
        case AST_NODE_MATCH:
            place_push_nodes(&stack, node->match.none, visit.in_list, false);
            place_push_nodes(&stack, node->match.some.second, visit.in_list, false);
            break;
        case AST_NODE_MATCH_ARMS:
            for (uint32_t i = node->match_arms.arms.count; i-- > 0;)
                place_push_nodes(&stack, node->match_arms.arms.at[i].body, visit.in_list, false);
            break;
        case AST_NODE_LET:
            place_push_nodes(&stack, node->let.body, visit.in_list, visit.unconditional);
            break;
        case AST_NODE_WITH_STYLE:
            place_push_nodes(&stack, node->with_style.body, visit.in_list, visit.unconditional);
            break;
        case AST_NODE_SECTION:
            place_push_nodes(&stack, node->section.body, visit.in_list, visit.unconditional);
            break;
        case AST_NODE_USE:
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
    struct expr_list controls = {};
    bool tabbed = false;
    for (uint32_t l = 0; l < lists.count; l++) {
        struct place_tab *list = &lists.at[l];
        bool selected = false;
        for (uint32_t c = 0; c < list->controls.count; c++) {
            struct place_name *control = &list->controls.at[c];
            for (uint32_t p = 0; p < panels.count; p++) {
                struct place_name *panel = &panels.at[p];
                if (!place_may_name(control->value, panel->value))
                    continue;
                PUSH(&controls, expr_clone(control->value));
                bool literal_roles = list->literal_role && control->literal_role && panel->literal_role;
                tabbed |= literal_roles;
                selected |= literal_roles && list->unconditional && control->unconditional
                            && panel->unconditional && control->value->kind == EXPR_STR
                            && panel->value->kind == EXPR_STR;
            }
        }
        // A later list can own the stack only while an earlier one's links are uncertain.
        if (selected)
            break;
    }
    return (struct expr_list_bool_pair){controls, tabbed};
}

// place.rs:547-552
bool place_may_name(const struct expr *control, const struct expr *panel) {
    if (control->kind == EXPR_STR && panel->kind == EXPR_STR)
        return slice_equal(control->str.text, panel->str.text);
    return true;
}

// place.rs:555-561
// A choice is closed only when both branches have known ids.
struct bool_option place_matches_id(const struct expr *value, struct slice name) {
    switch (value->kind) {
    case EXPR_STR:
        return (struct bool_option){true, slice_equal(value->str.text, name)};
    case EXPR_TERNARY: {
        struct bool_option yes = place_matches_id(value->ternary.yes, name);
        if (!yes.some)
            return yes;
        struct bool_option no = place_matches_id(value->ternary.no, name);
        if (!no.some)
            return no;
        return (struct bool_option){true, yes.value || no.value};
    }
    default:
        return (struct bool_option){};
    }
}

// The state of the search in `place_check_scroll` for the element that the scroller is named by.
struct scroll_probe {
    struct slice name;
    bool has_still;
    struct slice still_tag;
    struct syntax_span still_span;
};

// Whether an element may scroll. An element whose id is the name and that stays on y is recorded as still.
static bool place_could_scroll(struct scroll_probe *probe, struct slice tag, struct ast_attr_list attrs) {
    const struct ast_attr *id = place_last_attr(attrs, "id");
    if (!id)
        return false;
    struct bool_option matches = place_matches_id(&id->value, probe->name);
    if (matches.some && !matches.value)
        return false;
    if (matches.some && place_still_on_y(tag, attrs)) {
        if (!probe->has_still) {
            probe->has_still = true;
            probe->still_tag = tag;
            probe->still_span = id->span;
        }
        return false;
    }
    return true;
}

// place.rs:569-618
bool place_check_scroll(struct slice tag, struct ast_attr_list attrs, struct ast_node_list children,
                        struct slice_option *out, struct lower_error *error) {
    const struct ast_attr *named = place_last_attr(attrs, "navigationScroll");
    if (!named || named->value.kind != EXPR_STR || !named->value.str.text.length) {
        *out = (struct slice_option){};
        return true;
    }
    struct slice name = named->value.str.text;
    struct scroll_probe probe = {name};
    bool found = place_could_scroll(&probe, tag, attrs);
    if (!found) {
        struct ast_node_ref_list walk = ast_node_walk(children);
        for (uint32_t i = 0; i < walk.count && !found; i++) {
            const struct ast_node *node = walk.at[i];
            switch (node->kind) {
            case AST_NODE_ELEMENT:
                found = place_could_scroll(&probe, node->element.tag, node->element.attrs);
                break;
            case AST_NODE_USE:
            case AST_NODE_CHILDREN:
                found = true;
                break;
            default:
                break;
            }
        }
    }
    if (found) {
        *out = (struct slice_option){true, name};
        return true;
    }
    if (!probe.has_still)
        return error_err(
            TEXT("lower-route-scroll"),
            format("this route's `navigationScroll=\"{}\"` names no element: nothing in the route has "
                   "`id=\"{}\"`, so no host finds its content scroller (on iOS the large title stays "
                   "still and nothing scrolls under the bar). Give the route's scroller, a `scroll` or "
                   "`list` right after its `header`, `id=\"{}\"`, or remove `navigationScroll` "
                   "(docs/site/pages/navigation.md)",
                   name, name, name),
            named->span, error);
    return error_err(
        TEXT("lower-route-scroll"),
        format("this route's `navigationScroll=\"{}\"` names a `{}` that never scrolls on y: its "
               "overflow-y is visible or hidden, so it grows with or clips its content and the host has "
               "no scroller to follow (on iOS the large title stays still). Make `id=\"{}\"` a `scroll` "
               "or `list` with `flex=1 min-height=0`, or give it `overflow-y=\"auto\"` and a bounded "
               "height (docs/site/pages/navigation.md)",
               name, probe.still_tag, name),
        probe.still_span, error);
}

// place.rs:631-644
// Whether a box provably never scrolls on y: a plain box, or a `scroll` or `list` (whose block
// axis scrolls unless a row says otherwise), whose literal overflow rows leave y visible or
// hidden, CSS's computation included (a visible y beside a non-visible x computes to auto). A
// class, a style or a computed row may say otherwise, so they are doubt.
static bool place_still_on_y(struct slice tag, struct ast_attr_list attrs) {
    bool scrolls = slice_in(tag, "scroll", "list");
    if (!scrolls && !slice_list_has(PLACE_PLAIN, tag))
        return false;
    for (uint32_t i = 0; i < attrs.count; i++) {
        struct slice name = attrs.at[i].name;
        if (slice_in(name, "class", "className", "style") || slice_starts(name, TEXT("ua:")))
            return false;
    }
    struct bool_option scrolls_y =
        place_overflow_scrolls_y(attrs, scrolls ? TEXT("scroll") : TEXT("visible"));
    return scrolls_y.some && !scrolls_y.value;
}

// The elements `nodes` hold, through `if`, `for` and `match` but not through an element, in order.
static void place_level(struct ast_node_list nodes, struct place_el_list *out) {
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct ast_node *node = &nodes.at[i];
        if (node->kind == AST_NODE_ELEMENT) {
            struct place_el el = {node->element.tag, node->element.attrs, node->element.children};
            PUSH(out, el);
        } else if (node->kind != AST_NODE_USE) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            for (uint32_t j = 0; j < lists.count; j++)
                place_level(lists.at[j], out);
        }
    }
}

// Whether an element is a grouped list: its style is `inset-grouped` or `grouped`.
static bool place_grouped(const struct place_el *el) {
    struct slice_option style = {};
    struct lower_error ignored = {};
    if (!grouped_style(el->tag, el->attrs, &style, &ignored))
        return false;
    return style.some && slice_in(style.value, "inset-grouped", "grouped");
}

// place.rs:655-728
bool place_scrolls_a_grouped_list(struct slice tag, struct ast_attr_list attrs,
                                  struct ast_node_list children) {
    const struct ast_attr *named = place_last_attr(attrs, "navigationScroll");
    bool has_name = false;
    struct slice name = {};
    if (named) {
        if (named->value.kind != EXPR_STR)
            return false;
        has_name = named->value.str.text.length != 0;
        name = named->value.str.text;
    }
    if (has_name) {
        // Every element of the route: the carriers of the id must all be grouped lists, and a computed id may name
        // another.
        struct place_el_list stack = {};
        struct place_el_list all = {};
        struct place_el_list carriers = {};
        place_level(children, &stack);
        struct place_el *top;
        while ((top = POP(&stack))) {
            struct place_el el = *top;
            PUSH(&all, el);
            place_level(el.children, &stack);
        }
        for (uint32_t i = 0; i < all.count; i++) {
            const struct ast_attr *id = place_last_attr(all.at[i].attrs, "id");
            if (!id)
                continue;
            if (id->value.kind != EXPR_STR)
                return false;
            if (slice_equal(id->value.str.text, name))
                PUSH(&carriers, all.at[i]);
        }
        if (!carriers.count)
            return false;
        for (uint32_t i = 0; i < carriers.count; i++)
            if (!place_grouped(&carriers.at[i]))
                return false;
        return true;
    }
    // The route itself comes first, as the hosts' search starts at it.
    struct place_el first = {tag, attrs, children};
    struct place_el_list row = {};
    PUSH(&row, first);
    for (int depth = 0; depth < 8; depth++) {
        for (uint32_t i = 0; i < row.count; i++) {
            struct bool_option scrolls = place_scrolls_y(row.at[i].tag, row.at[i].attrs);
            if (!scrolls.some)
                return false;
            if (scrolls.value)
                return place_grouped(&row.at[i]);
        }
        struct place_el_list next = {};
        for (uint32_t i = 0; i < row.count; i++)
            place_level(row.at[i].children, &next);
        if (!next.count)
            break;
        row = next;
    }
    return false;
}

// place.rs:733-748
struct bool_option place_scrolls_y(struct slice tag, struct ast_attr_list attrs) {
    bool scroller = slice_in(tag, "scroll", "list");
    if (!scroller && !slice_list_has(PLACE_PLAIN, tag))
        return (struct bool_option){true, false};
    for (uint32_t i = 0; i < attrs.count; i++) {
        struct slice name = attrs.at[i].name;
        if (slice_in(name, "class", "style") || slice_starts(name, TEXT("ua:")))
            return (struct bool_option){};
        if (scroller && slice_is(name, "flex-direction"))
            return (struct bool_option){};
    }
    return place_overflow_scrolls_y(attrs, scroller ? TEXT("scroll") : TEXT("visible"));
}
