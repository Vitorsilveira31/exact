// engine/core-plan/src/live_time.rs
#include "core-plan.h"

// Writes of a turn's time properties, as the callback of `core_turn_for_each_time_write` gets them.
struct stage_writes {
    struct live_times *next;
    struct slot_id_list *dirty;
    double now_ms;
};

static void stage_time_write(void *context, struct slot_id id, struct time_write write) {
    struct stage_writes *w = context;
    struct live_times *next = w->next;
    if (write.kind == TIME_WRITE_REMOVED) {
        ordered_ordered_slot_id_live_node_remove_slot_id(&next->nodes, id);
        if (slot_id_live_time_interval_map_has(*next->intervals, id)) {
            OWN(&next->intervals, slot_id_live_time_interval_map_clone(*next->intervals));
            slot_id_live_time_interval_map_remove(next->intervals, id, nullptr);
        }
        return;
    }
    if (write.kind == TIME_WRITE_START || write.kind == TIME_WRITE_END) {
        OWN(&next->intervals, slot_id_live_time_interval_map_clone(*next->intervals));
        struct live_time_interval *interval =
            slot_id_live_time_interval_map_entry(next->intervals, id, nullptr);
        if (write.kind == TIME_WRITE_START)
            interval->start = write.start;
        else
            interval->end = write.end;
        interval->due = (struct f64_option){true, w->now_ms};
        return;
    }
    bool is_time_tag = write.kind == TIME_WRITE_TAG && write.tag.some && slice_is(write.tag.value, "time");
    if (write.kind == TIME_WRITE_TAG && !is_time_tag
        && !ordered_ordered_slot_id_live_node_contains_key_slot_id(&next->nodes, id))
        return;
    struct live_node node = {};
    const struct live_node *found = ordered_ordered_slot_id_live_node_get_slot_id(&next->nodes, id);
    if (found)
        node = *found;
    switch (write.kind) {
    case TIME_WRITE_TAG:
        node.is_time = is_time_tag;
        break;
    case TIME_WRITE_DATETIME:
        node.datetime = write.datetime;
        break;
    case TIME_WRITE_FORMAT:
        node.format = write.format.some ? (struct u8_option){true, live_time_format_index(write.format.value)}
                                        : (struct u8_option){};
        break;
    default:
        UNREACHABLE("time write without a node change");
    }
    ordered_ordered_slot_id_live_node_insert(&next->nodes, id, node);
    PUSH(w->dirty, id);
}

// Whether a node or interval must be read again: a reset, a removed turn entry, or a due time.
static bool stage_needs_refresh(bool reset, const struct core_turn *turn, double now_ms, struct slot_id id,
                                struct f64_option due) {
    return reset || !core_turn_is_live(turn, id) || (due.some && due.value <= now_ms);
}

struct stage_dirty_context {
    bool reset;
    const struct core_turn *turn;
    double now_ms;
    struct slot_id_list *dirty;
};

static void stage_mark_refresh(void *context, struct slot_id id, const struct live_node *node) {
    struct stage_dirty_context *c = context;
    if (stage_needs_refresh(c->reset, c->turn, c->now_ms, id, node->due))
        PUSH(c->dirty, id);
}

static void stage_earliest_due(void *context, struct slot_id, const struct live_node *node) {
    struct f64_option *earliest = context;
    if (node->due.some)
        *earliest =
            earliest->some ? (struct f64_option){true, fmin(earliest->value, node->due.value)} : node->due;
}

// live_time.rs:323-336
struct live_times live_times_new(const struct column_link *columns, const struct host_facts *facts) {
    struct time_context context = facts ? time_context_from_host_facts(facts) : time_context_default();
    return (struct live_times){
        .context = BOX(context),
        .columns = columns,
        .nodes = ordered_ordered_slot_id_live_node_default(),
        .intervals = BOX((struct slot_id_live_time_interval_map){}),
    };
}

// live_time.rs:338-340
struct f64_option live_times_due(const struct live_times *self) {
    return self->next_due;
}

// live_time.rs:347-349
bool live_times_has_text(const struct live_times *self, struct slot_id id) {
    const struct live_node *node = ordered_ordered_slot_id_live_node_get_slot_id(&self->nodes, id);
    return node && node->text.some;
}

// live_time.rs:352-358
struct f64_slice_pair_option live_times_shown(const struct live_times *self, struct slot_id id) {
    const struct live_node *node = ordered_ordered_slot_id_live_node_get_slot_id(&self->nodes, id);
    if (!node || !node->is_time)
        return (struct f64_slice_pair_option){};
    struct slice format = TEXT("date-medium");
    if (node->format.some) {
        if (node->format.value >= TIME_FORMATS.count)
            return (struct f64_slice_pair_option){};
        format = TIME_FORMATS.at[node->format.value];
    }
    if (!node->datetime.some)
        return (struct f64_slice_pair_option){};
    return (struct f64_slice_pair_option){true, {node->datetime.value, format}};
}

// live_time.rs:360-528
bool live_times_stage(const struct live_times *self, struct core_turn *turn, struct scene_names_names *names,
                      double now_ms, const struct time_context *context, struct live_times_bool_pair *out,
                      struct core_fault *error) {
    struct live_times next = live_times_clone(self);
    bool replace_context = !time_context_equal(self->context, context);
    bool reset = self->context_changed || replace_context;
    next.context_changed = false;
    if (replace_context)
        next.context = BOX(time_context_clone(context));
    struct slot_id_list dirty = {};
    struct stage_writes writes = {&next, &dirty, now_ms};
    core_turn_for_each_time_write(turn, GENERATED_PROP_ID_DATETIME, GENERATED_PROP_ID_TIME_FORMAT,
                                  (struct u16_x2){{GENERATED_PROP_ID_START, GENERATED_PROP_ID_END}},
                                  stage_time_write, &writes);

    bool mutated = false;
    bool intervals_need_work = reset || next.intervals != self->intervals;
    if (!intervals_need_work) {
        EACH (e, *self->intervals)
            if (stage_needs_refresh(reset, turn, now_ms, e->key, e->value.due)) {
                intervals_need_work = true;
                break;
            }
    }
    struct stage_dirty_context marks = {reset, turn, now_ms, &dirty};
    ordered_ordered_slot_id_live_node_for_each(&next.nodes, stage_mark_refresh, &marks);
    bool nodes_written = !ordered_ordered_slot_id_live_node_ptr_eq(&next.nodes, &self->nodes);
    if (!intervals_need_work && !nodes_written && dirty.count == 0) {
        *out = (struct live_times_bool_pair){next, false};
        return true;
    }
    if (intervals_need_work) {
        OWN(&next.intervals, slot_id_live_time_interval_map_clone(*next.intervals));
        RETAIN(e, next.intervals, core_turn_is_live(turn, e->key));
        EACH (e, *next.intervals) {
            if (reset || (e->value.due.some && e->value.due.value <= now_ms)) {
                bool refreshed = false;
                if (!live_time_interval_refresh(&e->value, turn, self->columns, e->key, now_ms,
                                                context->epoch_at_zero, &refreshed, error))
                    return false;
                mutated |= refreshed;
            }
        }
    }
    SORT(&dirty, slot_id_order);
    DEDUP(&dirty, slot_id_order);
    double now = context->epoch_at_zero + now_ms;
    for (uint32_t i = 0; i < dirty.count; i++) {
        struct slot_id id = dirty.at[i];
        if (!core_turn_is_live(turn, id)) {
            ordered_ordered_slot_id_live_node_remove_slot_id(&next.nodes, id);
            continue;
        }
        const struct live_node *found = ordered_ordered_slot_id_live_node_get_slot_id(&next.nodes, id);
        if (!found)
            continue;
        struct live_node live = *found;
        const struct live_node *old = ordered_ordered_slot_id_live_node_get_slot_id(&self->nodes, id);
        bool changed =
            reset
            || (nodes_written
                && (!old || old->is_time != live.is_time || !f64_option_equal(old->datetime, live.datetime)
                    || !u8_option_equal(old->format, live.format)));
        if (!changed && !(live.due.some && live.due.value <= now_ms))
            continue;
        struct slice format = TEXT("date-medium");
        if (live.format.some)
            format = live.format.value < TIME_FORMATS.count ? TIME_FORMATS.at[live.format.value] : TEXT("");
        bool has_request = live.datetime.some && live.is_time;
        struct time_request request = {};
        if (has_request)
            request = (struct time_request){live.datetime.value, now, format, context->utc_offset};
        struct slice_option text = {};
        if (has_request)
            text = live_time_english(&request);
        if (has_request && text.some) {
            uint32_t shape = live_time_duration_shape(&request);
            if (changed || (slice_is(request.format, "timer") && shape > live.duration_shape)) {
                live.duration_shape = shape;
                struct slice reserve = live_time_reservation(&request, text.value);
                struct slice_option reserve_option = {true, reserve};
                if (!slice_option_equal(live.reserve, reserve_option)) {
                    if (!core_turn_set_text_reservation(turn, id, reserve_option, error))
                        return false;
                    live.reserve = reserve_option;
                    mutated = true;
                }
            }
            if (slice_is(request.format, "relative")) {
                live.due =
                    (struct f64_option){true, now_ms + live_time_relative_delay(request.datetime, now)};
            } else if ((slice_is(request.format, "timer") || slice_is(request.format, "countdown"))
                       && (!slice_is(request.format, "countdown") || request.datetime > now)) {
                live.due = (struct f64_option){
                    true, now_ms + 1000.0 - live_time_f64_rem_euclid(now - request.datetime, 1000.0)};
            } else {
                live.due = (struct f64_option){};
            }
        } else {
            live.due = (struct f64_option){};
            if (live.reserve.some) {
                live.reserve = (struct slice_option){};
                if (!core_turn_set_text_reservation(turn, id, (struct slice_option){}, error))
                    return false;
                mutated = true;
            }
        }
        if (!slice_option_equal(live.text, text)) {
            if (!core_turn_text_present(turn, id, text.some, error))
                return false;
            if (!core_turn_set_text(turn, id, text.some ? text.value : TEXT(""), error))
                return false;
            if (scene_names_names_role(names, id).some
                && !scene_names_names_show(names, id, text.some, error))
                return false;
            live.text = text;
            mutated = true;
        }
        if (live.is_time)
            ordered_ordered_slot_id_live_node_insert(&next.nodes, id, live);
        else
            ordered_ordered_slot_id_live_node_remove_slot_id(&next.nodes, id);
    }
    struct f64_option earliest = {};
    EACH (e, *next.intervals)
        if (e->value.due.some)
            earliest = earliest.some ? (struct f64_option){true, fmin(earliest.value, e->value.due.value)}
                                     : e->value.due;
    ordered_ordered_slot_id_live_node_for_each(&next.nodes, stage_earliest_due, &earliest);
    next.next_due = earliest;
    *out = (struct live_times_bool_pair){next, mutated};
    return true;
}
