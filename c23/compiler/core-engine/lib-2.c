// engine/core-engine/src/lib.rs
#include "core-engine.h"
#include "development-turn.h"
#include "development-design.h"

// lib.rs:1001-1003
struct capability_info core_engine_core_engine_info(const struct data_capability *capability) {
    return data_capability_info(capability);
}

// lib.rs:1005-1022
enum verdict core_engine_core_engine_post(struct core_engine_core_engine *self, struct api_event event) {
    core_engine_core_engine_sync_auth_fence(self);
#if EXACT_NATIVE
    if (!self->receiver.captured && self->view.sites.submit && event.kind == API_EVENT_SHOWN
        && event.shown.input->kind == API_EVENT_SUBMIT)
        return core_engine_core_engine_enqueue(self, event, false, false);
#endif
    struct verdict_option refusal = core_engine_core_engine_refuse_posted(self, &event);
    if (refusal.some)
        return refusal.value;
    return core_engine_core_engine_enqueue(self, event, false, false);
}

// lib.rs:1029-1212
enum verdict core_engine_core_engine_run(struct core_engine_core_engine *self) {
    core_engine_core_engine_sync_auth_fence(self);
    struct queued_input *popped = POP_FRONT(&self->queue);
    if (!popped)
        return VERDICT_IDLE;
    // Rust moves the input out of the queue. A popped pointer stays readable only until the next push,
    // and the work below can push.
    struct queued_input queued_value = *popped;
    struct queued_input *queued = &queued_value;
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    if (queued->event.kind == API_EVENT_NATIVE && queued->event.native.kind == NATIVE_EVENT_KEY)
        self->window.prevented_key = (struct u64_option){};
#endif
#if EXACT_DISPATCH_RECEIPT
    self->receiver.dispatched = VERDICT_IDLE;
#endif
#if EXACT_BACK_FENCE_ACTIVE
    struct u64_option_option back_fence = core_engine_core_engine_advance_back_fence_on_pop(self);
#endif
    if (queued->wake.some)
        return core_engine_core_engine_fire_deadline(self, queued->wake.value.first,
                                                     queued->wake.value.second);
    if (!self->session.some && queued->event.kind == API_EVENT_CLOCK)
        return VERDICT_ENDED;
    enum verdict due_verdict =
        queued->arrival.some
            ? core_engine_core_engine_settle_timed_arrival(self, &queued->arrival, queued->order)
            : VERDICT_ACCEPTED;
    // The due work above can cover, disable or remove the input's target.
    if (queued->arrival_ms.some)
        core_engine_core_engine_live_due(self, queued->arrival_ms.value);
    if (queued->event.kind == API_EVENT_CLOCK) {
        struct verdict_option due = core_engine_core_engine_clock_due(self, queued->event.clock.by_ms);
        if (due.some) {
            core_engine_core_engine_finish_timed_arrival(self, false);
            return due.value;
        }
    }
    struct api_event admitted_event = {};
    enum verdict admit_error = VERDICT_DROPPED;
    bool admitted;
#if EXACT_NATIVE
    if (queued->delivery == NATIVE_DELIVERY_RETIRED_CLOSE) {
        admitted = false;
    } else if (queued->event.kind == API_EVENT_SHOWN && queued->delivery == NATIVE_DELIVERY_FINISH
               && core_engine_core_engine_finishes_use(self, queued->event.shown.input)) {
        admitted = true;
        admitted_event = *queued->event.shown.input;
    } else {
        admitted = core_engine_core_engine_admit_shown_input(self, queued->event, queued->captured,
                                                             &admitted_event, &admit_error);
    }
#else
    admitted = core_engine_core_engine_admit_shown_input(self, queued->event, queued->captured,
                                                         &admitted_event, &admit_error);
#endif
    if (!admitted)
        return core_engine_core_engine_refuse_input(self, admit_error, due_verdict);
    struct api_event event = admitted_event;
    struct api_event *input = &event;
    if (event.kind == API_EVENT_SHOWN) {
        struct api_event *shown = event.shown.input;
        uint32_t node;
        switch (shown->kind) {
        case API_EVENT_PRESS:
            node = shown->press.node;
            break;
        case API_EVENT_MOUSE_PRESS:
            node = shown->mouse_press.node;
            break;
        case API_EVENT_TEXT:
            node = shown->text.node;
            break;
        case API_EVENT_FIELD:
            node = shown->field.node;
            break;
        default:
            return core_engine_core_engine_refuse_input(self, VERDICT_DROPPED, due_verdict);
        }
        struct scene_target target = scene_target_new(event.shown.revision, node, event.shown.generation);
        if (!core_engine_core_engine_accepts_shown(self, target, shown))
            return core_engine_core_engine_refuse_input(self, VERDICT_DROPPED, due_verdict);
        input = shown;
    }
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    bool secure = queued->secure || core_engine_core_engine_secure(self, input);
#endif
#if EXACT_ENGINE_DEVELOPMENT
    // A masked key cannot reproduce the action when the test reopens this turn.
    if (secure && input->kind == API_EVENT_KEY)
        return core_engine_core_engine_refuse_input(self, VERDICT_APP_REFUSED, due_verdict);
    struct dev_turn aimed = dev_aim_input(self, input);
#endif
#if EXACT_BACK_FENCE_ACTIVE
    if (back_fence.some) {
        struct u64_option want = back_fence.value;
#if EXACT_NATIVE
        bool blocked = core_engine_core_engine_has_pending_dialog_show(self);
#else
        bool blocked = false;
#endif
        if (blocked || (want.some && !u64_option_equal(core_engine_core_engine_back_top_visit(self), want))) {
            self->receiver.dispatched = VERDICT_DROPPED;
            return core_engine_core_engine_refuse_input(self, VERDICT_DROPPED, due_verdict);
        }
    }
#endif
#if CORE_ENGINE_APP_MODULES
    // AppKit itself says whether a person is behind a call. It needs only the element.
    struct content_owner_id_option origin = {};
    bool person = EXACT_HOST_APPKIT
                  || (queued->captured
                      && posted_order_equal(queued->order, (struct posted_order){POSTED_ORDER_ARRIVAL}));
    if (person && self->plan->modules.count)
        origin = core_engine_core_engine_person_behind(self, input);
#endif
#if EXACT_NATIVE && CORE_ENGINE_APP_MODULES && CORE_ENGINE_NAMES_ISSUERS
    struct str_id_option issuer = core_engine_core_engine_issuing_action(self, input);
#endif
    struct api_write_list writes = {};
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    core_engine_core_engine_start_password_turn(self);
#endif
#if EXACT_ENGINE_DEVELOPMENT
    enum verdict verdict = core_engine_core_engine_dispatch_event(
        self, input, &writes, aimed.active ? &aimed.input : nullptr);
#else
    enum verdict verdict = core_engine_core_engine_dispatch_event(self, input, &writes);
#endif
#if EXACT_DISPATCH_RECEIPT
    self->receiver.dispatched = verdict;
#endif
    core_engine_core_engine_finish_timed_arrival(self, verdict == VERDICT_ACCEPTED);
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    if (secure) {
        enum secure_edit edit = input_mask(&event);
        // SELECT includes a field type, so the typed branch is the one that runs.
        if (!self->log.passwords)
            self->log.passwords = NEW(struct passwords);
        self->log.passwords->edit = (struct secure_edit_option){true, edit};
#if EXACT_ENGINE_DEVELOPMENT
        if (edit == SECURE_EDIT_TEXT && aimed.active) {
            EACH (old, aimed.old) {
                if (!slice_starts(old->second, TEXT("[")))
                    continue;
                EACH (write, writes) {
                    if (slice_equal(write->slot, old->first)) {
                        PUSH(&self->log.passwords->records, *old);
                        break;
                    }
                }
            }
        }
#endif
    }
#endif
    struct api_cause cause = {.kind = API_CAUSE_EVENT, .event = event};
    verdict = core_engine_core_engine_record_with_arrival(self, cause, verdict, writes, queued->arrival);
#if CORE_ENGINE_APP_MODULES
    if (origin.some && verdict == VERDICT_ACCEPTED) {
        struct api_turn *turn = LAST(self->log.turns);
        EACH (ticket, turn->released)
            u64_content_owner_id_map_put(&self->calls.activated, *ticket, origin.value);
    }
#endif
#if EXACT_NATIVE && CORE_ENGINE_APP_MODULES && CORE_ENGINE_NAMES_ISSUERS
    if (issuer.some && verdict == VERDICT_ACCEPTED) {
        struct api_turn *turn = LAST(self->log.turns);
        EACH (ticket, turn->released)
            u64_str_id_map_put(&self->calls.issuers, *ticket, issuer.value);
    }
#endif
#if EXACT_ENGINE_DEVELOPMENT
    dev_describe_last_turn(self, aimed, secure);
#endif
    return due_verdict != VERDICT_ACCEPTED ? due_verdict : verdict;
}

// lib.rs:1214-1289
bool core_engine_core_engine_sync(struct core_engine_core_engine *self, struct api_question question,
                                  struct answered *out, enum verdict *error) {
    core_engine_core_engine_drain(self);
    // The question reads the result the drained turns committed (LLP 1172.008.001 D2).
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
    if (question.kind == API_QUESTION_WAKELOCK) {
        if (!self->session.some) {
            *error = VERDICT_ENDED;
            return false;
        }
        struct wake_change change = core_engine_core_engine_wake_change(self);
        core_engine_core_engine_refresh_wake(self, change);
        *out = (struct answered){ANSWERED_WAKELOCK, .wakelock = wake_holders_state(&self->wake)};
        return true;
    }
#endif
    if (!self->session.some) {
        *error = VERDICT_ENDED;
        return false;
    }
    struct state_session *session = &self->session.value;
    switch (question.kind) {
    case API_QUESTION_FIND: {
        struct slot_id_option id = core_engine_core_engine_test_target(self, question.find.test_id);
        if (!id.some) {
            *out = (struct answered){ANSWERED_NODE, .node = {}};
            return true;
        }
        struct reader_projection reader = state_session_reader(session);
        struct u32_option node = reader_projection_number(&reader, id.value);
        if (!node.some) {
            *error = VERDICT_APP_REFUSED;
            return false;
        }
        *out = (struct answered){ANSWERED_NODE, .node = node};
        return true;
    }
    case API_QUESTION_DISABLED: {
        struct slot_id_option id = core_engine_core_engine_test_target(self, question.disabled.test_id);
        struct bool_option disabled = {};
        if (id.some) {
            struct reader_projection reader = state_session_reader(session);
            disabled =
                (struct bool_option){true, publication_state_slot_disabled(&self->view, &reader, id.value)};
        }
        *out = (struct answered){ANSWERED_DISABLED, .disabled = disabled};
        return true;
    }
    case API_QUESTION_TEXT: {
        struct slice_list texts = {};
        if (!core_engine_core_engine_texts(self, question.text.node, &texts, error))
            return false;
        *out = (struct answered){ANSWERED_TEXTS, .texts = texts};
        return true;
    }
    case API_QUESTION_SOURCES: {
#if EXACT_ENGINE_DEVELOPMENT
        if (self->inspect.dev) {
            *out = (struct answered){ANSWERED_TEXTS, .texts = dev_sources(self->inspect.dev)};
            return true;
        }
#endif
        struct slice_list sources = {};
        if (self->inspect.sites.some)
            sources = development_sites_sources(&self->inspect.sites.value);
        *out = (struct answered){ANSWERED_TEXTS, .texts = sources};
        return true;
    }
    case API_QUESTION_SITE: {
#if EXACT_ENGINE_DEVELOPMENT
        if (self->inspect.dev) {
            struct api_site_option site = dev_site(self, question.site.node);
            if (!site.some) {
                *error = VERDICT_APP_REFUSED;
                return false;
            }
            *out = (struct answered){ANSWERED_SITE, .site = site.value};
            return true;
        }
#endif
        struct reader_projection reader = state_session_reader(session);
        struct slot_id_option id = node_numbers_resolve(&self->view.numbers, &reader, question.site.node);
        if (!id.some) {
            *error = VERDICT_APP_REFUSED;
            return false;
        }
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), id.value);
        if (!site.some) {
            *error = VERDICT_APP_REFUSED;
            return false;
        }
        struct api_site_option node_site = {};
        if (self->inspect.sites.some)
            node_site =
                development_sites_node_site(&self->inspect.sites.value, site.value.second.declaration);
        if (!node_site.some) {
            *error = VERDICT_APP_REFUSED;
            return false;
        }
        *out = (struct answered){ANSWERED_SITE, .site = node_site.value};
        return true;
    }
    case API_QUESTION_SET_TOKEN:
#if EXACT_ENGINE_DEVELOPMENT
        return dev_edit_design_token(self, question.set_token.name, question.set_token.value, out, error);
#else
        // Design edits exist only in development builds.
        *error = VERDICT_APP_REFUSED;
        return false;
#endif
    case API_QUESTION_WAKELOCK:
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    UNREACHABLE("question kind");
}

// lib.rs:1291-1294
enum verdict core_engine_core_engine_deliver(struct core_engine_core_engine *self,
                                             const struct data_capability *capability,
                                             struct api_reply reply) {
    core_engine_core_engine_sync_auth_fence(self);
    return core_engine_core_engine_deliver_reply(self, capability, reply);
}

// lib.rs:1307-1309
struct api_work_data_capability_list core_engine_core_engine_take_work(struct core_engine_core_engine *self) {
    return core_engine_core_engine_released_http(self);
}

// lib.rs:1311-1313
struct u64_list core_engine_core_engine_take_cancelled(struct core_engine_core_engine *self) {
    return core_engine_core_engine_cancelled_work(self);
}

// lib.rs:1316-1323
enum verdict core_engine_core_engine_resize(struct core_engine_core_engine *self,
                                            struct api_viewport viewport) {
    enum verdict result =
        core_engine_core_engine_resize_viewport(false, self, viewport, (struct i32_x4_option){});
    return result == VERDICT_IDLE ? VERDICT_ACCEPTED : result;
}

// lib.rs:1335-1337
enum verdict core_engine_core_engine_acknowledge(struct core_engine_core_engine *self,
                                                 struct acknowledgement shown) {
    return core_engine_core_engine_settle(self, shown, true);
}

// lib.rs:1339-1341
enum verdict core_engine_core_engine_refuse(struct core_engine_core_engine *self,
                                            struct acknowledgement shown) {
    return core_engine_core_engine_settle(self, shown, false);
}

// lib.rs:1343-1345
bool core_engine_core_engine_open(struct core_engine_core_engine *self, struct slice url, struct slice *out,
                                  struct model_refusal *error) {
    return core_engine_core_engine_open_with_seed(self, url, nullptr, out, error);
}

// lib.rs:1347-1349
struct slice core_engine_core_engine_url(struct core_engine_core_engine *self) {
    return self->url;
}

// lib.rs:1351-1353
struct api_turn_list core_engine_core_engine_turns(struct core_engine_core_engine *self, uint64_t from) {
    return turn_log_since(&self->log, self->plan, from);
}

// lib.rs:1355-1357
uint64_t core_engine_core_engine_next_turn_index(struct core_engine_core_engine *self) {
    return core_engine_core_engine_recorded(self);
}

// lib.rs:1359-1368
void core_engine_core_engine_forget_turns(struct core_engine_core_engine *self, uint64_t before) {
#if EXACT_ENGINE_DEVELOPMENT
    uint64_t forgotten = turn_log_forget(&self->log, before);
    if (self->inspect.dev)
        RETAIN(detail, &self->inspect.dev->details, detail->key >= forgotten);
#else
    turn_log_forget(&self->log, before);
#endif
    if (self->session.some)
        state_session_forget_outcomes(&self->session.value);
}

// lib.rs:1401-1403
// The closure of `take_revision` observes nothing.
static void take_revision_observe_nothing(void *context, struct core_engine_core_engine *engine) {
    (void)context;
    (void)engine;
}

bool core_engine_core_engine_take_revision(struct core_engine_core_engine *self,
                                           struct scene_revision_option *out, struct slice *error) {
    return core_engine_core_engine_take_revision_observing_edits(self, take_revision_observe_nothing, nullptr,
                                                                 out, error);
}
