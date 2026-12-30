// engine/core-plan/src/state/list/tall.rs
#include "../../core-plan.h"

const double SHARE = 0.34999999999999998;

// tall.rs:10-12
bool tall_row(const struct size_index *index, size_t row, double height) {
    struct f64_option h = size_index_height(index, row);
    return h.some && h.value > height * SHARE;
}

static size_t saturating_sub(size_t a, size_t b) {
    return a > b ? a - b : 0;
}

struct passed_side {
    struct size_option row;
    bool behind;
};

// tall.rs:18-39
struct size_option list_list_passed_row(struct list_list *self, struct list_list *old,
                                        const struct size_index *index, double step, double height) {
    if (self->jump_buffer.some || height <= 0.)
        return (struct size_option){};
    struct size_size_pair_option rows = list_list_contiguous_rows(old);
    if (!rows.some)
        return (struct size_option){};
    size_t first = rows.value.first, last = rows.value.second;
    struct f64_x2 lead = {{self->lead_mult.at[0] * height, self->lead_mult.at[1] * height}};
    struct size_range wanted;
    enum index_error error;
    if (!size_index_window_band(index, self->offset, height, lead, &wanted, &error))
        return (struct size_option){};
    size_t entering = saturating_sub(first, wanted.start) + saturating_sub(wanted.end, last + 1);
    // The row next to the window, so that the mounted rows stay contiguous.
    struct size_option above = {}, below = {};
    if (wanted.start > first + entering)
        above = (struct size_option){true, wanted.start - 1};
    if (last + 1 > wanted.end + entering)
        below = (struct size_option){true, wanted.end};
    struct passed_side sides[2] = {{above, step > 0.}, {below, step < 0.}};
    for (size_t k = 0; k < 2; k++) {
        struct size_option at = sides[k].row;
        if (!at.some || !(sides[k].behind || (old->passed.some && old->passed.value == at.value)))
            continue;
        if (at.value >= first && at.value <= last && tall_row(index, at.value, height))
            return at;
    }
    return (struct size_option){};
}
