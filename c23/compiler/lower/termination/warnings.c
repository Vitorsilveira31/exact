// contract/lower/src/termination/warnings.rs
#include "../lower.h"

#define INCOMPLETE_REMEDY                                                                                    \
    TEXT(" This is a fault in the analysis, not in the app. Report this diagnostic with its source "         \
         "location.")
#define VISITS_REMEDY                                                                                        \
    TEXT(" If the app itself loops over `stack(nav)`, cap it, for example `stack(nav).slice(-20)`.")
#define BOUNDED_STATE                                                                                        \
    TEXT(" Or declare a bounded list type on the state slot, for example `state items: Item[256] = ...`.")

static void warnings_append_for(const struct plan *plan, const struct types_checked *checked,
                                const struct sites *mapped, struct lower_error_list *warnings);
static bool warnings_web_counts(const struct plan *plan, struct termination_site site);
static struct slice_option warnings_at_rows(const struct plan *plan, struct termination_input_list inputs,
                                            uint64_t rows);
static struct slice warnings_repeated_note(struct slice derive);

// A warning is listed once for each span and text: the key of the sets that drop repeats.
struct warnings_key {
    struct syntax_span span;
    struct slice text;
};
static int warnings_key_order(const void *a, const void *b) {
    const struct warnings_key *x = a, *y = b;
    int order = syntax_span_compare(x->span, y->span);
    return order ? order : slice_compare(x->text, y->text);
}
SET(warnings_key_set, struct warnings_key, warnings_key_order);

// Where a finding is reported: the site it belongs to, and the callback that receives it.
struct warnings_emitter {
    void (*warn)(void *context, struct termination_site, struct warnings_finding);
    void *context;
    struct visits *visits;
    struct termination_site site;
    struct syntax_span span;
    struct slice name;
};

static void warnings_emit(struct warnings_emitter *e, struct slice id, struct slice message,
                          struct warnings_cause_list causes, struct warnings_stop_option stop) {
    visits_count(e->visits, message.length);
    struct lower_error error = {id, message, e->span};
    e->warn(e->context, e->site, (struct warnings_finding){error, e->name, causes, stop});
}

// warnings.rs:51-64
struct warnings_cause warnings_cause(const struct plan *plan, struct termination_input input,
                                     struct remedies remedies, struct u64_option rows) {
    struct slice_list advice = input.kind == TERMINATION_INPUT_ROUTE_STACK
                                   ? LIST_OF(struct slice_list, OUTLET_VISITS, VISITS_REMEDY)
                                   : warnings_suggestions(remedies, rows);
    if (remedies_contains(remedies, REMEDY_LIST) && warnings_is_state(input))
        PUSH(&advice, BOUNDED_STATE);
    return (struct warnings_cause){warnings_format_input(plan, input),
                                   input.kind != TERMINATION_INPUT_ROUTE_STACK, advice};
}

static void warnings_push(void *context, struct termination_site site, struct warnings_finding finding) {
    (void)site;
    PUSH((struct lower_error_list *)context, finding.error);
}

// warnings.rs:80-88
void warnings_append(const struct plan_sites_option_pair_lower_error_list_result *result,
                     const struct types_checked *checked, struct lower_error_list *warnings) {
    if (result->ok)
        warnings_append_for(&result->value.first, checked,
                            result->value.second.some ? &result->value.second.value : nullptr, warnings);
}

// warnings.rs:90-107
static void warnings_append_for(const struct plan *plan, const struct types_checked *checked,
                                const struct sites *mapped, struct lower_error_list *warnings) {
    struct site_bound_list_visits_pair run = termination_pass_run(termination_pass_new(plan));
    warnings_format_for(plan, (struct types_checked_ref_sites_ref_pair){checked, mapped}, run.first, false,
                        warnings_push, warnings, &run.second);
}

// warnings.rs:109-272
void warnings_format_for(const struct plan *plan, struct types_checked_ref_sites_ref_pair arg1,
                         struct site_bound_list estimates, bool report_rows,
                         void (*warn)(void *context, struct termination_site, struct warnings_finding),
                         void *context, struct visits *visits) {
    struct warnings_names names = {};
    struct warnings_key_set row_findings = {};
    struct warnings_key_set step_findings = {};
    struct u32_u64_map derives = {};
    EACH (estimate, estimates)
        if (estimate->site.kind == TERMINATION_SITE_DERIVE
            && estimate->steps.kind == TERMINATION_BOUND_AT_MOST)
            u32_u64_map_put(&derives, estimate->site.derive, estimate->steps.at_most);
    EACH (estimate, estimates) {
        visits_count(visits, 1);
        bool unbounded_steps = !site_bound_holds_for_all_admitted_values(estimate);
        bool rows = report_rows && warnings_unbounded_rows(plan, estimate);
        if (!unbounded_steps && !rows)
            continue;
        struct slice_syntax_span_pair named = warnings_name(plan, arg1.first, arg1.second, estimate->site);
        struct slice site = named.first;
        struct syntax_span span = named.second;
        struct warnings_emitter emitter = {warn, context, visits, estimate->site, span, site};
        if (unbounded_steps) {
            // A place in the view has no name of its own.
            bool in_view = estimate->site.kind == TERMINATION_SITE_RENDER_REGION
                           || estimate->site.kind == TERMINATION_SITE_RENDER_NODE;
            struct slice shown = in_view ? format("this {}", site) : site;
            struct slice_option analysis = {};
            if (estimate->steps.kind == TERMINATION_BOUND_FROM_INPUT)
                analysis = warnings_analysis_note(estimate->steps.from_input);
            bool incomplete = estimate->steps.kind == TERMINATION_BOUND_FROM_INPUT
                              && estimate->steps.from_input.kind == TERMINATION_INPUT_ANALYSIS_INCOMPLETE;
            struct slice base = {};
            if (analysis.some) {
                base = format("{} while checking {}.", analysis.value, shown);
            } else if (estimate->steps.kind == TERMINATION_BOUND_AT_MOST
                       && estimate->steps.at_most == UINT64_MAX) {
                base = format(" In the worst case {} takes more list steps than the compiler can count. The "
                              "limit is 65,536.",
                              shown);
            } else if (estimate->steps.kind == TERMINATION_BOUND_AT_MOST) {
                base = format(" In the worst case {} takes {} list steps. The limit is 65,536.", shown,
                              warnings_grouped(estimate->steps.at_most));
            } else {
                struct slice_bool_pair read = warnings_names_read(&names, plan, &estimate->steps, visits);
                incomplete = read.second;
                if (estimate->steps.kind == TERMINATION_BOUND_FROM_INPUT)
                    base = format(" {} has no limit, and {} can take at most 65,536 list steps.", read.first,
                                  shown);
                else
                    base =
                        format(" These inputs have no limit ({}), and {} can take at most 65,536 list steps.",
                               read.first, shown);
            }
            struct warnings_stop_option stop = {};
            if (!analysis.some)
                stop = (struct warnings_stop_option){true, warnings_stop(plan, estimate, visits)};
            // The stop's sentence leads the message.
            struct builder message = {};
            if (stop.some)
                put(&message, stop.value.sentence);
            put(&message, base);
            if (stop.some) {
                if (stop.value.repeated.some)
                    put(&message, warnings_repeated_note(stop.value.repeated.value));
                else if (stop.value.steps.some)
                    put(&message,
                        warnings_reread_note(plan, estimate->site, stop.value.steps.value, derives));
            }
            struct slice_option limit_edit = {};
            if (estimate->steps.kind == TERMINATION_BOUND_FROM_INPUT
                && estimate->steps.from_input.kind == TERMINATION_INPUT_ANALYSIS_SNAPSHOT_LIMIT)
                limit_edit =
                    (struct slice_option){true, TEXT(" Evaluate the nested conditional in a local before "
                                                     "constructing the expression that holds it")};
            else if (estimate->steps.kind == TERMINATION_BOUND_FROM_INPUT
                     && estimate->steps.from_input.kind == TERMINATION_INPUT_ANALYSIS_CALLBACK_LIMIT)
                limit_edit =
                    (struct slice_option){true, TEXT(" Move a nested callback into a separate evaluation")};
            if (limit_edit.some) {
                put(&message, limit_edit.value);
                put(&message, TEXT(", then rebuild: what the limit hid is reported next."));
            } else if (estimate->steps.kind == TERMINATION_BOUND_FROM_INPUT
                       && estimate->steps.from_input.kind == TERMINATION_INPUT_ROUTE_STACK) {
                put(&message, OUTLET_VISITS);
                put(&message, VISITS_REMEDY);
            } else if (!analysis.some) {
                warnings_remedies(&message, estimate->remedies, estimate->rows);
                if (remedies_contains(estimate->remedies, REMEDY_LIST)
                    && warnings_bound_has_state_input(&estimate->steps))
                    put(&message, BOUNDED_STATE);
            }
            if (incomplete)
                put(&message, INCOMPLETE_REMEDY);
            struct slice text = built(&message);
            if (!arg1.second || span.line == 0
                || warnings_key_set_add(&step_findings, (struct warnings_key){span, text})) {
                struct warnings_cause_list causes = {};
                if (report_rows && !analysis.some) {
                    struct termination_input_list steps_inputs = warnings_inputs(&estimate->steps, visits);
                    EACH (input, steps_inputs)
                        PUSH(&causes, warnings_cause(plan, *input, estimate->remedies, estimate->rows));
                }
                warnings_emit(&emitter, TEXT("lower-termination-bound"), text, causes, stop);
            }
        }
        if (rows) {
            struct termination_input_list row_inputs = warnings_inputs(&estimate->instances, visits);
            if (!row_inputs.count) {
                struct slice text =
                    format("The upper bound for instances of {} exceeds the compiler's counting range. "
                           "Cap the current and enclosing loop subjects with `.slice(0, 1)`.",
                           site);
                if (span.line == 0 || warnings_key_set_add(&row_findings, (struct warnings_key){span, text}))
                    warnings_emit(&emitter, TEXT("unbounded-render-rows"), text,
                                  (struct warnings_cause_list){}, (struct warnings_stop_option){});
            }
            EACH (input, row_inputs) {
                struct slice input_name = warnings_names_input(&names.inputs, plan, *input, visits);
                if (span.line != 0
                    && !warnings_key_set_add(&row_findings, (struct warnings_key){span, input_name}))
                    continue;
                struct builder message = {};
                put_format(&message, "The compiler cannot bound the instances of {} from this input ({}).",
                           site, input_name);
                struct slice_option note = warnings_analysis_note(*input);
                if (input->kind == TERMINATION_INPUT_ANALYSIS_INCOMPLETE) {
                    put(&message, INCOMPLETE_REMEDY);
                } else if (input->kind == TERMINATION_INPUT_ROUTE_STACK) {
                    put(&message,
                        TEXT(" Each visit can render a separate row, even when visits share a route."));
                    put(&message, OUTLET_VISITS);
                    put(&message, VISITS_REMEDY);
                } else if (!note.some) {
                    put(&message, TEXT(" Cap the unbounded subjects of this loop and its enclosing loops."));
                    warnings_remedies(&message, estimate->row_remedies, (struct u64_option){});
                }
                struct warnings_cause_list causes = {};
                if (!note.some)
                    PUSH(&causes,
                         warnings_cause(plan, *input, estimate->row_remedies, (struct u64_option){}));
                warnings_emit(&emitter, TEXT("unbounded-render-rows"), built(&message), causes,
                              (struct warnings_stop_option){});
            }
        }
    }
}

// warnings.rs:274-280
struct termination_input_list warnings_inputs(const struct termination_bound *bound, struct visits *visits) {
    switch (bound->kind) {
    case TERMINATION_BOUND_FROM_INPUT:
        return LIST_OF(struct termination_input_list, bound->from_input);
    case TERMINATION_BOUND_FROM_INPUTS:
        return inputs_values_counted(&bound->from_inputs, visits);
    case TERMINATION_BOUND_AT_MOST:
        return (struct termination_input_list){};
    }
    UNREACHABLE("unknown bound");
}

// warnings.rs:283-311
struct warnings_stop warnings_stop(const struct plan *plan, const struct site_bound *estimate,
                                   struct visits *visits) {
    struct u64_option rows = {};
    if (estimate->rows.some)
        rows = (struct u64_option){true, warnings_about(estimate->rows.value)};
    struct slice when = {};
    if (estimate->steps.kind != TERMINATION_BOUND_AT_MOST) {
        struct slice_option at = {};
        if (rows.some)
            at = warnings_at_rows(plan, warnings_inputs(&estimate->steps, visits), rows.value);
        when = at.some ? at.value : TEXT(" once a list is long enough");
    }
    struct slice result = TEXT("the page can stop updating");
    if (estimate->site.kind == TERMINATION_SITE_ACTION || estimate->site.kind == TERMINATION_SITE_HANDLER)
        result = TEXT("an action can stop and undo its changes");
    else if (estimate->site.kind == TERMINATION_SITE_STATE)
        result = TEXT("the page can fail to open");
    else if (estimate->site.kind == TERMINATION_SITE_RENDER_NODE)
        result = TEXT("the page can stop updating or show nothing here");
    struct slice sentence =
        warnings_web_counts(plan, estimate->site)
            ? format("On every platform {}{}.", result, when)
            : format("On iOS, macOS, Android, Linux and Windows {}{}; a published web page only gets slow.",
                     result, when);
    struct warnings_stop stop = {.sentence = sentence, .rows = rows};
    if (estimate->steps.kind == TERMINATION_BOUND_AT_MOST)
        stop.steps = (struct u64_option){true, estimate->steps.at_most};
    if (estimate->repeated.some)
        stop.repeated = (struct slice_option){true, warnings_called(plan, estimate->repeated.value)};
    return stop;
}

// warnings.rs:315-327
// A web page counts the steps of an action that joins lists. With a paged resource it also counts
// those of requests and root derives.
static bool warnings_joins(const struct plan *plan, struct plan_code body) {
    struct bytecode_instruction_bytecode_decode_error_result_list steps =
        bytecode_instructions(plan_code(plan, body));
    EACH (step, steps)
        if (step->ok && step->value.op == OPCODE_CALL && step->value.args.at[0] == STDLIB_CONCAT)
            return true;
    return false;
}

static bool warnings_web_counts(const struct plan *plan, struct termination_site site) {
    switch (site.kind) {
    case TERMINATION_SITE_ACTION:
        return warnings_joins(plan, plan_action(plan, site.action)->body);
    case TERMINATION_SITE_DERIVE:
        return plan->resource_pages.count != 0 && !plan_derive(plan, site.derive)->owner.some;
    case TERMINATION_SITE_RESOURCE:
        return plan->resource_pages.count != 0;
    default:
        return false;
    }
}

// warnings.rs:330-333
uint64_t warnings_about(uint64_t n) {
    // The number of digits of max(n, 1), less one: ilog10 saturating at zero.
    uint32_t places = 0;
    for (uint64_t rest = n > 1 ? n : 1; rest >= 10; rest /= 10)
        places++;
    uint64_t unit = 1;
    for (uint32_t i = 1; i < places; i++)
        unit *= 10;
    return n / unit * unit;
}

// warnings.rs:336-346
struct slice warnings_grouped(uint64_t n) {
    struct slice digits = format("{}", n);
    struct builder out = {};
    for (uint32_t i = 0; i < digits.length; i++) {
        if (i > 0 && (digits.length - i) % 3 == 0)
            put_byte(&out, ',');
        put_byte(&out, digits.at[i]);
    }
    return built(&out);
}

struct warnings_named {
    struct slice name;
    enum type_kind kind;
};
LIST(warnings_named_list, struct warnings_named);

static uint32_t warnings_slot_id(struct termination_input input) {
    switch (input.kind) {
    case TERMINATION_INPUT_SLOT:
        return input.slot;
    case TERMINATION_INPUT_SNAPSHOT:
        return input.snapshot;
    case TERMINATION_INPUT_PERSISTED_STATE:
        return input.persisted_state;
    case TERMINATION_INPUT_CARRIED_STATE:
        return input.carried_state;
    case TERMINATION_INPUT_LATE_STATE:
        return input.late_state;
    default:
        UNREACHABLE("not a slot input");
    }
}

// The name and type of an input that the message can name; false for one that it cannot, which ends the whole list.
static bool warnings_named_input(const struct plan *plan, struct termination_input input,
                                 struct warnings_named *out) {
    struct str_id name = {};
    uint32_t ty = 0;
    switch (input.kind) {
    case TERMINATION_INPUT_REPLY:
        name = plan_resource(plan, input.reply)->name;
        ty = plan_resource(plan, input.reply)->ty;
        break;
    case TERMINATION_INPUT_MUTATION:
        name = plan_mutation(plan, input.mutation)->name;
        ty = plan_mutation(plan, input.mutation)->ty;
        break;
    case TERMINATION_INPUT_SLOT:
    case TERMINATION_INPUT_SNAPSHOT:
    case TERMINATION_INPUT_PERSISTED_STATE:
    case TERMINATION_INPUT_CARRIED_STATE:
    case TERMINATION_INPUT_LATE_STATE:
        name = plan_slot(plan, warnings_slot_id(input))->name;
        ty = plan_slot(plan, warnings_slot_id(input))->ty;
        break;
    case TERMINATION_INPUT_PARAMETER: {
        const struct actions_row *action = plan_action(plan, input.parameter.first);
        if (input.parameter.second >= action->params.len)
            return false;
        uint32_t param = action->params.start + input.parameter.second;
        name = plan_param(plan, param)->name;
        ty = plan_param(plan, param)->ty;
        break;
    }
    default:
        return false;
    }
    struct slice text = warnings_authored(plan, name);
    if (slice_starts(text, TEXT("@")))
        return false;
    *out = (struct warnings_named){format("`{}`", text), plan_type(plan, ty)->kind};
    return true;
}

// warnings.rs:348-381
static struct slice_option warnings_at_rows(const struct plan *plan, struct termination_input_list inputs,
                                            uint64_t rows) {
    struct warnings_named_list named = {};
    EACH (input, inputs) {
        struct warnings_named item = {};
        if (!warnings_named_input(plan, *input, &item))
            return (struct slice_option){};
        PUSH(&named, item);
    }
    if (!named.count)
        return (struct slice_option){};
    struct slice count = format("{} row{}", warnings_grouped(rows), rows == 1 ? "" : "s");
    struct warnings_named *last = &named.at[named.count - 1];
    if (named.count == 1 && last->kind == TYPE_KIND_LIST)
        return (struct slice_option){true, format(" at about {} of {}", count, last->name)};
    if (named.count == 1)
        return (struct slice_option){true, format(" once a list in {} has about {}", last->name, count)};
    struct builder first = {};
    for (uint32_t i = 0; i + 1 < named.count; i++) {
        if (i)
            put(&first, TEXT(", "));
        put(&first, named.at[i].name);
    }
    return (struct slice_option){
        true, format(" once {} and {} have about {} each", built(&first), last->name, count)};
}

// warnings.rs:383-387
static struct slice warnings_repeated_note(struct slice derive) {
    return format(" {}{} is charged again for each item, because it is read inside a function that runs for "
                  "each item, such as the one in "
                  "`items.filter(…)`. Pass its value as an argument of a `fn` that does the filtering, so "
                  "that it is charged once.",
                  slice_upper(slice_to(derive, 1)), slice_from(derive, 1));
}
