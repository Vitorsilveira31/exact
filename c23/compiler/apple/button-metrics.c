// apple/src/button_metrics.rs
#include "session-product.h"
#include "../base/host.h"

#if EXACT_BUTTON_METRICS

static struct f32_x3 button_metrics_measure(void *context, struct button_request request);
static struct f32_f32_pair_option button_metrics_symbol(void *context, struct slice role);

// button_metrics.rs:24-26
void button_metrics_snapshot_drop(struct button_metrics_snapshot *self) {
    self->release(self->context);
}

// button_metrics.rs:32-46
struct button_metrics_snapshot button_metrics_snapshot_take(
    uint64_t generation, void *context,
    void (*measure)(void *, uint32_t, uint32_t, const uint8_t *, size_t, int32_t, int32_t, int32_t,
                    struct scene_metrics *),
    void (*symbol)(void *, const uint8_t *, size_t, struct scene_metrics *), void (*release)(void *)) {
    return (struct button_metrics_snapshot){
        .generation = generation,
        .context = context,
        .measure = measure,
        .symbol = symbol,
        .release = release,
    };
}

// button_metrics.rs:48-90
enum verdict button_metrics_snapshot_install(struct button_metrics_snapshot self,
                                             struct core_engine_core_engine *engine) {
    // Keep the Swift context until both measurement callbacks have been retired.
    struct button_metrics_snapshot *owner = BOX(self);
    struct button_metrics *next = button_metrics_with_symbols(owner->generation, button_metrics_measure,
                                                              owner, button_metrics_symbol, owner);
    enum verdict verdict = core_engine_core_engine_set_button_metrics(engine, next);
    if (verdict == VERDICT_ACCEPTED)
        owns(owner, owner->release, owner->context);
    else
        button_metrics_snapshot_drop(owner);
    return verdict;
}

static struct f32_x3 button_metrics_measure(void *context, struct button_request request) {
    const struct button_metrics_snapshot *owner = context;
    struct scene_metrics answer = {NAN, NAN, NAN};
    // The borrowed title and output are valid for this synchronous call only.
    owner->measure(owner->context, request.configuration.at[0], request.configuration.at[1],
                   (const uint8_t *)request.title.at, request.title.length, request.symbol.at[0],
                   request.symbol.at[1], request.width.some ? request.width.value : -1, &answer);
    return (struct f32_x3){{answer.width, answer.height, answer.baseline}};
}

static struct f32_f32_pair_option button_metrics_symbol(void *context, struct slice role) {
    const struct button_metrics_snapshot *owner = context;
    if (!owner->symbol)
        return (struct f32_f32_pair_option){};
    struct scene_metrics answer = {0, 0, 0};
    owner->symbol(owner->context, (const uint8_t *)role.at, role.length, &answer);
    if (answer.width > 0 && answer.height > 0)
        return (struct f32_f32_pair_option){true, {answer.width, answer.height}};
    return (struct f32_f32_pair_option){};
}

// button_metrics.rs:96-120
bool exact_session_button_metrics(void *raw, uint64_t generation, void *context,
                                  void (*measure)(void *, uint32_t, uint32_t, const uint8_t *, size_t,
                                                  int32_t, int32_t, int32_t, struct scene_metrics *),
                                  void (*symbol)(void *, const uint8_t *, size_t, struct scene_metrics *),
                                  void (*release)(void *)) {
    HOST_CALL;
    struct button_metrics_snapshot snapshot =
        button_metrics_snapshot_take(generation, context, measure, symbol, release);
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    struct unit_slice_result result = {.ok = true};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error)) {
        button_metrics_snapshot_drop(&snapshot);
        result = (struct unit_slice_result){.ok = false, .error = error};
    } else {
        enum verdict verdict = button_metrics_snapshot_install(snapshot, &loaded->engine);
        if (verdict == VERDICT_ACCEPTED) {
            session_state_core_engine_core_engine_settler(session, loaded);
        } else if (verdict != VERDICT_IDLE) {
            result = (struct unit_slice_result){
                .ok = false,
                .error = format("button measurements refused ({}); recapture the session environment",
                                session_verdict_debug(verdict)),
            };
        }
    }
    return session_state_core_engine_core_engine_record(session, result);
}
#endif
