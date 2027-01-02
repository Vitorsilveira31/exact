static bool verify_snapshot_placements(struct plan *plan, struct slice *error) {
    struct u32_list roots = {};
    EACH (node, plan->nodes)
        if (node->parent.some && node->parent.value == 0 && !node->arm.some)
            PUSH(&roots, (uint32_t)(node - plan->nodes.at));

    if (roots.count != ACTIVITY_PLACEMENTS.count) {
        *error = TEXT("each activity slot needs one view root");
        return false;
    }

    EACH (name, ACTIVITY_PLACEMENTS) {
        struct str_id id = {};
        bool found = false;
        EACH (string, plan->strings) {
            if (slice_equal(*string, *name)) {
                id.value = (uint32_t)(string - plan->strings.at);
                found = true;
                break;
            }
        }
        if (!found) {
            id.value = plan->strings.count;
            PUSH(&plan->strings, *name);
        }
        uint32_t index = (uint32_t)(name - ACTIVITY_PLACEMENTS.at);
        PUSH(&plan->activity_slots, ((struct activity_slots_row){
                                         .name = id,
                                         .root = roots.at[index],
                                     }));
    }
    return true;
}

struct verify_snapshot_slot_context {
    struct ast_node placed[8];
    bool present[8];
};

static bool verify_snapshot_slots_walk(struct ast_node_list nodes, struct slice prefix,
                                       struct verify_snapshot_slot_context *context,
                                       struct slice *error) {
    EACH (source, nodes) {
        if (source->kind != AST_NODE_ELEMENT) {
            *error = format("declare each placement with `view slot=\"lockScreen\"` (and `view slot=\"expanded\"` with its four regions)");
            return false;
        }
        struct ast_node node = *source;
        if (!slice_is(node.element.tag, "view") || node.element.positional.count) {
            *error = format("`{}` is not a placement view; use `view slot=…`", node.element.tag);
            return false;
        }

        const struct ast_attr *slot = nullptr;
        uint32_t slots = 0;
        EACH (attr, node.element.attrs)
            if (slice_is(attr->name, "slot")) {
                if (!slots)
                    slot = attr;
                slots++;
            }
        if (!slots) {
            *error = TEXT("missing `slot`; name this view's placement");
            return false;
        }
        if (slots > 1) {
            *error = TEXT("`slot` repeats; keep one placement attribute");
            return false;
        }
        if (slot->value.kind != EXPR_STR) {
            *error = TEXT("`slot` must be a string literal naming a placement");
            return false;
        }

        struct syntax_span at = slot->span;
        struct slice name = format("{}{}", prefix, slot->value.str.text);
        RETAIN(attr, &node.element.attrs, !slice_is(attr->name, "slot"));
        if (slice_is(name, "expanded")) {
            if (node.element.attrs.count || !node.element.children.count) {
                *error = TEXT("expanded only groups regions; put layout attributes on each region's view");
                return false;
            }
            if (!verify_snapshot_slots_walk(node.element.children, TEXT("expanded."), context, error))
                return false;
            continue;
        }
        if (!slice_list_has(ACTIVITY_PLACEMENTS, name)) {
            *error = format("unknown placement `{}`; use lockScreen, compactLeading, compactTrailing, minimal or expanded's leading, trailing, center and bottom", name);
            return false;
        }

        EACH (attr, node.element.attrs)
            if (slice_is(attr->name, "position") || slice_is(attr->name, "left")
                || slice_is(attr->name, "top") || slice_is(attr->name, "right")
                || slice_is(attr->name, "bottom")) {
                *error = format("`{}` on a placement: its position is the system's; remove it", attr->name);
                return false;
            }

        uint32_t index = 0;
        while (index < ACTIVITY_PLACEMENTS.count
               && !slice_equal(ACTIVITY_PLACEMENTS.at[index], name))
            index++;
        if (context->present[index]) {
            *error = format("placement `{}` repeats; keep one view per slot", name);
            return false;
        }

        struct ast_attr left = {.name = TEXT("left"),
                                .value = {.kind = EXPR_NUMBER,
                                          .number = {.value = 0, .span = at}},
                                .span = at};
        struct ast_attr top = {.name = TEXT("top"),
                               .value = {.kind = EXPR_NUMBER,
                                         .number = {.value = 0, .span = at}},
                               .span = at};
        struct ast_attr position = {.name = TEXT("position"),
                                    .value = {.kind = EXPR_STR,
                                              .str = {.text = TEXT("absolute"), .span = at}},
                                    .span = at};
        PUSH(&node.element.attrs, position);
        PUSH(&node.element.attrs, left);
        PUSH(&node.element.attrs, top);
        if (slice_is(name, "lockScreen") || slice_is(name, "expanded.bottom"))
            PUSH(&node.element.attrs, ((struct ast_attr){
                                           .name = TEXT("right"),
                                           .value = {.kind = EXPR_NUMBER,
                                                     .number = {.value = 0, .span = at}},
                                           .span = at,
                                       }));
        context->placed[index] = node;
        context->present[index] = true;
    }
    return true;
}

static bool verify_snapshot_slots(struct ast_component *root, struct slice *error) {
    struct verify_snapshot_slot_context context = {};
    struct ast_node_list source = TAKE(&root->view);
    if (!verify_snapshot_slots_walk(source, (struct slice){}, &context, error))
        return false;
    EACH (name, ACTIVITY_PLACEMENTS) {
        uint32_t index = (uint32_t)(name - ACTIVITY_PLACEMENTS.at);
        if (!context.present[index]) {
            *error = format("missing placement `{}`; add its `view slot=…` to the activity component",
                            *name);
            return false;
        }
    }

    struct ast_node_list children = {};
    EACH (name, ACTIVITY_PLACEMENTS) {
        uint32_t index = (uint32_t)(name - ACTIVITY_PLACEMENTS.at);
        PUSH(&children, context.placed[index]);
    }
    struct ast_node container = {
        .kind = AST_NODE_ELEMENT,
        .element = {
            .tag = TEXT("view"),
            .children = children,
            .span = root->span,
        },
    };
    PUSH(&root->view, container);
    return true;
}
