// engine/core-plan/src/lists.rs
#include "core-plan.h"

static const double RAMP_LIMIT = 1.5;
static const double FAST_LEAD = 1.35;

// The text of a binding's literal, when the binding holds one.
static struct slice_option lists_word_literal(const struct plan *p, struct bindings_row b) {
    struct code_scan scan = {};
    struct code_value value = {};
    struct expression_error error = {};
    if (code_scan_literal(&scan, plan_code_at(p, b.expr), &value, &error) && value.kind == CODE_VALUE_STR)
        return (struct slice_option){true, plan_str(p, value.str)};
    return (struct slice_option){};
}

// The kind of the parameter `i` of a range, or none past its end.
static struct type_kind_option lists_param_kind(const struct plan *p, struct params_range params, size_t i) {
    if (i >= params.len)
        return (struct type_kind_option){};
    return (struct type_kind_option){true,
                                     plan_type(p, plan_param(p, (uint32_t)(params.start + i))->ty)->kind};
}

// The `keys` closure of `drops_several`: an action takes a list of keys, and not the key of one row.
static bool lists_takes_keys(void *context, uint32_t action) {
    const struct plan *p = context;
    struct params_range params = plan_action(p, action)->params;
    size_t len = params.len;
    struct type_kind_option last = len ? lists_param_kind(p, params, len - 1) : (struct type_kind_option){};
    size_t after = 2 + (last.some && last.value == TYPE_KIND_RECORD);
    struct type_kind_option key =
        len >= after ? lists_param_kind(p, params, len - after) : (struct type_kind_option){};
    return key.some && key.value == TYPE_KIND_LIST;
}

// lists.rs:11-16
struct support_lower_option lists_lookup(struct slice key) {
    EACH (row, LIST_SUPPORT)
        if (slice_equal(row->first, key))
            return (struct support_lower_option){true, row->second};
    return (struct support_lower_option){};
}

// lists.rs:61-63
bool lists_jumps_window(double step, double height) {
    return fabs(step) > height * 3.;
}

// A coalesced report just over the threshold grows the forward buffer
// continuously from one viewport before switching to the fling lead.
// lists.rs:67-75
struct f64_x2_option lists_directional_lead(double step, double height) {
    double threshold = height * JUMP_THRESHOLD;
    if (fabs(step) < threshold)
        return (struct f64_x2_option){};
    double ramp = fmin(fabs(step) / threshold, RAMP_LIMIT);
    double lead = fabs(step) / height * FAST_LEAD;
    if (lead < ramp)
        lead = ramp;
    if (lead > 3.2)
        lead = 3.2;
    struct f64_x2 out = step > 0. ? (struct f64_x2){{1., lead}} : (struct f64_x2){{lead, 1.}};
    return (struct f64_x2_option){true, out};
}

// lists.rs:142-147
struct f32_option lists_scroll_offset(const struct properties_properties *props,
                                      enum generated_prop_id prop) {
    const struct set *carried = properties_properties_carried(props);
    if (!carried)
        return (struct f32_option){};
    const struct columns_value *value = carried->get(carried->self, (uint16_t)prop);
    if (!value || value->kind != COLUMNS_VALUE_FLOAT)
        return (struct f32_option){};
    return (struct f32_option){true, (float)bits_double(value->float_)};
}

// Whether an ordinary horizontal scroll opens at its trailing edge.
// lists.rs:172-177
bool lists_scroll_opens_at_end(const struct properties_properties *props) {
    const struct set *carried = properties_properties_carried(props);
    if (!carried)
        return false;
    const struct columns_value *word = carried->get(carried->self, GENERATED_PROP_ID_SCROLL_START);
    return word && word->kind == COLUMNS_VALUE_STR && slice_is(word->str.value, "end");
}

// lists.rs:183-194
struct u32_option lists_selection(const struct plan *p, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_LIST)
        return (struct u32_option){};
    EACH (id, handlers_range_iter(node->handlers)) {
        const struct handlers_row *h = plan_handler(p, *id);
        if (h->event != EVENT_KIND_CHANGE)
            continue;
        const struct actions_row *action = plan_action(p, h->action);
        bool binds =
            slice_starts(plan_str(p, action->name), TEXT("@__bind_list_")) && action->writes.len == 2;
        return binds ? (struct u32_option){true, h->action} : (struct u32_option){};
    }
    return (struct u32_option){};
}

// Whether the state of this list's `selection` holds one optional key and not a list of keys.
// lists.rs:197-204
bool lists_selects_one(const struct plan *p, uint32_t selection) {
    struct u32_list writes = writes_range_iter(plan_action(p, selection)->writes);
    if (!writes.count)
        return false;
    uint32_t ty = plan_slot(p, plan_write(p, writes.at[0])->slot)->ty;
    const struct types_row *row = plan_type(p, ty);
    if (row->kind != TYPE_KIND_OPTION || !row->elem.some)
        return false;
    return plan_type(p, row->elem.value)->kind != TYPE_KIND_LIST;
}

// Whether the action of this list's `reorderdrop` takes `string[]`, and not the key of one row.
// The place and perhaps a `ReorderEvent` follow the keys.
// lists.rs:218-234
bool lists_drops_several(const struct plan *p, const struct nodes_row *node) {
    EACH (id, handlers_range_iter(node->handlers)) {
        const struct handlers_row *drop = plan_handler(p, *id);
        if (drop->event != EVENT_KIND_REORDERDROP)
            continue;
        struct handlers_row_ref_list once = {&drop, 1, 1};
        if (plan_takes_record(p, once, 0, lists_takes_keys, (void *)p))
            return true;
    }
    return false;
}

#if CORE_PLAN_LIST_SELECTION
// Whether the row element of this loop can be disabled.
// lists.rs:238-245
bool lists_refuses_rows(const struct plan *p, uint32_t region) {
    struct u32_option list = p->regions.at[region].parent;
    for (uint32_t id = 0; id < p->nodes.count; id++) {
        if (!u32_option_equal(sites_enclosing(p, id), list))
            continue;
        EACH (site, lists_binding_sites(p, id))
            if (lists_option(site->second, GENERATED_PROP_ID_DISABLED)
                || lists_option(site->second, GENERATED_PROP_ID_INERT))
                return true;
    }
    return false;
}
#endif

// lists.rs:247-249
bool lists_uses_window(const struct plan *p) {
    EACH (b, p->bindings)
        if (lists_sets_virtualized(p, *b, true))
            return true;
    return false;
}

// lists.rs:251-253
bool lists_sets_virtualized(const struct plan *p, struct bindings_row b, bool value) {
    if (!lists_option(b, GENERATED_PROP_ID_VIRTUALIZED))
        return false;
    struct plan_value_option literal = computed_literal_value(p, b);
    return literal.some && literal.value.kind == PLAN_VALUE_BOOL && literal.value.bool_ == value;
}

// lists.rs:268-270
bool lists_option(struct bindings_row b, enum generated_prop_id id) {
    return bindings_row_is_prop(b, id);
}

// Only a host with a placement consumer can open a list at its end (LLP 1172.002.001).
// UIKit and AppKit also check that the selected product links the consumer.
// lists.rs:290-297
bool lists_places_end(enum admission_host host) {
    if (host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_APP_KIT)
        return true;
#if !EXACT_CORE_PRODUCT || EXACT_ANDROID_PLACEMENT
    if (host == ADMISSION_HOST_ANDROID_HYBRID)
        return true;
#endif
    return false;
}

// lists.rs:300-316
struct slice_option lists_window_policy_gap(const struct plan *p, struct bindings_row b, bool end) {
    if (bindings_row_is_style(b, GENERATED_STYLE_ID_DISPLAY)) {
        struct slice_option word = lists_word_literal(p, b);
        bool block = word.some && slice_is(word.value, "block");
        return block ? (struct slice_option){} : (struct slice_option){true, TEXT("list.window-axis")};
    }
    if (lists_option(b, GENERATED_PROP_ID_SCROLL_START)) {
        struct slice_option word = lists_word_literal(p, b);
        bool allowed = word.some && (slice_is(word.value, "start") || (end && slice_is(word.value, "end")));
        return allowed ? (struct slice_option){} : (struct slice_option){true, TEXT("list.window-policy")};
    }
    bool gap = lists_option(b, GENERATED_PROP_ID_SCROLL_RESTORATION)
               || lists_option(b, GENERATED_PROP_ID_KEEP_MOUNTED)
               || lists_option(b, GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH);
    return gap ? (struct slice_option){true, TEXT("list.window-policy")} : (struct slice_option){};
}

// lists.rs:318-327
struct slice_option lists_window_option(struct bindings_row b) {
    if (b.kind != BINDING_KIND_PROP)
        return (struct slice_option){};
    struct generated_prop_id_option id = generated_prop_id_from_wire(b.id);
    if (!id.some)
        return (struct slice_option){};
    switch (id.value) {
    case GENERATED_PROP_ID_VIRTUALIZED:
        return (struct slice_option){true, TEXT("virtualized")};
    case GENERATED_PROP_ID_INITIAL_ITEM_COUNT:
        return (struct slice_option){true, TEXT("initialItemCount")};
    case GENERATED_PROP_ID_REACH_MARGIN:
        return (struct slice_option){true, TEXT("reachMargin")};
    default:
        return (struct slice_option){};
    }
}

// lists.rs:329-331
bool lists_owned_option(struct bindings_row b) {
    return lists_option(b, GENERATED_PROP_ID_SCROLL_FOLLOW_END) || lists_window_option(b).some;
}

// lists.rs:333-335
struct bindings_row_list lists_bindings(const struct plan *p, uint32_t id) {
    struct bindings_row_list out = {};
    EACH (site, lists_binding_sites(p, id))
        PUSH(&out, site->second);
    return out;
}

// lists.rs:337-342
struct admission_site_bindings_row_pair_list lists_binding_sites(const struct plan *p, uint32_t id) {
    struct admission_site_bindings_row_pair_list out = {};
    EACH (binding, bindings_range_iter(plan_node(p, id).bindings)) {
        struct admission_site site = {.kind = ADMISSION_SITE_BINDING, .binding = *binding};
        PUSH(&out, {site, plan_binding(p, *binding)});
    }
    return out;
}

// lists.rs:344-348
struct u32_list lists_ancestors(const struct plan *p, uint32_t id) {
    struct u32_list out = {};
    for (struct u32_option n = sites_enclosing(p, id); n.some; n = sites_enclosing(p, n.value))
        PUSH(&out, n.value);
    return out;
}

// lists.rs:350-357
struct admission_site_generated_style_id_bindings_row_triple_list lists_written_styles(const struct plan *p,
                                                                                       uint32_t id) {
    struct admission_site_generated_style_id_bindings_row_triple_list out = {};
    EACH (site, lists_binding_sites(p, id)) {
        if (!site->second.written)
            continue;
        struct generated_style_id_option style = bindings_row_style_id(site->second);
        if (style.some)
            PUSH(&out, {site->first, style.value, site->second});
    }
    return out;
}

// lists.rs:359-361
struct generated_style_id_bindings_row_pair_list lists_style_bindings(const struct plan *p, uint32_t id) {
    struct generated_style_id_bindings_row_pair_list out = {};
    EACH (b, lists_bindings(p, id)) {
        struct generated_style_id_option style = bindings_row_style_id(*b);
        if (style.some)
            PUSH(&out, {style.value, *b});
    }
    return out;
}

// Keep the inset test inside the selected list paths in release products.
// lists.rs:365-388
bool lists_unsupported_window_inset(const struct plan *p, struct bindings_row b, bool vertical) {
    if (b.kind != BINDING_KIND_STYLE || !b.written)
        return false;
    struct generated_style_id_option style = generated_style_id_from_bit(b.id);
    if (!style.some)
        return false;
    bool horizontal_padding;
    switch (style.value) {
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
        horizontal_padding = true;
        break;
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
        if (vertical)
            return false;
        horizontal_padding = false;
        break;
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
        horizontal_padding = false;
        break;
    default:
        return false;
    }
    struct code_scan scan = {};
    struct code_value value = {};
    struct expression_error error = {};
    if (!code_scan_literal(&scan, plan_code_at(p, b.expr), &value, &error))
        return true;
    if (value.kind == CODE_VALUE_NUMBER)
        return value.number != 0.;
    if (value.kind != CODE_VALUE_STR)
        return true;
    struct slice text = plan_str(p, value.str);
    if (slice_in(text, "0", "0px", "normal"))
        return false;
    if (slice_is(text, "0%"))
        return !horizontal_padding;
    return true;
}

// Whether the host reports the padding above and below its rows to the window.
// lists.rs:391-394
bool lists_places_vertical_padding(enum admission_host host, const struct core_plan_links *links) {
    enum admission_host presenter = admission_host_presenter(host);
    return presenter == ADMISSION_HOST_APP_KIT || presenter == ADMISSION_HOST_ANDROID_CANVAS
           || admission_host_uikit_viewport(host, links->style_column);
}

// Whether a virtualized list uses container insets, a non-block axis, or a window policy
// outside the windowed fast path (rendered eagerly on contextual hosts).
// lists.rs:398-406
bool lists_fallback_eager(const struct plan *p, uint32_t id, const struct core_plan_links *links) {
    bool hostless = links->regions.some && region_links_hostless_lists(&links->regions.value);
    enum admission_host host = core_plan_links_admission_host(*links);
    bool end = hostless || lists_places_end(host);
    bool vertical = lists_places_vertical_padding(host, links);
    EACH (b, lists_bindings(p, id))
        if (lists_window_policy_gap(p, *b, end).some || lists_unsupported_window_inset(p, *b, vertical))
            return true;
    return false;
}

// A list that takes a drop, keeps every row mounted and has no sections is a grid of tiles.
// lists.rs:421-425
bool lists_is_tile_grid(const struct plan *plan, uint32_t id) {
    struct nodes_row node = plan_node(plan, id);
    return sites_handles(plan, &node, EVENT_KIND_REORDERDROP) && !lists_enabled(plan, id)
           && !lists_is_grouped(plan, &node);
}

// lists.rs:431-436
bool lists_is_grouped(const struct plan *plan, const struct nodes_row *node) {
    struct slice_option style = sites_literal_text(plan, node, GENERATED_PROP_ID_LIST_STYLE);
    return style.some && slice_in(style.value, "grouped", "inset-grouped");
}

// Whether the list declares a style, so that its rows can be sections.
// lists.rs:439-444
bool lists_has_style(const struct plan *p, uint32_t list) {
    struct nodes_row node = plan_node(p, list);
    struct slice_option style = sites_literal_text(p, &node, GENERATED_PROP_ID_LIST_STYLE);
    return style.some && slice_in(style.value, "plain", "grouped", "inset-grouped");
}

// The region of the list and the card around `region`, when it repeats the rows of a section.
// lists.rs:447-453
struct u32_u32_pair_option lists_section_rows(const struct plan *p, uint32_t region) {
    const struct regions_row *row = &p->regions.at[region];
    if (!row->parent.some || row->kind != REGION_KIND_EACH)
        return (struct u32_u32_pair_option){};
    uint32_t card = row->parent.value;
    struct u32_option card_parent = plan_node(p, card).parent;
    if (!card_parent.some)
        return (struct u32_u32_pair_option){};
    struct nodes_row root = plan_node(p, card_parent.value);
    if (!root.arm.some || root.parent.some)
        return (struct u32_u32_pair_option){};
    return (struct u32_u32_pair_option){true, {plan_arm(p, root.arm.value)->region, card}};
}

// Whether `region` repeats the rows of a section and its list windows them.
// lists.rs:456-460
bool lists_windows_section(const struct plan *p, uint32_t region) {
    struct u32_u32_pair_option rows = lists_section_rows(p, region);
    if (!rows.some)
        return false;
    struct u32_option list = p->regions.at[rows.value.first].parent;
    return list.some && lists_enabled(p, list.value) && lists_has_style(p, list.value);
}

// Whether this node is a list that declares `virtualized=true`.
// lists.rs:504-507
bool lists_enabled(const struct plan *p, uint32_t id) {
    if (plan_node(p, id).node_type != GENERATED_NODE_TYPE_LIST)
        return false;
    EACH (b, lists_bindings(p, id))
        if (lists_sets_virtualized(p, *b, true))
            return true;
    return false;
}

// lists.rs:535-545
bool lists_estimate_expr(const struct plan *p, struct plan_code expr, struct plan_code *out,
                         struct slice *error) {
    struct u32_option id = bytecode_direct(plan_code_at(p, expr), OPCODE_LOAD_DERIVE);
    if (!id.some) {
        *out = expr;
        return true;
    }
    if (id.value >= p->derives.count) {
        *error = TEXT("list.estimate");
        return false;
    }
    const struct derives_row *row = &p->derives.at[id.value];
    // A component argument can override the body of an at-read derive.
    if (row->unsettled || plan_type(p, row->ty)->kind != TYPE_KIND_NUMBER) {
        *error = TEXT("list.estimate");
        return false;
    }
    *out = row->body;
    return true;
}
