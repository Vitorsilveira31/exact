// engine/core-plan/src/computed.rs
#include "core-plan.h"

static bool computed_choice_scalar(const struct computed_declaration *d, bool height, uint32_t *out,
                                   struct core_fault *error);
static bool computed_flexes(struct slice word);
static bool computed_each_display(const struct plan *p, void (*word)(void *context, struct slice),
                                  void *context);
static bool computed_node_display(const struct plan *p, const struct nodes_row *node,
                                  void (*word)(void *context, struct slice), void *context);

// A style link takes no context, while the alternatives of a binding call their parser with one.
struct style_link {
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *);
};

static struct computed_declaration_option style_link_call(void *context, const struct plan *p,
                                                          struct bindings_row b,
                                                          const struct plan_value *value) {
    const struct style_link *link = context;
    return link->parse(p, b, value);
}

// The parser of a binding with its context, and the alternatives that the parser fills.
struct alternatives_fill {
    struct computed_declaration_option (*parse)(void *context, const struct plan *, struct bindings_row,
                                                const struct plan_value *);
    void *parse_context;
    const struct plan *p;
    struct bindings_row b;
    struct alternatives *out;
};

// A display keyword sink with its context, which takes each text value of a guarded list.
struct word_sink {
    void (*word)(void *context, struct slice);
    void *context;
};

// The display keywords that the solvers need: whether a flex or a grid is laid out.
struct solver_words {
    bool flex;
    bool grid;
};

// computed.rs:976-994
struct bound_style *computed_bind_painted_style(
    const struct plan *p, struct bindings_row b,
    struct computed_declaration_option (*parse)(const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    struct computed_mounted_option at) {
    struct support_lower_option lower = columns_rule_of(b, nullptr);
    if (!lower.some)
        return nullptr;
    struct style_prop_id_option property = support_lower_style(lower.value);
    if (!property.some)
        return nullptr;
    bool dimension = at.some && native_tables_tracks_dimension(p, b, at.value);
    struct u16_bool_pair_option tracked = {};
    if (style_prop_id_paints_edge(property.value) || dimension)
        tracked = (struct u16_bool_pair_option){true, {b.id, dimension}};
    struct style_link link = {parse};
    struct alternatives_option table = computed_alternatives(
        LINKS_GUARD_CALLS | DISPLAY_TOGGLE | OPTIONAL_DISPLAY, p, b, style_link_call, &link);
    if (table.some) {
        if (tracked.some)
            return BOX(border_binding_as_bound_style(BOX((struct border_binding){
                .first = tracked.value.first, .second = tracked.value.second, .third = table.value})));
        return BOX(alternatives_as_bound_style(BOX(table.value)));
    }
    return computed_dynamic_style(p, b, parse, property.value, tracked);
}

// computed.rs:996-1009
static bool computed_choice_scalar(const struct computed_declaration *d, bool height, uint32_t *out,
                                   struct core_fault *error) {
    if (height) {
        if (d->kind == COMPUTED_DECLARATION_SET && d->set.kind == VALUE_STYLE_VALUE_LENGTH)
            *out = (uint32_t)d->set.length;
        else if (d->kind == COMPUTED_DECLARATION_SET && d->set.kind == VALUE_STYLE_VALUE_POINTS)
            *out = d->set.points;
        else
            *out = UINT32_MAX;
        return true;
    }
    if (d->kind == COMPUTED_DECLARATION_SET) {
        struct u32_option scalar = value_style_value_edge_scalar(d->set);
        if (!scalar.some) {
            *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
            return false;
        }
        *out = scalar.value;
        return true;
    }
    if (d->kind == COMPUTED_DECLARATION_CLEAR || d->kind == COMPUTED_DECLARATION_INVALID) {
        *out = UINT32_MAX;
        return true;
    }
    *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
    return false;
}

// computed.rs:1019-1063
bool dynamic_style_callback_publish(const struct dynamic_style_callback *self, const struct plan_value *value,
                                    struct style_write write, struct core_fault *error) {
    struct computed_declaration d;
    if (value->kind == PLAN_VALUE_OPTION && !value->option) {
        d = (struct computed_declaration){.kind = COMPUTED_DECLARATION_CLEAR};
    } else {
        struct computed_declaration_option found =
            self->parse(self->parse_context, write.plan, self->binding, value);
        if (!found.some && self->open_height) {
            found = self->open_height(write.plan, self->binding, value);
            if (!found.some && value->kind == PLAN_VALUE_STR) {
                struct value_style_value_option baked = core_turn_baked_style(
                    write.turn, (struct u32_option){}, STYLE_PROP_ID_LINE_HEIGHT, self->binding.written,
                    (struct literal_literal){.kind = LITERAL_LITERAL_STR, .str = value->str});
                if (baked.some)
                    found = (struct computed_declaration_option){
                        true, {.kind = COMPUTED_DECLARATION_SET, .set = baked.value}};
            }
        }
#if EXACT_ANDROID_CANVAS
        // A text colour that has no inherited ink to fall back to is refused with a message.
        if (!found.some && bindings_row_is_style(self->binding, GENERATED_STYLE_ID_TEXT_COLOR)
            && value->kind == PLAN_VALUE_STR && !core_turn_read(write.turn, write.site).some)
            found = (struct computed_declaration_option){
                true,
                {.kind = COMPUTED_DECLARATION_INVALID,
                 .invalid = TEXT("invalid color value, using inherited ink")}};
#endif
        if (!found.some) {
            *error = (struct core_fault){CORE_FAULT_MALFORMED_STYLE};
            return false;
        }
        d = found.value;
    }
    // A host links the room between lines for a plan that names it. A word that the plan
    // cannot foresee, such as one from a server, gives none.
    bool unforeseen = d.kind == COMPUTED_DECLARATION_SET && d.set.kind == VALUE_STYLE_VALUE_LENGTH
                      && d.set.length <= -1 && !sites_gaps_lines(write.plan, self->binding);
    if (self->open_height
        && (unforeseen || d.kind == COMPUTED_DECLARATION_INVALID
            || d.kind == COMPUTED_DECLARATION_MALFORMED_HEIGHT)) {
        *error = (struct core_fault){CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    if (self->tracked.some) {
        uint32_t scalar;
        if (!computed_choice_scalar(&d, self->tracked.value.second, &scalar, error))
            return false;
        if (!computed_declaration_publish(&d, &write, error))
            return false;
        return core_turn_set_style_choice(write.turn, write.site, self->tracked.value.first, scalar, error);
    }
    return computed_declaration_publish(&d, &write, error);
}

// computed.rs:1098-1105
bool alternatives_get(const struct alternatives *self, const struct plan_value *value,
                      const struct computed_declaration **out, struct core_fault *error) {
    const struct computed_declaration *found = nullptr;
    if (value->kind == PLAN_VALUE_OPTION && !value->option) {
        if (self->none.some)
            found = &self->none.value;
    } else if (value->kind == PLAN_VALUE_NUMBER) {
        found = u64_computed_declaration_map_get(self->numbers, double_bits(value->number));
    } else if (value->kind == PLAN_VALUE_STR) {
        found = slice_computed_declaration_map_get(self->strings, value->str);
    }
    if (!found) {
        *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
        return false;
    }
    *out = found;
    return true;
}

// computed.rs:1109-1114
bool border_binding_publish(const struct border_binding *self, const struct plan_value *value,
                            struct style_write write, struct core_fault *error) {
    const struct computed_declaration *d;
    if (!alternatives_get(&self->third, value, &d, error))
        return false;
    uint32_t scalar;
    if (!computed_choice_scalar(d, self->second, &scalar, error))
        return false;
    if (!computed_declaration_publish(d, &write, error))
        return false;
    return core_turn_set_style_choice(write.turn, write.site, self->first, scalar, error);
}

// computed.rs:1118-1120
bool alternatives_publish(const struct alternatives *self, const struct plan_value *value,
                          struct style_write write, struct core_fault *error) {
    const struct computed_declaration *d;
    if (!alternatives_get(self, value, &d, error))
        return false;
    return computed_declaration_publish(d, &write, error);
}

// computed.rs:1127-1133
struct computed_declaration_list computed_declaration_in_modes(const struct computed_declaration *self) {
    if (self->kind == COMPUTED_DECLARATION_MODED)
        return self->moded->values;
    return LIST_OF(struct computed_declaration_list, *self);
}

// computed.rs:1137-1162
bool computed_declaration_supports_box_value(struct style_prop_id p) {
    if (style_prop_id_font_relative_length(p) || style_prop_id_border_style_side(p).some
        || style_prop_id_border_width_side(p).some)
        return true;
    const struct style_prop_id *const props[] = {
        &STYLE_PROP_ID_SHRINK,         &STYLE_PROP_ID_FLEX_GROW,      &STYLE_PROP_ID_BOX_SIZING,
        &STYLE_PROP_ID_APPEARANCE,     &STYLE_PROP_ID_FLEX_DIRECTION, &STYLE_PROP_ID_WRAP,
        &STYLE_PROP_ID_ALIGN,          &STYLE_PROP_ID_ALIGN_SELF,     &STYLE_PROP_ID_JUSTIFY_ITEMS,
        &STYLE_PROP_ID_ALIGN_CONTENT,  &STYLE_PROP_ID_JUSTIFY,        &STYLE_PROP_ID_POSITION,
        &STYLE_PROP_ID_WHITE_SPACE,    &STYLE_PROP_ID_TEXT_OVERFLOW,  &STYLE_PROP_ID_TEXT_DECORATION,
        &STYLE_PROP_ID_TEXT_TRANSFORM, &STYLE_PROP_ID_OPACITY,        &STYLE_PROP_ID_ORDER,
    };
    for (size_t i = 0; i < sizeof props / sizeof *props; i++)
        if (style_prop_id_equal(p, *props[i]))
            return true;
    return false;
}

// computed.rs:1164-1178
bool computed_declaration_publish(const struct computed_declaration *self, struct style_write *write,
                                  struct core_fault *error) {
    if (write->field.kind != PROPERTIES_FIELD_STYLE) {
        *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct style_prop_id property = write->field.style.id;
    bool written = write->field.style.value;
    struct style_operand_option operand = {};
    switch (self->kind) {
    case COMPUTED_DECLARATION_SET:
        operand = (struct style_operand_option){true, style_operand_binding(self->set, written)};
        break;
    case COMPUTED_DECLARATION_CLEAR:
        break;
    case COMPUTED_DECLARATION_INVALID:
        PUSH(write->journal, format("view {}: {}", write->view, self->invalid));
        break;
    default:
        *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
        return false;
    }
    return core_turn_set_style_value(write->turn, write->site, property, operand, error);
}

// computed.rs:1182-1189
bool alternatives_insert(struct alternatives *self, struct plan_value v, struct computed_declaration d) {
    if (v.kind == PLAN_VALUE_OPTION && !v.option) {
        self->none = (struct computed_declaration_option){true, d};
        return true;
    }
    if (v.kind == PLAN_VALUE_NUMBER) {
        u64_computed_declaration_map_put(&self->numbers, double_bits(v.number), d);
        return true;
    }
    if (v.kind != PLAN_VALUE_STR)
        return false;
    slice_computed_declaration_map_put(&self->strings, v.str, d);
    return true;
}

// The alternative of one guarded value, unless its parser gives none or a refused invalid line height.
static bool alternatives_fill_one(void *context, struct plan_value v) {
    struct alternatives_fill *fill = context;
    struct computed_declaration_option d = fill->parse(fill->parse_context, fill->p, fill->b, &v);
    if (!d.some)
        return false;
    // Direct line heights retain their view number. The region check
    // separately refuses invalid alternatives in a row.
    if (d.value.kind == COMPUTED_DECLARATION_INVALID && fill->p->regions.count
        && !bindings_row_is_style(fill->b, GENERATED_STYLE_ID_LINE_HEIGHT))
        return false;
    return alternatives_insert(fill->out, v, d.value);
}

// computed.rs:1192-1211
struct alternatives_option computed_alternatives(
    uint32_t select, const struct plan *p, struct bindings_row b,
    struct computed_declaration_option (*parse)(void *context, const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    void *context) {
    struct alternatives out = {};
    struct alternatives_fill fill = {parse, context, p, b, &out};
    if (!code_guarded_values(select, p, b, alternatives_fill_one, &fill))
        return (struct alternatives_option){};
    return (struct alternatives_option){true, out};
}

// computed.rs:1229-1245
struct plan_value_computed_declaration_pair_list_option computed_guarded_forms(
    uint32_t select, const struct plan *p, struct bindings_row b,
    struct computed_declaration_option (*parse)(void *context, const struct plan *, struct bindings_row,
                                                const struct plan_value *),
    void *context) {
    struct alternatives_option found = computed_alternatives(select, p, b, parse, context);
    if (!found.some)
        return (struct plan_value_computed_declaration_pair_list_option){};
    struct alternatives *a = &found.value;
    struct plan_value_computed_declaration_pair_list out = {};
    EACH (e, a->numbers)
        PUSH(&out, ((struct plan_value_computed_declaration_pair){
                       {.kind = PLAN_VALUE_NUMBER, .number = bits_double(e->key)}, e->value}));
    EACH (e, a->strings)
        PUSH(&out, ((struct plan_value_computed_declaration_pair){plan_value_str(e->key), e->value}));
    if (a->none.some)
        PUSH(&out, ((struct plan_value_computed_declaration_pair){
                       {.kind = PLAN_VALUE_OPTION, .option = nullptr}, a->none.value}));
    return (struct plan_value_computed_declaration_pair_list_option){true, out};
}

// computed.rs:1260-1263
struct bool_bool_pair computed_solvers(const struct plan *p) {
    struct bool_bool_pair declared = computed_declared_solvers(p);
    return (struct bool_bool_pair){declared.first || lists_uses_window(p), declared.second};
}

// Each display keyword of the solvers: a grid, or a keyword that the flex solver lays out.
static void solver_word(void *context, struct slice word) {
    struct solver_words *words = context;
    if (slice_is(word, "grid"))
        words->grid = true;
    else
        words->flex |= computed_flexes(word);
}

// computed.rs:1265-1280
struct bool_bool_pair computed_declared_solvers(const struct plan *p) {
    struct solver_words words = {};
    bool known = computed_each_display(p, solver_word, &words);
    EACH (node, p->nodes)
        if (sites_table_part(p, node).some) {
            words.grid = true;
            break;
        }
    if (known)
        return (struct bool_bool_pair){words.flex, words.grid};
    return (struct bool_bool_pair){true, true};
}

// computed.rs:1301-1303
// Whether a display keyword is laid out by the flex solver.
static bool computed_flexes(struct slice word) {
    return !slice_in(word, "grid", "block", "none");
}

// computed.rs:1310-1312
static bool computed_each_display(const struct plan *p, void (*word)(void *context, struct slice),
                                  void *context) {
    EACH (node, p->nodes)
        if (!computed_node_display(p, node, word, context))
            return false;
    return true;
}

// Each text value of a guarded list is one display keyword.
static bool word_sink_value(void *context, struct plan_value v) {
    const struct word_sink *sink = context;
    if (v.kind != PLAN_VALUE_STR)
        return false;
    sink->word(sink->context, v.str);
    return true;
}

// computed.rs:1316-1359
// The display keywords one node may take, or `None` where its domain is open. A measured leaf has
// none.
static bool computed_node_display(const struct plan *p, const struct nodes_row *node,
                                  void (*word)(void *context, struct slice), void *context) {
    EACH (b, sites_node_bindings(p, node)) {
        // The empty detail starts hidden. Opening the split reveals a flex column.
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_NAVIGATION_SPLIT)) {
            struct slice_option text = bindings_row_direct_text(*b, p);
            if (text.some && slice_is(text.value, "placeholder"))
                word(context, TEXT("flex"));
        }
        if (b->kind != BINDING_KIND_STYLE || b->id != GENERATED_STYLE_ID_DISPLAY)
            continue;
        struct layout_kind_option kind = sites_selected_layout_kind(false, 0, p, node);
        if (kind.some
            && (layout_kind_is_text(kind.value) || layout_kind_is_form_control(kind.value)
                || kind.value == LAYOUT_KIND_BUTTON || kind.value == LAYOUT_KIND_PROGRESS
                || kind.value == LAYOUT_KIND_PROGRESS_BAR || kind.value == LAYOUT_KIND_IMAGE
                || kind.value == LAYOUT_KIND_SVG || kind.value == LAYOUT_KIND_VIDEO
                || kind.value == LAYOUT_KIND_NATIVE_VIEW))
            continue;
        struct u32_option id = bytecode_direct(plan_code_at(p, b->expr), OPCODE_STR);
        if (id.some) {
            word(context, plan_str(p, (struct str_id){id.value}));
            continue;
        }
        struct word_sink sink = {word, context};
        if (!code_guarded_values(UINT32_MAX, p, *b, word_sink_value, &sink))
            return false;
    }
    return true;
}

// computed.rs:1362-1364
struct plan_value_option computed_literal_value(const struct plan *p, struct bindings_row b) {
    return computed_scalar_value(p, b.expr);
}

// computed.rs:1366-1372
struct plan_value_option computed_scalar_value(const struct plan *p, struct plan_code expr) {
    struct code_value_option scalar = code_scan_scalar(plan_code_at(p, expr));
    if (!scalar.some)
        return (struct plan_value_option){};
    struct code_value v = scalar.value;
    switch (v.kind) {
    case CODE_VALUE_NUMBER:
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = v.number}};
    case CODE_VALUE_BOOL:
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = v.bool_}};
    case CODE_VALUE_STR:
        return (struct plan_value_option){true, plan_value_str(plan_str(p, v.str))};
    }
    UNREACHABLE("code value kind");
}
