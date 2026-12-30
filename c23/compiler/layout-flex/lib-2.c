// layout/flex/src/lib.rs
#include "layout-flex.h"

extern const struct layout_flex_links MEASURED_LINKS;

static const struct layout_flex_links FAST_LINKS = {LAYOUT_FLEX_FLEX_MODE_FAST, box_children_new, nullptr};

// `Whole` takes the trait's defaults for `finished_children` and `resume`; the rest is the flex frame's.
static void whole_finished_children(void *self, struct completed_children run) {
    (void)self;
    (void)run;
}

static bool whole_resume(void *self, const struct saved_children *saved) {
    (void)self;
    (void)saved;
    return false;
}

// lib.rs:285-310
static struct solver_frame whole_as_solver_frame(struct layout_flex_whole *self) {
    struct solver_frame frame = flex_frame_as_solver_frame(&self->value);
    frame.self = self;
    frame.finished_children = whole_finished_children;
    frame.resume = whole_resume;
    return frame;
}

// lib.rs:225-237
bool layout_flex_flex_factory(struct node_key arg0, const struct question_kind *kind,
                              struct solver_frame **out, struct layout_refusal *error) {
    (void)arg0;
    (void)error;
    *out = BOX(flex_frame_as_solver_frame(BOX(flex_frame_new(kind, &FAST_LINKS))));
    return true;
}

// lib.rs:313-322
bool layout_flex_row_factory(struct node_key arg0, const struct question_kind *kind,
                             struct solver_frame **out, struct layout_refusal *error) {
    (void)arg0;
    (void)error;
    struct layout_flex_whole whole = {flex_frame_new(kind, &FAST_LINKS)};
    *out = BOX(whole_as_solver_frame(BOX(whole)));
    return true;
}

// lib.rs:325-337
bool layout_flex_measured_row_factory(struct node_key arg0, const struct question_kind *kind,
                                      struct solver_frame **out, struct layout_refusal *error) {
    (void)arg0;
    (void)error;
    struct layout_flex_whole whole = {flex_frame_new(kind, &MEASURED_LINKS)};
    *out = BOX(whole_as_solver_frame(BOX(whole)));
    return true;
}
