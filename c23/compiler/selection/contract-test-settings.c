// session/src/test_driver/launch.rs
#include "contract-test.h"
#include "../base/file.h"
#include "../observe/observe.h"

static struct plan_value_option load(void *context, const struct plan *plan, uint32_t id) {
    struct slice_slice_map *settings = context;
    const struct slots_row *row = plan_slot(plan, id);
    const struct slice *text = slice_slice_map_get(*settings, plan_str(plan, row->name));
    return text ? observe_restore(plan, row->ty, bytes_of_text(*text)) : (struct plan_value_option){};
}

static void save(void *context, const struct plan *plan, uint32_t id, const struct plan_value *value) {
    const struct slots_row *row = plan_slot(plan, id);
    struct slice_option stored = observe_save(plan, row->ty, value);
    if (stored.some)
        slice_slice_map_put(context, plan_str(plan, row->name), stored.value);
}

struct root_settings *contract_test_settings(void) {
    return BOX((struct root_settings){.self = NEW(struct slice_slice_map), .load = load, .save = save});
}

bool contract_test_stored(struct root_settings *settings, const struct plan *plan,
                          const struct test_steps_step *step, struct slice *error) {
    struct slice name = step->stored.name;
    struct slice at = format("{}:{}: stored {}", step->stored.span.line, step->stored.span.col, name);
    EACH (row, plan->slots) {
        if (!row->persist || row->owner.some || !slice_equal(plan_str(plan, row->name), name))
            continue;
        struct plan_value_option decoded = observe_decode(plan, row->ty, bytes_of_text(step->stored.value));
        if (!decoded.some) {
            *error = format("{} needs a value of type {}", at, plan_str(plan, plan_type(plan, row->ty)->name));
            return false;
        }
        if (!plan_value_conforms(&decoded.value, plan, row->ty)) {
            *error = format("{}: {}", at, mismatch(plan, &decoded.value, row->ty));
            return false;
        }
        struct slice_option stored = observe_save(plan, row->ty, &decoded.value);
        if (!stored.some) {
            *error = format("{} exceeds {} bytes", at, (size_t)PERSIST_LIMIT);
            return false;
        }
        slice_slice_map_put(settings->self, name, stored.value);
        return true;
    }
    *error = format("{} needs a root state declared with `persist`", at);
    return false;
}
