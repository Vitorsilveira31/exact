// apple/src/snapshot.rs
#include "apple.h"
#include "../base/host.h"

#if EXACT_SCENE_ADMISSION
// The reading order of the held snapshot, as the title lookups need it.
static struct u32_list snapshot_held_order(void *context) {
    return snapshot_held_ensure_all(context);
}

// The consumer of exact_snapshot_visit_titles, which the title visits are forwarded to.
struct snapshot_title_emit {
    void *ctx;
    void (*emit)(void *, uint64_t, const uint8_t *, size_t);
};

static void snapshot_title_visit(void *context, uint64_t visit, struct slice_option title) {
    struct snapshot_title_emit *forward = context;
    forward->emit(forward->ctx, visit, title.some ? (const uint8_t *)title.value.at : nullptr,
                  title.some ? title.value.length : 0);
}

// snapshot.rs:739-756
void exact_snapshot_visit_titles(const void *raw, void *ctx,
                                 void (*emit)(void *, uint64_t, const uint8_t *, size_t)) {
    HOST_CALL;
    struct snapshot_held *held = (struct snapshot_held *)raw;
    struct snapshot_title_emit forward = {ctx, emit};
    snapshot_snapshot_visit_titles(&held->scene, snapshot_held_order, held, snapshot_title_visit, &forward);
}
#endif

#if EXACT_SCENE_ADMISSION
// snapshot.rs:762-767
const uint8_t *exact_snapshot_title(const void *raw, size_t *count) {
    HOST_CALL;
    struct snapshot_held *h = (struct snapshot_held *)raw;
    struct slice_option title = snapshot_snapshot_document_title(&h->scene, snapshot_held_order, h);
    *count = title.some ? title.value.length : 0;
    return title.some ? (const uint8_t *)title.value.at : nullptr;
}
#endif

#if EXACT_SCENE_ADMISSION
// The two counters of exact_snapshot_apply_measured: the first counts the reading order's steps and
// the second the collection's.
static void snapshot_count_order(void *context) {
    size_t *work = context;
    work[0] += 1;
}

static void snapshot_count_collect(void *context) {
    size_t *work = context;
    work[1] += 1;
}

// snapshot.rs:838-851
bool exact_snapshot_apply_measured(void *raw, const void *revision, size_t *work) {
    HOST_CALL;
    if (!exact_snapshot_apply(raw, revision))
        return false;
    struct snapshot_held *h = raw;
    h->order = snapshot_snapshot_reading_order_visiting(&h->scene, snapshot_count_order, work);
    h->order_ready = true;
    snapshot_held_collect_all(h, snapshot_count_collect, work);
    return true;
}
#endif
