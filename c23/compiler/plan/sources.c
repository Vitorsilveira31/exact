// plan/src/sources.rs
#include "plan.h"

static const struct slice RUNNER_OWNED_SOURCES_1[] = {
    TEXT("exactDelivery"),  TEXT("exactViewport"), TEXT("exactGeometry"),          TEXT("exactNativeChain"),
    TEXT("exactPage"),      TEXT("exactSurface"),  TEXT("exactCanvasPerformance"), TEXT("exactTime"),
    TEXT("exactTransport"), TEXT("exactMIDI"),     TEXT("exactActivities"),        TEXT("startActivity"),
    TEXT("updateActivity"), TEXT("endActivity"),   TEXT("commitTextRange"),        TEXT("@share"),
};
const struct slice_list RUNNER_OWNED_SOURCES = {(void *)RUNNER_OWNED_SOURCES_1, 16, 0};

// sources.rs:40-42
bool sources_is_account_source(struct slice name) {
    return slice_in(name, "exactAccount", "exactSignIn", "exactSignOut");
}

// sources.rs:47-49
bool sources_runner_owned_source(struct slice name) {
    return slice_list_has(RUNNER_OWNED_SOURCES, name);
}

// sources.rs:52-54
bool sources_host_owned_source(struct slice name) {
    return sources_runner_owned_source(name) || sources_is_account_source(name);
}

// sources.rs:102-107
struct type_kind_option sources_account_field(struct slice name) {
    if (slice_in(name, "state", "subject", "error"))
        return (struct type_kind_option){true, TYPE_KIND_STRING};
    return (struct type_kind_option){};
}
