// engine/core-plan/src/baked.rs
#include "core-plan.h"

// The style property a binding lowers to: `rule_of(&b, None).and_then(|r| r.style())`.
static struct style_prop_id_option baked_binding_style(struct bindings_row b) {
    struct support_lower_option rule = columns_rule_of(b, nullptr);
    if (!rule.some)
        return (struct style_prop_id_option){};
    return support_lower_style(rule.value);
}

// The state of the closure that accepts a scalar number, for `guarded_values`.
struct prepare_scalar {
    struct style_prop_id prop;
    const struct named_named *names;
};

// The reader of one style unit for one column, as the closure of `guarded_forms`.
struct prepare_reader {
    const struct style_unit *unit;
    struct metrics_column_option column;
};

static bool prepare_scalar_number(void *context, struct plan_value v) {
    const struct prepare_scalar *scalars = context;
    return v.kind == PLAN_VALUE_NUMBER && baked_scalar(scalars->prop, &v, scalars->names).some;
}

static bool prepare_accept(void *context, struct plan_value v) {
    (void)context;
    (void)v;
    return true;
}

static struct computed_declaration_option prepare_reader_call(void *context, const struct plan *p,
                                                              struct bindings_row b,
                                                              const struct plan_value *v) {
    const struct prepare_reader *reader = context;
    return style_unit_reader(reader->unit, reader->column, p, b, v);
}

// baked.rs:375-377
struct literal_baked *baked_prepare(const struct plan *p, struct core_plan_links links) {
    return baked_prepare_with_0(p, links);
}

// baked.rs:386-461
struct literal_baked *baked_prepare_with_0(const struct plan *p, struct core_plan_links links) {
    struct baked_values table = {};
    uint8_t *seen = allocate(p->bindings.count * sizeof *seen);
    struct schedule_interval_u32_option span = {};
    if (links.regions.some)
        span = links.regions.value.interval(p);
    for (uint32_t n = 0; n < p->nodes.count; n++) {
        const struct nodes_row *node = &p->nodes.at[n];
        bool forest = regions_in_forest(p, span, *node);
        uint8_t mask = (uint8_t)(1 | (forest << 1));
        uint32_t end = node->bindings.start + node->bindings.len;
        for (uint32_t id = node->bindings.start; id < end; id++) {
            uint8_t *entry = &seen[id];
            if ((*entry & mask) == mask)
                continue;
            *entry |= mask;
            struct bindings_row b = plan_binding(p, id);
            if (b.kind != BINDING_KIND_STYLE)
                continue;
            struct style_prop_id_option found = baked_binding_style(b);
            if (!found.some)
                continue;
            struct style_prop_id prop = found.value;
            struct style_prop_id_bool_pair key = {prop, b.written};
            struct computed_declaration_option declared = translate_linked_declaration(p, b, links);
            if (declared.some) {
                struct plan_value_option raw_option = computed_literal_value(p, b);
                if (!raw_option.some)
                    return nullptr;
                struct plan_value raw = raw_option.value;
                struct value_style_value_option typed = {};
                if (declared.value.kind == COMPUTED_DECLARATION_SET)
                    typed = (struct value_style_value_option){true, declared.value.set};
                else if (declared.value.kind != COMPUTED_DECLARATION_CLEAR
                         || baked_scalar_clear(p, plan_value_as_str(&raw)))
                    continue;
                if (links.theme.some) {
                    struct properties_field field = {.kind = PROPERTIES_FIELD_STYLE,
                                                     .style = {prop, b.written}};
                    struct plan_value themed =
                        links.theme.value.themed(p, (struct u32_list){}, field, plan_value_clone(&raw));
                    if (!plan_value_equal(&themed, &raw) && !baked_values_store(&table, key, &themed, typed))
                        return nullptr;
                }
                if (!baked_values_store(&table, key, &raw, typed))
                    return nullptr;
            } else if (forest && !code_scan_scalar(plan_code_at(p, b.expr)).some) {
                if (!links.styles)
                    return nullptr;
                const struct style_unit *unit = links.styles;
                struct prepare_scalar scalars = {prop, unit->named};
                // A closed set of scalar numbers needs no mounted declarations.
                if (code_guarded_values(0, p, b, prepare_scalar_number, &scalars))
                    continue;
                struct prepare_reader reader = {unit, links.style_column};
                struct plan_value_computed_declaration_pair_list_option forms =
                    computed_guarded_forms(0, p, b, prepare_reader_call, &reader);
                if (forms.some) {
                    EACH (form, forms.value) {
                        struct value_style_value_option value = {};
                        if (form->second.kind != COMPUTED_DECLARATION_CLEAR
                            || !baked_table_clear(&form->first).some) {
                            value = baked_selected_in(prop, &form->first, &form->second, unit->named);
                            if (!value.some)
                                continue;
                        }
                        if (!baked_values_store(&table, key, &form->first, value))
                            return nullptr;
                    }
                } else if ((links.product.some
                            && !style_unit_prepare(unit, p, b, false, (struct computed_mounted_option){},
                                                   links.style_column))
                           || !computed_open_style_supported(prop)
                           || code_guarded_values(0, p, b, prepare_accept, nullptr)) {
                    return nullptr;
                }
            }
        }
    }
    if (!table.numbers.count && !table.strings.count && !table.clears.count)
        return nullptr;
    return BOX(baked_values_as_literal_baked(BOX(table)));
}
