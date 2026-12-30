// engine/core-plan/src/presentation/literals.rs (LLP 1231.000 D30)
#include "../base/flags.h"
#if EXACT_CANVAS_DRAW || EXACT_ENGINE_DEVELOPMENT
#include "presentation-edit.h"
#if EXACT_ENGINE_DEVELOPMENT
#include "design.h"
#include "../plan/design.h"
#endif
#if EXACT_CANVAS_DRAW
#include "../plan/table-strings.h"

struct literal_interface {
    const struct plan *plan;
    bool *keep;
    struct u64_u32_map moved;
    struct u8_list bytes;
    bool invalid;
};

static void keep_string(void *context, struct str_id id) {
    struct literal_interface *fixed = context;
    if (id.value >= fixed->plan->strings.count)
        fixed->invalid = true;
    else
        fixed->keep[id.value] = true;
}

static void retain_code(void *context, struct plan_code *address) {
    struct literal_interface *fixed = context;
    if (!address->len || fixed->invalid)
        return;
    uint64_t key = (uint64_t)address->offset << 32 | address->len;
    bool fresh;
    uint32_t *offset = u64_u32_map_entry(&fixed->moved, key, &fresh);
    if (!fresh) {
        address->offset = *offset;
        return;
    }
    size_t length = plan_code_len(fixed->plan);
    if (address->len > length || address->offset > length - address->len
        || fixed->bytes.count > length - address->len) {
        fixed->invalid = true;
        return;
    }
    struct u8_list body = plan_code_at(fixed->plan, *address);
    *offset = fixed->bytes.count;
    address->offset = *offset;
    EXTEND(&fixed->bytes, body);
    EACH (step, bytecode_instructions(body)) {
        if (!step->ok) {
            fixed->invalid = true;
            return;
        }
        struct generated_operand_list operands = opcode_operands(step->value.op);
        for (uint32_t i = 0; i < operands.count; ++i) {
            if (operands.at[i].kind == GENERATED_OPERAND_STR)
                keep_string(fixed, (struct str_id){(uint32_t)step->value.args.at[i]});
        }
    }
}

static bool private_literal(const struct plan *plan, struct bindings_row binding, bool styles) {
    if (!(styles && binding.kind == BINDING_KIND_STYLE)
        && !bindings_row_is_prop(binding, GENERATED_PROP_ID_TEXT))
        return false;
    if ((uint64_t)binding.expr.offset + binding.expr.len > plan_code_len(plan))
        return false;
    struct bytecode_instruction_bytecode_decode_error_result_list body =
        bytecode_instructions_of(plan_code_at(plan, binding.expr));
    if (body.count != 2 || !body.at[0].ok || !body.at[1].ok || body.at[1].value.op != OPCODE_RETURN)
        return false;
    enum opcode op = body.at[0].value.op;
    return op == OPCODE_STR || op == OPCODE_NUMBER;
}

// Compact the remaining expressions once per original range. A query may still
// refer to the same code or text as the label we removed.
static bool literal_interface(const struct plan *plan, bool styles, struct plan *out, struct slice *error) {
    struct plan fixed = plan_clone(plan);
    EACH (binding, fixed.bindings) {
        if (private_literal(plan, *binding, styles))
            binding->expr = (struct plan_code){};
    }
    struct literal_interface walk = {.plan = plan, .keep = allocate(plan->strings.count * sizeof(bool))};
    plan_each_table_string(&fixed, keep_string, &walk);
    plan_each_code_mut(&fixed, retain_code, &walk);
    if (walk.invalid) {
        *error = TEXT("Invalid code in a drawing plan.");
        return false;
    }
    plan_replace_code(&fixed, walk.bytes);
    for (uint32_t i = 0; i < fixed.strings.count; ++i)
        if (!walk.keep[i])
            fixed.strings.at[i] = TEXT("");
    *out = fixed;
    return true;
}

bool literals_interface(const struct plan *plan, struct plan *out, struct slice *error) {
    return literal_interface(plan, true, out, error);
}

bool literals_text_interface(const struct plan *plan, struct plan *out, struct slice *error) {
    return literal_interface(plan, false, out, error);
}

static void remember_address(void *context, struct plan_code *code) {
    struct plan_code_list *addresses = context;
    PUSH(addresses, *code);
}

static struct plan_code_list addresses(struct plan *plan) {
    struct plan_code_list list = {};
    plan_each_code_mut(plan, remember_address, &list);
    return list;
}

static bool supported(uint32_t select, const struct plan *plan, struct bindings_row binding,
                      struct core_plan_links links) {
    const struct column_link *columns = select & LINKS_CARRIED ? core_plan_links_selected_columns(&links) : nullptr;
    struct support_lower_option rule = columns_rule_of(binding, columns);
    if (!rule.some)
        return false;
    struct code_scan scan = {};
    struct code_value literal;
    struct expression_error error;
    TRY(code_scan_literal(&scan, plan_code_at(plan, binding.expr), &literal, &error));
    struct translate_binding_option result = translate_binding(select, plan, binding, rule.value, literal, links);
    return result.some && (result.value.kind == TRANSLATE_BINDING_TEXT || result.value.kind == TRANSLATE_BINDING_STYLE
                           || result.value.kind == TRANSLATE_BINDING_LINKED || result.value.kind == TRANSLATE_BINDING_CLEAR);
}

bool literals_edit_prepare(uint32_t select, struct plan *before, struct plan *after, struct core_plan_links links,
                           struct literals_edit *out, struct slice *error) {
    struct plan a, b;
    TRY(literals_interface(before, &a, error));
    TRY(literals_interface(after, &b, error));
    if (!u8_list_equal(plan_encode(&a), plan_encode(&b))
        || !plan_code_list_equal(addresses(before), addresses(after))) {
        *error = TEXT("Open this release on the next launch. Its program or addresses changed.");
        return false;
    }
    struct literals_edit edit = {.before = before, .after = after};
    for (uint32_t i = 0; i < before->bindings.count; i++) {
        struct bindings_row old = plan_binding(before, i);
        struct bindings_row next = plan_binding(after, i);
        if (plan_value_option_equal(computed_literal_value(before, old), computed_literal_value(after, next)))
            continue;
        if (!supported(select, before, old, links) || !supported(select, after, next, links)) {
            *error = format("Open this release on the next launch. Binding {} requires a new mount.", i);
            return false;
        }
        u32_set_add(&edit.sites, i);
    }
    *out = edit;
    return true;
}

#endif

// engine/core-plan/src/state/hooks.rs
#if !EXACT_CORE_PRODUCT
static int choice_index(const void *a, const void *b) {
    const struct slice_u32_map_entry *left = a, *right = b;
    return (left->value > right->value) - (left->value < right->value);
}

static void inherit_filters(struct paint_rows *paint, const struct plan *plan, const struct paint_rows *old) {
    if (!old->filters.some)
        return;
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_style(*binding, GENERATED_STYLE_ID_FILTER))
            continue;
        const struct preview_filters *previous = old->filters.value;
        struct preview_filters *next = NEW(struct preview_filters);
        // Mounted choices keep their indices, including a filter whose ink is now missing.
        struct slice_u32_map ordered = slice_u32_map_clone(previous->choices);
        SORT(&ordered, choice_index);
        EACH (choice, ordered) {
            struct plan_value value = plan_value_str(choice->key);
            struct computed_declaration_option decl = paint->parse(plan, *binding, &value);
            struct core_plan_paint_op_option op = {};
            if (decl.some)
                op = core_plan_paint_op_from(decl.value);
            struct core_plan_paint_op invalid = {.kind = CORE_PLAN_PAINT_OP_INVALID_FILTER};
            op_slab_push(&next->ops, op.some ? op.value : invalid);
        }
        next->choices = slice_u32_map_clone(previous->choices);
        paint->filters = (struct preview_filters_box_option){true, next};
        return;
    }
}
#endif

struct literal_write {
    struct slot_id slot;
    struct style_prop_id property;
    struct style_operand_option operand;
};
LIST(literal_writes, struct literal_write);

#if EXACT_ENGINE_DEVELOPMENT
struct design_write {
    struct slot_id slot;
    struct properties_field field;
    struct plan_value_option value;
    struct style_target *style;
    bool subscribed;
};
LIST(design_writes, struct design_write);

MAP(prepared_forms, struct slot_id_u32_pair, struct bound_style *, slot_id_u32_pair_order);
#endif

struct presentation_change {
    struct plan *plan;
    struct core_plan_links links;
    struct operands *styles;
    struct paint_rows *paint;
    struct session_theme_option theme;
    struct modes modes;
    struct dial_reader dials;
    struct u32_slot_id_pair_list mounted, labels;
    struct literal_writes updates;
    struct state_state *state;
    struct u32_option refused;
    uint32_t select;
#if EXACT_ENGINE_DEVELOPMENT
    struct design_writes rows, dynamic;
    struct bool_option datasets;
    struct scene_names_names *names;
    struct slice_list journal;
    struct prepared_forms prepared;
#endif
#if EXACT_POSITIONS
    struct mounted_region *moving;
    struct region_change_option replacement;
#endif
};

static struct modes open_modes(void *context) {
    struct presentation_change *change = context;
    const struct style_unit *styles = change->links.styles;
    return modes_open(change->plan, styles ? styles->parse : nullptr, change->modes.window);
}

static bool refill_all(void *context, uint8_t dial) {
    (void)context;
    (void)dial;
    return true;
}

static void stage_literal(struct presentation_change *change, struct slot_id slot,
                          struct translate_binding value) {
    struct literal_write write = {.slot = slot};
    switch (value.kind) {
    case TRANSLATE_BINDING_TEXT:
        PUSH(&change->labels, {value.text.value, slot});
        return;
    case TRANSLATE_BINDING_STYLE:
        write.property = value.style.id;
        write.operand = (struct style_operand_option){true, {STYLE_OPERAND_VALUE, .value = value.style.value}};
        break;
    case TRANSLATE_BINDING_LINKED:
        write.property = value.linked.first;
        write.operand = (struct style_operand_option){true, {STYLE_OPERAND_VALUE, .value = value.linked.second}};
        break;
    case TRANSLATE_BINDING_CLEAR:
        write.property = value.clear;
        break;
    default:
        return;
    }
    PUSH(&change->updates, write);
}

#if EXACT_POSITIONS
static struct positions *moving_positions(struct presentation_change *change) {
    if (!change->state || !change->state->region.some)
        return nullptr;
    struct mounted_region *region = &change->state->region.value;
    if (!region->rows.some || region->rows.value.second.kind != ANY_CORE_PLAN_ROWS_ROWS)
        return nullptr;
    struct core_plan_rows_rows *rows = region->rows.value.second.at;
    if (!rows->column)
        return nullptr;
    change->moving = region;
    return &rows->column->base;
}
#endif

#if EXACT_POSITIONS || EXACT_ENGINE_DEVELOPMENT
static bool publish_row(void *context, struct properties_field field, struct core_turn *turn,
                        struct slot_id slot, const struct plan_value *value, struct core_fault *error) {
    struct presentation_change *change = context;
    const struct column_link *columns = change->select & LINKS_CARRIED
                                            ? core_plan_links_selected_columns(&change->links) : nullptr;
    const struct description_margins *descriptions =
        change->state->region.some ? change->state->region.value.descriptions : nullptr;
    return field_repeated(change->plan, columns, change->styles, change->theme.some ? &change->theme.value : nullptr,
                          descriptions, &change->refused, field, turn, slot, value, error);
}
#endif

#if EXACT_POSITIONS
static bool replace_positions(struct presentation_change *change, struct core_turn *turn, struct core_fault *error) {
    struct mounted_region *region = change->moving;
    struct rows_program program = rows_program_new(change->state, region->rows.value.first,
                                                   mounted_region_program(region), region->positions, publish_row, change);
    struct image image = image_new(change->select, change->state, (struct size_plan_value_map){});
    struct region_change_size_pair replacement;
    struct rows_failure failure;
    if (!mounted_region_render_whole(region, change->plan, &program, &image, (struct slice_u32_plan_value_map_map){},
                                     turn, nullptr, publish_row, change, &replacement, &failure)) {
        *error = failure.kind == ROWS_FAILURE_FAULT ? failure.fault : (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    change->replacement = (struct region_change_option){true, replacement.first};
    return true;
}
#endif

#if EXACT_ENGINE_DEVELOPMENT
static bool stage_dynamic(struct presentation_change *change, struct state_session *session,
                          struct slot_id slot, uint32_t id, const struct instances_context_plan_value *ctx,
                          const struct nodes_row *node, uint32_t index, struct bindings_row binding,
                          struct support_lower rule, struct slice *error) {
    const struct plan *plan = change->plan;
    struct style_prop_id_option property = support_lower_style(rule);
    bool filter = bindings_row_is_style(binding, GENERATED_STYLE_ID_FILTER);
    if (filter || paint_rotates(binding)
        || (property.some && (property.value.value == STYLE_PROP_ID_DISPLAY.value
                              || style_prop_id_grid_template(property.value)))) {
        // Keep the mounted choice. Its caller or item context may no longer be available.
        if (filter && change->paint) {
            struct reader_projection reader = core_session_reader(&session->core);
            struct text_node_option row = reader_projection_get(&reader, slot);
            struct u32_option choice = row.some ? properties_properties_style_choice(&row.value.properties, binding.id)
                                                : (struct u32_option){};
            if (choice.some && paint_rows_invalid_mounted_filter(change->paint, plan, id, choice.value)) {
                *error = TEXT("The mounted filter no longer resolves. Restore its colour or change the filter.");
                return false;
            }
        }
        return true;
    }
    struct properties_field_option field = support_lower_field(rule, binding.written);
    if (!field.some || !change->links.run || !change->state)
        return true;
    if (change->state->region.some) {
        const struct instances_instances_plan_value *rows =
            state_session_instances(session, &change->state->region.value, slot);
        struct properties_field cached = regions_computed_field(binding.id, field.value);
        EACH_BACK (entry, instances_instances_plan_value_fields(rows, slot)) {
            if (properties_field_equal(entry->first, cached)) {
                PUSH(&change->rows, {.slot = slot, .field = cached, .value = plan_value_option_clone(entry->second)});
                return true;
            }
        }
    }
    struct core_eval_step_list body;
    TRY(change->links.body.lower(plan_code_at(plan, binding.expr), &body, error));
    struct image image = image_new(change->select, change->state, (struct size_plan_value_map){});
    if (ctx)
        image.context = instances_context_plan_value_clone(ctx);
    struct core_eval_scope scope = image_as_core_eval_scope(change->select, &image);
    struct trap trap = {};
    struct design_write write = {.slot = slot, .field = field.value, .value.some = true};
    if (!change->links.run(body, plan, &scope, &write.value.value, &trap)) {
        if (!trap_refused(&trap) || !properties_field_unsets_on_refusal(field.value)) {
            struct builder description = {};
            trap_debug(&description, &trap);
            *error = format("binding {}: {}", index, description);
            return false;
        }
        write.value = (struct plan_value_option){};
    }
    bool paint = field.value.kind == PROPERTIES_FIELD_HOST_STYLE;
    if ((change->select & BOUND_STYLE) && (paint || field.value.kind == PROPERTIES_FIELD_STYLE)
        && !core_session_declaration(&session->core, slot).some) {
        struct computed_mounted at = {node, &change->datasets};
        struct bound_style *forms;
        TRY(mount_prepare_style(&change->links, plan, binding, paint, at, &forms, error));
        write.style = BOX(((struct style_target){slot, field.value, forms, slot.slot + 1, index}));
        write.subscribed = image.reads.count != 0;
    } else if (change->theme.some && write.value.some) {
        write.value.value = session_theme_themed(&change->theme.value, plan, field.value, write.value.value);
    }
    PUSH(&change->dynamic, write);
    return true;
}

static bool publish_dynamic(struct presentation_change *change, struct core_turn *turn, struct core_fault *error) {
    const struct column_link *columns = change->select & LINKS_CARRIED
                                            ? core_plan_links_selected_columns(&change->links) : nullptr;
    EACH (row, change->rows) {
        const struct plan_value *value = row->value.some ? &row->value.value : nullptr;
        TRY(publish_row(change, row->field, turn, row->slot, value, error));
    }
    EACH (write, change->dynamic) {
        const struct plan_value *value = write->value.some ? &write->value.value : nullptr;
        const struct style_target *style = write->style;
        if (style) {
            TRY(style_target_publish(style, change->plan, change->paint, turn, value,
                                     &change->journal, &change->refused, error));
            if (write->subscribed) {
                struct slot_id_u32_pair key = {write->slot, style->fifth};
                prepared_forms_put(&change->prepared, key, style->third);
            }
        } else {
            TRY(field_publish(change->plan, columns, write->field, turn, change->names,
                              write->slot, value, nullptr, error));
        }
    }
    return true;
}

static void install_forms(struct presentation_change *change) {
    if (!change->prepared.count)
        return;
    EACH (binding, change->state->graph.bindings) {
        if (binding->target.kind != DESTINATION_STYLE)
            continue;
        struct style_target *style = binding->target.style;
        struct slot_id_u32_pair key = {style->first, style->fifth};
        struct bound_style *forms;
        if (prepared_forms_remove(&change->prepared, key, &forms))
            style->third = forms;
    }
}
#endif

static bool publish_change(void *context, struct core_turn *turn, struct core_fault *error) {
    struct presentation_change *change = context;
    if (change->styles)
        turn->baked = change->styles->values(change->styles->self);
    TRY(core_turn_set_modes(turn, change->modes, error));
    EACH (item, change->mounted) {
        struct slot_id slot = item->second;
        struct u32_u8_pair_option read = {};
        if (change->dials.call)
            read = change->dials.call(change->dials.context, slot.slot, (struct u32_option){true, item->first});
        TRY(core_turn_set_dial_paint(turn, slot, read.some ? read.value.second : 0, error));
        bool active = change->paint && paint_rows_reads_body(change->paint, change->plan, item->first);
        TRY(core_turn_set_body_paint(turn, slot, active, error));
    }
    EACH (item, change->labels) {
        struct slice text = plan_str(change->plan, (struct str_id){item->first});
        TRY(core_turn_set_text(turn, item->second, text, error));
    }
    EACH (item, change->updates)
        TRY(core_turn_set_style_value(turn, item->slot, item->property, item->operand, error));
#if EXACT_ENGINE_DEVELOPMENT
    TRY(publish_dynamic(change, turn, error));
#endif
#if EXACT_POSITIONS
    if (change->moving)
        TRY(replace_positions(change, turn, error));
#endif
    return true;
}

static bool collect_change(struct presentation_change *change, struct state_session *session,
                           const struct u32_set *changed, struct slot_id_list roots, struct u32_list order,
                           struct slice *error) {
    uint32_t select = change->select;
    const struct column_link *columns =
        select & LINKS_CARRIED ? core_plan_links_selected_columns(&change->links) : nullptr;
#if !EXACT_ENGINE_DEVELOPMENT
    (void)error;
#endif
#if EXACT_POSITIONS
    struct positions *moving = moving_positions(change);
#endif
    struct reader_projection reader = core_session_reader(&session->core);
    EACH (entry, hooks_preorder(&reader, roots)) {
        struct slot_id slot = entry->second;
#if EXACT_POSITIONS
        if (moving && slot.slot - moving->first < moving->values->count)
            continue;
#endif
        struct u32_instances_context_plan_value_ref_pair_option site = state_session_mounted_context(session, slot);
        uint32_t id;
        if (site.some)
            id = site.value.first;
        else if (!change->state && !slot.generation && slot.slot < order.count)
            id = order.at[slot.slot];
        else
            continue;
        if (select & MOUNTED_STYLE)
            PUSH(&change->mounted, {id, slot});
        struct nodes_row node = plan_node(change->plan, id);
        EACH (index, bindings_range_iter(node.bindings)) {
            struct bindings_row binding = plan_binding(change->plan, *index);
            if (changed ? !u32_set_has(*changed, *index) : binding.kind != BINDING_KIND_STYLE)
                continue;
            struct support_lower_option rule = columns_rule_of(binding, columns);
            if (!rule.some && slice_is(change->plan->surface, "terminal"))
                rule = terminal_lookup(style_selection_binding_name(binding));
            if (!rule.some)
                continue;
            struct code_scan scan = {};
            struct code_value literal;
            struct expression_error failure;
            if (code_scan_literal(&scan, plan_code_at(change->plan, binding.expr), &literal, &failure)) {
                struct translate_binding_option result =
                    translate_binding(select, change->plan, binding, rule.value, literal, change->links);
                if (result.some)
                    stage_literal(change, slot, result.value);
                continue;
            }
#if EXACT_ENGINE_DEVELOPMENT
            const struct instances_context_plan_value *ctx = site.some ? site.value.second : nullptr;
            TRY(stage_dynamic(change, session, slot, id, ctx, &node, *index, binding, rule.value, error));
#endif
        }
    }
    return true;
}

static bool republish(uint32_t select, struct state_session *self, struct plan *plan,
                      struct core_plan_links links, struct slot_id_list roots,
                      const struct u32_set *changed, struct slice *error) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    struct presentation_change change = {.plan = plan, .links = links, .state = state, .select = select};
#if EXACT_ENGINE_DEVELOPMENT
    change.names = &self->mounted.names;
#endif
    if (select & MOUNTED_STYLE)
        change.styles = baked_mount_operands(plan, links, state != nullptr);
    if (change.styles)
        change.paint = change.styles->paint(change.styles->self);
#if !EXACT_CORE_PRODUCT
    if (change.paint && self->styles) {
        struct paint_rows *old = self->styles->paint(self->styles->self);
        if (old)
            inherit_filters(change.paint, plan, old);
    }
#endif
    bool link_body = change.paint && change.paint->link_body;
    struct u32_list order = {};
    if (!state || link_body || plan_has_dials(plan))
        order = translate_mount_order(plan, links.regions);
    change.dials = dials_readers(plan, &links, change.paint, order);
    change.theme = session_theme_of(&links, plan);
    TRY(collect_change(&change, self, changed, roots, order, error));

    const struct modes *shown = core_session_modes(&self->core);
    change.modes.window = shown->window;
    change.modes = theme_in_batch_modes(&links, plan, open_modes, &change);
    struct inks *inks = inks_of(plan, &links);
    if (inks && change.modes.dials.count == shown->dials.count) {
        change.modes.dials = u64_list_clone(shown->dials);
        inks_fill(inks, &change.modes, refill_all, nullptr);
    }
    struct core_verdict verdict;
    if (!core_session_turn_unit(&self->core, publish_change, &change, &verdict)) {
#if EXACT_POSITIONS || EXACT_ENGINE_DEVELOPMENT
        if (change.refused.some) {
            *error = field_style_refusal(plan, change.refused.value);
            return false;
        }
#endif
        struct builder message = {};
        put(&message, TEXT("replace_design_plan refused: "));
        core_verdict_debug(&message, verdict);
        *error = built(&message);
        return false;
    }
#if EXACT_ENGINE_DEVELOPMENT
    EXTEND(&self->journal, change.journal);
#endif
    if (link_body)
        change.paint->link_body(change.paint, plan, &self->core, order);
    else if (select & MOUNTED_STYLE)
        core_session_clear_body_paint(&self->core);
    if (select & MOUNTED_STYLE) {
        core_session_link_dial_paint(&self->core, change.dials.call, change.dials.context);
        self->styles = change.styles;
    }
    self->plan = plan;
    dials_refill(self->styles, &self->core);
    if (state) {
#if EXACT_ENGINE_DEVELOPMENT
        install_forms(&change);
#endif
        state->theme = change.theme;
        state->dials = inks;
        if (state->region.some) {
#if EXACT_POSITIONS
            if (change.replacement.some)
                mounted_region_install_region(&state->region.value, change.replacement.value);
#endif
            state->region.value.reads.parts = (struct siblings_part_plan_value_list){};
        }
    }
    return true;
}

#if EXACT_CANVAS_DRAW
bool state_session_apply_presentation(bool data, uint32_t select, struct state_session *self,
                                      struct literals_edit edit, struct core_plan_links links,
                                      struct slot_id_list roots, struct slice *error) {
    (void)data;
    if (edit.before != self->plan) {
        *error = TEXT("Prepare this edit against the current release.");
        return false;
    }
    return republish(select, self, edit.after, links, roots, &edit.sites, error);
}
#endif

#if EXACT_ENGINE_DEVELOPMENT
bool state_session_replace_design_plan(bool data, uint32_t select, struct state_session *self,
                                       struct plan *plan, struct core_plan_links links,
                                       struct slot_id_list roots, struct slice *error) {
    (void)data;
    struct plan *live = plan_with_design(self->plan, plan);
    if (!live) {
        *error = TEXT("the app structure changed; reload before editing a token");
        return false;
    }
    return republish(select, self, live, links, roots, nullptr, error);
}
#endif
#endif
