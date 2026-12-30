// layout/flex/src/distribution.rs
#include "layout-flex.h"

static int64_t distribution_abs(int64_t v) {
    return v < 0 ? -v : v;
}

// The `Ordering` of `v` against zero, as -1, 0 or 1.
static int distribution_sign(int64_t v) {
    return (v > 0) - (v < 0);
}

// distribution.rs:11-17
double distribution_factor(float v) {
    if (v > 0.f)
        return (double)fminf(v, FLT_MAX);
    return 0.;
}

// distribution.rs:33-42
struct distribution_target distribution_target_new(struct flex_item css) {
    return (struct distribution_target){.css = css, .size = css.base};
}

// distribution.rs:44-46
struct layout_unit distribution_target_hypothetical(const struct distribution_target *self) {
    struct layout_unit low = MIN_OF(layout_unit_compare, self->css.base, self->css.max);
    low = MAX_OF(layout_unit_compare, low, self->css.min);
    return MAX_OF(layout_unit_compare, low, GEOMETRY_ZERO);
}

// distribution.rs:58-60
struct phase_shares phase_shares_new(int64_t remaining) {
    return (struct phase_shares){remaining};
}

// distribution.rs:67-82
int64_t phase_shares_next(struct phase_shares *self, double weight, double through) {
    if (weight == 0. || self->remaining == 0)
        return 0;
    // The pinned browser divides the weight by the weights left before
    // it multiplies, both in binary64, and rounds half away from zero.
    // A share of exactly half a unit falls to whichever side that
    // ratio's last bit puts it.
    double ratio = weight / through;
    int64_t share = (int64_t)round((double)self->remaining * ratio);
    self->remaining -= share;
    return share;
}

// distribution.rs:108-121
struct distribution_resolution distribution_resolution_new(int64_t capacity, bool growing) {
    return (struct distribution_resolution){
        .index = 0,
        .pass = {.kind = DISTRIBUTION_PASS_INITIAL},
        .capacity = capacity,
        .growing = growing,
        .initial = capacity,
        .free = capacity,
    };
}

// distribution.rs:122-128
void distribution_resolution_round(struct distribution_resolution *self) {
    self->pass = (struct distribution_pass){.kind = DISTRIBUTION_PASS_FREEZE,
                                            .freeze = distribution_sign(self->violations)};
    self->weights = 0.;
    self->free = self->capacity;
    self->factors = 0.;
    self->violations = 0;
}

// distribution.rs:130-216
bool distribution_resolution_step(struct distribution_resolution *self,
                                  struct distribution_target_list *items) {
    if (self->index == items->count) {
        self->index = 0;
        if (self->pass.kind != DISTRIBUTION_PASS_SHARES) {
            if (self->pass.kind == DISTRIBUTION_PASS_INITIAL)
                self->initial = self->free;
            // Every unfrozen factor is positive, even for a zero base.
            if (self->factors == 0.)
                return true;
            // Factors that sum below one share out that part of
            // the initial free space, in whole units toward zero.
            if (self->factors < 1.) {
                int64_t part = (int64_t)((double)self->initial * self->factors);
                if (distribution_abs(part) < distribution_abs(self->free))
                    self->free = part;
            }
            self->shares = phase_shares_new(self->free);
            self->pass = (struct distribution_pass){.kind = DISTRIBUTION_PASS_SHARES};
        } else if (self->violations == 0) {
            return true;
        } else {
            distribution_resolution_round(self);
        }
        return false;
    }
    // Shares run from the last CSS item to the first.
    bool shares = self->pass.kind == DISTRIBUTION_PASS_SHARES;
    size_t index = shares ? items->count - self->index - 1 : self->index;
    struct distribution_target *t = &items->at[index];
    self->index++;
    int64_t base = layout_unit_raw(t->css.base);
    if (shares) {
        if (!t->frozen) {
            int64_t raw = base + phase_shares_next(&self->shares, t->weight, t->through);
            int64_t clamped = raw;
            if (clamped > layout_unit_raw(t->css.max))
                clamped = layout_unit_raw(t->css.max);
            if (clamped < layout_unit_raw(t->css.min))
                clamped = layout_unit_raw(t->css.min);
            if (clamped < 0)
                clamped = 0;
            t->size = layout_unit_from_raw((int32_t)clamped);
            t->violation = clamped - raw;
            self->violations += t->violation;
        }
        return false;
    }
    double weight = distribution_factor(self->growing ? t->css.grow : t->css.shrink);
    if (self->pass.kind == DISTRIBUTION_PASS_INITIAL) {
        struct layout_unit hyp = distribution_target_hypothetical(t);
        int order = layout_unit_compare(t->css.base, hyp);
        t->frozen = weight == 0. || (self->growing ? order > 0 : order < 0);
        t->size = t->frozen ? hyp : t->css.base;
    } else {
        t->frozen = t->frozen || distribution_sign(t->violation) == self->pass.freeze;
    }
    // Freezing one item does not consult its neighbours. Collect the
    // next round's weights in this same forward pass, still in CSS order.
    if (t->frozen) {
        self->free -= layout_unit_raw(t->size);
    } else {
        self->free -= base;
        self->factors += weight;
        // A shrink weight is the binary64 product of the
        // factor and the base, each held exactly.
        int32_t base_raw = layout_unit_raw(t->css.base);
        t->weight = self->growing ? weight : weight * (double)(base_raw > 0 ? base_raw : 0);
        self->weights += t->weight;
        t->through = self->weights;
    }
    return false;
}
