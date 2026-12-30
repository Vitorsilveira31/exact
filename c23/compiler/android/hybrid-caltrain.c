// apps/caltrain/app.contract. The Android registration must name the plan's app sources in order.
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_RUST_SOURCES && EXACT_CALTRAIN
#include "hybrid-source-worker.h"

static void *start(void (*wake)(void *), void *context) {
    return hybrid_worker_start(caltrain_query, wake, context);
}

const struct hybrid_source_registration *hybrid_linked_sources(void) {
    static const struct slice names[] = {TEXT("board"),  TEXT("defaultLocation"), TEXT("nearest"),
                                         TEXT("search"), TEXT("station"),         TEXT("stations")};
    static const struct hybrid_source_registration caltrain = {
        .names = LIST_AT(struct slice_list, names),
        .start = start,
        .pump = hybrid_worker_pump,
        .close = hybrid_worker_close,
    };
    return &caltrain;
}
#endif
