// layout/grid/src/tracks.rs
#include "layout-grid.h"

static void planned_tracks_max_insert(struct planned_tracks *self, size_t index, int64_t value);
static __int128 spread_weight_for(const struct spread *self, __int128 weight);
static bool spread_finish_round(struct spread *self);

// tracks.rs:343-350
struct layout_unit intrinsic_stage_value(enum intrinsic_stage self, struct contribution c, bool spanning,
                                         bool flexible) {
    switch (self) {
    case INTRINSIC_STAGE_MINIMUM:
        if (spanning && flexible)
            return c.explicit_minimum;
        return c.minimum;
    case INTRINSIC_STAGE_MIN_CONTENT:
    case INTRINSIC_STAGE_MIN_LIMIT:
        return c.min_content;
    case INTRINSIC_STAGE_MAX_CONTENT:
    case INTRINSIC_STAGE_MAX_LIMIT:
        return c.max_content;
    }
    UNREACHABLE("intrinsic stage");
}

// tracks.rs:352-361
void intrinsic_stage_apply(enum intrinsic_stage self, struct tracks_track *track, int64_t proposed,
                           size_t group) {
    if (intrinsic_stage_grows_base(self)) {
        track->base = tracks_unit(proposed);
    } else {
        if (self == INTRINSIC_STAGE_MIN_LIMIT && !track->limit.some)
            track->growing_limit_group = (uint32_t)group;
        track->limit = (struct layout_unit_option){true, tracks_unit(proposed)};
    }
}

// tracks.rs:363-369
struct layout_unit intrinsic_stage_size(enum intrinsic_stage self, const struct tracks_track *track) {
    return intrinsic_stage_grows_base(self) ? track->base : tracks_track_limit(track);
}

// tracks.rs:371-378
bool intrinsic_stage_preferred(enum intrinsic_stage self, struct tracks_breadth max) {
    if (self == INTRINSIC_STAGE_MAX_CONTENT)
        return max.kind == TRACKS_BREADTH_AUTO || max.kind == TRACKS_BREADTH_MAX_CONTENT
               || max.kind == TRACKS_BREADTH_FIT;
    return max.kind != TRACKS_BREADTH_FIXED;
}

// tracks.rs:389-395
struct targets_option targets_next(enum targets self) {
    switch (self) {
    case TARGETS_AFFECTED:
        return (struct targets_option){true, TARGETS_PREFERRED};
    case TARGETS_PREFERRED:
        return (struct targets_option){true, TARGETS_BEYOND};
    case TARGETS_BEYOND:
        return (struct targets_option){};
    }
    UNREACHABLE("targets");
}

// tracks.rs:530-532
void planned_tracks_clear_entries(struct planned_tracks *self) {
    self->entries.count = 0;
}

// tracks.rs:534-536
bool planned_tracks_is_empty(const struct planned_tracks *self) {
    return self->dirty.count == 0;
}

// tracks.rs:539-547
void planned_tracks_ensure_len(struct planned_tracks *self, size_t len) {
    if (self->vals.count < len) {
        while (self->vals.count < len)
            PUSH(&self->vals, 0);
        while (self->stamp.count < len)
            PUSH(&self->stamp, 0);
    }
    if (self->gen == 0)
        self->gen = 1;
}

// tracks.rs:550-556
void planned_tracks_or_insert(struct planned_tracks *self, size_t index, int64_t value) {
    if (self->stamp.at[index] != self->gen) {
        self->stamp.at[index] = self->gen;
        self->vals.at[index] = value;
        PUSH(&self->dirty, index);
    }
}

// tracks.rs:559-567
static void planned_tracks_max_insert(struct planned_tracks *self, size_t index, int64_t value) {
    if (self->stamp.at[index] != self->gen) {
        self->stamp.at[index] = self->gen;
        self->vals.at[index] = value;
        PUSH(&self->dirty, index);
    } else if (value > self->vals.at[index]) {
        self->vals.at[index] = value;
    }
}

// tracks.rs:570-581
struct size_i64_pair_option planned_tracks_pop(struct planned_tracks *self) {
    size_t *top = POP(&self->dirty);
    if (!top)
        return (struct size_i64_pair_option){};
    size_t index = *top;
    int64_t value = self->vals.at[index];
    if (self->dirty.count == 0) {
        self->gen += 1;
        if (self->gen == 0) {
            for (uint32_t i = 0; i < self->stamp.count; i++)
                self->stamp.at[i] = 0;
            self->gen = 1;
        }
    }
    return (struct size_i64_pair_option){true, {index, value}};
}

// tracks.rs:610-638
struct spread spread_new(struct size_range range, enum intrinsic_stage stage, struct layout_unit target,
                         struct layout_unit gap, bool flexible, size_t group) {
    size_t len = range.end > range.start ? range.end - range.start : 0;
    int64_t space =
        (int64_t)layout_unit_raw(target) - (int64_t)layout_unit_raw(gap) * (int64_t)(len ? len - 1 : 0);
    return (struct spread){
        .first = range.start,
        .end = range.end,
        .stage = stage,
        .flexible = flexible,
        .group = group,
        .space = space,
        .targets = TARGETS_AFFECTED,
        .phase = SPREAD_PHASE_SCAN,
    };
}

// tracks.rs:642-677
// Each scan or allocation touches one track. Planned increases are committed
// only after every item in this span group has proposed its increase.
bool spread_step(struct spread *self, struct tracks_track_list tracks, struct planned_tracks *planned,
                 struct job_budget *budget) {
    (void)budget;
    if (self->space <= 0 && (intrinsic_stage_grows_base(self->stage) || self->phase != SPREAD_PHASE_SCAN))
        return true;
    if (self->first + self->cursor == self->end)
        return spread_finish_round(self);
    switch (self->phase) {
    case SPREAD_PHASE_SCAN: {
        size_t index = self->first + self->cursor;
        const struct tracks_track *track = &tracks.at[index];
        spread_scan(self, track, &planned->entries);
        if (!intrinsic_stage_grows_base(self->stage)) {
            if (planned->entries.at[self->cursor].affected && !track->limit.some)
                planned_tracks_or_insert(planned, index, layout_unit_raw(track->base));
        }
        break;
    }
    case SPREAD_PHASE_PREPARE:
        spread_prepare(self, &planned->entries);
        break;
    case SPREAD_PHASE_DISTRIBUTE:
        spread_distribute(self, planned);
        break;
    }
    self->cursor += 1;
    return false;
}

// tracks.rs:679-719
void spread_scan(struct spread *self, const struct tracks_track *track, struct spread_entry_list *entries) {
    struct layout_unit size = intrinsic_stage_size(self->stage, track);
    self->space -= layout_unit_raw(size);
    bool spanning = self->end - self->first > 1;
    bool affected = intrinsic_stage_affected(self->stage, track, self->flexible, spanning || self->flexible);
    struct layout_unit fit = track->max.kind == TRACKS_BREADTH_FIT ? track->max.fit : LAYOUT_UNIT_MAX;
    struct layout_unit limit = track->limit.some ? track->limit.value : LAYOUT_UNIT_MAX;
    bool grows_base = intrinsic_stage_grows_base(self->stage);
    struct layout_unit cap = fit;
    if (grows_base)
        cap = limit;
    else if (spanning && track->growing_limit_group != self->group)
        cap = MIN_OF(layout_unit_compare, limit, fit);
    struct layout_unit beyond = grows_base ? LAYOUT_UNIT_MAX : fit;
    __int128 weight = self->flexible ? tracks_track_weight(track) : 1;
    if (affected) {
        self->affected += 1;
        self->factor_sum += weight;
    }
    PUSH(entries, (struct spread_entry){
                      .size = size,
                      .cap = cap,
                      .beyond = beyond,
                      .weight = weight,
                      .affected = affected,
                      .preferred = intrinsic_stage_preferred(self->stage, track->max),
                  });
}

// tracks.rs:721-733
void spread_prepare(struct spread *self, struct spread_entry_list *entries) {
    struct spread_entry *entry = &entries->at[self->cursor];
    struct layout_unit cap = LAYOUT_UNIT_ZERO;
    if (self->targets == TARGETS_AFFECTED && entry->affected)
        cap = entry->cap;
    else if (self->targets == TARGETS_PREFERRED && entry->affected && entry->preferred)
        cap = entry->beyond;
    else if (self->targets == TARGETS_BEYOND && entry->affected)
        cap = entry->beyond;
    int64_t room = (int64_t)layout_unit_raw(cap) - (int64_t)layout_unit_raw(entry->size) - entry->increase;
    entry->room = room > 0 ? room : 0;
    if (entry->room > 0)
        self->next_weight += spread_weight_for(self, entry->weight);
}

// tracks.rs:735-741
static __int128 spread_weight_for(const struct spread *self, __int128 weight) {
    if (self->flexible && self->factor_sum < ONE_FR)
        return weight * (__int128)self->affected + ONE_FR - self->factor_sum;
    return weight;
}

// tracks.rs:743-763
void spread_distribute(struct spread *self, struct planned_tracks *planned) {
    struct spread_entry *entry = &planned->entries.at[self->cursor];
    __int128 weight = spread_weight_for(self, entry->weight);
    if (entry->room == 0 || weight == 0)
        return;
    self->prefix += weight;
    int64_t end = tracks_share(self->space, self->prefix, self->weight);
    int64_t increase = end - self->distributed;
    if (entry->room < increase)
        increase = entry->room;
    self->distributed = end;
    entry->room -= increase;
    entry->increase += increase;
    self->applied += increase;
    if (entry->room > 0)
        self->next_weight += weight;
    if (increase > 0) {
        int64_t proposed = (int64_t)layout_unit_raw(entry->size) + entry->increase;
        planned_tracks_max_insert(planned, self->first + self->cursor, proposed);
    }
}

// tracks.rs:765-785
static bool spread_finish_round(struct spread *self) {
    self->space -= TAKE(&self->applied);
    if (self->space <= 0 || self->affected == 0)
        return true;
    self->cursor = 0;
    self->prefix = 0;
    self->distributed = 0;
    self->weight = TAKE(&self->next_weight);
    if (self->phase == SPREAD_PHASE_SCAN) {
        self->phase = SPREAD_PHASE_PREPARE;
    } else if (self->weight > 0) {
        self->phase = SPREAD_PHASE_DISTRIBUTE;
    } else {
        struct targets_option next = targets_next(self->targets);
        if (!next.some)
            return true;
        self->targets = next.value;
        self->phase = SPREAD_PHASE_PREPARE;
    }
    return false;
}
