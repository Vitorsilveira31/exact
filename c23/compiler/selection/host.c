// engine/core-plan/src/queries.rs and engine/core-data/src/host_facts.rs
#include "queries.h"

bool select_app_sources(const struct plan *plan) {
    return queries_has_app_sources(plan);
}

bool select_bundle_version(const struct plan *plan) {
    return host_facts_reads_bundle_version(plan);
}

bool select_catalogs(const struct plan *plan) {
    return plan->locale.some;
}

bool select_page(const struct plan *plan) {
    if (plan_has_live_sources(plan))
        return true;
    struct page_page visible = page_page_default(), hidden = visible;
    hidden.hidden = true;
    hidden.has_focus = false;
    struct page_page_page_page_pair_option change = {true, {visible, hidden}};
    EACH (row, plan->resources)
        if (host_facts_reads_window(plan, row, change))
            return true;
    return false;
}

bool select_orientationlock(const struct plan *plan) {
    return core_plan_orientationlock_required(plan);
}

bool select_wakelock(const struct plan *plan) {
    return core_plan_wakelock_required(plan);
}

bool select_resize(const struct plan *plan) {
    EACH (h, plan->handlers)
        if (h->event == EVENT_KIND_RESIZE)
            return true;
    return false;
}

bool select_wall_clock(const struct plan *plan) {
    return time_reads_wall_clock(plan) || queries_shows_time(plan);
}

static bool command_named(void *context, struct slice name, uint64_t argc) {
    (void)argc;
    return slice_is(name, context);
}

bool select_share(const struct plan *plan) {
    return queries_any_command(plan, command_named, "share");
}

bool select_haptic_commands(const struct plan *plan) {
    if (!slice_list_has(plan->strings, TEXT("haptic")))
        return false;
    EACH (action, code_native_action_entries(plan))
        if (code_action_command(plan, *action, command_named, "haptic"))
            return true;
    return false;
}

static bool timed_command(void *context, struct slice name, uint64_t argc) {
    (void)context;
    (void)argc;
    return slice_list_has(SOUND_COMMANDS, name) || slice_in(name, "sendMIDI", "requestMIDIAccess");
}

static bool activity(struct slice name) {
    return slice_in(name, "startActivity", "updateActivity", "endActivity") || slice_equal(name, COMMIT_TEXT_RANGE);
}

// A reply, an input or an animation can schedule the next frame. A sound
// needs the same clock even when no frame is scheduled.
bool select_clock(const struct plan *plan) {
    if (plan->timers.count || plan->sounds.count || plan->sequences.count || plan->mutation_failures.count
        || plan->module_events.count || plan->tools.count || plan->modules.count || plan->views.count
        || plan->hatches.count || plan_has_live_sources(plan) || plan_has_timeouts(plan) || queries_shows_time(plan))
        return true;
    EACH (row, plan->mutations)
        if (row->then.some || row->mode == GENERATED_MUTATION_MODE_QUEUE)
            return true;
    EACH (row, plan->sources) {
        struct slice name = plan_str(plan, row->name);
        if (!plan_fetch_named(plan, name) && !sources_host_owned_source(name))
            return true;
    }
    EACH (row, plan->resources) {
        struct slice name = plan_str(plan, row->source);
        if (row->reader || slice_is(name, "exactMIDI")
            || (!plan_fetch_named(plan, name) && (!sources_runner_owned_source(name) || activity(name))))
            return true;
    }
    EACH (binding, plan->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_REORDER_FOR)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_TRANSITION)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_ANIMATION))
            return true;
    EACH (action, plan->actions) {
        EACH (op, bytecode_instructions(plan_code(plan, action->body))) {
            if (!op->ok || op->value.op != OPCODE_SEND)
                continue;
            struct slice name = plan_str(plan, (struct str_id){op->value.args.at[1]});
            if (!activity(name) && !plan_fetch_named(plan, name))
                return true;
        }
    }
    return native_tables_listeners(plan, EVENT_KIND_MIDIMESSAGE).count || queries_any_command(plan, timed_command, nullptr);
}
