// contract/lower/src/warnings/required_header.rs
#include "../lower.h"

static bool required_header_refuse(const struct ast_node *header, struct slice why,
                                   struct syntax_span_slice_pair *error);
static bool required_header_asks_any(void *context, const struct ast_node *node);
static bool required_header_is_node(void *context, const struct ast_node *node);

// required_header.rs:15-35
struct lower_error_list required_header_refusals(struct ast_node_list view, const struct ast_file *file) {
    if (!required_header_any(view, required_header_asks_any, (void *)file))
        return (struct lower_error_list){};
    struct required_header_check check = {file->styles, file->routes.some, {}};
    required_header_check_walk(
        &check, view, &(struct nav_place){NAV_PLACE_OUTSIDE}, SPOT_ROOT,
        (struct ast_attr_list_ast_node_list_pair_slice_result){.error = TEXT("no route holds it")});
    // A component used twice is inlined twice: one refusal for its source.
    struct lower_error_list out = {};
    EACH (refused, check.out) {
        bool seen = false;
        EACH (kept, out)
            seen |=
                syntax_span_equal(kept->span, refused->span) && slice_equal(kept->message, refused->message);
        if (!seen)
            PUSH(&out, *refused);
    }
    return out;
}

// required_header.rs:44-59
struct asks_option required_header_asks(const struct ast_node *node, struct style_decl_list styles) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "header"))
        return (struct asks_option){};
    struct slice_option requires = warnings_literal(node->element.attrs, REQUIRES);
    if (requires.some && slice_is(requires.value, "navigation-bar"))
        return (struct asks_option){true, ASKS_REQUIRES};
    if (required_header_has_role(node->element.children, styles))
        return (struct asks_option){true, ASKS_ROLE};
    return (struct asks_option){};
}

// required_header.rs:61-70
bool required_header_has_role(struct ast_node_list nodes, struct style_decl_list styles) {
    EACH (node, nodes) {
        if (node->kind != AST_NODE_ELEMENT) {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                if (required_header_has_role(*list, styles))
                    return true;
            continue;
        }
        struct ast_attr_ref_list_option rows = width_rows(node->element.attrs, styles);
        if (rows.some) {
            EACH (a, rows.value)
                if (slice_equal((*a)->name, BUTTON_ROLE))
                    return true;
        }
        if (warnings_has(node->element.attrs, BUTTON_ROLE))
            return true;
    }
    return false;
}

// required_header.rs:73-75
bool required_header_outlet(struct slice var) {
    struct slice name = var;
    uint32_t hash = slice_find(var, TEXT("#"), 0);
    if (hash != NONE)
        name = slice_to(var, hash);
    return slice_equal(name, ROUTE_ENTRY_VAR);
}

// required_header.rs:77-79
bool required_header_any(struct ast_node_list nodes, bool (*test)(void *context, const struct ast_node *),
                         void *context) {
    EACH (node, nodes) {
        if (test(context, node))
            return true;
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH (list, lists)
            if (required_header_any(*list, test, context))
                return true;
    }
    return false;
}

// required_header.rs:104-174
void required_header_check_walk(struct required_header_check *self, struct ast_node_list nodes,
                                const struct nav_place *place, enum spot spot,
                                struct ast_attr_list_ast_node_list_pair_slice_result route) {
    for (uint32_t index = 0; index < nodes.count; index++) {
        struct ast_node *node = &nodes.at[index];
        bool first_root = spot == SPOT_ROOT && index == 0;
        if (node->kind != AST_NODE_ELEMENT) {
            bool named = node->kind == AST_NODE_LET || node->kind == AST_NODE_WITH_STYLE;
            bool outlet = node->kind == AST_NODE_EACH && required_header_outlet(node->each.var);
            enum spot inner_spot = spot;
            struct ast_attr_list_ast_node_list_pair_slice_result inner_route = route;
            if (outlet && spot == SPOT_CHILD) {
                inner_spot = SPOT_SCREEN;
            } else if (outlet) {
                inner_spot = SPOT_DEEPER;
                inner_route = (struct ast_attr_list_ast_node_list_pair_slice_result){
                    .error = TEXT("a view around the `outlet` keeps iOS from finding its screens")};
            } else if (spot == SPOT_ROOT && !(first_root && named)) {
                inner_spot = SPOT_DEEPER;
            }
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists)
                required_header_check_walk(self, *list, place, inner_spot, inner_route);
            continue;
        }
        struct asks_option asks = required_header_asks(node, self->styles);
        if (asks.some) {
            struct ast_attr_list_ast_node_list_pair_slice_result bar_route = route;
            if (!self->routed)
                bar_route = (struct ast_attr_list_ast_node_list_pair_slice_result){
                    .error = TEXT("the app declares no `routes`")};
            struct syntax_span_slice_pair refusal;
            if (!required_header_bar(node, node->element.attrs, node->element.children, bar_route,
                                     self->styles, &refusal)) {
                struct slice message = asks.value == ASKS_REQUIRES
                                           ? format("This `header` requires `navigation-bar`, but {}. Change "
                                                    "that or remove `requires`.",
                                                    refusal.second)
                                           : format("`{}` needs this `header` to be the navigation bar, but "
                                                    "{}. Change that, or give "
                                                    "the button a title and remove the role.",
                                                    BUTTON_ROLE, refusal.second);
                struct lower_error error = {TEXT("lower-route-bar"), message, refusal.first};
                PUSH(&self->out, error);
            }
        }
        // A place that is refused names itself elsewhere.
        struct nav_place next;
        struct lower_error entered;
        if (!nav_place_enter(place, first_root, node->element.tag, node->element.attrs,
                             node->element.children, node->element.span, &next, &entered))
            continue;
        struct ast_attr_list_ast_node_list_pair_slice_result inside = route;
        if (spot == SPOT_SCREEN || nav_place_is_route(place, node->element.attrs))
            inside = (struct ast_attr_list_ast_node_list_pair_slice_result){
                .ok = true, .value = {node->element.attrs, node->element.children}};
        struct slice_option role = warnings_literal(node->element.attrs, TEXT("role"));
        bool panel = spot == SPOT_CHILD && role.some && slice_is(role.value, "tabpanel");
        enum spot child_spot = first_root || panel ? SPOT_CHILD : SPOT_DEEPER;
        required_header_check_walk(self, node->element.children, &next, child_spot, inside);
    }
}

// required_header.rs:177-229
bool required_header_bar(const struct ast_node *header, struct ast_attr_list attrs,
                         struct ast_node_list children,
                         struct ast_attr_list_ast_node_list_pair_slice_result route,
                         struct style_decl_list styles, struct syntax_span_slice_pair *error) {
    if (!route.ok)
        return required_header_refuse(header, route.error, error);
    struct ast_attr_list route_attrs = route.value.first;
    struct ast_node_list screen = route.value.second;
    struct slice_option bar_none = warnings_literal(route_attrs, TEXT("navigationBar"));
    if (bar_none.some && slice_is(bar_none.value, "none"))
        return required_header_refuse(header, TEXT("its route has `navigationBar=\"none\"`"), error);
    if (warnings_computed(route_attrs, TEXT("navigationBar")))
        return required_header_refuse(header, TEXT("its route decides `navigationBar` while the app runs"),
                                      error);
    if (!required_header_opens(screen, header)) {
        const struct ast_node *first = required_header_first(screen);
        if (!first)
            return required_header_refuse(header, TEXT("it is not its route's first child"), error);
        struct slice what = first->kind == AST_NODE_ELEMENT ? format("`{}`", first->element.tag)
                                                            : TEXT("a condition or a loop");
        struct ast_node_list just_first = {(struct ast_node *)first, 1, 0};
        bool around = required_header_any(just_first, required_header_is_node, (void *)header);
        struct slice where = around ? TEXT("is around it") : TEXT("comes before it");
        *error = (struct syntax_span_slice_pair){
            ast_node_span(first),
            format("{} {}, and only a route's first child becomes the bar", what, where)};
        return false;
    }
    struct ast_attr_ref_list_option rows = width_rows(attrs, styles);
    bool classed = false;
    if (rows.some)
        classed = routeless_header_none_or_computed(rows.value, TEXT("display"))
                  || routeless_header_none_or_computed(rows.value, TEXT("appearance"));
    if (classed || nested_header_no_bar(attrs) || warnings_has(attrs, TEXT("popover")))
        return required_header_refuse(header, TEXT("it can be hidden, or it draws itself with `appearance`"),
                                      error);
    struct size_option headings = routeless_header_headings(children, styles);
    if (!headings.some)
        return required_header_refuse(header, TEXT("a condition decides how many headings it has"), error);
    if (headings.value == 1)
        return true;
    if (headings.value == 0) {
        if (header_bar_untitled(header, styles))
            return true;
        return required_header_refuse(
            header, TEXT("it has no `text role=\"heading\"`, and not all of it is a bar item"), error);
    }
    return required_header_refuse(header, format("it has {} headings, and a bar takes one", headings.value),
                                  error);
}

// required_header.rs:232-239
const struct ast_node *required_header_first(struct ast_node_list nodes) {
    struct ast_node_list visible = warnings_after_metadata(nodes);
    const struct ast_node *node = FIRST(visible);
    if (!node)
        return nullptr;
    switch (node->kind) {
    case AST_NODE_LET:
        return required_header_first(node->let.body);
    case AST_NODE_WITH_STYLE:
        return required_header_first(node->with_style.body);
    case AST_NODE_SECTION:
        return required_header_first(node->section.body);
    default:
        return node;
    }
}

// required_header.rs:242-249
bool required_header_opens(struct ast_node_list nodes, const struct ast_node *header) {
    const struct ast_node *node = required_header_first(nodes);
    if (!node)
        return false;
    if (node == header)
        return true;
    if (node->kind == AST_NODE_ELEMENT || node->kind == AST_NODE_EACH)
        return false;
    struct ast_node_list_list lists = ast_node_child_lists(node);
    EACH (list, lists)
        if (required_header_opens(*list, header))
            return true;
    return false;
}

static bool required_header_refuse(const struct ast_node *header, struct slice why,
                                   struct syntax_span_slice_pair *error) {
    *error = (struct syntax_span_slice_pair){ast_node_span(header), why};
    return false;
}

static bool required_header_asks_any(void *context, const struct ast_node *node) {
    const struct ast_file *file = context;
    return required_header_asks(node, file->styles).some;
}

static bool required_header_is_node(void *context, const struct ast_node *node) {
    return node == context;
}
