// layout/api/src/job/shaping.rs
#include "../layout.h"

// shaping.rs:107-109
void layout_job_set_shaper(struct layout_job *self, struct shaper *shaper) {
    // Attach a session-local synchronous shaper used by transactional revalidation when a Tier-2
    // inline frame requests glyph shaping (`LLP 1186.003` D4). Leaving this `None` preserves the
    // Tier-1 `UnlinkedSolver("shaping")` refusal.
    self->state.shaper = shaper;
}

// shaping.rs:112-114
struct slice layout_job_with_lines(struct layout_job *self, struct lines_id id,
                                   struct slice (*read)(void *context, struct line_record_list),
                                   void *context) {
    return fragment_arena_with_lines(&self->state.arena, id, read, context);
}
