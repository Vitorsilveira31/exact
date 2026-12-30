// Constants of files that have no other C of their own.
#include "model.h"

// model/src/fixtures.rs
const struct protocol_source FIXTURES_SOURCE = {.file = 1, .start = 0, .end = 1};

// model/src/fixtures.rs
static const enum fixture FIXTURE_ALL_1[] = {
    FIXTURE_COUNTER, FIXTURE_RETIRED_REPLY, FIXTURE_MUTATION_REFETCH, FIXTURE_OVERLAP, FIXTURE_SUBSCRIPTION,
    FIXTURE_TIMER, FIXTURE_DURABLE, FIXTURE_REFUSED_COMMIT, FIXTURE_UNRECOVERABLE, FIXTURE_DURABLE_ORDERED,
};
const struct fixture_list FIXTURE_ALL = {(void *)FIXTURE_ALL_1, 10, 0};
