// text/engine/src/lines/start.rs
#include "../text.h"

// start.rs:14-20
struct line_start line_job_line_start(const struct line_job *self) {
    return (struct line_start){
        .start = self->start, .block = self->block, .break_cursor = self->break_cursor};
}

// start.rs:23-31
struct line_job line_job_from_line(struct line_start at) {
    return (struct line_job){
        .start = at.start,
        .block = at.block,
        .continuation = at.start > 0,
        .break_cursor = at.break_cursor,
    };
}
