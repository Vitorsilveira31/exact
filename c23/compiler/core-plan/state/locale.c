// engine/core-plan/src/state/locale.rs
#include "../core-plan.h"

#if CORE_PLAN_LOCALIZED
// locale.rs:24-48
struct device *device_sample(const struct plan *plan, const struct host_facts *facts,
                             const struct device *old) {
    if (!plan->locale.some)
        return nullptr;
    struct slice_list languages = {};
    if (facts && facts->preferred_languages.count)
        languages = facts->preferred_languages;
    else if (facts)
        languages = LIST_OF(struct slice_list, facts->locale);
    struct str_id_option system = plan_resolve_languages(plan, languages);
    if (!system.some)
        return nullptr;
    struct slice regional = facts ? locale_regional(facts) : TEXT("");
    if (old && old->system.value == system.value.value && slice_equal(old->regional, regional))
        return nullptr;
    return BOX(((struct device){
        .system = system.value,
        .regional = regional,
        .chosen = old ? old->chosen : (struct str_id_option){},
    }));
}

// locale.rs:50-56
struct str_id device_table(const struct device *self) {
    if (self->chosen.some)
        return self->chosen.value;
    return self->system;
}

// locale.rs:61-72
void device_restore(struct device *self, const struct plan *plan, struct root_settings *store) {
    if (!store || !plan->locale.some)
        return;
    struct plan_value_option kept = store->load(store->self, plan, plan->locale.value);
    struct slice_option tag = kept.some ? plan_value_as_str(&kept.value) : (struct slice_option){};
    self->chosen = (struct str_id_option){};
    if (tag.some && tag.value.length && strings_valid_preference(tag.value) && plan_chooses_locale(plan))
        self->chosen = plan_resolve_languages(plan, LIST_OF(struct slice_list, tag.value));
}

// locale.rs:74-76
struct u32_plan_value_pair_option device_format(const struct device *self, const struct plan *plan,
                                                struct slice table) {
    if (!plan->format.some)
        return (struct u32_plan_value_pair_option){};
    return (struct u32_plan_value_pair_option){
        .some = true,
        .value = {.first = plan->format.value,
                  .second = plan_value_str(strings_format_tag(table, self->regional))},
    };
}

// locale.rs:79-110
bool device_command(const struct device *self, const struct plan *plan, struct plan_value_list args,
                    size_t pc, struct u32_plan_value_pair_list *writes, struct choice *out,
                    struct trap *error) {
    if (args.count != 1) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {pc}};
        return false;
    }
    const struct plan_value *arg = &args.at[0];
    struct slice_option preference = plan_value_as_str(arg);
    if (!preference.some || !strings_valid_preference(preference.value)) {
        *error = (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {pc, OPCODE_COMMAND}};
        return false;
    }
    struct str_id_option table = {};
    if (preference.value.length) {
        table = plan_resolve_languages(plan, LIST_OF(struct slice_list, preference.value));
        if (!table.some) {
            *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {pc}};
            return false;
        }
    }
    struct slice shown = plan_str(plan, table.some ? table.value : self->system);
    if (!plan->locale.some) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {pc}};
        return false;
    }
    PUSH(writes, {plan->locale.value, plan_value_str(shown)});
    struct u32_plan_value_pair_option format = device_format(self, plan, shown);
    if (format.some)
        PUSH(writes, format.value);
    *out = (struct choice){table, plan_value_clone(arg)};
    return true;
}

// locale.rs:113-119
struct slice locale_regional(const struct host_facts *facts) {
    if (!facts->format_locale.length)
        return facts->locale;
    return facts->format_locale;
}

// locale.rs:123-151
struct slice_option locale_project(const struct plan *plan, struct state_state *state,
                                   struct u32_plan_value_pair_list writes, struct size_demand_map *demands) {
    if (!plan->locale.some)
        return (struct slice_option){};
    uint32_t id = plan->locale.value;
    struct u32_plan_value_pair *found = nullptr;
    EACH_BACK (w, writes) {
        if (w->first == id) {
            found = w;
            break;
        }
    }
    if (!found)
        return (struct slice_option){};
    struct slice_option text = plan_value_as_str(&found->second);
    if (!text.some || !state->data)
        return (struct slice_option){};
    struct book *data = state->data;
    const struct host_facts *facts = data->host_facts(data->self);
    if (!facts || slice_equal(facts->resolved_locale, text.value))
        return (struct slice_option){};
    struct size_list rows = data->host_fact_rows(data->self);
    EACH (index, rows) {
        size_t i = *index;
        const struct resources_row *row = &plan->resources.at[i];
        if (slice_is(plan_str(plan, row->source), "exactTime")
            && (plan_field_index(plan, row->ty, TEXT("resolvedLocale")).some
                || plan_field_index(plan, row->ty, TEXT("direction")).some))
            size_demand_map_put(demands, i, DEMAND_REFRESH);
    }
    return data->replace_resolved_locale(data->self, text.value);
}
#endif
