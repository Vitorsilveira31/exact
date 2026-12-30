// plan/src/input.rs
#include "plan.h"
#include "format.h"

static bool tables_check(struct plan_view input, bool pages, unsigned __int128 ordinary,
                         unsigned __int128 resources, const struct plan **out, struct plan_error *error);

// input.rs:147-152
static bool plan_view_validated(struct plan_view view, unsigned __int128 tables, const struct plan **out,
                                struct plan_error *error) {
    if (!view.digest.some || view.digest.value != tables)
        TRY(plan_validate_admitted(view.plan, tables, error));
    *out = view.plan;
    return true;
}

// input.rs:156-159
const unsigned __int128 TEXT_ROOT_TABLES =
    ((unsigned __int128)1 << TABLE_ID_TYPES) | ((unsigned __int128)1 << STACKS)
    | ((unsigned __int128)1 << STACK_MEMBERS) | ((unsigned __int128)1 << TABLE_ID_NODES)
    | ((unsigned __int128)1 << BINDINGS);

// input.rs:193-207
unsigned __int128 tables_base(bool components, bool paginated) {
    unsigned __int128 mask = BASE_MASK;
    if (components)
        mask |= COMPONENT_MASK | FRAMES_MASK;
    if (paginated)
        mask |= PAGINATED_MASK;
    return mask;
}

// input.rs:210-238
unsigned __int128 tables_mask(struct tables self) {
    unsigned __int128 mask = tables_base(self.components, self.paginated);
    if (self.functions)
        mask |= FUNCTION_MASK;
    if (self.failures)
        mask |= FAILURE_MASK;
    if (self.refusals)
        mask |= REFUSAL_MASK;
    if (self.lives)
        mask |= LIVE_MASK;
    if (self.timeouts)
        mask |= TIMEOUT_MASK;
    if (self.field_defaults)
        mask |= DEFAULT_MASK;
    if (self.timer_delays)
        mask |= TIMER_MASK;
    return mask;
}

// input.rs:246-313
bool tables_validator(struct tables self, struct plan_view arg1, bool arg2, const struct plan **out,
                      struct plan_error *error) {
    unsigned __int128 extra = 0;
    if (self.timer_delays && TIMER_MASK != 0)
        extra |= TIMER_MASK;
    if (self.failures)
        extra |= FAILURE_MASK;
    if (self.timeouts)
        extra |= TIMEOUT_MASK;
    if (self.lives)
        extra |= LIVE_MASK;
    if (self.refusals)
        extra |= REFUSAL_MASK;
    if (self.functions)
        extra |= FUNCTION_MASK;
    if (self.field_defaults)
        extra |= DEFAULT_MASK;
    unsigned __int128 ordinary = tables_base(self.components, false) | extra;
    unsigned __int128 resources = tables_base(self.components, self.paginated) | extra;
    return tables_check(arg1, arg2, ordinary, resources, out, error);
}

// input.rs:317-332
static bool tables_check(struct plan_view input, bool pages, unsigned __int128 ordinary,
                         unsigned __int128 resources, const struct plan **out, struct plan_error *error) {
    if (!pages) {
        if (resources != ordinary && input.plan->resource_pages.count) {
            *error = (struct plan_error){.kind = PLAN_ERROR_UNADMITTED_TABLE,
                                         .unadmitted_table = {RESOURCE_PAGES, table_id_name(RESOURCE_PAGES)}};
            return false;
        }
        if (input.digest.some && input.digest.value == ordinary) {
            *out = input.plan;
            return true;
        }
    }
    return plan_view_validated(input, resources, out, error);
}
