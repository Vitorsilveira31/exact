// layout/api/src/job/shaping.rs
#include "shape-sync.h"

static void layout_job_reset_frame_shaping(struct layout_job *self, struct active_frame *frame, size_t cap);
static void job_state_trim_idle_shaping(struct job_state *self);

// shaping.rs:116-125
static void layout_job_reset_frame_shaping(struct layout_job *self, struct active_frame *frame, size_t cap) {
    (void)self;
    (void)cap;
    frame->shaping = (struct shaped_run_shared_shape_failure_result_list){};
}

// shaping.rs:129-153
bool layout_job_shape_sync(struct layout_job *self, struct job_work *w,
                           struct node_key_shape_input_pair_list inputs) {
    if (!self->state.shaper)
        return false;
    struct active_frame *frame = LAST(w->stack);
    if (!frame)
        UNREACHABLE("the stack has a frame to shape for");
    layout_job_reset_frame_shaping(self, frame, inputs.count);
    struct shaper *shaper = self->state.shaper;
    uint64_t serial = self->state.serial;
    EACH (input, inputs) {
        struct shaped_run_shared_shape_failure_result result = layout_shape_sync(shaper, &input->second);
        if (!result.ok)
            frame->provisional = (struct estimate_revision_option){true, estimate_revision_new(serial)};
        PUSH(&frame->shaping, result);
    }
    return true;
}

// shaping.rs:437-459
bool job_state_trim_post_burst(struct job_state *self) {
    size_t live = layout_pages_pages_node_cache_len(&self->caches);
    if (live > self->caches_peak)
        self->caches_peak = live;
    size_t doubled = live > SIZE_MAX / 2 ? SIZE_MAX : live * 2;
    size_t fallen = self->caches_peak > live ? self->caches_peak - live : 0;
    if (self->caches_peak >= 128 && (doubled < self->caches_peak || fallen >= 256)) {
        self->caches_peak = live;
        if (self->spare_work)
            self->spare_work->frame_pool = (struct solver_frame_mut_list_x3){};
        self->txn.scratch_answers = (struct observed_entry_list){};
        self->txn.scratch_heap = (struct size_node_key_pair_list){};
        self->leaf_memos = layout_pages_pages_leaf_memo_default();
        self->memos_from = (struct epoch){UINT64_MAX};
        job_state_trim_idle_shaping(self);
        return true;
    }
    return false;
}

// shaping.rs:463-470
static void job_state_trim_idle_shaping(struct job_state *self) {
    if (!self->shaping)
        return;
    const struct shape_tables *tables = self->shaping->tables(self->shaping->self);
    if (tables->pending.count == 0 && tables->checking.count == 0) {
        struct shape_store *shaping = TAKE(&self->shaping);
        shaping->close(shaping->self, &self->arena);
    }
}
