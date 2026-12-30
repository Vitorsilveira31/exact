// engine/core-plan/src/lists/cells.rs
#include "../core-plan.h"

enum : uint8_t { PHYSICAL = 6 };
enum : uint8_t { MASK_PAD_ALL = 14 };

static uint8_t cells_parent_flags(const struct plan *p, uint32_t parent, const struct core_plan_links *host,
                                  bool has_inset);
static uint8_t cells_node_mask(const struct plan *p, uint32_t id, uint8_t mask);
static struct f64_option cells_host_inset(const struct core_plan_links *host);
static struct u8_option cells_mask_for(struct u32_u8_pair_list fields, uint32_t id);
struct f64_option cells_points(struct value_style_value length);

// The same bits select the static rules and the fields of each rendered occurrence. The property
// values are those of the `STYLE_PROP_ID_…` constants of `style-ir.c`, written out because a static
// table needs constant initializers.
// cells.rs:13-22
static const struct u8_generated_style_id_style_prop_id_triple DEFAULTS_1[] = {
    {1, GENERATED_STYLE_ID_FLEX_SHRINK, {13}},           {2, GENERATED_STYLE_ID_PADDING_LEFT, {31}},
    {4, GENERATED_STYLE_ID_PADDING_RIGHT, {29}},         {8, GENERATED_STYLE_ID_BOX_SIZING, {12}},
#if EXACT_INLINE_SIDES
    {16, GENERATED_STYLE_ID_PADDING_INLINE_START, {94}}, {32, GENERATED_STYLE_ID_PADDING_INLINE_END, {95}},
#endif
};
#if EXACT_INLINE_SIDES
static const struct u8_generated_style_id_style_prop_id_triple_list DEFAULTS = {(void *)DEFAULTS_1, 6, 0};
#else
static const struct u8_generated_style_id_style_prop_id_triple_list DEFAULTS = {(void *)DEFAULTS_1, 4, 0};
#endif

// `sites::button`: a control whose type is "button".
static bool cells_is_button(const struct plan *p, const struct nodes_row *n) {
    if (n->node_type != GENERATED_NODE_TYPE_CONTROL)
        return false;
    struct slice_option type = sites_literal_text(p, n, GENERATED_PROP_ID_TYPE);
    return type.some && slice_is(type.value, "button");
}

// `style(p, id, key)` of the lists: the first binding of the node that sets that style.
static struct bindings_row_option cells_style(const struct plan *p, uint32_t id,
                                              enum generated_style_id key) {
    struct bindings_row_list bindings = lists_bindings(p, id);
    EACH (b, bindings) {
        if (bindings_row_is_style(*b, key))
            return (struct bindings_row_option){true, *b};
    }
    return (struct bindings_row_option){};
}

static bool cells_is_style(const struct properties_field *field, struct style_prop_id id) {
    return field->kind == PROPERTIES_FIELD_STYLE && field->style.id.value == id.value;
}

static struct plan_value_option cells_number(double n) {
    return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = n}};
}

// `x as i32` of a float: truncated toward zero, saturated at both ends, NaN as zero.
static int32_t cells_to_i32(double x) {
    if (isnan(x))
        return 0;
    if (x >= 2147483647.0)
        return INT32_MAX;
    if (x <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)x;
}

// The margin of a section side: a fixed literal, else a linked literal in points.
static struct f64_option cells_margin(const struct plan *p, const struct bindings_row *b,
                                      const struct core_plan_links *host) {
    struct plan_value_option literal = computed_literal_value(p, *b);
    if (!literal.some)
        return (struct f64_option){};
    struct f64_option number = lists_fixed(&literal.value);
    if (number.some)
        return number;
    struct value_style_value_option linked = translate_linked_literal(p, *b, *host);
    if (!linked.some)
        return (struct f64_option){};
    return cells_points(linked.value);
}

// cells.rs:28-32
struct style_prop_id_list cells_properties(uint8_t mask) {
    struct style_prop_id_list out = {};
    for (uint32_t i = 0; i < DEFAULTS.count; i++) {
        if (mask & DEFAULTS.at[i].first)
            PUSH(&out, DEFAULTS.at[i].third);
    }
    return out;
}

// cells.rs:34-38
bool cells_pads_rows(const struct plan *p, uint32_t parent) {
    struct bindings_row_list bindings = lists_bindings(p, parent);
    EACH (b, bindings) {
        if (!lists_option(*b, GENERATED_PROP_ID_LIST_ROWS))
            continue;
        struct plan_value_option value = computed_literal_value(p, *b);
        if (value.some && value.value.kind == PLAN_VALUE_BOOL && value.value.bool_)
            return true;
    }
    return false;
}

// cells.rs:40-43
static uint8_t cells_parent_flags(const struct plan *p, uint32_t parent, const struct core_plan_links *host,
                                  bool has_inset) {
    return (uint8_t)(lists_enabled(p, parent) && lists_fallback_eager(p, parent, host))
           | (uint8_t)((has_inset && cells_pads_rows(p, parent)) * MASK_PAD_ALL);
}

// cells.rs:45-62
static uint8_t cells_node_mask(const struct plan *p, uint32_t id, uint8_t mask) {
    struct nodes_row n = plan_node(p, id);
    if (n.node_type == GENERATED_NODE_TYPE_TEXT_INPUT
        || (n.node_type == GENERATED_NODE_TYPE_CONTROL && !cells_is_button(p, &n)))
        mask &= (uint8_t)~MASK_PAD_ALL;
    struct bindings_row_list bindings = lists_bindings(p, id);
    EACH (b, bindings) {
        if (!b->written || b->kind != BINDING_KIND_STYLE)
            continue;
        for (uint32_t d = 0; d < DEFAULTS.count; d++) {
            const struct u8_generated_style_id_style_prop_id_triple *entry = &DEFAULTS.at[d];
            if (entry->second != b->id)
                continue;
            // A conditional side still reserves its edge when it evaluates to none.
#if EXACT_INLINE_SIDES
            if ((entry->first & INLINE) && (mask & PHYSICAL))
                mask = (uint8_t)((mask & ~PHYSICAL) | INLINE);
#endif
            mask &= (uint8_t)~entry->first;
            break;
        }
    }
    return mask;
}

// cells.rs:64-70
static struct f64_option cells_host_inset(const struct core_plan_links *host) {
    enum metrics_column col = host->style_column.some ? host->style_column.value : METRICS_COLUMN_WEB;
    if (col == METRICS_COLUMN_TERMINAL)
        return (struct f64_option){};
    struct f32_option row = vocab_list_row_inset(col);
    if (!row.some)
        return (struct f64_option){};
    return (struct f64_option){true, row.value};
}

// cells.rs:72-89
void cells_rules(const struct plan *p, uint32_t id, const struct core_plan_links *host,
                 struct style_rule_list *out) {
    struct nodes_row node = plan_node(p, id);
    struct u32_option parent = plan_layout_parent(p, &node);
    if (!parent.some || plan_node(p, parent.value).node_type != GENERATED_NODE_TYPE_LIST)
        return;
    struct f64_option inset = cells_host_inset(host);
    uint8_t mask = cells_node_mask(p, id, cells_parent_flags(p, parent.value, host, inset.some));
    struct style_prop_id_list props = cells_properties(mask);
    EACH (property, props) {
        struct value_style_value value;
        if (property->value == STYLE_PROP_ID_SHRINK.value)
            value = (struct value_style_value){.kind = VALUE_STYLE_VALUE_FACTOR, .factor = float_bits(0.0f)};
        else if (property->value == STYLE_PROP_ID_BOX_SIZING.value)
            value = (struct value_style_value){.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = 1};
        else
            value = (struct value_style_value){
                .kind = VALUE_STYLE_VALUE_LENGTH,
                .length = cells_to_i32((inset.some ? inset.value : 0.0) * 64.),
            };
        tags_implied(out, *property, value);
    }
}

// cells.rs:91-94
static struct u8_option cells_mask_for(struct u32_u8_pair_list fields, uint32_t id) {
    size_t lo = 0, hi = fields.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (fields.at[mid].first == id)
            return (struct u8_option){true, fields.at[mid].second};
        if (fields.at[mid].first < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return (struct u8_option){};
}

// The Cells behind a program, or null when the program is another kind (`downcast_ref`).
static const struct cells *cells_downcast(struct any program) {
    return program.kind == ANY_CELLS ? program.at : nullptr;
}

// cells.rs:105-107
bool cells_get(struct any program, const struct cells **out, struct trap *error) {
    const struct cells *cells = cells_downcast(program);
    if (!cells) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    *out = cells;
    return true;
}

// cells.rs:108-125
void cells_apply(const struct cells *self, struct core_tree_node_plan_value_list *nodes) {
    if (!self->fields.count)
        return;
    for (uint32_t i = 0; i < nodes->count; i++) {
        struct core_tree_node_plan_value *node = &nodes->at[i];
        struct u8_option mask = cells_mask_for(self->fields, node->declaration);
        if (mask.some) {
            struct style_prop_id_list props = cells_properties(mask.value);
            EACH (prop, props) {
                struct plan_value value;
                if (prop->value == STYLE_PROP_ID_SHRINK.value)
                    value = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = 0.0};
                else if (prop->value == STYLE_PROP_ID_BOX_SIZING.value)
                    value = plan_value_str(TEXT("border-box"));
                else
                    value = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = self->inset};
                struct properties_field field = {.kind = PROPERTIES_FIELD_STYLE, .style = {*prop, false}};
                struct properties_field_plan_value_option_pair pair = {field, {true, value}};
                PUSH(&node->fields, pair);
            }
        }
        cells_apply(self, &node->children);
    }
}

// cells.rs:128-132
struct any cells_authored(struct any program) {
    const struct cells *cells = cells_downcast(program);
    return cells ? cells->program : program;
}

// cells.rs:149-151
bool section_space_follows_end(struct section_space self) {
    return self.kind == SECTION_SPACE_CHOSEN;
}

// cells.rs:154-156
bool section_space_places(struct section_space self, size_t index) {
    return index != 0 || section_space_follows_end(self);
}

// cells.rs:158-196
void section_space_place(struct section_space self, const struct plan *p, uint32_t section,
                         struct bool_bool_pair arg3,
                         struct properties_field_plan_value_option_pair_mut_list fields) {
    if (self.kind == SECTION_SPACE_FOLLOWING) {
        EACH (field, fields) {
            struct properties_field_plan_value_option_pair *pair = *field;
            if (cells_is_style(&pair->first, STYLE_PROP_ID_MARGIN_TOP))
                pair->second = cells_number(self.following);
        }
        return;
    }
    EACH (field, fields) {
        struct properties_field_plan_value_option_pair *pair = *field;
        if (cells_is_style(&pair->first, STYLE_PROP_ID_MARGIN_TOP)) {
            if (!arg3.first)
                pair->second = cells_number(0.);
        } else if (cells_is_style(&pair->first, STYLE_PROP_ID_MARGIN_BOTTOM) && !arg3.second) {
            struct f64_option bottom = {};
            if (pair->second.some) {
                struct bindings_row_option b = cells_style(p, section, GENERATED_STYLE_ID_MARGIN_BOTTOM);
                if (b.some) {
                    struct computed_declaration_option d = self.chosen.parse(p, b.value, &pair->second.value);
                    if (d.some && d.value.kind == COMPUTED_DECLARATION_SET)
                        bottom = cells_points(d.value.set);
                }
            }
            if (bottom.some)
                pair->second = cells_number(fmax(bottom.value, self.chosen.top));
        }
    }
}

// cells.rs:199-205
struct f64_option cells_points(struct value_style_value length) {
    int32_t units;
    if (length.kind == VALUE_STYLE_VALUE_CONTROLLER_MARGIN) {
        units = length.controller_margin;
    } else {
        struct i32_option resolved = {};
        struct core_fault fault = {};
        if (!value_style_value_length(length, 0, &resolved, &fault) || !resolved.some)
            return (struct f64_option){};
        units = resolved.value;
    }
    return (struct f64_option){true, (double)units / 64.};
}

// cells.rs:207-221
struct section_space_option cells_section_space(const struct plan *p, uint32_t id,
                                                const struct core_plan_links *host) {
    struct bindings_row_option top_row = cells_style(p, id, GENERATED_STYLE_ID_MARGIN_TOP);
    if (!top_row.some)
        return (struct section_space_option){};
    struct f64_option top = cells_margin(p, &top_row.value, host);
    if (!top.some)
        return (struct section_space_option){};
    struct bindings_row_option bottom_row = cells_style(p, id, GENERATED_STYLE_ID_MARGIN_BOTTOM);
    if (!bottom_row.some)
        return (struct section_space_option){};
    if (!computed_literal_value(p, bottom_row.value).some) {
        if (!host->styles)
            return (struct section_space_option){};
        struct section_space space = {.kind = SECTION_SPACE_CHOSEN,
                                      .chosen = {top.value, host->styles->parse}};
        return (struct section_space_option){true, space};
    }
    // The preceding section already paid its full bottom margin inside its own flex wrapper.
    struct f64_option bottom = cells_margin(p, &bottom_row.value, host);
    if (!bottom.some)
        return (struct section_space_option){};
    if (top.value > 0. && bottom.value > 0.) {
        struct section_space space = {.kind = SECTION_SPACE_FOLLOWING,
                                      .following = fmax(top.value - bottom.value, 0.)};
        return (struct section_space_option){true, space};
    }
    return (struct section_space_option){};
}

// cells.rs:223-230
struct section_space_option cells_section_spacing(struct any program, uint32_t list) {
    const struct cells *cells = cells_downcast(program);
    if (!cells)
        return (struct section_space_option){};
    EACH (section, cells->sections) {
        if (section->first == list)
            return (struct section_space_option){true, section->second};
    }
    return (struct section_space_option){};
}

// The render of a cell list: the rows of the program, with the fields that the cells imply.
static bool cells_render(struct any erased, const struct plan *p, struct core_eval_scope *scope,
                         const struct instances_instances_plan_value *previous,
                         struct slice_u32_plan_value_map_map writes, struct sole *hook,
                         struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                         struct trap *error) {
    const struct cells *cells;
    if (!cells_get(erased, &cells, error))
        return false;
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair rendered = {};
    if (!cells->links.render(cells->program, p, scope, previous, writes, hook, &rendered, error))
        return false;
    cells_apply(cells, &rendered.first);
    *out = rendered;
    return true;
}

static struct u32_option cells_kept_rows(struct any erased) {
    const struct cells *c = cells_downcast(erased);
    if (!c || !c->links.kept.some)
        return (struct u32_option){};
    return c->links.kept.value.rows(c->program);
}

static bool cells_kept_occurrences(struct any erased, const struct plan *p, uint32_t region,
                                   struct core_eval_scope *scope, struct template_kept *kept,
                                   struct occurrences *out, struct trap *error) {
    const struct cells *c;
    if (!cells_get(erased, &c, error))
        return false;
    return c->links.kept.value.occurrences(c->program, p, region, scope, kept, out, error);
}

static bool cells_kept_occurrence(struct any erased, const struct template_occurrence *input,
                                  struct core_eval_scope *scope, struct instances_instances_plan_value *live,
                                  struct sole *hook, struct rendered *out, struct trap *error) {
    const struct cells *c;
    if (!cells_get(erased, &c, error))
        return false;
    struct rendered row = {};
    if (!c->links.kept.value.occurrence(c->program, input, scope, live, hook, &row, error))
        return false;
    cells_apply(c, &row.nodes);
    *out = row;
    return true;
}

// cells.rs:234-314
struct region_links_any_pair cells_select(const struct plan *p, const struct core_plan_links *host,
                                          struct region_links links, struct any program) {
    struct f64_option inset = cells_host_inset(host);
    struct u32_u8_pair_list lists = {};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *node = &p->nodes.at[i];
        if (node->node_type != GENERATED_NODE_TYPE_LIST)
            continue;
        uint8_t mask = cells_parent_flags(p, i, host, inset.some);
        if (lists_enabled(p, i)) {
            struct slice_option style = sites_literal_text(p, node, GENERATED_PROP_ID_LIST_STYLE);
            if (style.some && slice_in(style.value, "plain", "grouped", "inset-grouped"))
                mask |= SECTION;
        }
        if (mask) {
            struct u32_u8_pair pair = {i, mask};
            PUSH(&lists, pair);
        }
    }
    if (!lists.count)
        return (struct region_links_any_pair){links, program};
    struct u32_section_space_pair_list sections = {};
    struct u32_u8_pair_list fields = {};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *node = &p->nodes.at[i];
        if (!node->arm.some)
            continue;
        struct u32_option list = plan_layout_parents(p, node);
        if (!list.some)
            continue;
        struct u8_option mask = cells_mask_for(lists, list.value);
        if (!mask.some)
            continue;
        if (mask.value & SECTION) {
            struct section_space_option space = cells_section_space(p, i, host);
            if (space.some) {
                struct u32_section_space_pair pair = {list.value, space.value};
                PUSH(&sections, pair);
            }
        }
        uint8_t node_mask = cells_node_mask(p, i, (uint8_t)(mask.value & ~SECTION));
        if (node_mask) {
            struct u32_u8_pair pair = {i, node_mask};
            PUSH(&fields, pair);
        }
    }
    if (!fields.count && !sections.count)
        return (struct region_links_any_pair){links, program};
    // The Cells keep the links as they were before the renderer below is set on `links`.
    struct cells value = {
        .program = program,
        .links = links,
        .inset = inset.some ? inset.value : 0.0,
        .fields = fields,
        .sections = sections,
    };
    struct cells *cells = BOX(value);
    links.render = cells_render;
    if (links.kept.some) {
        links.kept.value.rows = cells_kept_rows;
        links.kept.value.occurrences = cells_kept_occurrences;
        links.kept.value.occurrence = cells_kept_occurrence;
    }
    return (struct region_links_any_pair){links, (struct any){cells, ANY_CELLS}};
}
