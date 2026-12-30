// engine/core-link/src/theme_batch.rs
#include "theme-batch.h"

// theme_batch.rs:25-27
static thread_local struct theme_batch_batch_option ACTIVE;

// theme_batch.rs:32-34
void theme_batch_guard_drop(struct theme_batch_guard *self) {
    ACTIVE = TAKE(&self->value);
}

// theme_batch.rs:37-47
struct theme_batch_guard_option theme_batch_enter(const struct plan *plan) {
    if (ACTIVE.some && ACTIVE.value.plan == plan)
        return (struct theme_batch_guard_option){};
    if (!ACTIVE.some)
        clear_at_end(&ACTIVE, sizeof ACTIVE);
    struct theme_batch_batch batch = {.plan = plan};
    struct theme_batch_batch_option next = {true, batch};
    struct theme_batch_guard guard = {REPLACE(&ACTIVE, next)};
    return (struct theme_batch_guard_option){true, guard};
}

// theme_batch.rs:49-52
void theme_batch_run(const struct plan *plan, void (*parse)(void *context), void *context) {
    struct theme_batch_guard_option guard = theme_batch_enter(plan);
    parse(context);
    if (guard.some)
        theme_batch_guard_drop(&guard.value);
}

// theme_batch.rs:54-68
struct theme_scope theme_batch_bind(const struct plan *plan) {
    if (!ACTIVE.some || ACTIVE.value.plan != plan)
        return theme_bind(style_plan_theme_table(plan, 0, (struct theme_batch_read){}));
    struct theme_batch_batch *batch = &ACTIVE.value;
    struct size_theme_batch_read_pair now = batch->now;
    uint32_t at = 0;
    bool known = false;
    for (; at < batch->tables.count; at++) {
        if (size_theme_batch_read_pair_equal(batch->tables.at[at].first, now)) {
            known = true;
            break;
        }
    }
    if (!known) {
        struct style_style_theme_entry_list table = style_plan_theme_table(plan, now.first, now.second);
        PUSH(&batch->tables,
             ((struct size_theme_batch_read_pair_style_style_theme_entry_list_pair){now, table}));
        at = batch->tables.count - 1;
    }
    return theme_bind(batch->tables.at[at].second);
}

bool theme_batch_at_bool(const struct plan *plan, size_t tuple, bool (*parse)(void *context), void *context) {
    struct theme_batch_guard_option guard = theme_batch_enter(plan);
    struct size_theme_batch_read_pair saved = ACTIVE.value.now;
    ACTIVE.value.now = (struct size_theme_batch_read_pair){.first = tuple};
    bool result = parse(context);
    ACTIVE.value.now = saved;
    if (guard.some)
        theme_batch_guard_drop(&guard.value);
    return result;
}

// theme_batch.rs:72-87
// Parse with each colour as `tuple` has it.
struct background_image_option theme_batch_at_background_image_option(
    const struct plan *plan, size_t tuple, struct theme_batch_read read,
    struct background_image_option (*parse)(void *context), void *context) {
    struct theme_batch_guard_option guard = theme_batch_enter(plan);
    ACTIVE.value.now = (struct size_theme_batch_read_pair){tuple, read};
    struct background_image_option result = parse(context);
    if (ACTIVE.some)
        ACTIVE.value.now = (struct size_theme_batch_read_pair){};
    if (guard.some)
        theme_batch_guard_drop(&guard.value);
    return result;
}

// theme_batch.rs:72-87
// Parse with each colour as `tuple` has it.
struct computed_declaration_option theme_batch_at_computed_declaration_option(
    const struct plan *plan, size_t tuple, struct theme_batch_read read,
    struct computed_declaration_option (*parse)(void *context), void *context) {
    struct theme_batch_guard_option guard = theme_batch_enter(plan);
    ACTIVE.value.now = (struct size_theme_batch_read_pair){tuple, read};
    struct computed_declaration_option result = parse(context);
    if (ACTIVE.some)
        ACTIVE.value.now = (struct size_theme_batch_read_pair){};
    if (guard.some)
        theme_batch_guard_drop(&guard.value);
    return result;
}
