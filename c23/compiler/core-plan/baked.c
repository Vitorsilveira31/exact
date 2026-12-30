// engine/core-plan/src/baked.rs
#include "core-plan.h"

static struct computed_declaration_option baked_mounted_dynamic_decl(struct baked_mounted *self,
                                                                     struct u32_option node,
                                                                     struct style_prop_id prop, bool written,
                                                                     struct literal_literal value);
struct slice_option baked_table_clear(const struct plan_value *v);
struct value_style_value_option baked_selected_in(struct style_prop_id p, const struct plan_value *v,
                                                  const struct computed_declaration *declaration,
                                                  const struct named_named *names);

// The style property a binding lowers to: `rule_of(&b, None).and_then(|r| r.style())`.
static struct style_prop_id_option baked_binding_style(struct bindings_row b) {
    struct support_lower_option rule = columns_rule_of(b, nullptr);
    if (!rule.some)
        return (struct style_prop_id_option){};
    return support_lower_style(rule.value);
}

// A literal as the plan value it stands for.
static struct plan_value baked_literal_plan_value(struct literal_literal value) {
    if (value.kind == LITERAL_LITERAL_NUMBER)
        return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = value.number};
    if (value.kind == LITERAL_LITERAL_STR)
        return (struct plan_value){.kind = PLAN_VALUE_STR, .str = value.str};
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value.bool_};
}

// baked.rs:13-18
struct style_site_lookup core_plan_links_sheet_headers(struct core_plan_links self, const struct plan *p,
                                                       enum admission_host host) {
    if (!admission_host_uikit_viewport(host, self.style_column) || !self.native
        || !self.native->sheet_headers)
        return (struct style_site_lookup){};
    return self.native->sheet_headers(p);
}

// baked.rs:43-50
struct style_site_lookup baked_sheet_headers(struct operands *styles) {
    if (!styles)
        return (struct style_site_lookup){};
    return styles->sheet_headers(styles->self);
}

// baked.rs:53-55
struct style_site_lookup baked_mounted_sheet_headers(struct baked_mounted *self) {
    return (struct style_site_lookup){self->sheet_headers, self->sheet_headers_context};
}

// baked.rs:56-58
struct paint_rows *baked_mounted_operands_paint(struct baked_mounted *self) {
    return self->paint.some ? &self->paint.value : nullptr;
}

// baked.rs:60-62
struct paint_rows *baked_mounted_paint_mut(struct baked_mounted *self) {
    return self->paint.some ? &self->paint.value : nullptr;
}

// baked.rs:63-68
struct literal_baked *baked_mounted_values(struct baked_mounted *self) {
    if (!self->values && !self->dynamic.some
        && !(self->paint.some && paint_rows_has_regional(&self->paint.value)))
        return nullptr;
    return BOX(baked_mounted_as_literal_baked(self));
}

// The last binding wins. A literal removes an earlier dynamic entry.
// baked.rs:72-88
struct u32_bindings_row_pair_option baked_style_binding(const struct plan *plan, struct bindings_range range,
                                                        struct style_prop_id prop, bool written) {
    for (uint32_t n = range.len; n-- > 0;) {
        uint32_t id = range.start + n;
        struct bindings_row b = plan_binding(plan, id);
        if (b.kind != BINDING_KIND_STYLE || b.written != written)
            continue;
        struct style_prop_id_option style = baked_binding_style(b);
        if (style.some && style_prop_id_equal(style.value, prop))
            return (struct u32_bindings_row_pair_option){true, {id, b}};
    }
    return (struct u32_bindings_row_pair_option){};
}

// baked.rs:91-127
static struct computed_declaration_option baked_mounted_dynamic_decl(struct baked_mounted *self,
                                                                     struct u32_option node,
                                                                     struct style_prop_id prop, bool written,
                                                                     struct literal_literal value) {
    if (!self->dynamic.some)
        return (struct computed_declaration_option){};
    const struct style_unit *unit = self->dynamic.value.first;
    struct schedule_interval_u32_option span = self->dynamic.value.second;
    bool check_product = self->dynamic.value.third;
    struct metrics_column_option column = self->dynamic.value.fourth;
    if (!node.some || node.value >= self->plan->nodes.count)
        return (struct computed_declaration_option){};
    const struct nodes_row *row = &self->plan->nodes.at[node.value];
    if (!computed_open_style_supported(prop) || !regions_in_forest(self->plan, span, *row))
        return (struct computed_declaration_option){};
    struct u32_bindings_row_pair_option found = baked_style_binding(self->plan, row->bindings, prop, written);
    if (!found.some)
        return (struct computed_declaration_option){};
    struct bindings_row binding = found.value.second;
    bool line_height = style_prop_id_equal(prop, STYLE_PROP_ID_LINE_HEIGHT);
    if (code_scan_scalar(plan_code_at(self->plan, binding.expr)).some
        || (check_product && !line_height
            && !style_unit_prepare(unit, self->plan, binding, false, (struct computed_mounted_option){},
                                   column)))
        return (struct computed_declaration_option){};
    struct plan_value val = baked_literal_plan_value(value);
    struct computed_declaration_option declared = style_unit_reader(unit, column, self->plan, binding, &val);
    if (declared.some)
        return declared;
    if (!line_height || !unit->line_height.some || !unit->line_height.value.open)
        return (struct computed_declaration_option){};
    struct computed_declaration_option open = unit->line_height.value.open(self->plan, binding, &val);
    if (!open.some)
        return (struct computed_declaration_option){};
    if (open.value.kind == COMPUTED_DECLARATION_SET
        && style_unit_missing_environment(unit, prop, open.value.set).some)
        return (struct computed_declaration_option){};
    return open;
}

#if !EXACT_CORE_PRODUCT
// baked.rs:131-139
bool baked_mounted_contains_fixed(struct baked_mounted *self, uint32_t declaration) {
    // A generated list row has no declaration in the authored plan.
    return self->fixed && declaration < self->plan->nodes.count
           && tags_contains_fixed(self->plan, &self->plan->nodes.at[declaration]);
}
#endif

// baked.rs:141-159
struct value_style_value_option baked_mounted_get(struct baked_mounted *self, struct u32_option node,
                                                  struct style_prop_id prop, bool written,
                                                  struct literal_literal value) {
    if (self->values) {
        struct value_style_value_option typed =
            self->values->get(self->values->self, node, prop, written, value);
        if (typed.some)
            return typed;
    }
    struct computed_declaration_option declared =
        baked_mounted_dynamic_decl(self, node, prop, written, value);
    if (declared.some && declared.value.kind == COMPUTED_DECLARATION_SET)
        return (struct value_style_value_option){true, declared.value.set};
    return (struct value_style_value_option){};
}

// baked.rs:160-174
bool baked_mounted_clears(struct baked_mounted *self, struct u32_option node, struct style_prop_id prop,
                          bool written, struct literal_literal value) {
    if (self->values && self->values->clears(self->values->self, node, prop, written, value))
        return true;
    struct computed_declaration_option declared =
        baked_mounted_dynamic_decl(self, node, prop, written, value);
    return declared.some && declared.value.kind == COMPUTED_DECLARATION_CLEAR;
}

// baked.rs:175-179
struct u32_option baked_mounted_baked_paint(struct baked_mounted *self, uint32_t declaration,
                                            uint16_t ordinal, struct literal_literal value) {
    if (!self->paint.some)
        return (struct u32_option){};
    return paint_rows_regional_choice(&self->paint.value, self->plan, declaration, ordinal, value);
}

// baked.rs:182-217
struct operands *baked_mount_operands(struct plan *p, struct core_plan_links links, bool stateful) {
    if (!links.styles)
        return nullptr;
    const struct style_unit *unit = links.styles;
    struct paint_rows_option paint = {};
    if (unit->paint)
        paint = unit->paint->prepare(p, unit->parse, unit->metric, links.style_column);
    if (paint.some)
        paint.value.accent = theme_accent_name(&links, p);
    struct literal_baked *values = nullptr;
    if (stateful && unit->baked)
        values = unit->baked(p, links);
    struct schedule_interval_u32_option span = {};
    if (stateful && links.regions.some)
        span = links.regions.value.interval(p);
    struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option dynamic = {};
    if (stateful && (p->arms.count || span.some))
        dynamic =
            (struct style_unit_ref_schedule_interval_u32_option_bool_metrics_column_option_tuple_option){
                true, {unit, span, links.product.some, links.style_column}};
    struct style_site_lookup sheet_headers =
        core_plan_links_sheet_headers(links, p, core_plan_links_admission_host(links));
    if (!paint.some && !values && !dynamic.some && !sheet_headers.call)
        return nullptr;
    struct baked_mounted *mounted = BOX((struct baked_mounted){
        .plan = p,
#if !EXACT_CORE_PRODUCT
        .fixed = core_plan_links_measures_fixed(&links, p),
#endif
        .paint = paint,
        .sheet_headers = sheet_headers.call,
        .sheet_headers_context = sheet_headers.context,
        .values = values,
        .dynamic = dynamic,
    });
    return BOX(baked_mounted_as_operands(mounted));
}

// Metric declarations and the generated line-height guard share the same key.
// baked.rs:228-233
struct slice baked_word(struct style_prop_id p, struct slice s) {
    if (style_prop_id_equal(p, STYLE_PROP_ID_LINE_HEIGHT))
        return slice_trim_of(s, TEXT(" \t\n\f\r"));
    return s;
}

// baked.rs:235-248
struct value_style_value_option baked_values_get(const struct baked_values *self, struct u32_option arg1,
                                                 struct style_prop_id p, bool written,
                                                 struct literal_literal value) {
    (void)arg1;
    if (value.kind == LITERAL_LITERAL_NUMBER) {
        struct style_prop_id_bool_u64_triple key = {p, written, double_bits(value.number)};
        struct value_style_value *found =
            style_prop_id_bool_u64_triple_value_style_value_map_get(self->numbers, key);
        return found ? (struct value_style_value_option){true, *found} : (struct value_style_value_option){};
    }
    if (value.kind == LITERAL_LITERAL_STR) {
        struct style_prop_id_bool_pair key = {p, written};
        struct slice_value_style_value_map *words =
            style_prop_id_bool_pair_slice_value_style_value_map_map_get(self->strings, key);
        struct value_style_value *found =
            words ? slice_value_style_value_map_get(*words, baked_word(p, value.str)) : nullptr;
        return found ? (struct value_style_value_option){true, *found} : (struct value_style_value_option){};
    }
    return (struct value_style_value_option){};
}

// baked.rs:250-258
bool baked_values_clears(const struct baked_values *self, struct u32_option arg1, struct style_prop_id prop,
                         bool written, struct literal_literal value) {
    (void)arg1;
    if (value.kind != LITERAL_LITERAL_STR)
        return false;
    struct style_prop_id_bool_pair key = {prop, written};
    struct slice_set *set = style_prop_id_bool_pair_slice_set_map_get(self->clears, key);
    return set && slice_set_has(*set, baked_word(prop, value.str));
}

// baked.rs:260-262
struct u32_option baked_values_paint(const struct baked_values *self, uint32_t arg1, uint16_t arg2,
                                     struct literal_literal arg3) {
    (void)self;
    (void)arg1;
    (void)arg2;
    (void)arg3;
    return (struct u32_option){};
}

// baked.rs:268-275
struct style_value_reader baked_row_literals(void) {
    return (struct style_value_reader){baked_scalar};
}

// baked.rs:277-283
struct value_style_value_option baked_scalar(struct style_prop_id p, const struct plan_value *v,
                                             const struct named_named *names) {
    struct literal_literal literal = {};
    if (v->kind == PLAN_VALUE_NUMBER) {
        literal.kind = LITERAL_LITERAL_NUMBER;
        literal.number = v->number;
    } else {
        struct slice_option text = plan_value_as_str(v);
        if (!text.some)
            return (struct value_style_value_option){};
        literal.kind = LITERAL_LITERAL_STR;
        literal.str = text.value;
    }
    return literal_value_in(p, literal, names);
}

// baked.rs:285-288
struct slice_option baked_table_clear(const struct plan_value *v) {
    struct slice_option text = plan_value_as_str(v);
    if (!text.some || literal_clears(text.value))
        return (struct slice_option){};
    return text;
}

// A theme can replace even a clear keyword before the row sees it.
// baked.rs:292-295
bool baked_scalar_clear(const struct plan *p, struct slice_option word) {
    return word.some && literal_clears(word.value) && !theme_entry(p, word.value);
}

// baked.rs:321-331
// The table entry a mounted row needs in addition to the scalar parser of a product whose style
// unit holds `names`.
struct value_style_value_option baked_selected_in(struct style_prop_id p, const struct plan_value *v,
                                                  const struct computed_declaration *declaration,
                                                  const struct named_named *names) {
    if (declaration->kind == COMPUTED_DECLARATION_SET && !baked_scalar(p, v, names).some)
        return (struct value_style_value_option){true, declaration->set};
    return (struct value_style_value_option){};
}

// baked.rs:333-350
bool baked_region_value(const struct plan *p, struct bindings_row b, struct style_prop_id prop,
                        const struct plan_value *v,
                        struct style_unit_ref_style_value_reader_metrics_column_option_triple_option styles) {
    if (!styles.some)
        return false;
    const struct style_unit *unit = styles.value.first;
    if (styles.value.second.call(prop, v, unit->named).some)
        return true;
    struct computed_declaration_option declared = style_unit_reader(unit, styles.value.third, p, b, v);
    if (!declared.some)
        return false;
    if (declared.value.kind == COMPUTED_DECLARATION_SET) {
        if (style_unit_missing_environment(unit, prop, declared.value.set).some)
            return false;
    } else if (declared.value.kind != COMPUTED_DECLARATION_CLEAR) {
        return false;
    }
    if (declared.value.kind == COMPUTED_DECLARATION_CLEAR && !baked_table_clear(v).some)
        return true;
    return unit->baked != nullptr;
}

// baked.rs:353-372
bool baked_values_store(struct baked_values *self, struct style_prop_id_bool_pair key,
                        const struct plan_value *value, struct value_style_value_option typed) {
    if (typed.some && value->kind == PLAN_VALUE_NUMBER) {
        struct style_prop_id_bool_u64_triple triple = {key.first, key.second, double_bits(value->number)};
        style_prop_id_bool_u64_triple_value_style_value_map_put(&self->numbers, triple, typed.value);
        return true;
    }
    struct slice_option text = plan_value_as_str(value);
    if (!text.some)
        return !typed.some;
    struct slice word = baked_word(key.first, text.value);
    if (typed.some) {
        struct slice_value_style_value_map *words =
            style_prop_id_bool_pair_slice_value_style_value_map_map_entry(&self->strings, key, nullptr);
        slice_value_style_value_map_put(words, word, typed.value);
    } else {
        struct slice_set *set = style_prop_id_bool_pair_slice_set_map_entry(&self->clears, key, nullptr);
        slice_set_add(set, word);
    }
    return true;
}

// The state of the closure of `baked_prepare_with` that accepts a scalar number.
struct prepare_scalar {
    struct style_prop_id prop;
    const struct named_named *names;
};

// The style unit's reader for one column, as a function value.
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

// baked.rs:386-461
struct literal_baked *baked_prepare_with(const struct plan *p, struct core_plan_links links) {
    // SELECT = 50364436 in this program.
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
                if (code_guarded_values(50364436, p, b, prepare_scalar_number, &scalars))
                    continue;
                struct prepare_reader reader = {unit, links.style_column};
                struct plan_value_computed_declaration_pair_list_option forms =
                    computed_guarded_forms(50364436, p, b, prepare_reader_call, &reader);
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
                           || code_guarded_values(50364436, p, b, prepare_accept, nullptr)) {
                    return nullptr;
                }
            }
        }
    }
    if (!table.numbers.count && !table.strings.count && !table.clears.count)
        return nullptr;
    return BOX(baked_values_as_literal_baked(BOX(table)));
}
