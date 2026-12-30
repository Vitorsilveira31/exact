// engine/core-plan/src/style_selection.rs
#include "core-plan.h"

#define OFFSET_BASIS_KEY TEXT("layout.computed-offset-basis")

static bool style_selection_offset_input(
    const struct plan *p, struct bindings_row b,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    bool terminal);
static bool style_selection_changes_layout_kind(struct bindings_row b);
static bool style_selection_root_view(const struct nodes_row *root);
static bool style_selection_definite_root_height(
    const struct plan *p, uint32_t parent,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    bool terminal);
static bool style_selection_is_terminal_dialog(const struct plan *p, struct core_plan_links links,
                                               uint32_t declaration);
static bool style_selection_plain_viewport_root(const struct plan *p, uint32_t id);
static struct bool_list style_selection_viewport_roots(const struct plan *p, struct box_summary_list boxes);

// True when the literal word of a value is `word`.
static bool style_selection_literal_word(struct plan_value_option v, const char *word) {
    struct slice_option s = v.some ? plan_value_as_str(&v.value) : (struct slice_option){};
    return s.some && slice_is(s.value, word);
}

// style_selection.rs:545-549
bool style_selection_measures_typography(const struct plan *plan) {
    EACH (b, plan->bindings)
        if (style_selection_typography_style(*b))
            return true;
    return false;
}

// style_selection.rs:551-569
bool style_selection_typography_style(struct bindings_row b) {
    if (bindings_row_is_prop(b, GENERATED_PROP_ID_LANG))
        return true;
    struct generated_style_id_option id = bindings_row_style_id(b);
    if (!id.some)
        return false;
    switch (id.value) {
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_LINE_CLAMP:
    case GENERATED_STYLE_ID_WHITE_SPACE:
    case GENERATED_STYLE_ID_TEXT_OVERFLOW:
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
    case GENERATED_STYLE_ID_HYPHENS:
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE:
    case GENERATED_STYLE_ID_WRITING_MODE:
    case GENERATED_STYLE_ID_TEXT_BOX_TRIM:
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE:
        return true;
    default:
        return false;
    }
}

// style_selection.rs:571-579
bool style_selection_stacking_style(struct bindings_row b) {
    if (bindings_row_is_prop(b, GENERATED_PROP_ID_BACKGROUND_MATERIAL)
        || bindings_row_is_prop(b, GENERATED_PROP_ID_BUTTON_STYLE))
        return true;
    struct generated_style_id_option id = bindings_row_style_id(b);
    if (!id.some)
        return false;
    switch (id.value) {
    case GENERATED_STYLE_ID_Z_INDEX:
    case GENERATED_STYLE_ID_ORDER:
    case GENERATED_STYLE_ID_OPACITY:
    case GENERATED_STYLE_ID_TRANSLATE:
    case GENERATED_STYLE_ID_SCALE:
    case GENERATED_STYLE_ID_ROTATE:
        return true;
    default:
        return false;
    }
}

// style_selection.rs:581-599
struct style_selection_percent {
    const struct plan *p;
    struct bindings_row b;
    const struct style_unit *style;
    bool percent;
};

static bool style_selection_percent_add(void *context, struct plan_value v) {
    struct style_selection_percent *c = context;
    if (!c->style)
        return false;
    struct computed_declaration_option parsed = c->style->parse(c->p, c->b, &v);
    if (!parsed.some)
        return false;
    if (parsed.value.kind == COMPUTED_DECLARATION_SET) {
        const struct value_style_value *value = &parsed.value.set;
        c->percent |= value->kind == VALUE_STYLE_VALUE_PERCENT
                      || (value->kind == VALUE_STYLE_VALUE_CALC && value->calc.basis_points != 0);
    }
    return true;
}

bool style_selection_percent_block_offset(const struct plan *p, struct bindings_row b,
                                          const struct style_unit *style) {
    if (!(bindings_row_is_style(b, GENERATED_STYLE_ID_TOP)
          || bindings_row_is_style(b, GENERATED_STYLE_ID_BOTTOM)))
        return false;
    struct style_selection_percent c = {p, b, style, false};
    bool proven = code_guarded_values(UINT32_MAX, p, b, style_selection_percent_add, &c);
    return proven && c.percent;
}

// style_selection.rs:613-616
const struct offset_link OFFSET_BASES = {offset_bases_covers, offset_bases_record};

// style_selection.rs:618-634
struct style_selection_offset {
    const struct plan *p;
    struct bindings_row b;
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
    struct style_prop_id property;
};

static bool style_selection_offset_accept(void *context, const struct plan_value *v) {
    struct style_selection_offset *c = context;
    struct value_style_value_option exact = baked_scalar(c->property, v, nullptr);
    if (!exact.some)
        return false;
    // A design refresh reads the original scalar. The column parser can
    // accept other spellings or round a length through f32.
    if (style_prop_id_equal(c->property, STYLE_PROP_ID_HEIGHT)
        && exact.value.kind != VALUE_STYLE_VALUE_LENGTH)
        return false;
    struct computed_declaration_option parsed = c->parse(c->p, c->b, v);
    if (!parsed.some)
        return false;
    struct computed_declaration expected = {.kind = COMPUTED_DECLARATION_SET, .set = exact.value};
    return computed_declaration_equal(&parsed.value, &expected);
}

static bool style_selection_offset_input(
    const struct plan *p, struct bindings_row b,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    bool terminal) {
    struct generated_style_id_option id = generated_style_id_from_bit(b.id);
    if (!id.some)
        return false;
    struct style_selection_offset c = {p, b, parse, {}};
    switch (id.value) {
    case GENERATED_STYLE_ID_TOP:
        c.property = STYLE_PROP_ID_TOP;
        break;
    case GENERATED_STYLE_ID_BOTTOM:
        c.property = STYLE_PROP_ID_BOTTOM;
        break;
    case GENERATED_STYLE_ID_HEIGHT:
        c.property = STYLE_PROP_ID_HEIGHT;
        break;
    default:
        return false;
    }
    return code_offset_values(p, b, terminal, style_selection_offset_accept, &c);
}

// The host can trim a literal or expand a token inside a function.
static bool style_selection_stable_inset(
    const struct plan *p, struct bindings_row b,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    bool terminal) {
    struct plan_value_option v = style_selection_unthemed_literal(p, b);
    if (!v.some)
        return style_selection_offset_input(p, b, parse, terminal);
    struct slice_option s = plan_value_as_str(&v.value);
    return !s.some || (slice_equal(s.value, slice_trim(s.value)) && !slice_contains(s.value, TEXT("(")));
}

// style_selection.rs:641-681
bool offset_bases_covers(struct offset_bases *self, const struct plan *p, const struct nodes_row *node,
                         struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                                     const struct plan_value *),
                         bool terminal) {
    if (!node->parent.some || node->surface.some || node->arm.some)
        return false;
    uint32_t parent = node->parent.value;
    struct bindings_row_option position = {}, top = {}, bottom = {};
    struct bindings_row_list bindings = sites_node_bindings(p, node);
    EACH (b, bindings) {
        if (style_selection_changes_layout_kind(*b))
            return false;
        if (b->kind != BINDING_KIND_STYLE)
            continue;
        // Two subscriptions can publish in a different order after a state change.
        struct generated_style_id_option id = generated_style_id_from_bit(b->id);
        if (!id.some)
            continue;
        if (id.value == GENERATED_STYLE_ID_TOP && !top.some)
            top = (struct bindings_row_option){true, *b};
        else if (id.value == GENERATED_STYLE_ID_BOTTOM && !bottom.some)
            bottom = (struct bindings_row_option){true, *b};
        else if (id.value == GENERATED_STYLE_ID_POSITION_TYPE && !position.some && b->written)
            position = (struct bindings_row_option){true, *b};
        else if (id.value == GENERATED_STYLE_ID_TOP || id.value == GENERATED_STYLE_ID_BOTTOM
                 || id.value == GENERATED_STYLE_ID_POSITION_TYPE)
            return false;
    }
    // Refresh and reload publish both insets even when only one sets the position.
    if (!position.some
        || !style_selection_literal_word(style_selection_unthemed_literal(p, position.value), "relative"))
        return false;
    if (top.some && !style_selection_stable_inset(p, top.value, parse, terminal))
        return false;
    if (bottom.some && !style_selection_stable_inset(p, bottom.value, parse, terminal))
        return false;
    bool fresh = false;
    bool *fixed = u32_bool_map_entry(&self->value, parent, &fresh);
    if (fresh)
        *fixed = style_selection_definite_root_height(p, parent, parse, terminal);
    return *fixed;
}

// style_selection.rs:683-688
void offset_bases_record(struct offset_bases self, struct vm_admission *admission) {
    size_t roots = 0;
    EACH (e, self.value)
        if (e->value)
            roots++;
    if (roots != 0)
        vm_admission_count(admission, OFFSET_BASIS_KEY, roots, true);
}

// style_selection.rs:691-696
static bool style_selection_changes_layout_kind(struct bindings_row b) {
    if (b.kind == BINDING_KIND_STYLE)
        return b.id == GENERATED_STYLE_ID_SAFE_AREA;
    return style_selection_layout_prop(b.id);
}

// style_selection.rs:698-703
static bool style_selection_root_view(const struct nodes_row *root) {
    return !root->parent.some && !root->arm.some && !root->surface.some
           && root->node_type == GENERATED_NODE_TYPE_VIEW;
}

// style_selection.rs:746-765
// Only block flow is proven here. A grid item resolves against its grid area.
static bool style_selection_definite_root_height(
    const struct plan *p, uint32_t parent,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    bool terminal) {
    struct nodes_row root = plan_node(p, parent);
    if (!style_selection_root_view(&root))
        return false;
    struct bindings_row_option height = {};
    struct bindings_row_list bindings = sites_node_bindings(p, &root);
    EACH (b, bindings) {
        if (style_selection_changes_layout_kind(*b))
            return false;
        struct generated_style_id_option id = bindings_row_style_id(*b);
        if (!id.some)
            continue;
        if (id.value == GENERATED_STYLE_ID_DISPLAY) {
            if (style_selection_literal_word(style_selection_unthemed_literal(p, *b), "block"))
                continue;
            return false;
        }
        if (id.value == GENERATED_STYLE_ID_HEIGHT) {
            if (!b->written || height.some)
                return false;
            height = (struct bindings_row_option){true, *b};
            continue;
        }
        if (id.value == GENERATED_STYLE_ID_POSITION_TYPE)
            return false;
    }
    return height.some && style_selection_offset_input(p, height.value, parse, terminal);
}

// style_selection.rs:767-773
struct slice style_selection_paint_order_key(struct core_plan_links links) {
    if (links.property_mask & PAINT_ORDER)
        return TEXT("layout.positioned-paint-order");
    return TEXT("layout.positioned-paint-order-unlinked");
}

// style_selection.rs:775-791
bool style_selection_needs_paint_order(struct slice_size_map counts) {
    static const struct slice KEYS[] = {
        TEXT("layout.positioned-paint-order"),
        TEXT("layout.image-paint-order"),
        TEXT("node.Canvas"),
        TEXT("style.z_index"),
        TEXT("style.order"),
        TEXT("style.opacity"),
        TEXT("style.translate"),
        TEXT("style.scale"),
        TEXT("style.rotate"),
        TEXT("prop.backgroundMaterial"),
        TEXT("prop.buttonStyle"),
    };
    for (size_t i = 0; i < sizeof KEYS / sizeof KEYS[0]; i++)
        if (slice_size_map_has(counts, KEYS[i]))
            return true;
    return false;
}

// style_selection.rs:793-801
struct slice style_selection_binding_name(struct bindings_row b) {
    if (b.kind == BINDING_KIND_PROP)
        return style_selection_ordinal(TEXT("prop"), CATALOG_PROPS, b.id);
    struct slice_option name = support_style_name(b.id);
    if (name.some)
        return catalog_qualified(TEXT("style."), name.value);
    return format("style.unknown-{}", b.id);
}

// style_selection.rs:803-808
struct slice style_selection_ordinal(struct slice kind, struct u16_slice_pair_list rows, uint16_t id) {
    struct slice_option name = catalog_name(rows, id);
    if (name.some)
        return format("{}.{}", kind, name.value);
    return format("{}.unknown-{}", kind, id);
}

// style_selection.rs:810-819
static bool style_selection_is_terminal_dialog(const struct plan *p, struct core_plan_links links,
                                               uint32_t declaration) {
    if (!links.style_column.some || links.style_column.value != METRICS_COLUMN_TERMINAL)
        return false;
    struct nodes_row row = plan_node(p, declaration);
    struct bindings_row_list bindings = sites_node_bindings(p, &row);
    EACH (b, bindings) {
        if (!bindings_row_is_prop(*b, GENERATED_PROP_ID_SEMANTIC_TAG))
            continue;
        struct code_scan scan = {};
        struct code_value value = {};
        struct expression_error error = {};
        if (code_scan_literal(&scan, plan_code_at(p, b->expr), &value, &error) && value.kind == CODE_VALUE_STR
            && slice_equal(plan_str(p, value.str), TEXT("dialog")))
            return true;
    }
    return false;
}

// style_selection.rs:823-828
struct plan_value_option style_selection_unthemed_literal(const struct plan *p, struct bindings_row b) {
    struct plan_value_option v = computed_literal_value(p, b);
    if (v.some) {
        struct slice_option word = plan_value_as_str(&v.value);
        if (word.some && theme_any_token(p, word.value).some)
            return (struct plan_value_option){};
    }
    return v;
}

// The value of a root's edge that keeps the root a plain viewport.
static bool style_selection_plain_edge(struct style_prop_id prop, struct plan_value value) {
    struct slice_option word = plan_value_as_str(&value);
    if (style_prop_id_equal(prop, STYLE_PROP_ID_DISPLAY))
        return word.some && slice_is(word.value, "block");
    if (style_prop_id_equal(prop, STYLE_PROP_ID_POSITION))
        return word.some && slice_is(word.value, "static");
    if (style_prop_id_equal(prop, STYLE_PROP_ID_WIDTH) || style_prop_id_equal(prop, STYLE_PROP_ID_HEIGHT)) {
        struct slice percent = {};
        if (!word.some || !slice_strip_suffix(word.value, TEXT("%"), &percent))
            return false;
        struct i32_option basis = literal_basis_points(percent);
        return basis.some && basis.value == 10000;
    }
    if (style_prop_id_equal(prop, STYLE_PROP_ID_MAX_WIDTH)
        || style_prop_id_equal(prop, STYLE_PROP_ID_MAX_HEIGHT))
        return false;
    if (style_prop_id_border_style_side(prop).some) {
        struct literal_literal literal = {.kind = LITERAL_LITERAL_STR, .str = word.value};
        return word.some && literal_value_in(prop, literal, nullptr).some;
    }
    struct f64_option number = plan_value_as_number(&value);
    return (number.some && number.value == 0.) || (word.some && slice_is(word.value, "0px"));
}

// style_selection.rs:830-872
static bool style_selection_plain_viewport_root(const struct plan *p, uint32_t id) {
    struct nodes_row root = plan_node(p, id);
    if (!style_selection_root_view(&root))
        return false;
    struct bindings_row_list bindings = sites_node_bindings(p, &root);
    EACH (b, bindings) {
        // Tags can add margins or cell padding. A popover enters the top layer.
        if (b->kind == BINDING_KIND_PROP) {
            struct generated_prop_id_option prop = generated_prop_id_from_wire(b->id);
            if (prop.some
                && (prop.value == GENERATED_PROP_ID_SEMANTIC_TAG || prop.value == GENERATED_PROP_ID_POPOVER))
                return false;
            continue;
        }
        struct generated_style_id_option id = generated_style_id_from_bit(b->id);
        if (!id.some)
            continue;
        struct style_prop_id_option operand = style_selection_style_operand(id.value);
        if (!operand.some)
            continue;
        struct style_prop_id prop_id = operand.value;
        if (!eligibility_viewport_edge(prop_id) && !style_prop_id_limit(prop_id).some
            && !style_prop_id_equal(prop_id, STYLE_PROP_ID_DISPLAY)
            && !style_prop_id_equal(prop_id, STYLE_PROP_ID_POSITION))
            continue;
        // The resolved box loses theme names and skips clears that remove earlier rules at mount.
        struct plan_value_option value = style_selection_unthemed_literal(p, *b);
        if (!value.some || !style_selection_plain_edge(prop_id, value.value))
            return false;
    }
    return true;
}

// True when a node has a binding that can move its box out of the root's flow.
static bool style_selection_unproved_node(const struct plan *p, const struct nodes_row *n) {
    struct bindings_row_list bindings = sites_node_bindings(p, n);
    EACH (b, bindings) {
        if (b->kind == BINDING_KIND_PROP) {
            if (b->id == GENERATED_PROP_ID_SEMANTIC_TAG)
                return true;
            continue;
        }
        struct generated_style_id_option id = generated_style_id_from_bit(b->id);
        if (!id.some)
            continue;
        if (id.value == GENERATED_STYLE_ID_MARGIN_TOP || id.value == GENERATED_STYLE_ID_MARGIN_BOTTOM)
            return true;
        // A clear can remove a positioned ancestor that paint_gaps still sees.
        if (id.value == GENERATED_STYLE_ID_POSITION_TYPE) {
            struct plan_value_option v = style_selection_unthemed_literal(p, *b);
            struct slice_option s = v.some ? plan_value_as_str(&v.value) : (struct slice_option){};
            if (!s.some
                || !literal_value_in(STYLE_PROP_ID_POSITION,
                                     (struct literal_literal){.kind = LITERAL_LITERAL_STR, .str = s.value},
                                     nullptr)
                        .some)
                return true;
        }
    }
    return false;
}

// Clears the fixed flag of `at` and of its ancestors, up to the first one already clear.
static void style_selection_clear_fixed(const struct plan *p, struct bool_list *fixed, struct u32_option at) {
    while (at.some) {
        bool was_fixed = fixed->at[at.value];
        fixed->at[at.value] = false;
        if (!was_fixed)
            return;
        at = plan_node(p, at.value).parent;
    }
}

// style_selection.rs:874-911
static struct bool_list style_selection_viewport_roots(const struct plan *p, struct box_summary_list boxes) {
    // A descendant's block margin can collapse through its ancestors and move the
    // root. A region or component can supply different descendants on each mount.
    struct bool_list fixed = {};
    for (uint32_t i = 0; i < boxes.count; i++)
        PUSH(&fixed, true);
    EACH (n, p->nodes)
        if (n->parent.some && style_selection_unproved_node(p, n))
            style_selection_clear_fixed(p, &fixed, n->parent);
    EACH (r, p->regions)
        if (r->parent.some)
            style_selection_clear_fixed(p, &fixed, r->parent);
    EACH (u, p->component_uses)
        if (u->parent.some)
            style_selection_clear_fixed(p, &fixed, u->parent);
    for (uint32_t i = 0; i < fixed.count; i++)
        fixed.at[i] = fixed.at[i] && box_summary_viewport_with_zero_minima(boxes.at[i])
                      && style_selection_plain_viewport_root(p, i);
    return fixed;
}

// The state of one positioned_gaps call, which the report callbacks change.
struct style_selection_gaps {
    const struct plan *p;
    struct core_plan_links links;
    struct box_summary_list boxes;
    struct size_list children;
    void (*gap)(void *context, struct slice);
    void *gap_context;
    size_t zero_minima;
    bool roots_known;
    struct bool_list roots;
};

// Reports one kind of gap of a node once across the arms of its guard.
struct style_selection_once {
    struct style_selection_gaps *gaps;
    bool seen;
    enum positioned_gap_kind previous;
};

static bool style_selection_viewport_root_flag(struct style_selection_gaps *g, uint32_t id) {
    if (!g->roots_known) {
        g->roots = style_selection_viewport_roots(g->p, g->boxes);
        g->roots_known = true;
    }
    return g->roots.at[id];
}

static void style_selection_report(void *context, size_t node, struct positioned_gap reason) {
    struct style_selection_gaps *g = context;
    const struct plan *p = g->p;
    uint32_t declaration = node;
    struct nodes_row row = plan_node(p, declaration);
    bool viewport = reason.kind == POSITIONED_GAP_VIEWPORT_GEOMETRY;
    // Terminal and native modal dialogs are anchored against the viewport
    // out of flow, independent of the document root's containing block.
    if (viewport
        && (style_selection_is_terminal_dialog(p, g->links, declaration) || sites_dialog_block(p, &row)))
        return;
    if (viewport && reason.viewport_geometry.constrained) {
        if ((g->links.property_mask & VIEWPORT_MINIMA) && row.parent.some
            && style_selection_viewport_root_flag(g, row.parent.value))
            g->zero_minima++;
        else
            g->gap(g->gap_context, POSITIONED_VIEWPORT_GEOMETRY);
        return;
    }
    // Along a chain of only children a positioned box has no box outside its
    // parent to lie under.
    bool window_children = false;
    if ((g->links.property_mask & LISTS) && lists_enabled(p, declaration)) {
        window_children = true;
        EACH (r, p->regions)
            if (!r->parent.some || r->parent.value != declaration) {
                window_children = false;
                break;
            }
    }
    // A region inside the window cannot create a sibling of its ancestors.
    if (p->regions.count == 0 || window_children) {
        struct u32_option at = row.parent;
        for (uint32_t depth = 0; depth < MAX_LAYOUT_DEPTH; depth++) {
            if (!at.some)
                break;
            at = plan_node(p, at.value).parent;
            if (!at.some)
                return;
            if (g->children.at[at.value] != 1)
                break;
        }
    }
    if (viewport)
        g->gap(g->gap_context, POSITIONED_VIEWPORT_GEOMETRY);
    else
        g->gap(g->gap_context, style_selection_paint_order_key(g->links));
}

static void style_selection_report_once(void *context, size_t node, struct positioned_gap reason) {
    struct style_selection_once *once = context;
    bool repeat = once->seen && once->previous == reason.kind;
    once->seen = true;
    once->previous = reason.kind;
    if (!repeat)
        style_selection_report(once->gaps, node, reason);
}

static struct style_selection_positions_option style_selection_choice(
    struct style_selection_positions_option_list choices, size_t i) {
    if (i < choices.count)
        return choices.at[i];
    return (struct style_selection_positions_option){};
}

// style_selection.rs:913-1020
size_t style_selection_positioned_gaps(struct style_selection_positions_option_list choices,
                                       const struct plan *p, struct core_plan_links links,
                                       struct box_summary_list boxes, struct size_list children,
                                       struct size_option (*layout_parent)(void *context, size_t),
                                       void *layout_parent_context, void (*gap)(void *context, struct slice),
                                       void *gap_context) {
    struct style_selection_gaps gaps = {p, links, boxes, children, gap, gap_context};
    if (choices.count == 0) {
        struct size_box_summary_pair_list nodes = {};
        for (uint32_t i = 0; i < boxes.count; i++)
            PUSH(&nodes, {i, boxes.at[i]});
        eligibility_paint_gaps(nodes, boxes, layout_parent, layout_parent_context, style_selection_report,
                               &gaps);
        return gaps.zero_minima;
    }
    // Inspect the child once per guard value. On its ancestor path a
    // different guard may be static, but the same slot has the same value.
    struct box_summary_list projected = box_summary_list_clone(boxes);
    for (uint32_t node = 0; node < boxes.count; node++) {
        struct style_selection_positions_option child = style_selection_choice(choices, node);
        struct u32_u8_x2_pair_option guard = {};
        if (child.some)
            guard = child.value.guard;
        // A finding counts a box once, even when both arms expose it.
        struct style_selection_once once = {&gaps, false, POSITIONED_GAP_PAINT_ORDER};
        for (uint32_t arm = 0; arm < (guard.some ? 2u : 1u); arm++) {
            struct u32_size_pair_option key = {};
            if (guard.some)
                key = (struct u32_size_pair_option){true, {guard.value.first, arm}};
            if (child.some) {
                uint8_t mask = style_selection_positions_possible(child.value, key);
                if (mask == 1)
                    continue;
                box_summary_set_position(&projected.at[node], (mask & 4) != 0 ? 2 : 1);
            }
            struct size_option at = layout_parent(layout_parent_context, node);
            for (uint32_t step = 0; step < boxes.count; step++) {
                if (!at.some)
                    break;
                size_t id = at.value;
                struct style_selection_positions_option c = style_selection_choice(choices, id);
                if (c.some)
                    box_summary_set_position(&projected.at[id],
                                             (style_selection_positions_possible(c.value, key) & 1) == 0 ? 1
                                                                                                         : 0);
                at = layout_parent(layout_parent_context, id);
            }
            struct size_box_summary_pair one = {node, projected.at[node]};
            struct size_box_summary_pair_list nodes = {&one, 1, 1};
            eligibility_paint_gaps(nodes, projected, layout_parent, layout_parent_context,
                                   style_selection_report_once, &once);
        }
    }
    return gaps.zero_minima;
}
