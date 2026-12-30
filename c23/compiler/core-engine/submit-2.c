// engine/core-engine/src/submit.rs
#include "core-engine.h"

// submit.rs:38-45
#define FOCUS_PAIRS (!EXACT_CORE_PRODUCT || EXACT_HOST_APPKIT || EXACT_FOCUS_PAIRS)
#define FOCUS_WITHIN (!EXACT_CORE_PRODUCT || EXACT_FOCUS_PAIRS)

// A focus listener as the route collects it: whether its action takes the event's arguments.
struct focus_candidate {
    struct slot_id slot;
    enum event_kind kind;
    bool wants;
};
LIST(focus_candidate_list, struct focus_candidate);

// The names that a focus event carries: the target's id, and the other element's id or none.
struct focus_names {
    struct plan_value target, other;
};

// One listener of a key event, in the order that the key walk visits them.
struct key_step {
    struct slot_id slot;
    enum event_kind kind;
};
LIST(key_step_list, struct key_step);

#if EXACT_NATIVE && CORE_ENGINE_APP_MODULES
static bool core_engine_core_engine_follows_a_person(struct core_engine_core_engine *self,
                                                     struct scene_target target, enum native_event kind);
#endif
enum verdict core_engine_core_engine_deliver_focus_route(
    struct core_engine_core_engine *self, struct slot_id_event_kind_plan_value_option_triple_list route,
    struct api_write_list *writes, enum verdict verdict);

static bool presented_has(struct u32_list list, uint32_t item) {
    EACH (x, list)
        if (*x == item)
            return true;
    return false;
}

static bool slot_listed(struct slot_id_list list, struct slot_id slot) {
    EACH (x, list)
        if (slot_id_equal(*x, slot))
            return true;
    return false;
}

// The focus listener of `kind` on `slot`, when a handler of that kind is there.
static bool focus_candidate_of(struct core_engine_core_engine *self, struct state_session *session,
                               struct slot_id slot, enum event_kind kind, struct focus_candidate *out) {
    struct handlers_row_option handler = state_session_handler_row(session, slot, kind);
    if (!handler.some)
        return false;
    bool wants = handler.value.args.len < plan_action(self->plan, handler.value.action)->params.len;
    *out = (struct focus_candidate){slot, kind, wants};
    return true;
}

// The ancestors of a focus target take the bubbling listener, in the order of the walk.
struct focus_bubble {
    struct core_engine_core_engine *self;
    struct state_session *session;
    enum event_kind kind;
    struct focus_candidate_list *route;
};

static bool focus_bubble_visit(void *context, struct slot_id slot) {
    struct focus_bubble *walk = context;
    struct focus_candidate candidate;
    if (focus_candidate_of(walk->self, walk->session, slot, walk->kind, &candidate))
        PUSH(walk->route, candidate);
    return false;
}

static bool focus_collect(void *context, struct slot_id slot) {
    PUSH((struct slot_id_list *)context, slot);
    return false;
}

// The `id` property of an element, which the focus event names.
static bool focus_name(struct state_session *session, struct slot_id slot, struct slice_option *out,
                       enum verdict *error) {
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option node = reader_projection_get(&reader, slot);
    if (!node.some) {
        *error = VERDICT_DROPPED;
        return false;
    }
    struct core_fault fault;
    if (!properties_properties_owned(&node.value.properties, STRING_PROPERTY_ID, out, &fault)) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    return true;
}

#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT || CORE_ENGINE_TYPED_DRAG || CORE_ENGINE_FORM_CONTROLS
// submit.rs:423-438
struct slot_id_option core_engine_core_engine_live_native_slot(struct core_engine_core_engine *self,
                                                               struct scene_target target,
                                                               bool check_disabled) {
    if (!self->session.some)
        return (struct slot_id_option){};
    struct state_session *session = &self->session.value;
    struct slot_id_option id =
        state_session_shown_target(session, &self->view.numbers, target.node, target.generation);
    if (!id.some)
        return (struct slot_id_option){};
    struct reader_projection reader = state_session_reader(session);
    if (check_disabled && publication_state_slot_disabled(&self->view, &reader, id.value))
        return (struct slot_id_option){};
    if (core_engine_core_engine_slot_inert(self, &reader, id.value))
        return (struct slot_id_option){};
    return id;
}
#endif

#if CORE_ENGINE_APP_MODULES
// submit.rs:443-455
struct content_owner_id_option core_engine_core_engine_person_behind(struct core_engine_core_engine *self,
                                                                     const struct api_event *input) {
    uint32_t node = 0, generation = 0;
    switch (input->kind) {
    case API_EVENT_PRESS:
    case API_EVENT_TEXT: {
        node = input->kind == API_EVENT_PRESS ? input->press.node : input->text.node;
        struct u32_option node_generation = core_engine_core_engine_node_generation(self, node);
        if (!node_generation.some)
            return (struct content_owner_id_option){};
        generation = node_generation.value;
        break;
    }
#if EXACT_NATIVE
    case API_EVENT_SUBMIT:
        node = input->submit.target.node;
        generation = input->submit.target.generation;
        break;
    case API_EVENT_NATIVE:
        if (!core_engine_core_engine_follows_a_person(self, input->native.target, input->native.kind))
            return (struct content_owner_id_option){};
        node = input->native.target.node;
        generation = input->native.target.generation;
        break;
#endif
    default:
        return (struct content_owner_id_option){};
    }
    return (struct content_owner_id_option){true, {node, generation}};
}
#endif

#if EXACT_NATIVE && CORE_ENGINE_APP_MODULES
// submit.rs:459-471
// A range sends input all along a drag, and change when the person lets go.
static bool core_engine_core_engine_follows_a_person(struct core_engine_core_engine *self,
                                                     struct scene_target target, enum native_event kind) {
    switch (kind) {
    case NATIVE_EVENT_ACTIVATE:
    case NATIVE_EVENT_SUBMIT:
    case NATIVE_EVENT_CONTROL_CHANGE:
    case NATIVE_EVENT_DOUBLE_TAP:
    case NATIVE_EVENT_SWIPE_LEFT:
    case NATIVE_EVENT_SWIPE_RIGHT:
#if EXACT_ATOM_PRESS
    case NATIVE_EVENT_ATOM_PRESS:
#endif
        return true;
    case NATIVE_EVENT_CONTROL_INPUT: {
        struct slot_id_option live = core_engine_core_engine_live_native_slot(self, target, true);
        if (!live.some)
            return false;
        const struct core_session *core = state_session_core(&self->session.value);
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, core, live.value);
        return !(site.some && site.value.first == SCENE_KIND_RANGE);
    }
    default:
        return false;
    }
}
#endif

// submit.rs:487-500
// A native responder can report an unobserved transition. A shown
// field action must reach a listener to count as an accepted edit.
enum verdict core_engine_core_engine_dispatch_focus(struct core_engine_core_engine *self, struct slot_id id,
                                                    bool entering, struct slot_id_option related,
                                                    struct api_write_list *writes, enum verdict verdict) {
    struct slot_id_event_kind_plan_value_option_triple_list route = {};
    enum verdict error = {};
    if (!core_engine_core_engine_focus_route(self, id, entering, related, &route, &error))
        return error;
    return core_engine_core_engine_deliver_focus_route(self, route, writes, verdict);
}

// submit.rs:502-526
enum verdict core_engine_core_engine_deliver_focus_route(
    struct core_engine_core_engine *self, struct slot_id_event_kind_plan_value_option_triple_list route,
    struct api_write_list *writes, enum verdict verdict) {
    EACH (listener, route) {
        if (!core_engine_core_engine_focus_listener_live(self, listener->first))
            continue;
        verdict = core_engine_core_engine_deliver_action(self, listener->first, listener->second,
                                                         listener->third, writes);
        if (verdict != VERDICT_ACCEPTED)
            return verdict;
        // `focus` and `blur` do not bubble, so only their bubbling pair can stop here.
#if !EXACT_CORE_PRODUCT
        if ((listener->second == EVENT_KIND_FOCUSIN || listener->second == EVENT_KIND_FOCUSOUT)
            && core_engine_core_engine_authored_test(self) && self->session.some
            && state_session_stopped_key(&self->session.value))
            return verdict;
#endif
    }
    return verdict;
}

// submit.rs:580-589
// The other element of a focus move, or none if it is gone. A loss names no element that
// is now disabled or inert, because its gain would be dropped.
struct slot_id_option core_engine_core_engine_focus_other(struct core_engine_core_engine *self,
                                                          struct u32_u32_pair_option other, bool entering) {
    if (!FOCUS_PAIRS || !other.some)
        return (struct slot_id_option){};
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, other.value.first, other.value.second);
    if (!shown.some)
        return (struct slot_id_option){};
    struct reader_projection reader = state_session_reader(shown.value.first);
    struct slot_id id = shown.value.second;
    bool takes = entering
                 || !(publication_state_slot_disabled(&self->view, &reader, id)
                      || core_engine_core_engine_slot_inert(self, &reader, id));
    return takes ? (struct slot_id_option){true, id} : (struct slot_id_option){};
}

// submit.rs:591-595
bool core_engine_core_engine_focus_listener_live(struct core_engine_core_engine *self, struct slot_id slot) {
    if (!self->session.some)
        return false;
    struct reader_projection reader = state_session_reader(&self->session.value);
    return reader_projection_get(&reader, slot).some;
}

// submit.rs:597-658
bool core_engine_core_engine_focus_route(struct core_engine_core_engine *self, struct slot_id id,
                                         bool entering, struct slot_id_option related,
                                         struct slot_id_event_kind_plan_value_option_triple_list *out,
                                         enum verdict *error) {
    // The action of a loss can remove either element before the gain.
    struct slot_id_option other = {};
    if (related.some && FOCUS_PAIRS && !slot_id_equal(related.value, id)
        && core_engine_core_engine_focus_listener_live(self, related.value))
        other = related;
    struct event_kind_event_kind_pair kinds = submit_focus_events(entering);
    struct state_session *session = &self->session.value;
    // Capture the original path and id before a direct handler can edit the tree.
    struct focus_candidate_list candidates = {};
    struct focus_candidate candidate;
    if (focus_candidate_of(self, session, id, kinds.first, &candidate))
        PUSH(&candidates, candidate);
    if (self->view.sites.focus_bubbles) {
        struct reader_projection reader = state_session_reader(session);
        struct focus_bubble walk = {self, session, kinds.second, &candidates};
        reader_projection_ancestor(&reader, id, focus_bubble_visit, &walk);
    }
    bool named = false;
    EACH (c, candidates)
        named |= c->wants;
    struct focus_names names = {};
    struct slot_id_list around = {};
    if (named) {
        struct slice_option target_id = {};
        if (!focus_name(session, id, &target_id, error))
            return false;
        struct slice_option other_id = {};
        if (other.some && !focus_name(session, other.value, &other_id, error))
            return false;
        names.target = (struct plan_value){.kind = PLAN_VALUE_STR,
                                           .str = target_id.some ? target_id.value : (struct slice){}};
        names.other = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        if (other.some && other_id.some && other_id.value.length)
            names.other = (struct plan_value){
                .kind = PLAN_VALUE_OPTION,
                .option = BOX(((struct plan_value){.kind = PLAN_VALUE_STR, .str = other_id.value}))};
        if (other.some && FOCUS_WITHIN) {
            struct reader_projection reader = state_session_reader(session);
            reader_projection_ancestor(&reader, other.value, focus_collect, &around);
        }
    }
    *out = (struct slot_id_event_kind_plan_value_option_triple_list){};
    EACH (c, candidates) {
        struct plan_value_option payload = {};
        if (c->wants) {
            struct plan_value_list record = {};
            PUSH(&record, plan_value_clone(&names.target));
            PUSH(&record, plan_value_clone(&names.other));
            PUSH(&record,
                 ((struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = slot_listed(around, c->slot)}));
            payload = (struct plan_value_option){true, {.kind = PLAN_VALUE_RECORD, .record = record}};
        }
        PUSH(out, ((struct slot_id_event_kind_plan_value_option_triple){c->slot, c->kind, payload}));
    }
    return true;
}

// The state of the walk up from a key's focused element: the capture listeners and the bubbling
// listeners found so far, and whether the bubbling still goes on.
struct key_walk {
    struct core_engine_core_engine *self;
    struct state_session *session;
    const struct reader_projection *reader;
    enum event_kind heard;
    bool up;
    bool listen;
    struct key_step_list capture, bubble;
};

#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
// Visits an ancestor of the focused element. It stops the walk at a presented dialog or an
// active modal, and at a bubbling listener whose action does not pass the event on.
static bool key_walk_visit(void *context, struct slot_id slot) {
    struct key_walk *walk = context;
    struct core_engine_core_engine *self = walk->self;
    if (self->view.sites.key_capture && !walk->up
        && state_session_handler(walk->session, slot, EVENT_KIND_KEYCAPTURE).some
        && !publication_state_slot_disabled(&self->view, walk->reader, slot))
        PUSH(&walk->capture, ((struct key_step){slot, EVENT_KIND_KEYCAPTURE}));
    if (walk->listen) {
        struct u32_option action = state_session_handler(walk->session, slot, walk->heard);
        if (action.some && (walk->up || !publication_state_slot_disabled(&self->view, walk->reader, slot))) {
            PUSH(&walk->bubble, ((struct key_step){slot, walk->heard}));
            walk->listen = u32_set_has(self->view.sites.bubbling_keys, action.value);
            if (!walk->listen && !self->view.sites.key_capture)
                return true;
        }
    }
    struct u32_option number = node_numbers_held(&self->view.numbers, slot);
    if (number.some && presented_has(self->view.dialogs.presented, number.value))
        return true;
    return publication_state_is_active_modal_slot(&self->view, walk->reader, slot);
}
#endif

#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
// submit.rs:663-730
// A single shown event keeps password masking and worker completion tied to
// the focused field, even when only its parent listens.
enum verdict core_engine_core_engine_dispatch_routed_key(struct core_engine_core_engine *self,
                                                         struct scene_target target, struct slot_id id,
                                                         bool up, struct slice_plan_value_pair event,
                                                         struct api_write_list *writes) {
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    enum event_kind heard = up ? EVENT_KIND_KEYUP : EVENT_KIND_KEY;
    struct key_walk walk = {self, session, &reader, heard, up, true, {}, {}};
    reader_projection_ancestor(&reader, id, key_walk_visit, &walk);
    struct key_step *first = FIRST(walk.bubble);
    bool own = first && slot_id_equal(first->slot, id);
    // An element that listens only for the release leaves the press to its parents.
    bool passes = up || state_session_handler(session, id, EVENT_KIND_KEYUP).some;
    if (walk.capture.count == 0 && !own && (!passes || walk.bubble.count == 0))
        return VERDICT_DROPPED;
    struct key_step_list route = {};
    for (uint32_t i = walk.capture.count; i-- > 0;)
        PUSH(&route, walk.capture.at[i]);
    EXTEND(&route, walk.bubble);
    for (uint32_t i = 0; i < route.count; i++) {
        struct key_step step = route.at[i];
        if (i + 1 == route.count)
            return core_engine_core_engine_deliver_key(self, step.slot, step.kind, event, writes);
        enum verdict verdict = core_engine_core_engine_deliver_key(
            self, step.slot, step.kind,
            (struct slice_plan_value_pair){event.first, plan_value_clone(&event.second)}, writes);
        if (verdict != VERDICT_ACCEPTED)
            return verdict;
        // Closing a palette can retire or disable the original field.
        struct slot_id_option key = core_engine_core_engine_key_slot(self, target, up);
        if (!(key.some && slot_id_equal(key.value, id))
            || (self->session.some && state_session_stopped_key(&self->session.value)))
            return VERDICT_ACCEPTED;
    }
    return VERDICT_ACCEPTED;
}
#endif

#if EXACT_NATIVE
// submit.rs:773-779
bool core_engine_core_engine_native_receiver(struct core_engine_core_engine *self, enum native_event kind) {
    switch (kind) {
    case NATIVE_EVENT_KEY:
        return self->view.key_receiver_installed;
    case NATIVE_EVENT_HOVER_ENTER:
    case NATIVE_EVENT_HOVER_LEAVE:
        return self->view.sites.hover;
    default:
        return true;
    }
}

// submit.rs:782-814
struct verdict_option core_engine_core_engine_native_payload(struct core_engine_core_engine *self,
                                                             enum native_event kind, uint64_t request,
                                                             struct slice value,
                                                             struct scene_target_option target) {
#if !EXACT_CORE_PRODUCT || EXACT_COMPOSITION
    if (kind == NATIVE_EVENT_MARKED_INPUT && request > 1)
        return (struct verdict_option){true, VERDICT_APP_REFUSED};
#endif
    if (kind == NATIVE_EVENT_ACCESSIBILITY_FOCUS
        && (!EXACT_ACCESS_FOCUS || request != 0 || !(slice_is(value, "") || slice_is(value, "none"))))
        return (struct verdict_option){true, VERDICT_APP_REFUSED};
    if (kind == NATIVE_EVENT_KEY && value.length > MAX_NATIVE_KEY_BYTES)
        return (struct verdict_option){true, VERDICT_APP_REFUSED};
    if (kind != NATIVE_EVENT_REFRESH && kind != NATIVE_EVENT_SCROLL_DRAG_START)
        return (struct verdict_option){};
    if (request != 0 || value.length)
        return (struct verdict_option){true, VERDICT_APP_REFUSED};
    if (target.some) {
        uint64_t held = producer_snapshot(&self->view.scene)->header.revision;
        if (target.value.revision == 0 || (held != 0 && target.value.revision > held))
            return (struct verdict_option){true, VERDICT_DROPPED};
    }
    return (struct verdict_option){};
}
#endif
