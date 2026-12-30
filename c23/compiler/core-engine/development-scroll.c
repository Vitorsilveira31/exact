// engine/core-engine/src/development/authored_scroll.rs
#include "development-scroll.h"

#if EXACT_ENGINE_DEVELOPMENT
#include "development-viewport.h"
#include "../core-plan/state/list/authored.h"
#include <float.h>

bool dev_scroll_bound(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (binding->kind == BINDING_KIND_PROP
            && (binding->id == IDS_PROP_ID_SCROLL_LEFT || binding->id == IDS_PROP_ID_SCROLL_TOP
                || binding->id == IDS_PROP_ID_SCROLL_START))
            return true;
    }
    return false;
}

static struct u64_option request(const struct set *carried, uint16_t prop) {
    const struct columns_value *value = carried ? carried->get(carried->self, prop) : nullptr;
    if (!value || value->kind != COLUMNS_VALUE_FLOAT)
        return (struct u64_option){};
    return (struct u64_option){true, value->float_};
}

// A request stays applied across a manual scroll. Only a change in its bits can move the scroller again.
static bool settle_scrollers(struct state_session *session, struct publication_state *view,
                              struct slot_id_u64_option_x2_map *held) {
    const struct core_session *core = state_session_core(session);
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_u64_option_x2_map requests = {};
    bool moved = false;
    EACH (entry, reader_projection_preorder(&reader, view->sites.roots)) {
        if (!entry->ok)
            continue;
        struct text_node *row = &entry->value.first;
        struct slot_id id = row->id;
        struct scene_kind_sites_site_pair_option site = publication_sites_site(&view->sites, core, id);
        if (!site.some || site.value.first != SCENE_KIND_SCROLL)
            continue;
        const struct u64_option_x2 *applied = slot_id_u64_option_x2_map_get(*held, id);
        struct extended_option layout = core_session_layout_extended(core, id);
        struct scroll_bounds_option bounds = layout.some ? extended_scroll(&layout.value) : (struct scroll_bounds_option){};
        if (!bounds.some || state_session_observed_window_position(session, id).some) {
            if (applied)
                slot_id_u64_option_x2_map_put(&requests, id, *applied);
            continue;
        }
        struct set *carried = properties_properties_carried(&row->properties);
        const struct computed_style *style = core_session_computed_style(core, id);
        bool horizontal = style && computed_style_horizontal_scroll(style);
        bool left = style && computed_style_scrolls_left(style);
        struct f64_f64_pair travel = scroll_bounds_travel(bounds.value);
        struct u64_option_x2 asked = {{request(carried, IDS_PROP_ID_SCROLL_LEFT), request(carried, IDS_PROP_ID_SCROLL_TOP)}};
        if (travel.first > 0 && lists_scroll_opens_at_end(&row->properties)) {
            double end = left ? -DBL_MAX : DBL_MAX;
            asked.at[0].some = true;
            memcpy(&asked.at[0].value, &end, sizeof end);
        }
        if (asked.at[0].some || asked.at[1].some)
            slot_id_u64_option_x2_map_put(&requests, id, asked);
        uint32_t axis = horizontal ? 0 : 1;
        double maximum = horizontal ? travel.first : travel.second;
        double offset = node_numbers_scroll_offset(&view->numbers, id);
        double next = offset;
        struct u64_option bits = asked.at[axis];
        if (bits.some && (!applied || !applied->at[axis].some || applied->at[axis].value != bits.value)) {
            double value;
            memcpy(&value, &bits.value, sizeof value);
            if (isfinite(value))
                next = horizontal && left ? -value : value;
        }
        if (next < 0)
            next = 0;
        if (next > maximum)
            next = maximum;
        if (next != offset) {
            node_numbers_remember_offset(&view->numbers, id, next);
            moved = true;
        }
    }
    *held = requests;
    return moved;
}

void dev_apply_authored_offsets(struct core_engine_core_engine *self) {
    struct dev_state *dev = self->inspect.dev;
    if (!dev || !self->session.some)
        return;
    struct state_session *session = &self->session.value;
    bool moved = false;
    if (state_session_hostless_lists(session)) {
        struct action_fault_u32_event_error_trap error;
        if (!state_session_place_authored_lists(session, &moved, &error)) {
            struct builder detail = {};
            put(&detail, TEXT("list placement failed: "));
            action_fault_u32_event_error_trap_debug(&detail, &error);
            dev->list_error = (struct slice_option){true, built(&detail)};
        }
    }
    if (dev->scroll_requests.some)
        moved |= settle_scrollers(session, &self->view, &dev->scroll_requests.value);
    if (moved)
        publication_state_forget_frames(&self->view);
}

static struct u32_option ticket(struct slice_plan_value_list_pair_list commands, uint32_t *next) {
    if (*next >= commands.count)
        return (struct u32_option){};
    const struct slice_plan_value_list_pair *item = &commands.at[*next];
    struct u32_option result = reveal_results_ticket(item->first, item->second);
    if (result.some)
        (*next)++;
    return result;
}

// Smooth motion takes no time here, but another reveal in the same turn can supersede it.
static void follow(struct dev_followed_list *followed, struct slot_id_list_option moved, bool smooth,
                   struct u32_option then) {
    if (moved.some) {
        EACH (id, moved.value)
            EACH (earlier, *followed)
                EACH (active, earlier->under_way)
                    if (slot_id_equal(*id, *active))
                        earlier->outcome = TEXT("superseded");
    }
    if (!then.some)
        return;
    struct slice outcome = !moved.some ? TEXT("removed") : moved.value.count ? TEXT("arrived") : TEXT("unchanged");
    struct slot_id_list active = smooth && moved.some ? moved.value : (struct slot_id_list){};
    PUSH(followed, {then.value, outcome, active});
}

static bool keyed(struct slice name, size_t count) {
    return count == 7 && slice_is(name, "scrollIntoView");
}

static bool keyed_or_following(void *context, struct slice name, size_t count) {
    bool *previous = context;
    bool then = *previous && slice_starts(name, REVEAL_THEN);
    *previous = keyed(name, count);
    return *previous || then;
}

static bool named_reveal(struct state_session *session) {
    struct slice_plan_value_list_pair_list commands = state_session_commands(session);
    for (uint32_t i = 1; i < commands.count; i++) {
        struct slice_plan_value_list_pair *prior = &commands.at[i - 1];
        if (keyed(prior->first, prior->second.count) && slice_starts(commands.at[i].first, REVEAL_THEN))
            return true;
    }
    return false;
}

static bool absent(const struct plan_value *value) {
    return value->kind == PLAN_VALUE_OPTION && !value->option;
}

static bool smooth_behavior(const struct plan_value *value) {
    struct slice_option text = plan_value_as_str(value);
    return text.some && slice_is(text.value, "smooth");
}

void dev_reveal_rows(struct core_engine_core_engine *self, struct dev_followed_list *followed) {
    struct state_session *session = &self->session.value;
    if (followed->count || named_reveal(session)) {
        bool previous = false;
        struct slice_plan_value_list_pair_list commands =
            state_session_drain_command_overloads(session, keyed_or_following, &previous);
        uint32_t next = 0;
        while (next < commands.count) {
            struct slice_plan_value_list_pair command = commands.at[next++];
            if (command.second.count != 7)
                continue;
            const struct plan_value *args = command.second.at;
            const struct plan_value *outer = absent(&args[5]) ? nullptr : &args[5];
            const struct plan_value *offset = &args[6];
            bool smooth = smooth_behavior(&args[4]) && absent(offset);
            struct slot_id_list_option moved = {};
            if (offset->kind == PLAN_VALUE_NUMBER && !isfinite((float)offset->number)) {
                follow(followed, moved, smooth, ticket(commands, &next));
                continue;
            }
            struct slice_option list = plan_value_as_str(&args[0]);
            struct slot_id_option id = {};
            if (list.some)
                id = state_session_authored_row(session, list.value, &args[1], outer);
            struct f64_x2 from = {};
            if (id.some)
                from = core_engine_core_engine_travel(session, &self->view.numbers, id.value);
            state_session_restore_commands(session, LIST_OF(struct slice_plan_value_list_pair_list, command));
            dev_apply_authored_offsets(self);
            if (id.some) {
                moved.some = true;
                struct f64_x2 to = core_engine_core_engine_travel(session, &self->view.numbers, id.value);
                if (!f64_x2_equal(&from, &to))
                    PUSH(&moved.value, id.value);
            }
            follow(followed, moved, smooth, ticket(commands, &next));
        }
    }
    dev_apply_authored_offsets(self);
}

bool dev_reveal_elements(struct core_engine_core_engine *self, struct slice_plan_value_list_pair_list commands,
                         struct dev_followed_list *followed, struct api_write_list *writes, enum verdict *error) {
    uint32_t next = 0;
    while (next < commands.count) {
        struct plan_value_list args = commands.at[next++].second;
        struct slot_id_list_option moved = {};
        TRY(dev_reveal_element(self, args, writes, &moved, error));
        bool smooth = args.count && smooth_behavior(&args.at[args.count - 1]);
        follow(followed, moved, smooth, ticket(commands, &next));
    }
    struct dev_followed_list pending = *followed;
    followed->count = 0;
    EACH (reveal, pending) {
        enum verdict verdict = core_engine_core_engine_finish_reveal(self, reveal->ticket, reveal->outcome, writes);
        if (verdict != VERDICT_ACCEPTED && verdict != VERDICT_DROPPED) {
            *error = verdict;
            return false;
        }
    }
    return true;
}

struct u32_list dev_scrollable(struct core_engine_core_engine *self) {
    struct u32_list numbers = {};
    if (!self->session.some)
        return numbers;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    const struct core_session *core = state_session_core(session);
    EACH (id, core_engine_core_engine_mounted_slots(self, &reader)) {
        struct scene_kind_sites_site_pair_option site = publication_sites_site(&self->view.sites, core, *id);
        if (!site.some || (site.value.second.node_type != IDS_NODE_TYPE_LIST
                           && site.value.second.node_type != IDS_NODE_TYPE_SCROLL_VIEW))
            continue;
        struct u32_option number = reader_projection_number(&reader, *id);
        if (number.some)
            PUSH(&numbers, number.value);
    }
    return numbers;
}

struct u32_f64_x2_pair_list dev_scroll_offsets(struct core_engine_core_engine *self) {
    struct u32_f64_x2_pair_list offsets = {};
    if (!self->session.some)
        return offsets;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    EACH (number, dev_scrollable(self)) {
        struct slot_id_option id = node_numbers_resolve(&self->view.numbers, &reader, *number);
        if (!id.some)
            continue;
        struct f64_x2 travel = core_engine_core_engine_travel(session, &self->view.numbers, id.value);
        if (travel.at[0] != 0 || travel.at[1] != 0)
            PUSH(&offsets, {*number, travel});
    }
    return offsets;
}
#endif
