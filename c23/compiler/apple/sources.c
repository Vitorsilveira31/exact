// apps/caltrain/app.contract
#include "../base/flags.h"
#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
#include "sources.h"
#include "../apps/source.h"

// The widget shares the query implementation, but its sources belong to a different plan.
static const struct slice caltrain_sources[] = {
    TEXT("board"), TEXT("defaultLocation"), TEXT("nearest"),
    TEXT("search"), TEXT("station"), TEXT("stations"),
};

bool apple_sources_register(const struct plan *plan, struct slice *error) {
    if (slice_list_equal(queries_app_source_names(plan), LIST_AT(struct slice_list, caltrain_sources)))
        return true;
    *error = TEXT("The plan's app sources do not match the Caltrain provider.");
    return false;
}

struct api_reply apple_sources_reply(struct slice source, struct u8_list args) {
    struct api_reply reply = {.kind = API_REPLY_CALLED};
    if (slice_list_has(LIST_AT(struct slice_list, caltrain_sources), source))
        reply.called = app_source_answer(caltrain_query, source, args);
    else
        reply.called.error = api_call_failure_new(API_CALL_FAILURE_KIND_UNKNOWN_SOURCE, source);
    return reply;
}
#endif
