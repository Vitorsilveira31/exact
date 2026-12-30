// layout/api/src/incremental/observe.rs
#include "../layout.h"

enum : size_t { MAX_QUESTIONS = 12 };
enum : size_t { MAX_LATER = 6 };
enum : uint8_t { WIDTHS = 8 };
enum : uint8_t { EARLIER = 16 };

// The question of one observation, which the closures of the Rust read: the arena, the parent's
// solver, the cache input, the answer and what the parent read.
struct observe_probe {
    const struct fragment_arena *arena;
    enum solver solver;
    struct cache_input kind;
    struct frame_answer answer;
    enum observe_reads reads;
};

// observe.rs:887-892
static bool style_ineligible(enum solver parent, const struct style_box_style *s) {
    return s->display == STYLE_DISPLAY_CONTENTS
           || (s->display == STYLE_DISPLAY_INLINE && s->position != STYLE_POSITION_ABSOLUTE
               && s->position != STYLE_POSITION_FIXED && parent != SOLVER_FLEX && parent != SOLVER_GRID);
}

// observe.rs:626-631
// The layout asked for last, which the parent placed.
static struct fragment_id_option observe_last_layout(struct observed_entry_list asked) {
    EACH_BACK (entry, asked) {
        if (entry->kind == OBSERVED_ENTRY_BOX && entry->box.first == CACHE_KIND_LAYOUT)
            return (struct fragment_id_option){true, entry->box.fourth};
    }
    return (struct fragment_id_option){};
}

// observe.rs:559-587
// What a question of `caller` leaves in the record. `pending` is a run that has asked the first
// of its questions again, in order.
static struct observe_kept observed_node_kept_for(const struct observed_node *self,
                                                  struct observe_caller caller,
                                                  struct epoch_u64_u8_triple_option pending) {
    struct node_key_option parent = observed_node_parent(self);
    if (!parent.some || !node_key_equal(parent.value, caller.node))
        return (struct observe_kept){
            .questions = 0, .same_run = false, .replaced = caller.joined && parent.some};
    struct epoch epoch = pending.some ? pending.value.first : self->parent_epoch;
    uint64_t run = pending.some ? pending.value.second : self->parent_run;
    bool same_epoch = epoch_equal(epoch, caller.epoch);
    bool same_run = run == caller.run && (same_epoch || caller.joined);
    size_t questions;
    if (!same_run && !same_epoch)
        questions = 0;
    else if (!same_run && !caller.measuring)
        questions = self->standing;
    else if (pending.some)
        questions = pending.value.third;
    else
        questions = observed_questions_len(&self->questions);
    return (struct observe_kept){
        .questions = questions,
        .same_run = same_run,
        .replaced = caller.joined && !same_run && (caller.earlier || run == 0 || run > caller.run),
    };
}

// observe.rs:943-949 (the `matches_entry` closure)
// The entry asks the question of `p`, with the answer of `p`.
static bool probe_matches_entry(const struct observe_probe *p, const struct observed_entry *entry) {
    if (observed_entry_solver(entry) != p->solver)
        return false;
    if (p->kind.kind == CACHE_INPUT_BOX && p->answer.kind == FRAME_ANSWER_LAYOUT
        && entry->kind == OBSERVED_ENTRY_BOX) {
        return entry->box.first == p->kind.box.first && fragment_id_equal(entry->box.fourth, p->answer.layout)
               && space_id_equal(observe_asked_space(entry->box.third, p->arena, p->answer.layout),
                                 p->kind.box.second);
    }
    if (p->kind.kind == CACHE_INPUT_INTRINSIC && p->answer.kind == FRAME_ANSWER_INTRINSIC) {
        if (entry->kind == OBSERVED_ENTRY_INTRINSIC && p->reads == OBSERVE_READS_ANSWER) {
            const struct intrinsic_answer *ia = entry->intrinsic.second;
            return compact_intrinsic_key_matches(&ia->input, p->solver, p->kind.intrinsic)
                   && min_max_sizes_equal(ia->sizes, p->answer.intrinsic);
        }
        if (entry->kind == OBSERVED_ENTRY_ALLOWS && p->reads == OBSERVE_READS_LIMITS) {
            const struct intrinsic_answer *ia = entry->allows.second;
            return compact_intrinsic_key_matches(&ia->input, p->solver, p->kind.intrinsic)
                   && observe_within(ia->sizes, p->answer.intrinsic);
        }
    }
    return false;
}

// observe.rs:954-959 (the `asked_again` closure)
// One of `asked` asks the question of `p`, and for a layout question the layout `accepted`.
static bool probe_asked_again(const struct observe_probe *p, struct observed_entry_list asked,
                              struct fragment_id_option accepted) {
    bool layout = p->kind.kind == CACHE_INPUT_BOX && p->kind.box.first == CACHE_KIND_LAYOUT;
    EACH (entry, asked) {
        if (probe_matches_entry(p, entry)
            && (!layout || fragment_id_option_equal(observed_entry_layout(entry), accepted)))
            return true;
    }
    return false;
}

// observe.rs:1129-1132 (the `covers` closure)
// Limits as strict as the ones needed now stand for them.
static bool probe_covers(const struct observe_probe *p, const struct intrinsic_answer *strict) {
    return p->answer.kind == FRAME_ANSWER_INTRINSIC && observe_within(strict->sizes, p->answer.intrinsic);
}

// observe.rs:1134-1149 (the `already` closure)
// The entry records the question of `p`, with the same solver and cache input.
static bool probe_is_same_question(const struct observe_probe *p, const struct observed_entry *a) {
    if (p->kind.kind == CACHE_INPUT_BOX && a->kind == OBSERVED_ENTRY_BOX) {
        return a->box.second == p->solver && a->box.first == p->kind.box.first
               && space_id_equal(observe_asked_space(a->box.third, p->arena, a->box.fourth),
                                 p->kind.box.second);
    }
    if (p->kind.kind == CACHE_INPUT_INTRINSIC && a->kind == OBSERVED_ENTRY_INTRINSIC
        && p->reads == OBSERVE_READS_ANSWER) {
        return a->intrinsic.first == p->solver
               && compact_intrinsic_key_matches(&a->intrinsic.second->input, p->solver, p->kind.intrinsic);
    }
    if (p->kind.kind == CACHE_INPUT_INTRINSIC && a->kind == OBSERVED_ENTRY_ALLOWS
        && p->reads == OBSERVE_READS_LIMITS) {
        return a->allows.first == p->solver
               && compact_intrinsic_key_matches(&a->allows.second->input, p->solver, p->kind.intrinsic)
               && probe_covers(p, a->allows.second);
    }
    return false;
}

// observe.rs:896-1012
// The fast path for unchanged siblings during a parent re-run. True when the question is recorded
// already, so the observation is done.
static bool observe_unchanged_sibling(struct asking_simple_tree *self, const struct observe_probe *probe,
                                      struct observe_caller caller, struct node_key node) {
    struct job_state *state = self->state;
    if (caller.measuring || caller.solver == SOLVER_COLUMNS
        || style_ineligible(caller.solver, simple_tree_style(self->tree, node)))
        return false;
    if (probe->kind.kind == CACHE_INPUT_BOX && probe->kind.box.first == CACHE_KIND_LAYOUT
        && probe->answer.kind == FRAME_ANSWER_LAYOUT) {
        const struct bookmark *mark = bookmarks_get(&state->bookmarks, node);
        if ((mark && fragment_id_equal(mark->fragment, probe->answer.layout))
            || (!layout_pages_pages_u64_is_empty(&state->txn.isolated)
                && layout_pages_pages_u64_contains_key(&state->txn.isolated, node_key_slot(node))))
            return false;
    }
    struct observed_node *obs = layout_pages_pages_node_cache_observation_mut(&state->caches, node);
    if (!obs)
        return false;
    struct observed_entry_list qs = observed_questions_as_slice(&obs->questions);
    struct epoch_u64_u8_triple_option pending = pending_questions_get(&state->txn.pending_obs, node);
    struct observe_kept kept = observed_node_kept_for(obs, caller, pending);
    struct fragment_id_option last = observe_last_layout(qs);
    struct node_key_option parent = observed_node_parent(obs);
    if (!parent.some || !node_key_equal(parent.value, caller.node) || obs->missed != MISSED_NOTHING
        || obs->standing != 0 || !qs.count || kept.replaced
        || (last.some && !fragment_id_option_equal(observed_node_accepted(obs), last)))
        return false;
    if (!pending.some && kept.same_run)
        return probe_asked_again(probe, qs, observed_node_accepted(obs));
    // Of a pending run, or none.
    size_t matched = pending.some ? kept.questions : 0;
    if (matched < qs.count && probe_matches_entry(probe, &qs.at[matched])) {
        size_t next = matched + 1;
        if (next == qs.count) {
            struct epoch old_epoch = obs->parent_epoch;
            uint64_t old_run = obs->parent_run;
            obs->parent_epoch = caller.epoch;
            obs->parent_run = caller.run;
            if (matched > 0)
                pending_questions_remove(&state->txn.pending_obs, node);
            if (state->txn.active && !txn_state_inserted(&state->txn, node)
                && !node_marks_contains(&state->txn.observed_saved, node))
                incremental_chunked_txn_undo_push(
                    &state->txn.undo, (struct txn_undo){.kind = TXN_UNDO_OBSERVED_HEADER,
                                                        .observed_header = {node, old_epoch, old_run}});
        } else {
            pending_questions_insert(&state->txn.pending_obs, node,
                                     (struct epoch_u64_u8_triple){caller.epoch, caller.run, (uint8_t)next});
        }
        return true;
    }
    return probe_asked_again(probe, SUBLIST(qs, 0, matched), observe_last_layout(SUBLIST(qs, 0, matched)));
}

// observe.rs:874-1200
void asking_simple_tree_record_observation_inner(struct asking_simple_tree *self,
                                                 struct observe_caller_option caller, struct node_key node,
                                                 enum solver solver, struct cache_input kind,
                                                 struct frame_answer answer, struct u64_option node_run,
                                                 enum observe_reads reads) {
    if (node_key_is_anonymous_text(node) || (caller.some && node_key_equal(caller.value.node, node)))
        return;
    struct observe_probe probe = {
        .arena = &self->state->arena, .solver = solver, .kind = kind, .answer = answer, .reads = reads};
    if (!node_run.some && reads != OBSERVE_READS_MORE && caller.some
        && observe_unchanged_sibling(self, &probe, caller.value, node))
        return;
    struct job_state *state = self->state;
    const struct fragment_arena *arena = &state->arena;
    bool first = job_state_save_observed_for_txn(state, node);
    struct epoch_u64_u8_triple_option pending = pending_questions_remove(&state->txn.pending_obs, node);
    bool has_layout =
        kind.kind == CACHE_INPUT_BOX && answer.kind == FRAME_ANSWER_LAYOUT
        && (kind.box.first == CACHE_KIND_LAYOUT || kind.box.first == CACHE_KIND_MEASURED_BY_LAYOUT);
    bool placed = has_layout && kind.box.first == CACHE_KIND_LAYOUT;
    // The run that made the layout, where it is known.
    struct u64_option made = {};
    if (has_layout) {
        if (node_run.some) {
            made = node_run;
        } else {
            struct layout_tree tree = simple_tree_as_layout_tree(self->tree);
            made = job_state_saved_by(state, &tree, node, answer.layout);
        }
    }
    struct node_cache *cache = layout_pages_pages_node_cache_cache_for(&state->caches, arena, node);
    if (!cache->observed)
        cache->observed = BOX(observed_node_default());
    struct observed_node *obs = cache->observed;
    struct observe_kept kept = {};
    if (caller.some)
        kept = observed_node_kept_for(obs, caller.value, pending);
    size_t left = kept.questions;
    struct observed_entry_list qs = observed_questions_as_slice(&obs->questions);
    bool had = false;
    for (size_t i = 0; i < left && !had; i++)
        had = observed_entry_layout(&qs.at[i]).some;
    if (left == 0)
        obs->flags &= (uint8_t)~WIDTHS;
    bool mixed = had && observed_node_mixed(obs);
    // A measuring frame that asks again after the layout does not place the box.
    bool again = false;
    if (caller.some && caller.value.measuring) {
        size_t from = left < (size_t)obs->standing ? left : (size_t)obs->standing;
        again = observe_last_layout(SUBLIST(qs, from, left)).some;
    }
    if (has_layout) {
        bool place = placed && !again;
        if (!made.some && observed_node_made(obs, answer.layout))
            made = (struct u64_option){true, obs->run_serial};
        if (node_run.some && observe_held_below(obs->held))
            obs->held = OBSERVE_HELD_RENEWED;
        mixed |= !made.some || (made.value != obs->run_serial && (had || !place));
        if (place) {
            uint64_t serial = made.value;
            if (!made.some) {
                uint64_t next = state->pass_serial + 1;
                state->pass_serial = next > 1 ? next : 1;
                serial = state->pass_serial;
            }
            observed_node_set_run(obs, serial, made.some);
        }
    }
    observed_node_set_mixed(obs, mixed);
    if (!caller.some) {
        observed_node_set_parent(obs, (struct node_key_option){});
        obs->parent_epoch = (struct epoch){};
        obs->parent_run = 0;
        observed_questions_drain_from(&obs->questions, 0, arena);
        obs->standing = 0;
        obs->missed = MISSED_NOTHING;
        if (answer.kind == FRAME_ANSWER_LAYOUT)
            observed_node_set_accepted(obs, arena, answer.layout);
        return;
    }
    struct observe_caller c = caller.value;
    bool stands = c.measuring;
    // Whether the parent is the caller's, at the caller's epoch.
    struct node_key_option old_parent = observed_node_parent(obs);
    bool same_epoch = old_parent.some && node_key_equal(old_parent.value, c.node)
                      && epoch_equal(pending.some ? pending.value.first : obs->parent_epoch, c.epoch);
    if (first || !same_epoch)
        obs->flags = (uint8_t)((obs->flags & ~EARLIER) | (same_epoch ? EARLIER : 0));
    if (left < observed_questions_len(&obs->questions)) {
        observed_questions_drain_from(&obs->questions, left, arena);
        uint8_t cut = (uint8_t)left;
        if (obs->standing > cut)
            obs->standing = cut;
        // What the parent asked for last is the last layout left.
        struct fragment_id_option last = observe_last_layout(observed_questions_as_slice(&obs->questions));
        if (last.some && !mixed)
            observed_node_set_accepted(obs, arena, last.value);
    }
    if (pending.some)
        obs->parent_run = pending.value.second;
    if (!kept.same_run && !(stands && same_epoch)) {
        obs->parent_run = c.run;
        if (!(same_epoch && obs->missed == MISSED_STANDING))
            obs->missed = MISSED_NOTHING;
    }
    if (kept.replaced && obs->missed == MISSED_NOTHING)
        obs->missed = MISSED_ASKED;
    observed_node_set_parent(obs, (struct node_key_option){true, c.node});
    obs->parent_epoch = c.epoch;
    if (reads == OBSERVE_READS_MORE || c.solver == SOLVER_COLUMNS
        || style_ineligible(c.solver, simple_tree_style(self->tree, node)))
        observed_node_miss(obs, false);
    if (kind.kind == CACHE_INPUT_BOX && kind.box.first == CACHE_KIND_LAYOUT
        && answer.kind == FRAME_ANSWER_LAYOUT && !again)
        observed_node_set_accepted(obs, arena, answer.layout);
    if (obs->missed != MISSED_NOTHING) {
        observed_node_miss(obs, stands);
        return;
    }
    struct observed_entry_list asked = observed_questions_as_slice(&obs->questions);
    size_t index = 0;
    while (index < asked.count && !probe_is_same_question(&probe, &asked.at[index]))
        index++;
    bool already = index < asked.count;
    size_t at = already ? index : asked.count;
    bool earlier = !already && (obs->flags & EARLIER) != 0;
    if (at >= (earlier ? MAX_LATER : MAX_QUESTIONS)) {
        observed_node_miss(obs, stands);
        return;
    }
    const struct observed_entry *old = at < asked.count ? &asked.at[at] : nullptr;
    bool unchanged = false;
    if (old && old->kind == OBSERVED_ENTRY_BOX)
        unchanged = answer.kind == FRAME_ANSWER_LAYOUT && fragment_id_equal(old->box.fourth, answer.layout);
    else if (old && old->kind == OBSERVED_ENTRY_INTRINSIC)
        unchanged = answer.kind == FRAME_ANSWER_INTRINSIC
                    && min_max_sizes_equal(old->intrinsic.second->sizes, answer.intrinsic);
    else
        unchanged = old && old->kind == OBSERVED_ENTRY_ALLOWS;
    if (!unchanged) {
        struct observed_entry entry = {};
        if (kind.kind == CACHE_INPUT_BOX && answer.kind == FRAME_ANSWER_LAYOUT) {
            fragment_arena_retain(arena, answer.layout);
            entry = (struct observed_entry){.kind = OBSERVED_ENTRY_BOX,
                                            .box = {kind.box.first, solver,
                                                    observe_asked_new(arena, kind.box.second, answer.layout),
                                                    answer.layout}};
        } else if (kind.kind == CACHE_INPUT_INTRINSIC && answer.kind == FRAME_ANSWER_INTRINSIC) {
            struct intrinsic_answer *ia = BOX(intrinsic_answer_new(solver, kind.intrinsic, answer.intrinsic));
            entry =
                reads == OBSERVE_READS_LIMITS
                    ? (struct observed_entry){.kind = OBSERVED_ENTRY_ALLOWS, .allows = {solver, ia}}
                    : (struct observed_entry){.kind = OBSERVED_ENTRY_INTRINSIC, .intrinsic = {solver, ia}};
        } else {
            return;
        }
        if (already) {
            struct observed_entry previous = observed_questions_replace_at(&obs->questions, at, entry);
            observed_entry_release(&previous, arena);
        } else {
            observed_questions_push(&obs->questions, entry);
        }
    }
    if (stands && at >= (size_t)obs->standing) {
        observed_questions_move_to(&obs->questions, at, obs->standing);
        obs->standing += 1;
        state->any_standing = true;
    }
}
