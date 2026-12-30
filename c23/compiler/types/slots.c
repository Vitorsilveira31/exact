// contract/types/src/slots.rs
#include "types.h"

static void slots_check_misplaced(struct slice name, struct syntax_span span, bool empty, bool conditional,
                                  struct sink_sink *sink);
static void slots_check_use(const struct ast_component *callee, struct ast_node_list children,
                            struct syntax_span span, struct named_slot_list slots, bool draws_children,
                            struct sink_sink *sink);
static void slots_check_routes(const struct ast_file *file, struct slice_size_map index,
                               struct sink_sink *sink);

// A node waiting to be checked, with the node whose children it is and the component that hides it.
struct slots_pending {
    const struct ast_node *node;
    const struct ast_node *parent;
    struct slice_option hidden;
};

struct slots_pending_list {
    struct slots_pending *at;
    uint32_t count, room;
};

static bool slots_declares(struct named_slot_list slots, struct slice name) {
    EACH (slot, slots)
        if (slice_equal(slot->name, name))
            return true;
    return false;
}

// Whether a section or a placeholder is anywhere under `nodes`.
static bool slots_has_section_or_slot(struct ast_node_list nodes) {
    struct ast_node_ref_list refs = ast_node_walk(nodes);
    EACH (ref, refs)
        if ((*ref)->kind == AST_NODE_SECTION || (*ref)->kind == AST_NODE_SLOT)
            return true;
    return false;
}

static bool slots_any_view_has_slot(const struct ast_file *file) {
    EACH (c, file->components)
        if (slots_has_section_or_slot(c->view))
            return true;
    EACH (p, ast_file_previews(file))
        if (slots_has_section_or_slot(p->body))
            return true;
    return false;
}

static bool slots_reported_misplaced(const struct sink_sink *sink, struct syntax_span span) {
    EACH (e, sink->errors)
        if (slice_equal(e->id, TEXT("type-misplaced-slot")) && syntax_span_equal(e->span, span))
            return true;
    return false;
}

// slots.rs:9-33
void slots_check(const struct ast_file *file, struct slice_size_map index, struct sink_sink *sink) {
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    struct slice_set renderers = {};
    if (vnext && vnext->named_slots.count) {
        renderers = ast_file_child_renderers(file);
    } else if (!slots_any_view_has_slot(file)) {
        return;
    }
    EACH (c, file->components)
        slots_check_nodes(c->view, c, file, index, renderers, sink);
    EACH (p, ast_file_previews(file))
        slots_check_nodes(p->body, nullptr, file, index, renderers, sink);
    slots_check_routes(file, index, sink);
}

// slots.rs:35-179
void slots_check_nodes(struct ast_node_list nodes, const struct ast_component *owner,
                       const struct ast_file *file, struct slice_size_map index, struct slice_set renderers,
                       struct sink_sink *sink) {
    struct named_slot_list slots = {};
    if (owner)
        slots = ast_file_named_slots(file, owner->name);
    struct slice_syntax_span_pair_list undeclared = {};
    struct slice_list drawn = {};
    bool hole = false;
    // Carry the first use that discards this branch. Even a deeply nested
    // placeholder belongs to the component that wrote it.
    struct slots_pending_list pending = {};
    EACH_BACK (node, nodes)
        PUSH(&pending, {node, nullptr, {}});
    while (pending.count) {
        struct slots_pending item = pending.at[--pending.count];
        const struct ast_node *node = item.node;
        struct slice_option hides_children = {};
        switch (node->kind) {
        case AST_NODE_USE: {
            size_t *at = slice_size_map_get(index, node->use.name);
            if (!at)
                break;
            const struct ast_component *callee = &file->components.at[*at];
            bool draws_children = slice_set_has(renderers, node->use.name);
            slots_check_use(callee, node->use.children, node->use.span,
                            ast_file_named_slots(file, node->use.name), draws_children, sink);
            if (callee->slot && !draws_children && slots.count)
                hides_children = (struct slice_option){true, ast_component_declared_name(callee)};
            break;
        }
        case AST_NODE_SLOT: {
            if (!node->slot.name.some)
                break;
            struct slice name = node->slot.name.value;
            if (!slots_declares(slots, name)) {
                PUSH(&undeclared, {name, node->slot.span});
                continue;
            }
            PUSH(&drawn, name);
            if (item.hidden.some)
                sink_sink_push(sink,
                               type_error_new(TEXT("type-misplaced-slot"),
                                              format("`{}` does not draw `children`. Move `@{}` outside this "
                                                     "use or into a named fill.",
                                                     item.hidden.value, name),
                                              node->slot.span));
            break;
        }
        case AST_NODE_HOLE:
            hole = true;
            break;
        case AST_NODE_SECTION: {
            struct slice name = node->section.name;
            const struct ast_node *parent = item.parent;
            bool under_use = parent && parent->kind == AST_NODE_USE;
            bool under_list =
                parent && parent->kind == AST_NODE_ELEMENT && slice_is(parent->element.tag, "list");
            // List sections have already been lowered except in previews.
            if (under_use || under_list)
                break;
            bool empty = node->section.body.count == 0;
            if (empty && !node->section.when.some) {
                struct slice message;
                if (!node->section.attrs.count && slots_declares(slots, name))
                    message = format("Remove the colon after `@{}` to draw this component's own slot", name);
                else
                    message =
                        format("Indent content under `@{}:` directly inside the component use or `list` it "
                               "fills",
                               name);
                sink_sink_push(sink,
                               type_error_new(TEXT("type-misplaced-slot"), message, node->section.span));
                PUSH(&drawn, name);
                break;
            }
            bool conditional = parent && parent->kind == AST_NODE_WHEN;
            slots_check_misplaced(name, node->section.span, empty, conditional, sink);
            if (empty)
                PUSH(&drawn, name);
            break;
        }
        default:
            break;
        }
        struct ast_node_list_list lists = ast_node_child_lists(node);
        EACH_BACK (children, lists)
            EACH_BACK (child, *children) {
                struct slice_option child_hidden = item.hidden;
                if (child->kind != AST_NODE_SECTION && !child_hidden.some)
                    child_hidden = hides_children;
                PUSH(&pending, {child, node, child_hidden});
            }
    }
    EACH (u, undeclared) {
        if (slots_reported_misplaced(sink, u->second))
            continue;
        struct slice message;
        if (!owner) {
            message =
                format("A preview has no `@{}` to draw. Indent content under `@{}:` at a component use.",
                       u->first, u->first);
        } else {
            message = format("`@{}` belongs in a component that declares `slot {}`", u->first, u->first);
            if (owner->slot) {
                struct slice choice =
                    slots_choices(ast_component_declared_name(owner), u->first, slots, &drawn);
                message = format("{}; {}", message, choice);
            }
        }
        sink_sink_push(sink, type_error_new(TEXT("syntax-children-without-slot"), message, u->second));
    }
    // A typed hole stands for a view still to be written.
    if (owner && !hole) {
        struct slice_list undrawn = {};
        EACH (slot, slots)
            if (!slice_list_has(drawn, slot->name))
                PUSH(&undrawn, format("`@{}`", slot->name));
        if (undrawn.count)
            sink_sink_push(sink, type_error_new(TEXT("type-undrawn-slot"),
                                                format("`{}` declares {} but never draws {} in its view",
                                                       ast_component_declared_name(owner),
                                                       slice_join(undrawn, TEXT(", ")),
                                                       undrawn.count == 1 ? "it" : "them"),
                                                owner->span));
    }
}

// slots.rs:182-197
// A section anywhere but directly under a use or a `list` has no slot.
static void slots_check_misplaced(struct slice name, struct syntax_span span, bool empty, bool conditional,
                                  struct sink_sink *sink) {
    struct slice fix = {};
    if (empty)
        fix = format("; to draw this component's own slot on a condition, put `@{}` alone in an `if`", name);
    else if (conditional)
        fix = format("; its condition goes on it there, as in `@{} when shown:`", name);
    sink_sink_push(
        sink,
        type_error_new(
            TEXT("type-misplaced-slot"),
            format("`@{}` must stand directly under the component's use or `list` it fills{}", name, fix),
            span));
}

// slots.rs:201-209
// The first node under a use that belongs to no named slot. A condition is not content. A
// section or placeholder in it is refused on its own, with a better place for it.
const struct ast_node *slots_unnamed(struct ast_node_list children) {
    EACH (node, children) {
        switch (node->kind) {
        case AST_NODE_SECTION:
        case AST_NODE_SLOT:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
            break;
        case AST_NODE_WHEN:
        case AST_NODE_MATCH:
        case AST_NODE_MATCH_ARMS:
        case AST_NODE_EACH: {
            struct ast_node_list_list lists = ast_node_child_lists(node);
            EACH (list, lists) {
                const struct ast_node *found = slots_unnamed(*list);
                if (found)
                    return found;
            }
            break;
        }
        default:
            return node;
        }
    }
    return nullptr;
}

// slots.rs:212-312
// The fills under one use, and the slots it must fill.
static void slots_check_use(const struct ast_component *callee, struct ast_node_list children,
                            struct syntax_span span, struct named_slot_list slots, bool draws_children,
                            struct sink_sink *sink) {
    if (!callee->slot) {
        if (slots_has_section_or_slot(children))
            sink_sink_push(sink, type_error_new(TEXT("syntax-no-slot"), ast_component_no_slot_message(callee),
                                                ast_node_span(&children.at[0])));
        return;
    }
    struct slice component = ast_component_declared_name(callee);
    struct slice_list filled = {};
    EACH (child, children)
        if (child->kind == AST_NODE_SECTION)
            PUSH(&filled, child->section.name);
    EACH (node, children) {
        if (node->kind != AST_NODE_SECTION)
            continue;
        struct slice name = node->section.name;
        if (!slots_declares(slots, name)) {
            struct slice choice = slots_choices(component, name, slots, &filled);
            sink_sink_push(sink, type_error_new(TEXT("type-unknown-slot"),
                                                format("`{}` has no slot `@{}`; {}", component, name, choice),
                                                node->section.span));
            continue;
        }
        bool all_empty = true;
        EACH (child, node->section.body)
            if (child->kind != AST_NODE_EMPTY)
                all_empty = false;
        if (all_empty)
            sink_sink_push(sink, type_error_new(TEXT("type-misplaced-slot"),
                                                format("Indent content under `@{}` to fill the slot of `{}`",
                                                       name, component),
                                                node->section.span));
    }
    if (slots.count && !draws_children) {
        const struct ast_node *lost = slots_unnamed(children);
        if (lost) {
            struct slice_list names = {};
            EACH (slot, slots)
                PUSH(&names, format("`@{}:`", slot->name));
            sink_sink_push(
                sink, type_error_new(TEXT("syntax-no-slot"),
                                     format("`{}` does not draw `children`, so this is never shown. Indent "
                                            "it under {}",
                                            component, slice_join(names, TEXT(" or "))),
                                     ast_node_span(lost)));
        }
    }
    // A bare placeholder joins the unnamed children, even under a condition.
    EACH (child, children) {
        if (child->kind != AST_NODE_SLOT || !child->slot.name.some)
            continue;
        struct slice name = child->slot.name.value;
        bool fillable = false;
        EACH (slot, slots)
            if (slice_equal(slot->name, name) && (slot->required || !draws_children))
                fillable = true;
        if (!slice_list_has(filled, name) && fillable) {
            sink_sink_push(
                sink, type_error_new(TEXT("type-misplaced-slot"),
                                     format("`@{}` fills the slot of `{}` only with content indented under "
                                            "`@{}:`; to pass this component's own slot on, that content is "
                                            "`@{}`",
                                            name, component, name, name),
                                     child->slot.span));
            PUSH(&filled, name);
        }
    }
    struct slice_list missing = {};
    EACH (slot, slots)
        if (slot->required && !slice_list_has(filled, slot->name))
            PUSH(&missing, format("`@{}`", slot->name));
    if (missing.count)
        sink_sink_push(
            sink, type_error_new(TEXT("type-missing-slot"),
                                 format("`{}` needs {}", component, slice_join(missing, TEXT(", "))), span));
}

// slots.rs:316-341
// A route draws its components with nothing indented under them but the shell's screen, so none
// of their named slots is ever filled.
static void slots_check_routes(const struct ast_file *file, struct slice_size_map index,
                               struct sink_sink *sink) {
    if (!file->routes.some)
        return;
    EACH (route, routes_decl_components(&file->routes.value)) {
        struct slice component = route->first;
        struct named_slot_list declared = ast_file_named_slots(file, component);
        struct slice_list names = {};
        struct slice_list fixes = {};
        EACH (slot, declared) {
            if (!slot->required)
                continue;
            PUSH(&names, format("`@{}`", slot->name));
            PUSH(&fixes, format("`@{}?: view`", slot->name));
        }
        if (!names.count)
            continue;
        size_t *at = slice_size_map_get(index, component);
        if (!at)
            continue;
        sink_sink_push(sink,
                       type_error_new(TEXT("type-missing-slot"),
                                      format("`{}` needs {}. Routes cannot fill named slots. Declare {}",
                                             ast_component_declared_name(&file->components.at[*at]),
                                             slice_join(names, TEXT(", ")), slice_join(fixes, TEXT(", "))),
                                      route->second));
    }
}

// slots.rs:344-368
// Suggest an open slot only once. The spelling error explains why it is missing.
struct slice slots_choices(struct slice component, struct slice name, struct named_slot_list slots,
                           struct slice_list *filled) {
    if (!slots.count)
        return format("`{}` declares no named slots", component);
    struct slice_list names = {};
    struct slice_list open = {};
    EACH (slot, slots) {
        PUSH(&names, format("`@{}`", slot->name));
        if (!slice_list_has(*filled, slot->name))
            PUSH(&open, slot->name);
    }
    struct slice message = format("available slots: {}", slice_join(names, TEXT(", ")));
    struct slice_option suggestion = spelling_suggestion(name, open);
    if (suggestion.some) {
        PUSH(filled, suggestion.value);
        message = format("{}; did you mean `@{}`?", message, suggestion.value);
    }
    return message;
}
