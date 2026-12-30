// engine/core-engine/src/development/{mod,headers}.rs
#include "development-design.h"

#if EXACT_ENGINE_DEVELOPMENT
#include "development-turn.h"
#include "../core-link/core-link.h"

static struct u32_option component_use(struct state_session *session, struct slot_id id) {
    const struct keyed_row *row = core_session_repeated_row(state_session_core(session), id);
    const struct keyed_scalar *key = row ? keyed_row_key(row, 0) : nullptr;
    if (!key || key->kind != KEYED_SCALAR_UTF8)
        return (struct u32_option){};
    const struct plan *plan = session->plan;
    struct u32_list chain = {};
    EACH (ident, template_occurrences(key->utf8)) {
        if (ident->length < 2)
            continue;
        struct slice digits = slice_from(*ident, 1);
        uint32_t index;
        if (!is_ascii_digit(digits.at[0]) || !slice_u32(digits, &index))
            continue;
        if (ident->at[0] == 'u')
            PUSH(&chain, index);
        else if (ident->at[0] == 's' && index < plan->component_slots.count) {
            // A slot returns to the caller of its enclosing component.
            uint32_t def = plan->component_slots.at[index].def;
            while (chain.count) {
                uint32_t top = *POP(&chain);
                if (top < plan->component_uses.count && plan->component_uses.at[top].def == def)
                    break;
            }
        }
    }
    return chain.count ? (struct u32_option){true, chain.at[chain.count - 1]} : (struct u32_option){};
}

struct token_binding {
    const struct plan *plan;
    struct bindings_row binding;
    const struct plan_value *value;
    struct style_props *patch;
};

static bool apply_token(void *context, struct style_value_error *error) {
    (void)error;
    struct token_binding *b = context;
    enum generated_style_id key;
    return style_set_binding_style(b->patch, b->binding, b->value, b->plan, &key);
}

static struct slice_slice_pair_list node_tokens(struct state_session *session, struct slot_id id,
                                                uint32_t declaration) {
    struct slice_slice_pair_list out = {};
    const struct plan *plan = session->plan;
    if (!plan->theme.count || declaration >= plan->nodes.count)
        return out;
    struct u32_instances_context_plan_value_ref_pair_option mounted = state_session_mounted_context(session, id);
    struct nodes_row row = plan_node(plan, declaration);
    struct style_props patch = {};
    struct slice_slice_map names = {};
    EACH (index, bindings_range_iter(row.bindings)) {
        struct bindings_row b = plan_binding(plan, *index);
        struct generated_style_id_option style = bindings_row_style_id(b);
        if (!style.some)
            continue;
        struct plan_value_option value =
            state_session_evaluate_mounted(session, mounted.some ? mounted.value.second : nullptr, b.expr);
        if (!value.some || value.value.kind != PLAN_VALUE_STR)
            continue;
        struct token_binding binding = {plan, b, &value.value, &patch};
        struct unit_style_value_error_result_slice_list_pair recorded =
            theme_recorded_unit_style_value_error_result(apply_token, &binding);
        if (recorded.first.ok && recorded.second.count)
            slice_slice_map_put(&names, generated_style_id_name(style.value), value.value.str);
    }
    EACH (entry, names)
        PUSH(&out, {entry->key, entry->value});
    return out;
}

static struct slice header_reason(enum bars_missing reason) {
    switch (reason) {
    case BARS_MISSING_DISABLED:
        return TEXT("navigationBar is none on this route");
    case BARS_MISSING_PRECEDED:
        return TEXT("the header must be the route's first child after metadata");
    case BARS_MISSING_SUPPRESSED:
        return TEXT("the header is hidden, in a layer or has appearance none");
    case BARS_MISSING_EXTRA_HEADING:
        return TEXT("a navigation bar takes only one heading");
    case BARS_MISSING_UNPLACED:
        return TEXT("a header without a heading needs bar items only");
    }
}

static bool route_header(struct core_engine_core_engine *self, struct state_session *session,
                         const struct reader_projection *reader, struct slot_id route, struct slot_id header,
                         struct slot_id *failed, struct slice *reason) {
    struct slot_id_list slots = {};
    struct route_tree tree = {};
    struct u32_option expected = {true, UINT32_MAX};
    PUSH(&slots, route);
    for (uint32_t i = 0; i < slots.count; ++i) {
        struct slot_id slot = slots.at[i];
        struct text_node_option row = reader_projection_get(reader, slot);
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), slot);
        struct bar_node bar;
        struct slice error;
        if (!row.some || !site.some || !bar_read(&row.value, site.value.second, self->plan, &bar, &error))
            return false;
        struct nav_node node = {.props.facts = bar.facts};
        if (i && expected.value == UINT32_MAX && !(bar.facts & FACT_METADATA)) {
            // Only the first non-metadata child can reach this route's bar.
            slots.count = i + 1;
            tree.first.at[0].value.children.count = i;
            if (slot_id_equal(slot, header))
                expected.value = i;
        }
        if ((!i && !(bar.facts & NO_BAR)) ||
            (i >= expected.value && !(bar.facts & (FACT_HIDDEN | FACT_LAYER | FACT_AUTHORED)))) {
            struct child_order order = reader_projection_child_order(reader, slot);
            for (uint32_t j = 0; j < child_order_len(&order); ++j) {
                struct slot_id_option child = child_order_get(&order, j);
                if (child.some) {
                    PUSH(&node.children, slots.count);
                    PUSH(&slots, child.value);
                }
            }
        }
        u32_nav_node_map_put(&tree.first, i, node);
    }
    struct header_shape_u32 shape;
    struct u32_bars_missing_pair missing;
    if (bars_project(&tree, 0, false, true, expected, &shape, &missing)) {
        *reason = (struct slice){};
        return true;
    }
    *failed = slots.at[missing.first];
    *reason = header_reason(missing.second);
    return true;
}

static struct unit_u32_slice_pair_result_option inspect_header(struct core_engine_core_engine *self,
                                                               struct state_session *session, struct slot_id id) {
    struct unit_u32_slice_pair_result_option none = {};
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, id);
    if (!row.some)
        return none;
    struct scene_delta_text_option tag =
        properties_properties_string(&row.value.properties, STRING_PROPERTY_SEMANTIC_TAG);
    if (!tag.some || !slice_is(tag.value.value, "header"))
        return none;
    const struct helpers_projection *projection;
    const struct node_numbers *numbers;
    struct helpers_projection_node_numbers_pair pending;
    if (self->view.last.some && !host_publication_dirty(&self->view.status)) {
        projection = &self->view.last.value;
        numbers = &self->view.numbers;
    } else {
        struct core_plan_paint_reader style = state_session_style_reader(session);
        struct slice error;
        if (!publication_state_project(&self->view, &style, &pending, &error))
            return none;
        projection = &pending.first;
        numbers = &pending.second;
    }
    struct slot_id_option parent = row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
    struct slot_id failed = parent.some ? parent.value : id;
    struct slice reason = TEXT("put the header directly inside a mounted route");
    EACH (item, projection->tables.sides.entries) {
        uint32_t node = item->value.first.node;
        if (!parent.some || !node)
            continue;
        struct slot_id_option found = node_numbers_resolve(numbers, &reader, node);
        if (found.some && slot_id_equal(found.value, parent.value)) {
            if (!route_header(self, session, &reader, parent.value, id, &failed, &reason))
                return none;
            if (!reason.length)
                return (struct unit_u32_slice_pair_result_option){true, {.ok = true}};
            break;
        }
    }
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), failed);
    if (!site.some)
        return none;
    return (struct unit_u32_slice_pair_result_option){true, {.error = {site.value.second.declaration, reason}}};
}

struct api_site_option dev_site(struct core_engine_core_engine *self, uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    struct dev_state *dev = self->inspect.dev;
    if (!mounted.some || !dev || !dev->locations)
        return (struct api_site_option){};
    struct state_session *session = mounted.value.first;
    struct slot_id id = mounted.value.second;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some || site.value.second.declaration == VIEW)
        return (struct api_site_option){};
    uint32_t declaration = site.value.second.declaration;
    struct protocol_source_option source = dev_source(dev, 0, declaration);
    if (!source.some)
        return (struct api_site_option){};
    struct api_site answer = {.declaration = {true, declaration},
                              .source = source.value,
                              .tokens = node_tokens(session, id, declaration),
                              .header = inspect_header(self, session, id)};
    struct u32_option use = component_use(session, id);
    if (use.some && dev->locations->uses.some) {
        const struct component_locations *uses = &dev->locations->uses.value;
        if (use.value < uses->ranges.count) {
            struct u32_u32_x2_pair call = uses->ranges.at[use.value].call;
            if (call.first < uses->paths.count) {
                struct slice path = uses->paths.at[call.first];
                answer.instance = (struct component_use_source_option){
                    true, {.use_id = use.value, .file = {text_is_utf8(path), path},
                           .source = dev_intern_location(dev, path, call.second)}};
            }
        }
    }
    if (answer.instance.some || !dev->locations->presentations.some ||
        u32_set_has(dev->locations->presentations.value, declaration))
        answer.contract_revision = dev->locations->table.contract_revision;
    return (struct api_site_option){true, answer};
}
#endif
