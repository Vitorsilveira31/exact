// contract/lower/src/termination.rs
#include "lower.h"

static struct lower_values_value termination_pass_join_shape(struct termination_pass *self,
                                                             struct lower_values_value a,
                                                             struct lower_values_value b, size_t *remaining);

// termination.rs:872-918
void termination_pass_requests(struct termination_pass *self) {
    const struct plan *plan = self->plan;
    size_t next_page = 0;
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        const struct resources_row *row = &plan->resources.at[i];
        uint32_t id = i;
        termination_pass_visit_body(self, COVERAGE_KIND_RESOURCE, id);
        struct lower_code_scope scope = {};
        size_t steps = ZERO;
        size_t instances = ONE;
        struct plan_code_plan_code_pair_option each = plan_resource_each(plan, row);
        if (each.some) {
            struct u32_list arguments = args_range_iter(row->each);
            for (uint32_t k = 0; k < arguments.count && k < 2; k++)
                termination_pass_visit_body(self, COVERAGE_KIND_ARGUMENT, arguments.at[k]);
            struct evaluation subject = termination_pass_evaluate(self, each.value.first, scope);
            instances = subject.value.size;
            scope.member = (struct u32_lower_values_value_pair_option){
                true, {id, termination_pass_element(self, subject.value)}};
            struct evaluation key = termination_pass_evaluate(self, each.value.second, scope);
            steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, subject.steps, key.steps);
            // The runner gathers one value per member position, including
            // repeated keys. A reply changes the item, not that count.
            values_graph_link(&self->graph, self->resources.at[i].size, instances,
                              (struct termination_input){TERMINATION_INPUT_REPLY, .reply = id});
        }
        if (next_page < plan->resource_pages.count && plan->resource_pages.at[next_page].resource == id) {
            const struct resource_pages_row *page = &plan->resource_pages.at[next_page++];
            struct evaluation key = termination_pass_evaluate(self, page->query_key_expr, scope);
            struct lower_values_value reply = termination_pass_element(self, self->resources.at[i]);
            struct lower_values_value token = termination_pass_unknown(
                self, (struct values_form){VALUES_FORM_TYPED, .typed = page->cursor_ty},
                (struct termination_input){TERMINATION_INPUT_REPLY, .reply = id});
            struct lower_values_value cursor = termination_pass_option(self, token);
            scope.member = (struct u32_lower_values_value_pair_option){true, {id, cursor}};
            struct size_option previous_cursor = {true, termination_pass_save(self, cursor)};
            struct lower_code_scope next_scope = scope;
            next_scope.member = (struct u32_lower_values_value_pair_option){true, {id, reply}};
            next_scope.previous_cursor = previous_cursor;
            struct evaluation next = termination_pass_evaluate(self, page->next_expr, next_scope);
            termination_pass_visit_expression(self, COVERAGE_KIND_PAGES, (uint64_t)i * 2);
            termination_pass_visit_expression(self, COVERAGE_KIND_PAGES, (uint64_t)i * 2 + 1);
            steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, key.steps, next.steps);
        }
        struct u32_list arguments = {};
        EACH (arg, args_range_iter(row->args))
            PUSH(&arguments, *arg);
        EACH (arg, args_range_iter(row->gate))
            PUSH(&arguments, *arg);
        size_t args = termination_pass_argument_steps(self, arguments, scope);
        steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, steps, args);
        PUSH(&self->sites, ((struct termination_site_size_size_triple){
                               {TERMINATION_SITE_RESOURCE, .resource = id}, steps, instances}));
    }
}

// termination.rs:920-938
size_t termination_pass_bindings(struct termination_pass *self, struct bindings_range range,
                                 struct code_frame_list frames) {
    if (!self->render_bindings)
        return ZERO;
    size_t steps = ZERO;
    EACH (binding, bindings_range_iter(range)) {
        termination_pass_visit_body(self, COVERAGE_KIND_BINDING, *binding);
        values_graph_count(&self->graph, 1);
        struct evaluation evaluation = termination_pass_evaluate(
            self, plan_binding(self->plan, *binding).expr, (struct lower_code_scope){.frames = frames});
        steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, steps, evaluation.steps);
    }
    return steps;
}

// termination.rs:940-949
size_t termination_pass_callback_steps(struct termination_pass *self, size_t length, size_t per_item) {
    return values_graph_pair(&self->graph, VALUES_OP_PRODUCT, length, per_item);
}

// termination.rs:951-971
void termination_pass_record_write(struct termination_pass *self, uint32_t slot,
                                   struct lower_values_value value) {
    if (plan_list_maximum(self->plan, plan_slot(self->plan, slot)->ty).some)
        return;
    if (self->collecting_writer_shapes) {
        struct termination_slot *row = &self->slots.at[slot];
        if (!row->external.some) {
            struct lower_values_value_option written = row->writer_shape;
            row->writer_shape = (struct lower_values_value_option){
                true, written.some ? termination_pass_join(self, written.value, value) : value};
        }
        return;
    }
    struct termination_slot *row = &self->slots.at[slot];
    // A map or filter over the same slot has its incoming length as
    // its upper bound. That writer cannot raise the invariant.
    if (value.size != row->value.size)
        row->writes = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, row->writes, value.size);
}

// termination.rs:973-975
struct lower_values_value termination_pass_slot(const struct termination_pass *self, uint32_t slot) {
    return self->slots.at[slot].value;
}

// termination.rs:977-984
struct lower_values_value termination_pass_resource(struct termination_pass *self, uint32_t resource) {
    return self->resources.at[resource];
}

// termination.rs:986-1001
struct lower_values_value termination_pass_parameter(struct termination_pass *self, struct u32_option action,
                                                     uint16_t index) {
    if (!action.some)
        return termination_pass_opaque(self, (struct termination_input){TERMINATION_INPUT_PLAN_VALUE});
    struct values_form form = {VALUES_FORM_UNKNOWN};
    struct u32_list params = params_range_iter(plan_action(self->plan, action.value)->params);
    if (index < params.count)
        form = (struct values_form){VALUES_FORM_TYPED, .typed = plan_param(self->plan, params.at[index])->ty};
    return termination_pass_unknown(
        self, form,
        (struct termination_input){TERMINATION_INPUT_PARAMETER, .parameter = {action.value, index}});
}

// termination.rs:1003-1015
struct lower_values_value termination_pass_unknown(struct termination_pass *self, struct values_form form,
                                                   struct termination_input input) {
    struct u32_option maximum = {};
    if (form.kind == VALUES_FORM_TYPED)
        maximum = plan_list_maximum(self->plan, form.typed);
    size_t size = maximum.some ? values_graph_number(&self->graph, maximum.value)
                               : values_graph_input(&self->graph, input);
    struct lower_values_value value = lower_values_value_measured(size, form, input);
    termination_pass_note_length(self, value);
    return value;
}

// termination.rs:1017-1019
struct lower_values_value termination_pass_opaque(struct termination_pass *self,
                                                  struct termination_input input) {
    return termination_pass_unknown(self, (struct values_form){VALUES_FORM_UNKNOWN}, input);
}

// termination.rs:1021-1023
struct lower_values_value termination_pass_other(const struct termination_pass *self) {
    (void)self;
    return lower_values_value_measured(ZERO, (struct values_form){VALUES_FORM_OTHER},
                                       (struct termination_input){TERMINATION_INPUT_PLAN_VALUE});
}

// termination.rs:1025-1031
struct lower_values_value termination_pass_number(struct termination_pass *self, double value) {
    double ceiling = ceil(value);
    uint64_t whole = ceiling > 0 ? (ceiling >= 18446744073709551616.0 ? UINT64_MAX : (uint64_t)ceiling) : 0;
    size_t size = values_graph_number(&self->graph, whole);
    struct lower_values_value result =
        lower_values_value_measured(size, (struct values_form){VALUES_FORM_NUMBER},
                                    (struct termination_input){TERMINATION_INPUT_PLAN_VALUE});
    result.literal = (struct values_literal){.kind = VALUES_LITERAL_NUMBER, .number = value};
    return result;
}

// termination.rs:1033-1043
struct lower_values_value termination_pass_text(struct termination_pass *self, struct str_id id) {
    bool fresh;
    size_t *size = str_id_size_map_entry(&self->text_sizes, id, &fresh);
    if (fresh) {
        struct slice text = plan_str(self->plan, id);
        values_graph_count(&self->graph, text.length);
        *size = values_graph_number(&self->graph, utf16_length(text));
    }
    struct lower_values_value result =
        lower_values_value_measured(*size, (struct values_form){VALUES_FORM_TEXT},
                                    (struct termination_input){TERMINATION_INPUT_PLAN_VALUE});
    result.literal = (struct values_literal){.kind = VALUES_LITERAL_TEXT, .text = id};
    return result;
}

// termination.rs:1045-1050
size_t termination_pass_save(struct termination_pass *self, struct lower_values_value value) {
    values_graph_count(&self->graph, 1);
    size_t i = self->values.count;
    PUSH(&self->values, value);
    return i;
}

// termination.rs:1052-1054
struct lower_values_value termination_pass_list(struct termination_pass *self, size_t size,
                                                struct lower_values_value value,
                                                struct termination_input input) {
    return lower_values_value_measured(
        size, (struct values_form){VALUES_FORM_LIST, .list = termination_pass_save(self, value)}, input);
}

// termination.rs:1056-1058
struct lower_values_value termination_pass_option(struct termination_pass *self,
                                                  struct lower_values_value value) {
    return lower_values_value_measured(
        value.size, (struct values_form){VALUES_FORM_OPTION, .option = termination_pass_save(self, value)},
        value.input);
}

// termination.rs:1060-1069
struct lower_values_value termination_pass_record(struct termination_pass *self,
                                                  struct lower_values_value_list fields) {
    size_t offset = self->values.count;
    values_graph_count(&self->graph, fields.count);
    struct termination_input input = {TERMINATION_INPUT_PLAN_VALUE};
    EACH (field, fields)
        input = values_prefer(input, field->input);
    EXTEND(&self->values, fields);
    return termination_pass_unknown(
        self, (struct values_form){VALUES_FORM_RECORD, .record = {offset, fields.count}}, input);
}

// termination.rs:1071-1085
struct lower_values_value termination_pass_project(struct termination_pass *self,
                                                   struct lower_values_value value, struct values_form form) {
    if (form.kind == VALUES_FORM_TYPED) {
        struct u32_option maximum = plan_list_maximum(self->plan, form.typed);
        if (maximum.some)
            return lower_values_value_measured(values_graph_number(&self->graph, maximum.value), form,
                                               value.input);
    }
    size_t size = values_graph_project(&self->graph, value.size, value.input);
    struct lower_values_value projected = lower_values_value_measured(size, form, value.input);
    termination_pass_note_length(self, projected);
    return projected;
}

// termination.rs:1087-1091
void termination_pass_note_length(struct termination_pass *self, struct lower_values_value value) {
    if (value.form.kind == VALUES_FORM_TYPED
        && plan_type(self->plan, value.form.typed)->kind == TYPE_KIND_LIST)
        values_graph_list_length(&self->graph, value.size);
}

// termination.rs:1093-1109
struct lower_values_value termination_pass_field(struct termination_pass *self,
                                                 struct lower_values_value value, size_t index) {
    if (value.form.kind == VALUES_FORM_RECORD && index < value.form.record.second)
        return self->values.at[value.form.record.first + index];
    if (value.form.kind != VALUES_FORM_TYPED)
        return termination_pass_project(self, value, (struct values_form){VALUES_FORM_UNKNOWN});
    uint32_t ty = value.form.typed;
    struct u32_list ids = fields_range_iter(plan_type(self->plan, ty)->fields);
    const struct fields_row *field = index < ids.count ? plan_field(self->plan, ids.at[index]) : nullptr;
    if (field) {
        struct lower_values_value_option routed = termination_pass_routed(self, ty, field);
        if (routed.some)
            return routed.value;
        struct lower_values_value_option sampled = termination_pass_sampled(self, value.input, field);
        if (sampled.some)
            return sampled.value;
    }
    return termination_pass_project(self, value,
                                    field ? (struct values_form){VALUES_FORM_TYPED, .typed = field->ty}
                                          : (struct values_form){VALUES_FORM_UNKNOWN});
}

// termination.rs:1113-1124
// A list of the viewport: at most two kinds of pointer, and the four segments a host samples.
// Of the rows of a list, those on the screen: each takes a line of its pixels.
struct lower_values_value_option termination_pass_sampled(struct termination_pass *self,
                                                          struct termination_input of,
                                                          const struct fields_row *field) {
    if (of.kind != TERMINATION_INPUT_REPLY)
        return (struct lower_values_value_option){};
    struct slice source = plan_str(self->plan, self->plan->resources.at[of.reply].source);
    struct slice name = plan_str(self->plan, field->name);
    uint64_t most;
    if (slice_is(source, "exactViewport") && slice_is(name, "anyPointer"))
        most = 2;
    else if (slice_is(source, "exactViewport") && slice_is(name, "segments"))
        most = 4;
    else if (slice_is(source, "exactGeometry") && slice_is(name, "visibleKeys"))
        most = 4096;
    else
        return (struct lower_values_value_option){};
    size_t size = values_graph_number(&self->graph, most);
    return (struct lower_values_value_option){
        true,
        lower_values_value_measured(size, (struct values_form){VALUES_FORM_TYPED, .typed = field->ty}, of)};
}

// termination.rs:1127-1140
// The router's `tabs`, each named by a route, or the visits in one of them.
struct lower_values_value_option termination_pass_routed(struct termination_pass *self, uint32_t of,
                                                         const struct fields_row *field) {
    const struct plan *plan = self->plan;
    if (!plan->router.some)
        return (struct lower_values_value_option){};
    uint32_t router = plan_slot(plan, plan->router.value)->ty;
    const struct fields_row *tabs = nullptr;
    EACH (id, fields_range_iter(plan_type(plan, router)->fields)) {
        const struct fields_row *candidate = plan_field(plan, *id);
        if (slice_is(plan_str(plan, candidate->name), "tabs")) {
            tabs = candidate;
            break;
        }
    }
    if (!tabs)
        return (struct lower_values_value_option){};
    struct slice name = plan_str(plan, field->name);
    if (slice_is(name, "tabs") && of == router) {
        size_t most = values_graph_number(&self->graph, plan->routes.count);
        return (struct lower_values_value_option){
            true,
            lower_values_value_measured(most, (struct values_form){VALUES_FORM_TYPED, .typed = field->ty},
                                        (struct termination_input){TERMINATION_INPUT_ROUTE})};
    }
    struct u32_option elem = plan_type(plan, tabs->ty)->elem;
    if (slice_is(name, "stack") && elem.some && elem.value == of)
        return (struct lower_values_value_option){true, termination_pass_visits(self)};
    return (struct lower_values_value_option){};
}

// termination.rs:1143-1147
// The visits of a stack.
struct lower_values_value termination_pass_visits(struct termination_pass *self) {
    size_t size = values_graph_input(&self->graph, (struct termination_input){TERMINATION_INPUT_ROUTE_STACK});
    struct lower_values_value entry =
        termination_pass_opaque(self, (struct termination_input){TERMINATION_INPUT_ROUTE});
    return termination_pass_list(self, size, entry,
                                 (struct termination_input){TERMINATION_INPUT_ROUTE_STACK});
}

// termination.rs:1149-1158
struct lower_values_value termination_pass_element(struct termination_pass *self,
                                                   struct lower_values_value value) {
    if (value.form.kind == VALUES_FORM_LIST)
        return self->values.at[value.form.list];
    if (value.form.kind == VALUES_FORM_OPTION)
        return self->values.at[value.form.option];
    if (value.form.kind == VALUES_FORM_TYPED) {
        struct u32_option elem = plan_type(self->plan, value.form.typed)->elem;
        return termination_pass_project(self, value,
                                        elem.some
                                            ? (struct values_form){VALUES_FORM_TYPED, .typed = elem.value}
                                            : (struct values_form){VALUES_FORM_UNKNOWN});
    }
    return termination_pass_project(self, value, (struct values_form){VALUES_FORM_UNKNOWN});
}

// termination.rs:1160-1162
struct lower_values_value termination_pass_join(struct termination_pass *self, struct lower_values_value a,
                                                struct lower_values_value b) {
    size_t remaining = 64;
    return termination_pass_join_shape(self, a, b, &remaining);
}

// termination.rs:1164-1215
static struct lower_values_value termination_pass_join_shape(struct termination_pass *self,
                                                             struct lower_values_value a,
                                                             struct lower_values_value b, size_t *remaining) {
    values_graph_count(&self->graph, 1);
    if (a.form.kind == VALUES_FORM_EMPTY_ITEM || a.form.kind == VALUES_FORM_ABSENT)
        return b;
    if (b.form.kind == VALUES_FORM_EMPTY_ITEM || b.form.kind == VALUES_FORM_ABSENT)
        return a;
    struct values_form form;
    if (lower_values_value_nonnegative(a) && lower_values_value_nonnegative(b)) {
        form = (struct values_form){VALUES_FORM_NONNEGATIVE};
    } else if (values_form_equal(a.form, b.form)) {
        form = a.form;
    } else {
        struct lower_values_value opened_a = termination_pass_opened(self, a, b.form, *remaining);
        struct lower_values_value opened_b = termination_pass_opened(self, b, a.form, *remaining);
        if (opened_a.form.kind == VALUES_FORM_LIST && opened_b.form.kind == VALUES_FORM_LIST
            && *remaining > 0) {
            *remaining -= 1;
            struct lower_values_value item = termination_pass_join_shape(
                self, self->values.at[opened_a.form.list], self->values.at[opened_b.form.list], remaining);
            form = (struct values_form){VALUES_FORM_LIST, .list = termination_pass_save(self, item)};
        } else if (opened_a.form.kind == VALUES_FORM_RECORD && opened_b.form.kind == VALUES_FORM_RECORD
                   && opened_a.form.record.second == opened_b.form.record.second
                   && opened_a.form.record.second <= *remaining) {
            size_t n = opened_a.form.record.second;
            *remaining -= n;
            struct lower_values_value_list fields = {};
            for (size_t i = 0; i < n; i++) {
                struct lower_values_value item =
                    termination_pass_join_shape(self, self->values.at[opened_a.form.record.first + i],
                                                self->values.at[opened_b.form.record.first + i], remaining);
                PUSH(&fields, item);
            }
            form = termination_pass_record(self, fields).form;
        } else {
            struct type_kind_option kind_a = termination_pass_kind(self, opened_a);
            struct type_kind_option kind_b = termination_pass_kind(self, opened_b);
            bool same = kind_a.some == kind_b.some && (!kind_a.some || kind_a.value == kind_b.value);
            form = (struct values_form){VALUES_FORM_UNKNOWN};
            if (same && kind_a.some && kind_a.value == TYPE_KIND_STRING)
                form = (struct values_form){VALUES_FORM_TEXT};
            else if (same && kind_a.some && kind_a.value == TYPE_KIND_NUMBER)
                form = (struct values_form){VALUES_FORM_NUMBER};
        }
    }
    size_t size = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, a.size, b.size);
    struct termination_input input = values_prefer(a.input, b.input);
    struct values_literal literal = values_literal_equal(a.literal, b.literal)
                                        ? a.literal
                                        : (struct values_literal){.kind = VALUES_LITERAL_OTHER};
    return (struct lower_values_value){.size = size, .form = form, .input = input, .literal = literal};
}

// termination.rs:1219-1239
// `value` in the form of `beside`, which is written out, as in `rows.find(…) ?? Row(…)`.
// A value of a declared type then keeps the maximum of each list in it.
struct lower_values_value termination_pass_opened(struct termination_pass *self,
                                                  struct lower_values_value value, struct values_form beside,
                                                  size_t remaining) {
    if (value.form.kind != VALUES_FORM_TYPED)
        return value;
    const struct types_row *row = plan_type(self->plan, value.form.typed);
    if (beside.kind == VALUES_FORM_RECORD && row->kind == TYPE_KIND_RECORD
        && beside.record.second == row->fields.len && beside.record.second <= remaining) {
        struct lower_values_value_list fields = {};
        for (size_t i = 0; i < beside.record.second; i++) {
            struct lower_values_value item = termination_pass_field(self, value, i);
            PUSH(&fields, item);
        }
        return termination_pass_record(self, fields);
    }
    if (beside.kind == VALUES_FORM_LIST && row->kind == TYPE_KIND_LIST) {
        struct lower_values_value item = termination_pass_element(self, value);
        return termination_pass_list(self, value.size, item, value.input);
    }
    return value;
}

// termination.rs:1241-1248
struct type_kind_option termination_pass_kind(const struct termination_pass *self,
                                              struct lower_values_value value) {
    switch (value.form.kind) {
    case VALUES_FORM_TYPED:
        return (struct type_kind_option){true, plan_type(self->plan, value.form.typed)->kind};
    case VALUES_FORM_NUMBER:
    case VALUES_FORM_NONNEGATIVE:
        return (struct type_kind_option){true, TYPE_KIND_NUMBER};
    case VALUES_FORM_TEXT:
        return (struct type_kind_option){true, TYPE_KIND_STRING};
    default:
        return (struct type_kind_option){};
    }
}
