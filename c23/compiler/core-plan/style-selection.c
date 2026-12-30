// engine/core-plan/src/style_selection.rs
#include "core-plan.h"

static bool style_selection_flow_box(const struct plan *p, const struct nodes_row *node);
static bool style_selection_local_display(const struct plan *p, struct bindings_row b,
                                          struct metrics_column_option column);
static bool style_selection_grouped_inline_run(const struct mounts_mounts *mounts,
                                               const struct nodes_row *node);
static bool style_selection_paragraph_handlers(const struct plan *p, const struct nodes_row *node,
                                               bool menus);
static bool style_selection_requests_text_selection(const struct plan *p, const struct nodes_row *node);
static bool style_selection_labels_runs(const struct plan *p, uint32_t id);
static bool style_selection_unthemed_none(const struct plan *p);

// A block-capable node with the binding that chooses it, and whether the choice is safe to block.
struct style_panel {
    uint32_t node;
    uint32_t id;
    bool safe;
};
LIST(style_panel_list, struct style_panel);

// The plan that the ancestor walk of a grouped run reads.
struct grouped_run {
    const struct plan *p;
};

// The plan and styles that the grid's column tracks of a node read.
struct grid_columns_context {
    const struct plan *plan;
    const struct style_unit *styles;
};

// The keyword bits of a positioned binding, collected from the values it can take.
struct positions_mask_context {
    const struct style_unit *styles;
    const struct plan *p;
    struct bindings_row b;
    uint8_t mask;
};

// The bit that a value selects as a keyword 0 to 4, or the clear bit. False when it selects neither.
static bool positions_keyword_bit(const struct style_unit *styles, const struct plan *p,
                                  struct bindings_row b, const struct plan_value *value, uint8_t *bit) {
    struct computed_declaration_option declaration = styles->parse(p, b, value);
    if (!declaration.some)
        return false;
    if (declaration.value.kind == COMPUTED_DECLARATION_SET
        && declaration.value.set.kind == VALUE_STYLE_VALUE_KEYWORD && declaration.value.set.keyword <= 4) {
        *bit = (uint8_t)(1u << declaration.value.set.keyword);
        return true;
    }
    if (declaration.value.kind == COMPUTED_DECLARATION_CLEAR) {
        *bit = 1;
        return true;
    }
    return false;
}

static bool positions_mask_add(void *context, struct plan_value value) {
    struct positions_mask_context *c = context;
    uint8_t bit;
    if (!positions_keyword_bit(c->styles, c->p, c->b, &value, &bit))
        return false;
    c->mask |= bit;
    return true;
}

// The panel of the node `node`, found by a binary search: the panels are in node order.
static struct style_panel *style_panel_find(struct style_panel_list *panels, uint32_t node) {
    size_t lo = 0, hi = panels->count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (panels->at[mid].node == node)
            return &panels->at[mid];
        if (panels->at[mid].node < node)
            lo = mid + 1;
        else
            hi = mid;
    }
    return nullptr;
}

// Whether a binding of the node other than `id` sets the display.
static bool unsupported_other_display(const struct plan *p, struct u32_list ids, uint32_t id) {
    EACH (other, ids) {
        if (*other != id && bindings_row_is_style(plan_binding(p, *other), GENERATED_STYLE_ID_DISPLAY))
            return true;
    }
    return false;
}

// A parent's panel stays safe only when its child is a flow box too; a dynamic mount has no child.
static void unsupported_blocks_mark(const struct plan *p, struct style_panel_list *panels, uint32_t parent,
                                    const struct nodes_row *child) {
    struct style_panel *panel = style_panel_find(panels, parent);
    if (panel)
        panel->safe = panel->safe && child && style_selection_flow_box(p, child);
}

// The core operand for a schema style row, from the same table admission and mount read.
struct style_prop_id_option style_selection_style_operand(enum generated_style_id id) {
    struct support_lower_option bound = support_binding(BINDING_KIND_STYLE, (uint16_t)id);
    if (!bound.some)
        bound = terminal_style_name(generated_style_id_name(id));
    if (!bound.some)
        return (struct style_prop_id_option){};
    return support_lower_style(bound.value);
}

// Whether a property id is one that a flow box cannot carry.
bool style_selection_layout_prop(uint16_t id) {
    struct generated_prop_id_option prop = generated_prop_id_from_wire(id);
    return prop.some
           && (prop.value == GENERATED_PROP_ID_SEMANTIC_TAG || prop.value == GENERATED_PROP_ID_POPOVER
               || prop.value == GENERATED_PROP_ID_NAVIGATION_SPLIT
               || prop.value == GENERATED_PROP_ID_NAVIGATION_KEY);
}

// style_selection.rs:51-71
// Switching to block changes how lists collapse margins and positioned children align.
// Numeric sizes avoid dependence on flex sizing or a percentage reference box.
static bool style_selection_flow_box(const struct plan *p, const struct nodes_row *node) {
    struct generated_node_type_option kind = generated_node_type_from_wire(node->node_type);
    if (!kind.some || (kind.value != GENERATED_NODE_TYPE_VIEW && kind.value != GENERATED_NODE_TYPE_TEXT))
        return false;
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (b, bindings) {
        if (b->kind == BINDING_KIND_PROP) {
            if (style_selection_layout_prop(b->id))
                return false;
            continue;
        }
        struct generated_style_id_option id = generated_style_id_from_bit(b->id);
        if (!id.some)
            continue;
        switch (id.value) {
        case GENERATED_STYLE_ID_POSITION_TYPE: {
            struct plan_value_option literal = style_selection_unthemed_literal(p, *b);
            struct slice_option word =
                literal.some ? plan_value_as_str(&literal.value) : (struct slice_option){};
            if (!word.some || !slice_is(word.value, "static"))
                return false;
            break;
        }
        case GENERATED_STYLE_ID_FLEX_BASIS:
            return false;
        case GENERATED_STYLE_ID_WIDTH:
        case GENERATED_STYLE_ID_HEIGHT:
        case GENERATED_STYLE_ID_MIN_WIDTH:
        case GENERATED_STYLE_ID_MAX_WIDTH:
        case GENERATED_STYLE_ID_MIN_HEIGHT:
        case GENERATED_STYLE_ID_MAX_HEIGHT: {
            struct plan_value_option literal = computed_literal_value(p, *b);
            if (!literal.some || !plan_value_as_number(&literal.value).some)
                return false;
            break;
        }
        default:
            break;
        }
    }
    return true;
}

// style_selection.rs:73-90
static bool style_selection_local_display(const struct plan *p, struct bindings_row b,
                                          struct metrics_column_option column) {
    struct u32_option slot = bytecode_direct(plan_code_at(p, b.expr), OPCODE_LOAD_SLOT);
    if (!slot.some)
        return domain_local_display_guard(p, b);
    // Terminal reload can carry a keyword outside the new plan's choices.
    if (column.some && column.value == METRICS_COLUMN_TERMINAL)
        return false;
    if (domain_external_slot(p, slot.value))
        return false;
    struct u32_option hold = plan_route_hold_slot(p);
    if (hold.some && hold.value == slot.value)
        return false;
    // A decoded enum can admit the initial keyword and reject the next assignment.
    struct plan_value block = plan_value_str(TEXT("block"));
    if (!plan_value_conforms(&block, p, plan_slot(p, slot.value)->ty))
        return false;
    struct plan_value none = plan_value_str(TEXT("none"));
    return plan_value_conforms(&none, p, plan_slot(p, slot.value)->ty);
}

// style_selection.rs:93-136
// For each binding that can select block, `choice` says whether it can also select none.
void style_selection_unsupported_blocks(const struct plan *p,
                                        struct bool_option (*choice)(void *context, uint32_t),
                                        void *choice_context, struct metrics_column_option column,
                                        void (*refuse)(void *context, uint32_t), void *refuse_context) {
    bool block_token = theme_any_token(p, TEXT("block")).some;
    bool none_token = theme_any_token(p, TEXT("none")).some;
    struct style_panel_list panels = {};
    EACH (node, p->nodes) {
        uint32_t index = (uint32_t)(node - p->nodes.at);
        struct u32_list ids = bindings_range_iter(node->bindings);
        uint32_t id = 0;
        bool none = false, found = false;
        EACH (candidate, ids) {
            struct bool_option chosen = choice(choice_context, *candidate);
            if (chosen.some) {
                id = *candidate;
                none = chosen.value;
                found = true;
                break;
            }
        }
        if (!found)
            continue;
        bool safe = !block_token && !(none && none_token) && node->node_type == GENERATED_NODE_TYPE_VIEW
                    && !unsupported_other_display(p, ids, id)
                    && style_selection_local_display(p, plan_binding(p, id), column)
                    && style_selection_flow_box(p, node);
        struct style_panel panel = {index, id, safe};
        PUSH(&panels, panel);
    }
    if (!panels.count)
        return;
    EACH (node, p->nodes) {
        if (node->parent.some)
            unsupported_blocks_mark(p, &panels, node->parent.value, node);
    }
    struct u32_list dynamic = sites_mount_parents(p);
    EACH (parent, dynamic)
        unsupported_blocks_mark(p, &panels, *parent, nullptr);
    EACH (panel, panels) {
        if (!panel->safe)
            refuse(refuse_context, panel->id);
    }
}

// style_selection.rs:138-140
bool style_selection_opt_out_row(uint16_t style) {
    return support_unread_style(PLAIN_TEXT_NONE, style);
}

// style_selection.rs:151-158
struct style_opt_outs style_opt_outs_new(struct mounts_mounts mounts, enum admission_host host) {
    return (struct style_opt_outs){mounts, host, false, {}};
}

// style_selection.rs:163-198
// `Some(true)` means the host already honours the opt-out. For `Some(false)`,
// admission must find a presenter or refuse the value. Unselected and
// unrelated rows return `None`.
// The closure of `for_node`, applied at once to its binding `arg2`.
struct bool_option style_opt_outs_for_node(struct style_opt_outs *self, struct nodes_row node,
                                           struct bindings_row arg2) {
    struct bindings_row b = arg2;
    const struct plan *p = self->mounts.plan;
    if (b.kind != BINDING_KIND_STYLE || !support_unread_style(UINT32_MAX, b.id)
        || !style_selection_opt_out_row(b.id))
        return (struct bool_option){};
    if (!style_selection_literal_none(p, b))
        return (struct bool_option){true, false};
    if (!self->unthemed.some)
        self->unthemed = (struct bool_option){true, style_selection_unthemed_none(p)};
    if (!self->unthemed.value)
        return (struct bool_option){true, false};
    struct generated_node_type_option kind = generated_node_type_from_wire(node.node_type);
    bool uikit_control = self->host == ADMISSION_HOST_UI_KIT && support_uikit_none(node.node_type, b.id);
    if (style_selection_outline_binding(b)) {
        bool text_or_view =
            kind.some && (kind.value == GENERATED_NODE_TYPE_TEXT || kind.value == GENERATED_NODE_TYPE_VIEW);
        return (struct bool_option){true, self->host == ADMISSION_HOST_APP_KIT || uikit_control
                                              || (text_or_view && style_selection_passive(p, &node))};
    }
    bool preview_or_appkit = self->preview || self->host == ADMISSION_HOST_APP_KIT;
    bool excluded;
    if (preview_or_appkit && kind.some
        && (kind.value == GENERATED_NODE_TYPE_VIEW || kind.value == GENERATED_NODE_TYPE_TEXT
            || kind.value == GENERATED_NODE_TYPE_IMAGE || kind.value == GENERATED_NODE_TYPE_SCROLL_VIEW
            || kind.value == GENERATED_NODE_TYPE_LIST || kind.value == GENERATED_NODE_TYPE_PRESSABLE)) {
        excluded = true;
    } else if (kind.some && kind.value == GENERATED_NODE_TYPE_TEXT) {
        excluded =
            style_selection_passive(p, &node) && !style_selection_grouped_inline_run(&self->mounts, &node);
    } else if (kind.some && kind.value == GENERATED_NODE_TYPE_VIEW) {
        excluded = style_selection_passive(p, &node);
    } else {
        excluded = uikit_control;
    }
    return (struct bool_option){true, excluded && !style_selection_requests_text_selection(p, &node)};
}

// The text of a grouped run's ancestor: a text node.
static bool grouped_run_text(void *context, uint32_t id) {
    const struct grouped_run *run = context;
    return plan_node(run->p, id).node_type == GENERATED_NODE_TYPE_TEXT;
}

// The boundary of a grouped run: a selection boundary, a view with a press handler, or an interactive control.
static bool grouped_run_boundary(void *context, uint32_t id, uint32_t, bool) {
    const struct grouped_run *run = context;
    const struct plan *p = run->p;
    struct nodes_row n = plan_node(p, id);
    if (style_selection_selection_boundary(p, id, true).some)
        return true;
    struct generated_node_type_option kind = generated_node_type_from_wire(n.node_type);
    if (!kind.some)
        return false;
    switch (kind.value) {
    case GENERATED_NODE_TYPE_VIEW:
        return sites_press_handler(p, &n);
    case GENERATED_NODE_TYPE_SCROLL_VIEW:
    case GENERATED_NODE_TYPE_LIST:
    case GENERATED_NODE_TYPE_PRESSABLE:
    case GENERATED_NODE_TYPE_CONTROL:
    case GENERATED_NODE_TYPE_TEXT_INPUT:
        return true;
    default:
        return false;
    }
}

// style_selection.rs:203-220
// UIKit collects a whole paragraph as one label. An exclusion on a run
// cannot remove its substring from that label's selection document.
static bool style_selection_grouped_inline_run(const struct mounts_mounts *mounts,
                                               const struct nodes_row *node) {
    struct grouped_run run = {mounts->plan};
    struct u32_list ancestors = mounts_mounts_ancestors_until(
        UINT32_MAX, mounts, node->parent, node->arm, grouped_run_text, &run, grouped_run_boundary, &run);
    EACH (at, ancestors) {
        struct bool_option boundary = style_selection_selection_boundary(mounts->plan, *at, true);
        if (boundary.some && boundary.value)
            return true;
    }
    return false;
}

// style_selection.rs:222-224
bool style_selection_passive(const struct plan *p, const struct nodes_row *node) {
    return style_selection_paragraph_handlers(p, node, false);
}

// style_selection.rs:226-234
static bool style_selection_paragraph_handlers(const struct plan *p, const struct nodes_row *node,
                                               bool menus) {
    struct u32_list handlers = handlers_range_iter(node->handlers);
    EACH (h, handlers) {
        enum event_kind event = plan_handler(p, *h)->event;
        bool allowed = event == EVENT_KIND_SELECTIONCHANGE || (event == EVENT_KIND_CONTEXTMENU && menus)
                       || (event == EVENT_KIND_ATOMPRESS && ATOM_PRESS);
        if (!allowed)
            return false;
    }
    return !style_selection_binds_focus_or_link(p, node);
}

// style_selection.rs:236-244
bool style_selection_binds_focus_or_link(const struct plan *p, const struct nodes_row *node) {
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (prop, bindings) {
        if (prop->kind != BINDING_KIND_PROP)
            continue;
        struct generated_prop_id_option id = generated_prop_id_from_wire(prop->id);
        if (id.some
            && (id.value == GENERATED_PROP_ID_TAB_INDEX || id.value == GENERATED_PROP_ID_HREF
                || id.value == GENERATED_PROP_ID_FOCUSABLE || id.value == GENERATED_PROP_ID_AUTOFOCUS))
            return true;
    }
    return false;
}

// style_selection.rs:246-248
bool style_selection_selection_binding(const struct plan *p, struct bindings_row b) {
    struct slice_option text = bindings_row_direct_text(b, p);
    return bindings_row_is_style(b, GENERATED_STYLE_ID_USER_SELECT) && text.some
           && slice_is(text.value, "text");
}

// style_selection.rs:250-252
static bool style_selection_requests_text_selection(const struct plan *p, const struct nodes_row *node) {
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (b, bindings) {
        if (style_selection_selection_binding(p, *b))
            return true;
    }
    return false;
}

// style_selection.rs:254-256
bool style_selection_uses_text_selection(const struct plan *p) {
    EACH (b, p->bindings) {
        if (style_selection_selection_binding(p, *b))
            return true;
    }
    return false;
}

// style_selection.rs:260-263
// A single paragraph uses the native text view. An enclosing box needs an interaction shared by
// several labels, and so does UIKit's label with the runs of a paragraph.
bool style_selection_uses_selection_group(const struct plan *p, bool uikit) {
    if (!style_selection_uses_text_selection(p))
        return false;
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        struct bool_option boundary = style_selection_selection_boundary(p, i, uikit);
        if (boundary.some && boundary.value)
            return true;
    }
    return false;
}

// style_selection.rs:266-268
// Whether this paragraph is a label with the runs of its elements in UIKit.
static bool style_selection_labels_runs(const struct plan *p, uint32_t id) {
    return plan_node(p, id).node_type == GENERATED_NODE_TYPE_TEXT && style_selection_reads_runs(p, id)
           && !mounts_leaf_test(p, id);
}

// style_selection.rs:270-272
bool style_selection_uses_selectable_paragraph(const struct plan *p, enum admission_host host) {
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        if (style_selection_selectable_text(p, i, host))
            return true;
    }
    return false;
}

// style_selection.rs:276-281
// A presenter can also load a plan that uses only passive exclusions.
bool core_plan_links_publishes_selectable_text(const struct core_plan_links *self, const struct plan *p,
                                               struct slice_size_map used) {
    return support_unread_style(UINT32_MAX, GENERATED_STYLE_ID_USER_SELECT) && self->native
           && self->native->selectable_paragraphs && slice_size_map_has(used, TEXT("style.user_select"))
           && style_selection_uses_selectable_paragraph(p, ADMISSION_HOST_CURRENT);
}

// style_selection.rs:284-296
bool style_selection_selectable_group(const struct plan *p, uint32_t id, struct bindings_row b,
                                      bool (*leaf)(void *context, uint32_t), void *context) {
    struct nodes_row node = plan_node(p, id);
    return style_selection_selection_binding(p, b) && style_selection_passive(p, &node) && !leaf(context, id)
           && (node.node_type == GENERATED_NODE_TYPE_VIEW
               || (style_selection_labels_runs(p, id) && !tier2_needs_tier2_text(p)));
}

// style_selection.rs:300-316
// Explicit exclusions and inner groups stop traversal. A selectable
// paragraph already has its own native presenter.
struct bool_option style_selection_selection_boundary(const struct plan *p, uint32_t id, bool uikit) {
    struct nodes_row node = plan_node(p, id);
    struct bindings_row_list bindings = sites_node_bindings(p, &node);
    EACH (b, bindings) {
        if (!bindings_row_is_style(*b, GENERATED_STYLE_ID_USER_SELECT))
            continue;
        struct slice_option text = bindings_row_direct_text(*b, p);
        if (text.some && slice_is(text.value, "none"))
            return (struct bool_option){true, false};
        if (text.some && slice_is(text.value, "text")
            && (node.node_type == GENERATED_NODE_TYPE_VIEW || (uikit && style_selection_labels_runs(p, id))))
            return (struct bool_option){true, true};
    }
    return (struct bool_option){};
}

// style_selection.rs:319-332
// Whether a native text row should present a read-only selectable paragraph.
bool style_selection_selectable_text(const struct plan *p, uint32_t id, enum admission_host host) {
    if (!support_unread_style(UINT32_MAX, GENERATED_STYLE_ID_USER_SELECT))
        return false;
    struct nodes_row node = plan_node(p, id);
    if (node.node_type != GENERATED_NODE_TYPE_TEXT || !style_selection_requests_text_selection(p, &node))
        return false;
    bool menus = host == ADMISSION_HOST_ANDROID_CANVAS || (host == ADMISSION_HOST_APP_KIT && PARAGRAPH_MENUS);
    if (!style_selection_paragraph_handlers(p, &node, menus))
        return false;
    return !(host == ADMISSION_HOST_UI_KIT && style_selection_labels_runs(p, id));
}

// style_selection.rs:347-357
// A named popover can be unmounted. The text menu still needs a static decision.
struct bool_option style_selection_paragraph_menu_veto(const struct plan *p, const struct nodes_row *node) {
    struct u32_list handlers = handlers_range_iter(node->handlers);
    EACH (id, handlers) {
        const struct handlers_row *handler = plan_handler(p, *id);
        if (handler->event == EVENT_KIND_CONTEXTMENU)
            return wheel_consumption(p, handler->action);
    }
    return (struct bool_option){true, false};
}

// style_selection.rs:360-362
// Whether the text of this paragraph comes from its runs alone.
bool style_selection_reads_runs(const struct plan *p, uint32_t id) {
    struct nodes_row node = plan_node(p, id);
    struct bindings_row_list bindings = sites_node_bindings(p, &node);
    EACH (b, bindings) {
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_TEXT)
            || bindings_row_is_prop(*b, GENERATED_PROP_ID_DATETIME))
            return false;
    }
    return true;
}

// style_selection.rs:364-366
bool style_selection_literal_none(const struct plan *p, struct bindings_row b) {
    struct slice_option text = bindings_row_direct_text(b, p);
    return text.some && slice_is(text.value, "none");
}

// style_selection.rs:368-370
bool style_selection_outline_binding(struct bindings_row b) {
    return bindings_row_is_style(b, GENERATED_STYLE_ID_OUTLINE_STYLE);
}

// style_selection.rs:372-374
static bool style_selection_unthemed_none(const struct plan *p) {
    return !theme_any_token(p, TEXT("none")).some;
}

// style_selection.rs:393-396
bool style_selection_grid_binding(struct bindings_row b) {
    return bindings_row_is_style(b, GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS)
           || bindings_row_is_style(b, GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS);
}

// style_selection.rs:399-411
// Whether a grid or list binding can read the frame that owns its guard.
bool style_selection_grid_guard_in_scope(bool components, const struct plan *p, struct u32_option arm,
                                         uint32_t owner) {
    if (components)
        return display_scope_guard_in_scope(p, arm, owner);
    if (p->component_defs.count)
        return false;
    struct u32_option depth = plan_frame_cut(p, arm, (struct u32_option){true, owner});
    return depth.some && depth.value <= MAX_SITE_DEPTH;
}

// style_selection.rs:433-451
// The templates of a grid binding: each word with the offset it has in the plan. Resolve IDs against
// the loaded plan. A product can receive the same words at different offsets from the ones seen by
// the generator.
struct u32_slice_pair_list style_selection_grid_templates(const struct plan *p, struct bindings_row b) {
    struct u32_slice_pair_list out = {};
    if (!style_selection_grid_binding(b))
        return out;
    struct slice_option word = bindings_row_direct_text(b, p);
    if (word.some) {
        if (b.expr.offset != UINT32_MAX)
            PUSH(&out, ((struct u32_slice_pair){b.expr.offset + 1, word.value}));
        return out;
    }
    struct u32_option_u32_slice_pair_x2_pair_option choice = code_string_choice(p, b);
    if (!choice.some)
        return out;
    const struct u32_slice_pair *arms = choice.value.second.at;
    for (size_t i = 0; i < 2; i++) {
        if (theme_any_token(p, arms[i].second).some)
            return out;
    }
    PUSH(&out, arms[0]);
    PUSH(&out, arms[1]);
    return out;
}

// style_selection.rs:453-455
// The offset of the first template whose word is `word`.
struct u32_option style_selection_grid_template_id(const struct plan *p, struct bindings_row b,
                                                   struct slice word) {
    struct u32_slice_pair_list templates = style_selection_grid_templates(p, b);
    EACH (t, templates) {
        if (slice_equal(t->second, word))
            return (struct u32_option){true, t->first};
    }
    return (struct u32_option){};
}

// style_selection.rs:458-466
// The fewest tracks a binding can choose. Every alternative must be linked.
struct size_option style_selection_grid_track_count(const struct plan *p, struct bindings_row b,
                                                    struct size_option (*tracks)(struct slice)) {
    struct u32_slice_pair_list templates = style_selection_grid_templates(p, b);
    if (!templates.count)
        return (struct size_option){};
    struct size_option first = tracks(templates.at[0].second);
    if (!first.some)
        return (struct size_option){};
    size_t count = first.value;
    for (uint32_t i = 1; i < templates.count; i++) {
        struct size_option next = tracks(templates.at[i].second);
        if (!next.some)
            return (struct size_option){};
        if (next.value < count)
            count = next.value;
    }
    return (struct size_option){true, count};
}

// style_selection.rs:485-511
struct style_selection_positions_option style_selection_positions_of(const struct plan *p,
                                                                     struct bindings_row b,
                                                                     const struct style_unit *styles) {
    if (!styles)
        return (struct style_selection_positions_option){};
    struct u32_option_u32_slice_pair_x2_pair_option choice = code_string_choice(p, b);
    if (choice.some && choice.value.first.some) {
        const struct u32_slice_pair *arms = choice.value.second.at;
        struct plan_value yes = plan_value_str(arms[0].second);
        uint8_t yes_bit;
        if (!positions_keyword_bit(styles, p, b, &yes, &yes_bit))
            return (struct style_selection_positions_option){};
        struct plan_value no = plan_value_str(arms[1].second);
        uint8_t no_bit;
        if (!positions_keyword_bit(styles, p, b, &no, &no_bit))
            return (struct style_selection_positions_option){};
        struct u8_x2 arm_bits = {{yes_bit, no_bit}};
        struct u32_u8_x2_pair_option guard = {true, {choice.value.first.value, arm_bits}};
        return (struct style_selection_positions_option){true, {(uint8_t)(yes_bit | no_bit), guard}};
    }
    struct positions_mask_context mask = {styles, p, b, 0};
    if (!code_guarded_values(UINT32_MAX, p, b, positions_mask_add, &mask))
        return (struct style_selection_positions_option){};
    return (struct style_selection_positions_option){true, {mask.mask, (struct u32_u8_x2_pair_option){}}};
}

// style_selection.rs:513-518
// The keyword bits a positioned binding can take: the arm the guard selects when it is known.
uint8_t style_selection_positions_possible(struct style_selection_positions self,
                                           struct u32_size_pair_option guard) {
    if (self.guard.some && guard.some && self.guard.value.first == guard.value.first)
        return self.guard.value.second.at[guard.value.second];
    return self.mask;
}

// The tracks of a node's grid columns, read from its last columns binding.
static struct size_option grid_columns_tracks(void *context, size_t node) {
    const struct grid_columns_context *c = context;
    if (!c->styles || !c->styles->grid.some)
        return (struct size_option){};
    struct nodes_row n = plan_node(c->plan, (uint32_t)node);
    struct bindings_row_list bindings = sites_node_bindings(c->plan, &n);
    bool found = false;
    struct bindings_row binding = {};
    EACH (b, bindings) {
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS)) {
            binding = *b;
            found = true;
        }
    }
    if (!found)
        return (struct size_option){};
    return c->styles->grid.value.tracks(c->plan, binding);
}

// style_selection.rs:521-542
void style_selection_solver_gaps(struct u8_option (*positions)(void *context, size_t),
                                 void *positions_context, const struct plan *plan,
                                 const struct style_unit *styles, struct box_summary_list boxes,
                                 struct size_option (*parent)(void *context, size_t), void *parent_context,
                                 void (*gap)(void *context, struct slice), void *gap_context) {
    struct grid_columns_context grid = {plan, styles};
    eligibility_solver_gaps(boxes, parent, parent_context, grid_columns_tracks, &grid, positions,
                            positions_context, gap, gap_context);
}
