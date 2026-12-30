// plan/src/builder/runs.rs
#include "../plan.h"

// The start of an equal run already appended with the same hash, or `end` when the hash is new.
static uint32_t runs_start(struct runs *self, uint64_t hash, uint32_t end) {
    bool fresh;
    uint32_t *start = u64_u32_map_entry(&self->value, hash, &fresh);
    if (fresh)
        *start = end;
    return *start;
}

// runs.rs:19-38
uint32_t runs_share_args_row(struct runs *self, struct args_row_list *rows, struct args_row_list run,
                             uint64_t (*word)(const struct args_row *)) {
    uint32_t end = rows->count;
    if (!run.count)
        return end;
    struct body_hasher hasher = {};
    EACH (row, run)
        body_hasher_mix(&hasher, word(row));
    body_hasher_mix(&hasher, run.count);
    uint32_t start = runs_start(self, hasher.value, end);
    bool same = start + run.count <= rows->count;
    for (uint32_t i = 0; same && i < run.count; i++)
        same = args_row_equal(&rows->at[start + i], &run.at[i]);
    if (same)
        return start;
    EXTEND(rows, run);
    return end;
}

// runs.rs:19-38
uint32_t runs_share_params_row(struct runs *self, struct params_row_list *rows, struct params_row_list run,
                               uint64_t (*word)(const struct params_row *)) {
    uint32_t end = rows->count;
    if (!run.count)
        return end;
    struct body_hasher hasher = {};
    EACH (row, run)
        body_hasher_mix(&hasher, word(row));
    body_hasher_mix(&hasher, run.count);
    uint32_t start = runs_start(self, hasher.value, end);
    bool same = start + run.count <= rows->count;
    for (uint32_t i = 0; same && i < run.count; i++)
        same = params_row_equal(&rows->at[start + i], &run.at[i]);
    if (same)
        return start;
    EXTEND(rows, run);
    return end;
}
