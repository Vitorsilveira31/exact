// engine/core-engine/src/dialogs.rs
#include "dialogs.h"

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
static bool core_engine_core_engine_dialog_transition_pending(struct core_engine_core_engine *self,
                                                              bool projected_only);
#endif

#if EXACT_NATIVE
// Whether the list holds `node`.
static bool dialog_list_has(struct u32_list list, uint32_t node) {
    EACH (item, list)
        if (*item == node)
            return true;
    return false;
}
#endif

#if EXACT_NATIVE
// dialogs.rs:84-97
bool core_engine_core_engine_select_dialog_commands(struct core_engine_core_engine *self, bool *out,
                                                    struct slice *error) {
    (void)error;
    bool required = self->view.sites.modal_back || queries_direct_dialog_commands_required(self->plan);
    self->view.dialogs.selected = required;
    self->view.dialogs.binds = required && queries_binds_dialog(self->plan);
    // An attached window has already selected its guards in attach_app.
    if (!self->window.app)
        core_engine_core_engine_select_declared_back_guards(self);
    if (self->session.some && required)
        state_session_select_dialog_commands(&self->session.value, boot_admitted_links(&self->admitted));
    *out = required;
    return true;
}
#endif

#if EXACT_NATIVE
// dialogs.rs:99-102
void core_engine_core_engine_select_declared_back_guards(struct core_engine_core_engine *self) {
    self->view.sites.back_guards = self->view.sites.back_guards || queries_back_guards_required(self->plan);
}
#endif

#if EXACT_NATIVE
// dialogs.rs:361-363
// Does the host need to acknowledge this revision to receive a dialog command?
bool core_engine_core_engine_has_in_flight_dialog_commands(struct core_engine_core_engine *self) {
    return self->view.dialogs.in_flight.some && self->view.dialogs.in_flight.value.second.count > 0;
}
#endif

#if EXACT_NATIVE
// dialogs.rs:366-368
bool core_engine_core_engine_has_in_flight_commands(struct core_engine_core_engine *self) {
    return self->window.in_flight_host_commands.some
           || core_engine_core_engine_has_in_flight_dialog_commands(self);
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:372-374
// A close followed by a reopen can leave both the final stack and mount unchanged.
void core_engine_core_engine_interrupt_dialog_pan(struct core_engine_core_engine *self) {
    self->view.dialogs.pan_interrupted = self->receiver.pan.some;
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:379-381
// A pending invoker uses the policy that will be projected after due work. `popover` says that
// the dialog was opened as one.
void core_engine_core_engine_check_live_request(struct core_engine_core_engine *self, uint64_t request,
                                                bool popover) {
    self->view.dialogs.live_request = (struct u64_bool_pair_option){true, {request, popover}};
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// The table of a scene side, which `snapshot_snapshot_row` takes with the row.
static const struct side *row_table_side(enum scene_table table) {
    EACH_SIDE(side) {
        if (side->table == table)
            return side;
    }
    UNREACHABLE("scene table without a side");
}

// Reads whether the dialog of a live request can still be asked to close.
struct takes_live_request_probe {
    struct core_engine_core_engine *self;
    uint32_t node;
    bool popover;
};

static bool takes_live_request_read(void *context, const struct snapshot_snapshot *scene) {
    const struct takes_live_request_probe *probe = context;
    const struct scene_dialog *row =
        snapshot_snapshot_row(row_table_side(SCENE_TABLE_DIALOG), scene, probe->node);
    if (!row)
        return false;
    uint32_t closedby = row->closedby;
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    if (probe->popover)
        closedby = core_engine_core_engine_popover_closedby(probe->self, row);
#endif
    return row->commanded != 0 && closedby != 0;
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:385-400
bool core_engine_core_engine_takes_live_request(struct core_engine_core_engine *self, uint32_t node,
                                                bool _popover) {
    struct takes_live_request_probe probe = {self, node, _popover};
    struct bool_option answer =
        core_engine_core_engine_with_input_scene_bool(self, takes_live_request_read, &probe);
    return answer.some && answer.value;
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:405-407
// If an earlier transition wins after due work, leave the request in the host queue. It must run
// in order when that transition is presented.
bool core_engine_core_engine_take_waiting_request(struct core_engine_core_engine *self) {
    bool waiting = self->view.dialogs.live_request.some;
    self->view.dialogs.live_request = (struct u64_bool_pair_option){};
    return waiting;
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:411-413
// The Android host supplies unprojected shows before a request or pan sample.
void core_engine_core_engine_set_pan_shows(struct core_engine_core_engine *self,
                                           struct u32_bool_pair_list shows) {
    self->view.dialogs.invoker_shows = u32_bool_pair_list_clone(shows);
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// Probe of a dialog's opening against the input scene.
struct dialog_open_probe {
    uint32_t target;
    bool modal;
};

static bool dialog_can_open_read(void *context, const struct snapshot_snapshot *scene) {
    const struct dialog_open_probe *probe = context;
    return snapshot_snapshot_dialog_can_open(scene, probe->target, probe->modal);
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:418-425
// The host applies a projected show to the frozen snapshot, even when a later input has already
// changed the live target.
bool core_engine_core_engine_dialog_can_open(struct core_engine_core_engine *self, uint32_t target,
                                             bool projected, bool modal) {
    if (projected)
        return snapshot_snapshot_dialog_can_open(producer_snapshot(&self->view.scene), target, modal);
    struct dialog_open_probe probe = {target, modal};
    struct bool_option answer =
        core_engine_core_engine_with_input_scene_bool(self, dialog_can_open_read, &probe);
    return answer.some && answer.value;
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:428-434
bool core_engine_core_engine_dialog_interrupts_pan(struct core_engine_core_engine *self,
                                                   struct scene_target target) {
    return (self->view.dialogs.pan_interrupted
            && core_engine_core_engine_finishing_pan(self, target, NATIVE_EVENT_PAN_RELEASE).some)
           || core_engine_core_engine_dialog_transition_pending(self, false);
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// Whether a pending command survives a request or pan that starts: a show that the presented
// dialog already has is redundant.
static bool dialog_command_keeps(const struct dialog_state *d, const struct dialog_command *c) {
    return !(c->action == DIALOG_ACTION_SHOW_MODAL || c->action == DIALOG_ACTION_SHOW)
           || !dialog_list_has(d->presented, c->target);
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:440-456
// A redundant show before a deferred close must not replay after the close.
// Remove redundant shows from the checked batches before cancel or close
// handlers can append a new show.
bool core_engine_core_engine_begin_pan_request(struct core_engine_core_engine *self, bool projected_only) {
    if (core_engine_core_engine_dialog_transition_pending(self, projected_only))
        return false;
    struct dialog_state *d = &self->view.dialogs;
    if (d->in_flight.some)
        RETAIN(c, &d->in_flight.value.second, dialog_command_keeps(d, c));
    if (!projected_only)
        RETAIN(c, &d->pending, dialog_command_keeps(d, c));
    return true;
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// Whether a command changes the presented dialogs, as the projected or the live state reads them.
static bool dialog_command_changes(struct core_engine_core_engine *self, struct dialog_command c,
                                   bool projected) {
    bool open = dialog_list_has(self->view.dialogs.presented, c.target);
    switch (c.action) {
    case DIALOG_ACTION_SHOW_MODAL:
    case DIALOG_ACTION_SHOW:
        return !open
               && core_engine_core_engine_dialog_can_open(self, c.target, projected,
                                                          c.action == DIALOG_ACTION_SHOW_MODAL);
    case DIALOG_ACTION_TOGGLE:
        return open || core_engine_core_engine_dialog_can_open(self, c.target, projected, false);
    default:
        return open;
    }
}
#endif

#if EXACT_NATIVE && EXACT_CANVAS_PANS && EXACT_DIALOGS
// dialogs.rs:461-500
// The first effective transition interrupts even if later commands restore the stack. A projected
// request follows only the commands in the same frozen revision.
static bool core_engine_core_engine_dialog_transition_pending(struct core_engine_core_engine *self,
                                                              bool projected_only) {
    const struct dialog_state *d = &self->view.dialogs;
    if (d->in_flight.some)
        EACH (c, d->in_flight.value.second)
            if (dialog_command_changes(self, *c, true))
                return true;
    if (projected_only)
        return false;
#if EXACT_INVOKERS
    EACH (opener, d->openers)
        if (opener->modal.some && !dialog_list_has(d->presented, opener->modal.value.first)
            && core_engine_core_engine_dialog_can_open(self, opener->modal.value.first, false, true))
            return true;
#endif
    EACH (c, d->pending)
        if (dialog_command_changes(self, *c, false))
            return true;
    EACH (show, d->invoker_shows)
        if (core_engine_core_engine_dialog_can_open(self, show->first, false, show->second))
            return true;
    return false;
}
#endif

#if EXACT_NATIVE
// dialogs.rs:535-543
bool core_engine_core_engine_has_pending_dialog_show(struct core_engine_core_engine *self) {
    const struct dialog_state *d = &self->view.dialogs;
#if EXACT_INVOKERS
    EACH (opener, d->openers)
        if (opener->modal.some)
            return true;
#endif
    EACH (c, d->pending)
        if (c->action == DIALOG_ACTION_SHOW_MODAL)
            return true;
    if (d->in_flight.some)
        EACH (c, d->in_flight.value.second)
            if (c->action == DIALOG_ACTION_SHOW_MODAL)
                return true;
    return false;
}
#endif

#if EXACT_NATIVE
// dialogs.rs:546-548
// True when `Event::Back` on the live stack top will intercept through an active back guard.
bool core_engine_core_engine_back_top_is_guarded(struct core_engine_core_engine *self) {
    return self->view.sites.back_guards && core_engine_core_engine_find_active_back_guard(self).some;
}
#endif

#if EXACT_NATIVE
// dialogs.rs:554-565
bool core_engine_core_engine_acknowledge_dialogs(struct core_engine_core_engine *self,
                                                 struct acknowledgement shown,
                                                 struct dialog_command_list *out, enum verdict *error) {
    enum verdict verdict = core_engine_core_engine_acknowledge(self, shown);
    if (verdict == VERDICT_ACCEPTED) {
        *out = state_take_commands_dialog_command(&self->view.dialogs.in_flight, shown);
        return true;
    }
    *error = verdict;
    return false;
}
#endif

#if EXACT_NATIVE
// dialogs.rs:567-596
void core_engine_core_engine_set_presented_dialogs(struct core_engine_core_engine *self,
                                                   struct u32_list open) {
    struct dialog_state *dialogs = &self->view.dialogs;
    size_t kept = 0;
    for (size_t i = 0; i < dialogs->turnovers.count; i++) {
        struct u32_turnover_pair *turnover = &dialogs->turnovers.at[i];
        if (dialog_list_has(open, turnover->first)) {
            if (dialog_list_has(dialogs->presented, turnover->first)
                && turnover->second != TURNOVER_OPENING) {
                dialogs->turnovers.at[kept++] = *turnover;
                continue;
            }
            // The new opening can reuse both the node and its generation. Any close
            // already in the queue belongs to an earlier opening. Keep its FIFO turn.
            EACH (queued, self->queue) {
                struct api_event *input =
                    queued->event.kind == API_EVENT_SHOWN ? queued->event.shown.input : &queued->event;
                if (input->kind == API_EVENT_NATIVE && input->native.target.node == turnover->first
                    && input->native.kind == NATIVE_EVENT_CLOSE)
                    queued->delivery = NATIVE_DELIVERY_RETIRED_CLOSE;
            }
            continue;
        }
        if (turnover->second == TURNOVER_LEAVING)
            turnover->second = TURNOVER_OPENING;
        dialogs->turnovers.at[kept++] = *turnover;
    }
    dialogs->turnovers.count = kept;
    dialogs->presented = u32_list_clone(open);
}
#endif
