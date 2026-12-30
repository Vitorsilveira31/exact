// engine/core-engine/src/dialogs.rs
#include "core-engine.h"

#if EXACT_NATIVE
static void dialogs_turn_over(struct u32_turnover_pair_list *turnovers, uint32_t node, enum turnover next);
static bool core_engine_core_engine_is_bound(struct core_engine_core_engine *self, uint32_t node);
#endif

// A dialog opening that is still to be checked against what the host shows.
struct dialog_opening {
    uint32_t node;
    struct u32_u32_pair_option source;
};
LIST(dialog_opening_list, struct dialog_opening);

// The state of one `resolve_dialog_commands` pass.
struct resolve_pass {
    struct core_engine_core_engine *self;
    const struct snapshot_snapshot *scene;
    struct state_session *session;
    struct dialog_state *dialogs;
    struct u32_list bound;
    struct u32_list shows;
    struct dialog_opening_list open;
};

// The command targets a `resolve` of the collected commands reads.
struct dialog_targets {
    struct slice_command_target_map by_id;
    const struct reader_projection *reader;
    const struct core_plan_paint_reader *style;
};

#if EXACT_NATIVE
static bool dialogs_node_in(struct u32_list list, uint32_t node) {
    EACH (x, list)
        if (*x == node)
            return true;
    return false;
}

static bool dialogs_find_node(struct u32_list list, uint32_t node, size_t *at) {
    for (size_t i = 0; i < list.count; i++) {
        if (list.at[i] == node) {
            *at = i;
            return true;
        }
    }
    return false;
}

static bool dialogs_same_source(struct u32_u32_pair_option a, struct u32_u32_pair_option b) {
    if (a.some != b.some)
        return false;
    return !a.some || (a.value.first == b.value.first && a.value.second == b.value.second);
}

static bool dialogs_has_turnover(const struct u32_turnover_pair_list *turnovers, uint32_t node,
                                 enum turnover kind) {
    EACH (entry, *turnovers)
        if (entry->first == node && entry->second == kind)
            return true;
    return false;
}

// `Vec::swap_remove` of the element at `at`.
static void dialogs_swap_remove_turnover(struct u32_turnover_pair_list *turnovers, size_t at) {
    turnovers->at[at] = turnovers->at[--turnovers->count];
}

#if EXACT_NATIVE
static const struct scene_invocation_slice_pair *dialogs_invocation(const struct snapshot_snapshot *scene,
                                                                    uint32_t node) {
    return u64_scene_invocation_slice_pair_map_get(scene_invocation_of(&scene->sides), node);
}

// dialogs.rs:253-258
static bool dialogs_is_search(const struct snapshot_snapshot *scene, uint32_t id) {
    const struct scene_item *item = snapshot_snapshot_item(scene, id);
    return item && item->node.kind == SCENE_KIND_FIELD
           && u64_chrome_item_slice_pair_map_get(chrome_item_of(&scene->sides), id);
}

// Whether the host presents the dialog of `id` as a sheet, which AppKit dismisses with everything above it.
// dialogs.rs:259-262
static bool dialogs_is_sheet(const struct snapshot_snapshot *scene, uint32_t id) {
    const struct scene_dialog_slice_pair *row =
        u64_scene_dialog_slice_pair_map_get(scene_dialog_of(&scene->sides), id);
    return EXACT_HOST_APPKIT && row && row->first.kind == 1;
}
#endif

// dialogs.rs:250
static bool dialogs_live(const struct resolve_pass *pass, uint32_t node, uint32_t generation) {
    return state_session_shown_target(pass->session, &pass->self->view.numbers, node, generation).some;
}

// A popover whose target or source is no longer on screen.
// dialogs.rs:286-287
static bool dialogs_popover_dead(const struct resolve_pass *pass, uint32_t id,
                                 struct popover_target popover) {
    if (!dialogs_live(pass, id, popover.generation))
        return true;
    return popover.source.some
           && !dialogs_live(pass, popover.source.value.first, popover.source.value.second);
}

// dialogs.rs:137-140
static bool dialogs_drain_predicate(void *context, struct slice name, size_t argc) {
    (void)context;
    return slice_in(name, "showModal", "showPopover", "hidePopover")
           || (slice_is(name, "close") && argc != 0);
}

// `resolve` of a command's argument: the target's node and the generation of its mount.
// dialogs.rs:148-153
static bool dialogs_target(const struct dialog_targets *targets, const struct plan_value *arg,
                           struct u32_u32_pair *out) {
    struct slice_option key = plan_value_as_str(arg);
    if (!key.some)
        return false;
    struct command_target *target = slice_command_target_map_get(targets->by_id, key.value);
    if (!target)
        return false;
    struct u32_option generation = core_plan_paint_reader_list_generation(targets->style, target->slot);
    if (!generation.some) {
        struct text_node_option row = reader_projection_get(targets->reader, target->slot);
        if (!row.some)
            return false;
        generation = (struct u32_option){true, row.value.mount_generation};
    }
    *out = (struct u32_u32_pair){target->node, generation.value};
    return true;
}

// One drained command, `(name, args)`, as a dialog command. A command that does not resolve is dropped.
// dialogs.rs:155-173
static void dialogs_parse_command(const struct dialog_targets *targets, struct slice name,
                                  const struct plan_value_list *args, struct dialog_command_list *pending) {
    struct u32_u32_pair resolved;
    if (!args->count || !dialogs_target(targets, &args->at[0], &resolved))
        return;
    enum dialog_action action = DIALOG_ACTION_CLOSE;
    if (slice_is(name, "showModal"))
        action = DIALOG_ACTION_SHOW_MODAL;
    else if (slice_is(name, "showPopover"))
        action = DIALOG_ACTION_SHOW;
    else if (slice_is(name, "hidePopover"))
        action = DIALOG_ACTION_HIDE;
    struct u32_u32_pair_option source = {};
    if (action == DIALOG_ACTION_SHOW && args->count > 1 && plan_value_as_str(&args->at[1]).some) {
        struct u32_u32_pair second;
        if (!dialogs_target(targets, &args->at[1], &second))
            return;
        source = (struct u32_u32_pair_option){true, second};
    }
    struct popover_target_option popover = {};
    if (action == DIALOG_ACTION_SHOW || action == DIALOG_ACTION_HIDE)
        popover = (struct popover_target_option){true, {resolved.second, source}};
    PUSH(pending, ((struct dialog_command){resolved.first, action, popover}));
}
#endif

#if EXACT_NATIVE
// Whether the pending command stays, after the state of the pass changes what it names.
// dialogs.rs:285-327
static bool dialogs_keeps_command(struct resolve_pass *pass, struct dialog_command *command) {
    uint32_t id = command->target;
    if (command->popover.some && dialogs_popover_dead(pass, id, command->popover.value))
        return false;
    if (command->action == DIALOG_ACTION_SHOW_MODAL) {
        size_t at;
        if (dialogs_find_node(pass->shows, id, &at)) {
            pass->shows.at[at] = pass->shows.at[--pass->shows.count];
            if (dialogs_node_in(pass->shows, id))
                return false;
        }
    }
    struct u32_u32_pair_option source =
        command->popover.some ? command->popover.value.source : (struct u32_u32_pair_option){};
    struct dialog_state *dialogs = pass->dialogs;
    size_t pos = 0;
    bool found = false;
    for (size_t i = 0; i < pass->open.count && !found; i++) {
        if (pass->open.at[i].node == id) {
            pos = i;
            found = true;
        }
    }
    bool closing = dialogs_has_turnover(&dialogs->turnovers, id, TURNOVER_CLOSING);
    if (command->action == DIALOG_ACTION_SHOW_MODAL && (!found || closing)
        && dialogs_node_in(pass->bound, id)) {
        bool leaving = dialogs_node_in(dialogs->presented, id);
        dialogs_turn_over(&dialogs->turnovers, id, leaving ? TURNOVER_LEAVING : TURNOVER_OPENING);
    } else if (command->action == DIALOG_ACTION_CLOSE && found && dialogs_node_in(pass->bound, id)) {
        dialogs_turn_over(&dialogs->turnovers, id, TURNOVER_CLOSING);
    }
    if (!found) {
        if (command->action == DIALOG_ACTION_CLOSE && (closing || dialogs_is_search(pass->scene, id)))
            return true;
        if (command->action == DIALOG_ACTION_CLOSE || command->action == DIALOG_ACTION_HIDE)
            return false;
        PUSH(&pass->open, ((struct dialog_opening){id, source}));
        return true;
    }
    if (command->action == DIALOG_ACTION_SHOW) {
        if (!pass->open.at[pos].source.some || dialogs_same_source(pass->open.at[pos].source, source))
            return false;
        pass->open.at[pos].source = source;
        return true;
    }
    // AppKit dismisses every presentation above a closing sheet.
    if (command->action == DIALOG_ACTION_CLOSE && dialogs_is_sheet(pass->scene, id)) {
        pass->open.count = pos;
        return true;
    }
    if (command->action == DIALOG_ACTION_CLOSE || command->action == DIALOG_ACTION_HIDE)
        REMOVE(&pass->open, pos, 1);
    return true;
}
#endif

#if EXACT_NATIVE
// dialogs.rs:72-77
static void dialogs_turn_over(struct u32_turnover_pair_list *turnovers, uint32_t node, enum turnover next) {
    for (uint32_t i = 0; i < turnovers->count; i++) {
        if (turnovers->at[i].first == node) {
            turnovers->at[i].second = next;
            return;
        }
    }
    PUSH(turnovers, ((struct u32_turnover_pair){node, next}));
}
#endif

#if EXACT_NATIVE
// The opening of an `openers` entry, once the host's scene is known: it is queued as a command when it still holds.
// dialogs.rs:187-243
static void dialogs_queue_opener(const struct snapshot_snapshot *scene, struct dialog_state *dialogs,
                                 const struct opener *opener, size_t *inserted) {
    struct u32_u32_pair source = opener->source;
    const struct scene_invocation_slice_pair *row = dialogs_invocation(scene, source.first);
    if (!row)
        return;
    struct scene_invocation inv = row->first;
    bool is_show_modal = inv.command == scene_dialog_command(DIALOG_ACTION_SHOW_MODAL);
    bool is_show = inv.command == scene_dialog_command(DIALOG_ACTION_SHOW);
    bool is_toggle = inv.command == scene_dialog_command(DIALOG_ACTION_TOGGLE);
    if (!(is_show_modal || is_show || is_toggle))
        return;
    const struct scene_item *source_item = snapshot_snapshot_item(scene, source.first);
    if (!source_item || source_item->node.generation != source.second)
        return;
    const struct scene_item *target = snapshot_snapshot_item(scene, inv.target);
    if (!target)
        return;
    if (opener->modal.some) {
        struct u32_u32_pair mount = opener->modal.value;
        struct scene_target source_target = {scene->header.revision, source.first, source.second};
        if (!is_show_modal || mount.first != inv.target || mount.second != target->node.generation
            || !snapshot_snapshot_accepts_back_target(scene, source_target)
            || snapshot_snapshot_inert(scene, inv.target))
            return;
    }
    // A Back command belongs between the actions that preceded and followed it.
    // An idle press still yields to any explicit command for the same target.
    size_t at = dialogs->pending.count;
    if (opener->modal.some) {
        at = opener->after + *inserted;
        if (at > dialogs->pending.count)
            at = dialogs->pending.count;
    }
    for (size_t i = at; i-- > 0;) {
        if (dialogs->pending.at[i].target != inv.target)
            continue;
        enum dialog_action action = dialogs->pending.at[i].action;
        if (!opener->modal.some || (action != DIALOG_ACTION_CLOSE && action != DIALOG_ACTION_HIDE))
            return;
        break;
    }
    if (opener->modal.some)
        (*inserted)++;
    struct dialog_command command = {
        inv.target, is_show_modal ? DIALOG_ACTION_SHOW_MODAL : DIALOG_ACTION_SHOW, {}};
    if (!is_show_modal)
        command.popover = (struct popover_target_option){true, {target->node.generation, {true, source}}};
    INSERT(&dialogs->pending, at, command);
}
#endif

#if EXACT_NATIVE && EXACT_INVOKERS
// dialogs.rs:48-54
void dialog_state_queue_back(struct dialog_state *self, struct u32_u32_pair source,
                             struct u32_u32_pair target) {
    PUSH(&self->openers, ((struct opener){source, {true, target}, self->pending.count}));
}
#endif

#if EXACT_NATIVE
// dialogs.rs:56-69
void dialog_state_clear_open(struct dialog_state *self) {
    self->pending.count = 0;
#if EXACT_INVOKERS
    self->openers.count = 0;
#endif
    self->in_flight = (struct acknowledgement_dialog_command_list_pair_option){};
    self->presented.count = 0;
    self->turnovers.count = 0;
#if EXACT_CANVAS_PANS && EXACT_DIALOGS
    self->pan_interrupted = false;
    self->invoker_shows.count = 0;
    self->live_request = (struct u64_bool_pair_option){};
#endif
}

// dialogs.rs:104-109
void core_engine_core_engine_sync_dialog_open(struct core_engine_core_engine *self) {
    dialog_state_clear_open(&self->view.dialogs);
    if (self->session.some && self->view.dialogs.selected)
        state_session_select_dialog_commands(&self->session.value, boot_admitted_links(&self->admitted));
}
#endif

#if EXACT_NATIVE && EXACT_INVOKERS
// An interest target can already be mounted when the press mounts its command target.
// dialogs.rs:113-131
struct opener_option core_engine_core_engine_idle_invoker(struct core_engine_core_engine *self,
                                                          struct slot_id id) {
    if (!self->view.sites.invokers)
        return (struct opener_option){};
    struct u32_option held = node_numbers_held(&self->view.numbers, id);
    if (!held.some)
        return (struct opener_option){};
    uint32_t node = held.value;
    if (!self->view.last.some || !dialogs_invoker(&self->view.last.value.dialogs, node))
        return (struct opener_option){};
    const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
    // Without `exact_interest`, any invocation on the node makes the press no idle invoker.
    const struct scene_invocation_slice_pair *row = dialogs_invocation(scene, node);
    if (row && (!EXACT_INTEREST || row->first.command != 0))
        return (struct opener_option){};
    const struct scene_item *item = snapshot_snapshot_item(scene, node);
    if (!item)
        return (struct opener_option){};
    return (struct opener_option){true, {{node, item->node.generation}, {}, 0}};
}
#endif

#if EXACT_NATIVE
// dialogs.rs:133-176
void core_engine_core_engine_collect_dialog_commands(struct core_engine_core_engine *self) {
    if (!self->session.some || !self->view.dialogs.selected)
        return;
    struct state_session *session = &self->session.value;
    struct slice_plan_value_list_pair_list commands =
        state_session_drain_command_overloads(session, dialogs_drain_predicate, nullptr);
    if (!commands.count)
        return;
    // Pin both mounts before a later input can reuse an authored name.
    struct reader_projection reader = state_session_reader(session);
    struct core_plan_paint_reader style = state_session_style_reader(session);
    struct dialog_targets targets = {core_engine_core_engine_command_targets(self), &reader, &style};
    EACH (command, commands)
        dialogs_parse_command(&targets, command->first, &command->second, &self->view.dialogs.pending);
}

// dialogs.rs:178-328
void core_engine_core_engine_resolve_dialog_commands(struct core_engine_core_engine *self) {
    core_engine_core_engine_collect_dialog_commands(self);
    struct dialog_state *dialogs = &self->view.dialogs;
#if EXACT_INVOKERS
    if (dialogs->openers.count) {
        const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
        size_t inserted = 0;
        struct opener_list openers = dialogs->openers;
        dialogs->openers = (struct opener_list){};
        EACH (opener, openers)
            dialogs_queue_opener(scene, dialogs, opener, &inserted);
    }
#endif
    if (!core_engine_core_engine_has_pending_dialog_commands(self))
        return;
    if (!self->session.some)
        UNREACHABLE("mounted dialog target");
    struct resolve_pass pass = {
        .self = self,
        .scene = producer_snapshot(&self->view.scene),
        .session = &self->session.value,
        .dialogs = dialogs,
    };
    // Only the host can tell whether a named anchor is visible and attached.
    // Keep a distinct fallback until a window show or a confirmed presentation.
    if (dialogs->binds) {
        EACH (command, dialogs->pending)
            if (core_engine_core_engine_is_bound(self, command->target))
                PUSH(&pass.bound, command->target);
        EACH (turnover, dialogs->turnovers)
            if (core_engine_core_engine_is_bound(self, turnover->first))
                PUSH(&pass.bound, turnover->first);
        EACH (command, dialogs->pending)
            if (command->action == DIALOG_ACTION_SHOW_MODAL && dialogs_node_in(pass.bound, command->target))
                PUSH(&pass.shows, command->target);
    }
    RETAIN(turnover, &dialogs->turnovers, dialogs_node_in(pass.bound, turnover->first));
    EACH (id, dialogs->presented)
        PUSH(&pass.open, ((struct dialog_opening){*id, {}}));
    // A close also withdraws an opening that the host still holds back.
    EACH (turnover, dialogs->turnovers)
        if (turnover->second == TURNOVER_OPENING)
            PUSH(&pass.open, ((struct dialog_opening){turnover->first, {}}));
    RETAIN(command, &dialogs->pending, dialogs_keeps_command(&pass, command));
}

// dialogs.rs:336-338
size_t core_engine_core_engine_pending_dialog_command_count(struct core_engine_core_engine *self) {
    return self->view.dialogs.pending.count;
}

// dialogs.rs:340-347
bool core_engine_core_engine_has_pending_dialog_commands(struct core_engine_core_engine *self) {
    struct dialog_state *dialogs = &self->view.dialogs;
#if EXACT_INVOKERS
    if (dialogs->openers.count)
        return true;
#endif
    return dialogs->selected && dialogs->pending.count != 0;
}

// dialogs.rs:349-358
void core_engine_core_engine_bind_dialog_revision(struct core_engine_core_engine *self,
                                                  const struct scene_revision *revision) {
    if (!revision || !self->view.dialogs.selected)
        return;
    struct scene_header h = revision->header;
    struct acknowledgement ack = acknowledgement_new(h.session, h.revision, h.generation);
    struct dialog_command_list commands = TAKE(&self->view.dialogs.pending);
    self->view.dialogs.in_flight =
        (struct acknowledgement_dialog_command_list_pair_option){true, {ack, commands}};
}

#if EXACT_NATIVE
// Whether an item opens the dialog (LLP 1259.003).
// dialogs.rs:503-510
static bool core_engine_core_engine_is_bound(struct core_engine_core_engine *self, uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return false;
    struct handlers_row_option close =
        state_session_handler_row(mounted.value.first, mounted.value.second, EVENT_KIND_CLOSE);
    return close.some && queries_closes_bound_dialog(self->plan, &close.value);
}
#endif

// Whether a `close` event ends an opening whose item the state no longer holds.
// dialogs.rs:513-532
bool core_engine_core_engine_retires_close(struct core_engine_core_engine *self, uint32_t node) {
    if (!self->view.dialogs.binds)
        return false;
    core_engine_core_engine_collect_dialog_commands(self);
    struct dialog_state *dialogs = &self->view.dialogs;
    const struct dialog_command *last = nullptr;
    EACH_BACK (command, dialogs->pending)
        if (command->target == node) {
            last = command;
            break;
        }
    if (last && last->action == DIALOG_ACTION_SHOW_MODAL)
        return core_engine_core_engine_is_bound(self, node);
    struct u32_turnover_pair_list *turnovers = &dialogs->turnovers;
    size_t at = 0;
    bool found = false;
    for (size_t i = 0; i < turnovers->count && !found; i++) {
        if (turnovers->at[i].first == node) {
            at = i;
            found = true;
        }
    }
    if (!found)
        return false;
    enum turnover turnover = turnovers->at[at].second;
    if (turnover != TURNOVER_OPENING)
        dialogs_swap_remove_turnover(turnovers, at);
    return turnover != TURNOVER_CLOSING;
}
#endif
