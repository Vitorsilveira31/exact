// layout/api/src/leaf/memo.rs
#include "../layout.h"

// memo.rs:5-10
bool memo_baseline_safe(int32_t baseline, int32_t cap, struct layout_unit_option req_h) {
    return cap == NO_LEAF_UNIT || (req_h.some && layout_unit_raw(req_h.value) == cap)
           || baseline == NO_LEAF_UNIT || baseline < cap;
}

// memo.rs:13-15
struct layout_unit_option memo_baseline(int32_t baseline) {
    if (baseline == NO_LEAF_UNIT)
        return (struct layout_unit_option){};
    return (struct layout_unit_option){true, layout_unit_from_raw(baseline)};
}

static bool memo_holds(int32_t from, struct layout_unit w) {
    return from != NO_LEAF_UNIT && layout_unit_raw(w) >= from;
}

// The `metrics` closure of `memo_lookup_memo`.
// memo.rs:24-33
static struct leaf_metrics memo_metrics(struct measure_leaf *source, struct layout_unit_option_x2 known,
                                        struct layout_unit w, struct layout_unit nat_h, int32_t baseline) {
    struct layout_unit h = known.at[1].some ? known.at[1].value : nat_h;
    struct leaf_metrics out = leaf_metrics_fixed((struct layout_unit_x2){.at = {w, h}});
    out.baseline = memo_baseline(baseline);
    if (out.baseline.some && layout_unit_compare(out.baseline.value, h) > 0
        && (!source || source->baseline_stays_in_box(source->self)))
        out.baseline = (struct layout_unit_option){true, h};
    out.contributions.at[1] = min_max_sizes_fixed(nat_h);
    return out;
}

// memo.rs:18-64
struct leaf_metrics_option memo_lookup_memo(const struct leaf_memo *memo, struct measure_leaf *source,
                                            struct layout_unit_option_x2 known, bool allow_definite_reuse) {
    if (known.at[0].some) {
        struct layout_unit w = known.at[0].value;
        if (memo->last_w == layout_unit_raw(w)
            && memo_baseline_safe(memo->last_baseline, memo->last_block_cap, known.at[1]))
            return (struct leaf_metrics_option){
                true,
                memo_metrics(source, known, w, layout_unit_from_raw(memo->last_h), memo->last_baseline)};
    }
    if (!memo_baseline_safe(memo->nat_baseline, memo->nat_block_cap, known.at[1]))
        return (struct leaf_metrics_option){};
    struct layout_unit nat_h = layout_unit_from_raw(memo->nat_h);
    if (known.at[0].some) {
        struct layout_unit w = known.at[0].value;
        if (memo_holds(memo->max_w, w) || memo_holds(memo->invariant_from, w)) {
            if (source)
                source->reused_at(source->self, w);
            return (struct leaf_metrics_option){true,
                                                memo_metrics(source, known, w, nat_h, memo->nat_baseline)};
        }
        if (allow_definite_reuse && memo->max_w != NO_LEAF_UNIT) {
            if (!known.at[1].some)
                return (struct leaf_metrics_option){};
            return (struct leaf_metrics_option){
                true, memo_metrics(source, known, w, known.at[1].value, memo->nat_baseline)};
        }
        return (struct leaf_metrics_option){};
    }
    if (memo->min_w == NO_LEAF_UNIT || memo->max_w == NO_LEAF_UNIT)
        return (struct leaf_metrics_option){};
    struct leaf_metrics out =
        memo_metrics(source, known, layout_unit_from_raw(memo->max_w), nat_h, memo->nat_baseline);
    out.contributions.at[0].min_content = layout_unit_from_raw(memo->min_w);
    return (struct leaf_metrics_option){true, out};
}

// memo.rs:67-105
void memo_record_memo(struct leaf_memo *memo, struct layout_unit_option_x2 known,
                      const struct leaf_metrics *m, struct layout_unit_option inv) {
    int32_t baseline = m->baseline.some ? layout_unit_raw(m->baseline.value) : NO_LEAF_UNIT;
    int32_t cap = known.at[1].some ? layout_unit_raw(known.at[1].value) : NO_LEAF_UNIT;
    int32_t nat_h = layout_unit_raw(m->contributions.at[1].max_content);
    if (known.at[0].some) {
        struct layout_unit w = known.at[0].value;
        memo->last_w = layout_unit_raw(w);
        memo->last_h = nat_h;
        memo->last_baseline = baseline;
        memo->last_block_cap = cap;
        if (!inv.some || layout_unit_compare(inv.value, w) > 0 || cap != NO_LEAF_UNIT)
            return;
        int32_t floor_raw = layout_unit_raw(inv.value);
        if (memo->invariant_from == NO_LEAF_UNIT || floor_raw < memo->invariant_from)
            memo->invariant_from = floor_raw;
        if (memo->max_w != NO_LEAF_UNIT && memo->nat_block_cap == NO_LEAF_UNIT)
            return;
    } else {
        if (memo->min_w != NO_LEAF_UNIT && cap != NO_LEAF_UNIT)
            return;
        // A capped intrinsic probe can fill in the widths without replacing a known baseline.
        bool has_natural = memo->max_w != NO_LEAF_UNIT || memo->invariant_from != NO_LEAF_UNIT;
        memo->min_w = layout_unit_raw(m->contributions.at[0].min_content);
        memo->max_w = layout_unit_raw(m->contributions.at[0].max_content);
        if (has_natural && memo->nat_block_cap == NO_LEAF_UNIT && cap != NO_LEAF_UNIT)
            return;
    }
    memo->nat_h = nat_h;
    memo->nat_baseline = baseline;
    memo->nat_block_cap = cap;
}

struct memo_fresh {
    struct epoch epoch;
    struct env_revision env;
};

static struct leaf_memo memo_fresh_entry(void *context) {
    const struct memo_fresh *fresh = context;
    return leaf_memo_empty(fresh->epoch, fresh->env);
}

// memo.rs:108-120
struct leaf_memo *layout_pages_pages_leaf_memo_current(struct layout_pages_pages_leaf_memo *self,
                                                       struct node_key node, struct epoch epoch,
                                                       struct env_revision env) {
    struct memo_fresh fresh = {epoch, env};
    struct leaf_memo *entry =
        layout_pages_pages_leaf_memo_get_or_insert_with(self, node_key_slot(node), memo_fresh_entry, &fresh);
    if (entry->epoch.value != epoch.value || entry->env.value != env.value)
        *entry = leaf_memo_empty(epoch, env);
    return entry;
}

// The `(min, max)` of an answer that has them all.
static struct layout_unit_layout_unit_pair_option memo_min_max(
    struct layout_unit_layout_unit_layout_unit_layout_unit_option_tuple_option answer) {
    if (!answer.some)
        return (struct layout_unit_layout_unit_pair_option){};
    return (struct layout_unit_layout_unit_pair_option){true, {answer.value.first, answer.value.second}};
}

// memo.rs:126-158
struct layout_unit_layout_unit_pair_option memo_measure_leaf_over(
    struct layout_tree *tree, struct node_key node, struct measure_leaf *src, struct env_revision env,
    struct layout_unit enough, struct layout_pages_pages_leaf_memo *leaf_memos) {
    if (layout_unit_compare(enough, LAYOUT_UNIT_ZERO) < 0) {
        // Every width is over it.
        return memo_min_max(
            leaf_measure_leaf_cached(tree, node, src, env, (struct layout_unit_option_x2){}, leaf_memos));
    }
    struct epoch epoch = tree->epoch(tree->self, node);
    const struct leaf_memo *memo = layout_pages_pages_leaf_memo_get(leaf_memos, node_key_slot(node));
    bool known = memo && memo->epoch.value == epoch.value && memo->env.value == env.value
                 && memo->max_w != NO_LEAF_UNIT;
    if (known) {
        struct layout_unit widest = layout_unit_from_raw(memo->max_w);
        if (layout_unit_compare(widest, enough) <= 0)
            return (struct layout_unit_layout_unit_pair_option){true, {widest, widest}};
        if (memo->min_w != NO_LEAF_UNIT)
            return (struct layout_unit_layout_unit_pair_option){true,
                                                                {layout_unit_from_raw(memo->min_w), widest}};
    } else {
        struct layout_unit_x3_option text = {};
        enum leaf_failure error;
        if (!memo_unwrapped(src, &text, &error))
            return (struct layout_unit_layout_unit_pair_option){};
        if (text.some && layout_unit_compare(text.value.at[0], enough) <= 0) {
            memo_record_unwrapped(tree, node, src, epoch, env, text.value, leaf_memos);
            return (struct layout_unit_layout_unit_pair_option){true, {text.value.at[0], text.value.at[0]}};
        }
    }
    return memo_min_max(
        leaf_measure_leaf_cached(tree, node, src, env, (struct layout_unit_option_x2){}, leaf_memos));
}

// `unwrapped_text()`, checked.
// memo.rs:162-168
bool memo_unwrapped(struct measure_leaf *src, struct layout_unit_x3_option *out, enum leaf_failure *error) {
    struct layout_unit_x3_option text = {};
    if (!src->unwrapped_text(src->self, &text, error))
        return false;
    if (text.some) {
        struct layout_unit w = text.value.at[0], h = text.value.at[1], b = text.value.at[2];
        if (layout_unit_compare(w, LAYOUT_UNIT_ZERO) < 0 || layout_unit_compare(b, LAYOUT_UNIT_ZERO) < 0
            || layout_unit_compare(b, h) > 0) {
            *error = LEAF_FAILURE_INVALID_REPLY;
            return false;
        }
    }
    *out = text;
    return true;
}

// memo.rs:171-190
void memo_record_unwrapped(struct layout_tree *tree, struct node_key node, struct measure_leaf *src,
                           struct epoch epoch, struct env_revision env, struct layout_unit_x3 arg5,
                           struct layout_pages_pages_leaf_memo *leaf_memos) {
    struct layout_unit w = arg5.at[0], h = arg5.at[1], b = arg5.at[2];
    struct leaf_memo *memo = layout_pages_pages_leaf_memo_current(leaf_memos, node, epoch, env);
    memo->max_w = layout_unit_raw(w);
    memo->nat_h = layout_unit_raw(h);
    memo->nat_baseline = layout_unit_raw(b);
    memo->nat_block_cap = NO_LEAF_UNIT;
    struct layout_unit_option floor_u = leaf_invariant_from(src, tree, node, w);
    if (floor_u.some && layout_unit_compare(floor_u.value, w) < 0)
        memo->invariant_from = layout_unit_raw(floor_u.value);
}
