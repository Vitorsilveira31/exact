// engine/core-engine/src/origin_hooks.rs
#include "revision-names.h"
#include "publisher.h"

[[maybe_unused]] static struct api_turn_ref_list core_engine_core_engine_call_turn_heads(struct core_engine_core_engine *self,
                                                                        uint64_t from);
static struct api_turn_ref_list core_engine_core_engine_call_turns(struct core_engine_core_engine *self,
                                                                   uint64_t from);

// origin_hooks.rs:722-725
// The test identifier of one published host node, including a keyed row.
struct slice_option core_engine_core_engine_test_identifier(struct core_engine_core_engine *self,
                                                            uint32_t node) {
    struct slot_id_option slot = node_numbers_id(&self->view.numbers, node);
    if (!slot.some || !self->session.some)
        return (struct slice_option){};
    return state_session_display_site(&self->session.value, slot.value).second;
}

// The closure that `take_revision_with_test_ids` passes to `take_revision_observing_edits`.
struct test_ids_capture {
    struct slice_option (*previous)(void *context, uint32_t);
    void *context;
    struct u32_list *ids;
};

static void test_ids_observe(void *context, struct core_engine_core_engine *engine) {
    struct test_ids_capture *capture = context;
    bool names = EXACT_SHARED_ELEMENTS || !EXACT_ANDROID;
#if EXACT_NATIVE
    if ((!capture->previous && !names) || !producer_based(&engine->view.scene))
        return;
#else
    if ((!capture->previous && !names) || !publisher_based(&engine->view.scene))
        return;
#endif
    if (!engine->session.some)
        UNREACHABLE("a booted session");
    struct state_session *session = &engine->session.value;
    struct slot_id_list slots = core_session_pending_edit_ids(state_session_core(session));
    EACH (slot, slots) {
        struct u32_option node = node_numbers_held(&engine->view.numbers, *slot);
        if (!node.some)
            continue;
        bool renamed = false;
        if (capture->previous)
            renamed = !slice_option_equal(capture->previous(capture->context, node.value),
                                          state_session_display_site(session, *slot).second);
        if (renamed || (names && core_engine_core_engine_shared_element(engine, node.value).some))
            PUSH(capture->ids, node.value);
    }
}

// origin_hooks.rs:738-768
// Pair a revision with the mounted nodes whose test identifiers the host needs to replace. An
// identifier can change without changing any scene table. Pass the host's previous names for
// dynamic bindings. Literal names need only the metadata sent when a node mounts. An edited node
// with a `sharedElement` name is always among them.
bool core_engine_core_engine_take_revision_with_test_ids(
    struct core_engine_core_engine *self, struct slice_option (*previous)(void *context, uint32_t),
    void *context, struct scene_revision_u32_list_pair_option *out, struct slice *error) {
    struct u32_list ids = {};
    struct test_ids_capture capture = {previous, context, &ids};
    struct scene_revision_option next = {};
    TRY(core_engine_core_engine_take_revision_observing_edits(self, test_ids_observe, &capture, &next,
                                                              error));
    if (next.some) {
        *out = (struct scene_revision_u32_list_pair_option){true, {next.value, ids}};
        return true;
    }
    if (!ids.count) {
        *out = (struct scene_revision_u32_list_pair_option){};
        return true;
    }
    struct scene_revision revision = {};
    TRY(core_engine_core_engine_metadata_revision(self, &revision, error));
    *out = (struct scene_revision_u32_list_pair_option){true, {revision, ids}};
    return true;
}

// origin_hooks.rs:771-781
bool core_engine_core_engine_metadata_revision(struct core_engine_core_engine *self,
                                               struct scene_revision *out, struct slice *error) {
    struct scene_revision revision = {};
#if EXACT_NATIVE
    TRY(producer_own_effect_revision(&self->view.scene, &revision, error));
#else
    if (!self->view.last.some)
        UNREACHABLE("an acknowledged projection");
    TRY(publisher_empty_delta(&self->view.scene, self->view.last.value.tables.roots, &revision, error));
#endif
    TRY(core_engine_core_engine_freeze_revision(self, &revision, error));
    *out = revision;
    return true;
}

// The closure `live_matches` of `field_edit_queued`: true when no session is booted, or the node
// still has the target's generation.
static bool field_edit_live(struct core_engine_core_engine *self, struct scene_target target) {
    if (!self->session.some)
        return true;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct slot_id_option id = node_numbers_resolve(&self->view.numbers, &reader, target.node);
    return !id.some || id.value.generation == target.generation;
}

// origin_hooks.rs:784-808
bool core_engine_core_engine_field_edit_queued(struct core_engine_core_engine *self,
                                               struct scene_target target) {
    EACH (item, self->queue) {
        const struct api_event *event = &item->event;
        switch (event->kind) {
        case API_EVENT_SHOWN: {
            struct u32_option node = api_event_text_edit_node(event->shown.input);
            if (node.some && node.value == target.node && event->shown.generation == target.generation)
                return true;
            break;
        }
        case API_EVENT_TEXT:
            if (event->text.node == target.node && field_edit_live(self, target))
                return true;
            break;
        case API_EVENT_OBSERVED: {
            const struct scene_observation *record = &event->observed.record;
            struct scene_observed_option kind = scene_observed_of(record->kind);
            if (record->node == target.node && record->node_generation == target.generation && kind.some
                && (kind.value == SCENE_OBSERVED_VALUE || kind.value == SCENE_OBSERVED_COMPOSITION))
                return true;
            break;
        }
        default:
            break;
        }
    }
    return false;
}

#if EXACT_NATIVE
// origin_hooks.rs:812-826
enum verdict core_engine_core_engine_post_observation(struct core_engine_core_engine *self,
                                                      struct shown_input input) {
    struct api_event_bool_pair parts = shown_input_into_parts(input);
    struct api_event event = parts.first;
    bool is_field = false;
    if (event.kind == API_EVENT_OBSERVED) {
        struct scene_observed_option kind = scene_observed_of(event.observed.record.kind);
        is_field =
            kind.some && (kind.value == SCENE_OBSERVED_COMPOSITION || kind.value == SCENE_OBSERVED_VALUE);
    }
    if (!is_field)
        return VERDICT_APP_REFUSED;
    return core_engine_core_engine_push_input(self, event, parts.second, false, (struct arrival_option){},
                                              (struct posted_order){.kind = POSTED_ORDER_ARRIVAL});
}
#endif

// origin_hooks.rs:830-832
// Kept turn records starting at `from` or the oldest record still kept. A clock turn's writes are
// only in `turns`.
static struct api_turn_ref_list core_engine_core_engine_call_turn_heads(struct core_engine_core_engine *self,
                                                                        uint64_t from) {
    return core_engine_core_engine_call_turns(self, from);
}

// origin_hooks.rs:835-839
// The heads of the kept turn records, as `call_turn_heads` gives them.
static struct api_turn_ref_list core_engine_core_engine_call_turns(struct core_engine_core_engine *self,
                                                                   uint64_t from) {
    uint64_t forgotten = turn_log_forgotten(&self->log);
    uint64_t dropped = from > forgotten ? from - forgotten : 0;
    size_t offset = dropped > SIZE_MAX ? SIZE_MAX : (size_t)dropped;
    struct api_turn_ref_list out = {};
    if (offset > self->log.turns.count)
        return out;
    for (uint32_t i = (uint32_t)offset; i < self->log.turns.count; i++)
        PUSH(&out, &self->log.turns.at[i]);
    return out;
}
