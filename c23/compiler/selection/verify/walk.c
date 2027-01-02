// Source-to-source port of session/verify/src/walk.rs (LLP 1196 D1a).
// ---- Walk ---------------------------------------------------------------------------
#include "child.h"
#include "symmetry_inputs.h"
// Include key.c after verify-key-port.inc and verify_last_action_provenance, before walk_drive.c.

static struct verify_slot_scope_list verify_walk_slot_scopes(const struct expanded *expanded) {
    struct verify_slot_scope_list scopes = {};
    for (uint32_t instance = 0; instance < expanded->instances.count; instance++) {
        struct verify_slot_scope scope = {
            .instance = instance,
            .component = expanded->instances.at[instance].component,
        };
        for (uint32_t slot = 0; slot < expanded->root.states.count
                                && slot < expanded->state_instances.count; slot++)
            if (expanded->state_instances.at[slot] == instance)
                PUSH(&scope.slots, expanded->root.states.at[slot].name);
        PUSH(&scopes, scope);
    }
    return scopes;
}

// `Arrival.parent` is the prior state used by Rust for old(...). Keep the index stable in
// the walk's state array; a replay consumer reconstructs `parent.path + arrival.input`.
static const struct verify_state *verify_arrival_previous_state(
    const struct verify_walk *walk, const struct verify_arrival *arrival) {
    return arrival->parent < walk->states.count ? &walk->states.at[arrival->parent] : nullptr;
}

struct verify_arrival_replay {
    struct verify_drive_result previous;
    struct verify_drive_result current;
};

// Replay both sides of an arrival in fresh engines, through the same session world. This is the
// C counterpart of properties.rs reading states[arrival.parent] for old(...); the old value is
// never guessed from the current state's writes.
static bool verify_replay_arrival(struct verify_app *app, struct verify_world *world,
                                  struct slice_list *unanswered, const struct verify_walk *walk,
                                  const struct verify_arrival *arrival,
                                  struct verify_arrival_replay *out, struct slice *error) {
    const struct verify_state *previous = verify_arrival_previous_state(walk, arrival);
    if (!previous) {
        *error = TEXT("arrival has no prior state in the walk");
        return false;
    }
    struct verify_input_list prefix = {.count = previous->path.count,
                                       .room = previous->path.count};
    if (prefix.count) {
        prefix.at = allocate(prefix.count * sizeof *prefix.at);
        memcpy(prefix.at, previous->path.at, prefix.count * sizeof *prefix.at);
    }
    if (!verify_drive(app, world, unanswered, &prefix, &out->previous, error))
        return false;
    if (!out->previous.ok || out->previous.observed.key != previous->observed.key) {
        *error = TEXT("arrival prior state did not replay to its recorded observation");
        return false;
    }
    struct verify_input_list path = {.count = prefix.count + 1, .room = prefix.count + 1};
    path.at = allocate(path.count * sizeof *path.at);
    if (prefix.count)
        memcpy(path.at, prefix.at, prefix.count * sizeof *path.at);
    path.at[prefix.count] = arrival->input;
    if (!verify_drive(app, world, unanswered, &path, &out->current, error))
        return false;
    if (!out->current.ok || out->current.observed.key != arrival->key) {
        *error = TEXT("arrival current state did not replay to its recorded observation");
        return false;
    }
    return true;
}


struct verify_found {
    struct verify_walk *walk;
    struct verify_state_list *states;
    struct u64_list *keys;
    struct u32_list key_state; // parallel keys: index into states, or UINT32_MAX if cut
    struct verify_canonical_index exact;
    struct u32_list queue;
};

struct verify_walk_orbit_summary {
    uint32_t max_k;
    uint32_t max_stored;
};

static bool verify_walk_append_orbit(const struct verify_app *app,
                                     struct verify_observed *observed,
                                     struct verify_canonical_state *exact,
                                     struct verify_walk_orbit_summary *summary,
                                     struct slice *error) {
    if (!verify_symmetry_report_eligible(&app->symmetry.report))
        return true;
    struct verify_symmetry_observed_write_list writes = {};
    for (uint32_t i = 0; i < observed->writes.count; i++) {
        const struct verify_write *write = &observed->writes.at[i];
        PUSH(&writes, ((struct verify_symmetry_observed_write){write->slot, write->value}));
    }
    struct verify_orbit_state orbit =
        verify_symmetry_orbit_state_from_writes(&app->symmetry, writes);
    struct verify_orbit_representative representative = {};
    if (!verify_orbit_encode(&orbit, &representative, error))
        return false;

    if (representative.entity_count) {
        struct builder bytes = {};
        put(&bytes, exact->bytes);
        put(&bytes, representative.bytes);
        exact->bytes = built(&bytes);
        exact->digest = sha256(exact->bytes);
    }
    if (representative.stored_ids > summary->max_stored)
        summary->max_stored = representative.stored_ids;
    for (uint32_t i = 0; i < representative.entity_count; i++)
        if (representative.entities[i].distinct > summary->max_k)
            summary->max_k = representative.entities[i].distinct;
    return true;
}

static void verify_walk_orbit_scope(const struct verify_app *app,
                                    const struct verify_walk_orbit_summary *summary,
                                    struct verify_walk *walk) {
    if (walk->merge_kind != 1 || !verify_symmetry_report_eligible(&app->symmetry.report))
        return;
    struct builder entities = {};
    for (uint32_t i = 0; i < app->symmetry.report.entity_count; i++) {
        if (i)
            put(&entities, TEXT(", "));
        put_format(&entities, "Id<{}>", app->symmetry.report.entities[i]);
    }
    walk->orbit_scope = format(
        "bounded; symmetric in {} up to k={}, <= {} stored ids; assumes runner equivariance under Id<T> renaming",
        built(&entities), (uint64_t)summary->max_k, (uint64_t)summary->max_stored);
    PUSH(&walk->fixed, walk->orbit_scope);
}

static bool verify_walk_fork(struct verify_child_journal *journal, struct verify_app *app,
                             struct verify_world *world, struct slice_list *unanswered,
                             struct verify_walk *walk,
                             const struct verify_input_list *path, struct verify_drive_result *out,
                             bool *started, struct slice *error) {
    struct slice message = {};
    *started = verify_child_fork_begin(journal, verify_path_text(path), &message);
    if (!*started) {
        PUSH(&walk->panicked,
             ((struct verify_walk_panic){.path = *path, .message = message}));
        return true;
    }
    bool ok = verify_drive(app, world, unanswered, path, out, error);
    verify_child_fork_end(journal);
    return ok;
}

static void verify_collect_routes(struct verify_app *app, struct verify_walk *walk) {
    const struct plan *plan = app->plan;
    uint32_t longest = 0;
    EACH (route, plan->routes) {
        struct slice pattern = plan_str(plan, route->pattern);
        uint32_t segments = 0, start = 0;
        for (uint32_t i = 0; i <= pattern.length; i++)
            if (i == pattern.length || pattern.at[i] == '/') {
                if (i > start)
                    segments++;
                start = i + 1;
            }
        if (segments > longest)
            longest = segments;
    }
    struct builder unmatched = {};
    put(&unmatched, TEXT("/no-declared-route"));
    for (uint32_t i = 0; i < longest; i++)
        put(&unmatched, TEXT("/x"));
    struct slice unmatched_text = built(&unmatched);
    uint32_t number = 0;
    EACH (route, plan->routes) {
        number++;
        struct slice pattern = plan_str(plan, route->pattern);
        struct slice url = pattern;
        if (route->notfound) {
            url = unmatched_text;
        } else if (slice_contains(pattern, TEXT(":"))) {
            struct builder built_url = {};
            uint32_t start = 0;
            for (uint32_t i = 0; i <= pattern.length; i++)
                if (i == pattern.length || pattern.at[i] == '/') {
                    struct slice part = slice_range(pattern, start, i);
                    if (i == 0 && !part.length) {
                        start = i + 1;
                        continue;
                    }
                    put_byte(&built_url, '/');
                    if (slice_starts(part, TEXT(":")))
                        put_byte(&built_url, '1');
                    else
                        put(&built_url, part);
                    start = i + 1;
                }
            url = built(&built_url);
        }
        PUSH(&walk->routes, ((struct verify_route){plan_str(plan, route->name), url, number}));
    }
    PUSH(&walk->roots, TEXT("/"));
    EACH (route, walk->routes) {
        bool known = false;
        EACH (root, walk->roots)
            if (slice_equal(*root, route->url))
                known = true;
        if (!known)
            PUSH(&walk->roots, route->url);
    }
}

#include "failure-replay.inc"
#include "requests.inc"
#include "results.inc"

static void verify_visit(struct verify_app *app, struct verify_world *world,
                         struct verify_found *found, struct verify_input_list path,
                         struct verify_observed observed, struct verify_canonical_state exact,
                         const struct verify_projection_result *projection,
                         bool accepted, const struct verify_release *released,
                         void *live_engine, struct verify_walk_orbit_summary *orbit_summary) {
    struct verify_walk *walk = found->walk;
    if (walk->merge_kind == 1) {
        verify_projection_record(walk, projection);
        if (!walk->exact_falsified) {
            struct slice orbit_error = {};
            if (!verify_walk_append_orbit(app, &observed, &exact, orbit_summary, &orbit_error)) {
                walk->exact_falsified = true;
                PUSH(&walk->declined_paths, verify_path_text(&path));
                PUSH(&walk->declined_whys, orbit_error);
            }
        }
    }
    uint32_t existing = UINT32_MAX;
    if (walk->merge_kind == 0) {
        for (uint32_t i = 0; i < found->keys->count; i++) {
            if (found->keys->at[i] != observed.key)
                continue;
            if (found->key_state.at[i] == UINT32_MAX) {
                existing = i;
                break;
            }
            const struct verify_state *prior = &found->states->at[found->key_state.at[i]];
            if (prior->observed.has_deadline != observed.has_deadline
                || (observed.has_deadline
                    && (prior->observed.deadline_at != observed.deadline_at
                        || prior->observed.deadline_now != observed.deadline_now)))
                continue;
            existing = i;
            break;
        }
    } else if (walk->merge_kind == 1 && !walk->exact_falsified) {
        uint32_t exact_index = UINT32_MAX;
        if (verify_canonical_index_visit(&found->exact, exact, found->keys->count, &exact_index))
            existing = exact_index;
    }
    if (existing != UINT32_MAX && walk->merge_kind == 1
        && found->key_state.at[existing] != UINT32_MAX) {
        const struct verify_state *prior = &found->states->at[found->key_state.at[existing]];
        if (!verify_projection_equal(&prior->projection, projection)) {
            walk->exact_falsified = true;
            existing = UINT32_MAX;
            PUSH(&walk->declined_paths, TEXT("exact-state projection mismatch"));
            PUSH(&walk->declined_whys,
                 TEXT("replayed projection status or opaque fields differed"));
        }
    }
    if (existing != UINT32_MAX && walk->merge_kind == 1
        && found->key_state.at[existing] != UINT32_MAX) {
        const struct verify_state *prior = &found->states->at[found->key_state.at[existing]];
        struct verify_input probe = {.kind = VINPUT_BACK};
        if (prior->observed.presses.count)
            probe = (struct verify_input){.kind = VINPUT_PRESS,
                                          .node = prior->observed.presses.at[0]};
        else if (prior->observed.scrolls.count)
            probe = (struct verify_input){.kind = VINPUT_SCROLL,
                                          .node = prior->observed.scrolls.at[0]};
        else if (prior->observed.has_deadline) {
            double by_ms = prior->observed.deadline_at - prior->observed.deadline_now;
            probe = (struct verify_input){.kind = VINPUT_TIMER, .by_ms = by_ms > 0 ? by_ms : 0};
        }
        struct verify_input_list left = {.count = prior->path.count, .room = prior->path.count};
        left.at = allocate((left.count + 1) * sizeof *left.at);
        if (left.count)
            memcpy(left.at, prior->path.at, left.count * sizeof *left.at);
        PUSH(&left, probe);
        struct verify_input_list right = {.count = path.count, .room = path.count};
        right.at = allocate((right.count + 1) * sizeof *right.at);
        if (right.count)
            memcpy(right.at, path.at, right.count * sizeof *right.at);
        PUSH(&right, probe);
        struct verify_drive_result a = {}, b = {};
        struct slice replay_error = {};
        bool replayed_a = verify_drive(app, world, &walk->unanswered, &left, &a, &replay_error);
        bool replayed_b = verify_drive(app, world, &walk->unanswered, &right, &b, &replay_error);
        if (replayed_a)
            verify_projection_record(walk, &a.projection);
        if (replayed_b)
            verify_projection_record(walk, &b.projection);
        bool same = replayed_a && replayed_b && a.ok == b.ok;
        if (same && a.ok)
            same = slice_equal(a.observed.key_text, b.observed.key_text)
                   && slice_equal(a.exact.bytes, b.exact.bytes)
                   && verify_projection_equal(&a.projection, &b.projection);
        else if (same)
            same = slice_equal(a.error, b.error);
        if (!same) {
            PUSH(&walk->declined_paths,
                 format("merge falsified: {} vs {}", verify_path_text(&prior->path),
                        verify_path_text(&path)));
            PUSH(&walk->declined_whys,
                 TEXT("the common replay probe reached different post-step state"));
            walk->exact_falsified = true;
            existing = UINT32_MAX;
        }
    }
    if (path.count > 1) {
        uint32_t parent = UINT32_MAX;
        for (uint32_t i = 0; i < found->states->count; i++) {
            const struct verify_input_list *prior = &found->states->at[i].path;
            if (prior->count != path.count - 1)
                continue;
            bool same = true;
            for (uint32_t j = 0; j < prior->count; j++)
                if (!verify_input_equal(prior->at[j], path.at[j])) {
                    same = false;
                    break;
                }
            if (same) {
                parent = i;
                break;
            }
        }
        uint32_t target = existing != UINT32_MAX ? found->key_state.at[existing]
                                                  : found->states->count;
        if (accepted && parent != UINT32_MAX && target != UINT32_MAX && target < walk->budget)
            PUSH(&walk->arrivals,
                 verify_arrival_from_observation(parent, target, &path.at[path.count - 1],
                                                 &observed));
    }
    if (existing != UINT32_MAX)
        return;
    PUSH(found->keys, observed.key);
    if (found->states->count >= walk->budget) {
        walk->cut++;
        PUSH(&found->key_state, UINT32_MAX);
        return;
    }
    uint32_t index = found->states->count;
    PUSH(&found->key_state, index);
    PUSH(&found->queue, index);
    uint32_t depth = path.count ? path.count - 1 : 0;
    if (depth > walk->deepest)
        walk->deepest = depth;
    // Rust Found::visit calls URLs only for a newly stored state, after merge and budget checks.
    (void)verify_url_checks_check(&walk->urls, app->plan, observed.url, observed.key,
                                  verify_url_adapter_pack(&path), live_engine, walk->url_context,
                                  walk->url_ops);
    verify_requests_check(app, walk, &path, &observed, released);
    verify_results_check(app, walk, &path, &observed, released);
    PUSH(found->states, ((struct verify_state){.path = path, .observed = observed,
                                                .exact = exact, .projection = *projection}));
}

static bool verify_walk_run(struct verify_app *app, const struct expanded *expanded,
                            struct verify_walk *walk, struct slice *error) {
    struct verify_world *world = walk->world;
    if (!world || !walk->url_ops) {
        *error = TEXT("verify walk is missing its session world or URL adapter");
        return false;
    }
    struct verify_child_journal journal = {};
    if (!verify_child_journal_from_env(&journal, error))
        return false;
    bool ok = true;
    app->exact_state = walk->merge_kind == 1;
    verify_url_checks_init(&walk->urls);
    verify_collect_routes(app, walk);
    walk->slot_scopes = verify_walk_slot_scopes(expanded);
    struct verify_found found = {.walk = walk, .states = &walk->states, .keys = &walk->keys};
    struct verify_walk_orbit_summary orbit_summary = {};
    struct slice_list refused_urls = {}, refused_whys = {};
    for (uint32_t i = 0; i < walk->roots.count; i++) {
        if (verify_cancelled(app)) {
            walk->cancelled = true;
            goto finish;
        }
        struct verify_input_list path = {};
        PUSH(&path, ((struct verify_input){.kind = VINPUT_OPEN, .url = walk->roots.at[i]}));
        struct verify_drive_result result = {};
        bool started = false;
        if (!verify_walk_fork(&journal, app, world, &walk->unanswered, walk, &path, &result, &started,
                              error)) {
            ok = false;
            goto finish;
        }
        if (!started)
            continue;
        if (result.ok) {
            verify_visit(app, world, &found, path, result.observed, result.exact,
                         &result.projection, true, &result.released, result.engine,
                         &orbit_summary);
        } else {
            PUSH(&refused_urls, walk->roots.at[i]);
            PUSH(&refused_whys, result.error);
        }
    }
    uint32_t head = 0;
    while (head < found.queue.count) {
        if (verify_cancelled(app)) {
            walk->cancelled = true;
            goto finish;
        }
        uint32_t at = found.queue.at[head++];
        struct verify_state *state = &walk->states.at[at];
        uint32_t depth = state->path.count ? state->path.count - 1 : 0;
        if (depth >= walk->depth)
            continue;
        struct verify_input_list offered = {};
        EACH (node, state->observed.presses)
            PUSH(&offered, ((struct verify_input){.kind = VINPUT_PRESS, .node = *node}));
        EACH (node, state->observed.scrolls)
            PUSH(&offered, ((struct verify_input){.kind = VINPUT_SCROLL, .node = *node}));
        PUSH(&offered, ((struct verify_input){.kind = VINPUT_BACK}));
        if (state->observed.has_deadline) {
            double by_ms = state->observed.deadline_at - state->observed.deadline_now;
            if (by_ms < 0)
                by_ms = 0;
            PUSH(&offered, ((struct verify_input){.kind = VINPUT_TIMER, .by_ms = by_ms}));
        }
        if (walk->offer_seed)
            walk->offer_seed(walk->offer_seed_context, &offered);
        for (uint32_t i = 0; i < offered.count; i++) {
            if (verify_cancelled(app)) {
                walk->cancelled = true;
                goto finish;
            }
            walk->events++;
            struct verify_state *current = &walk->states.at[at];
            struct verify_input_list path = {.count = current->path.count, .room = current->path.count};
            path.at = allocate(path.count * sizeof *path.at + 1);
            if (path.count)
                memcpy(path.at, current->path.at, path.count * sizeof *path.at);
            PUSH(&path, offered.at[i]);
            struct verify_drive_result result = {};
            bool started = false;
            if (!verify_walk_fork(&journal, app, world, &walk->unanswered, walk, &path, &result,
                                  &started,
                                  error)) {
                ok = false;
                goto finish;
            }
            if (!started)
                continue;
            if (result.ok) {
                if (result.declined_last.length) {
                    PUSH(&walk->declined_paths, verify_path_text(&path));
                    PUSH(&walk->declined_whys, result.declined_last);
                }
                verify_visit(app, world, &found, path, result.observed, result.exact,
                             &result.projection, !result.declined_last.length,
                             &result.released, result.engine, &orbit_summary);
            } else {
                struct slice path_text = verify_path_text(&path);
                PUSH(&walk->declined_paths, path_text);
                PUSH(&walk->declined_whys, result.error);
            }
        }
    }
    verify_world_merge_unanswered(world, &walk->unanswered);
    walk->fixed = verify_world_fixed(world);
    if (walk->merge_kind == 1)
        PUSH(&walk->fixed, TEXT("process statics fixed across walk; read-only door journal (`Interim.turns`) excluded"));
    verify_walk_orbit_scope(app, &orbit_summary, walk);
    if (app->plan->timers.count) {
        struct slice_list fixed = {};
        EACH (item, walk->fixed)
            if (!slice_is(*item, "time"))
                PUSH(&fixed, *item);
        PUSH(&fixed, TEXT("the clock moves only to the next deadline"));
        walk->fixed = fixed;
        PUSH(&walk->varied, TEXT("advance to the next engine deadline for declared timers"));
    }
finish:
    verify_child_journal_close(&journal);
    if (walk->cancelled || verify_cancelled(app)) {
        walk->cancelled = true;
        *error = TEXT("the walk was cancelled");
        return false;
    }
    return ok;
}
