// engine/core-data/src/host_facts.rs
#include "core-data.h"

static bool host_facts_is_surface(const struct plan *plan, const struct resources_row *row,
                                  struct slice name);

// The literal argument of a row with one argument (`literal_target`, which `surface_name` re-exports; the
// header does not declare it, so its body stands here).
static struct slice_option host_facts_surface_name(const struct plan *plan, const struct resources_row *row) {
    if (row->args.len != 1)
        return (struct slice_option){};
    return host_facts_first_string(plan, row);
}

// host_facts.rs:14-18
static bool host_facts_is_surface(const struct plan *plan, const struct resources_row *row,
                                  struct slice name) {
    if (row->each.len != 0 || !slice_is(plan_str(plan, row->source), "exactSurface"))
        return false;
    struct slice_option surface = host_facts_surface_name(plan, row);
    return surface.some && slice_equal(surface.value, name);
}

// host_facts.rs:21-23
bool host_facts_plan_reads_surface(const struct plan *plan, struct slice name) {
    EACH (row, plan->resources)
        if (host_facts_is_surface(plan, row, name))
            return true;
    return false;
}

// host_facts.rs:27-43
bool host_facts_validate_surface_record(const struct plan *plan, struct slice name, struct slice text) {
    if (text.length > MAX_SURFACE_BYTES)
        return false;
    struct u32_option last_ty = {};
    EACH (row, plan->resources) {
        if (host_facts_is_surface(plan, row, name) && (!last_ty.some || last_ty.value != row->ty)) {
            if (plan_type(plan, row->ty)->kind != TYPE_KIND_RECORD
                || !json_reader_run(plan, (struct u32_option){true, row->ty}, text, (struct bool_option){},
                                    false)
                        .some)
                return false;
            last_ty = (struct u32_option){true, row->ty};
        }
    }
    return last_ty.some
           || json_reader_run(plan, (struct u32_option){}, text, (struct bool_option){}, false).some;
}

// host_facts.rs:49-56
bool host_facts_reads_bundle_version(const struct plan *plan) {
    EACH (row, plan->resources)
        if (slice_is(plan_str(plan, row->source), "exactDelivery")
            && (plan_field_index(plan, row->ty, TEXT("version")).some
                || plan_field_index(plan, row->ty, TEXT("buildNumber")).some))
            return true;
    return false;
}
