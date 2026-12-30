// motion/src/gesture/dsl.rs
#include "../motion.h"

static bool dsl_split_call_into(struct slice item, struct slice_list *args, struct slice *out,
                                struct gesture_error *error);
static bool dsl_parse_swipe(struct slice_list args, struct gesture_program *out, struct gesture_error *error);

static bool dsl_invalid_spec(struct gesture_error *error, struct slice message) {
    *error = (struct gesture_error){GESTURE_ERROR_INVALID_SPEC, .invalid_spec = message};
    return false;
}

static struct gesture_clause dsl_program_clause(struct gesture_program program) {
    return (struct gesture_clause){GESTURE_CLAUSE_PROGRAM, .program = program};
}

static struct dsl_relation dsl_build_simultaneous(void *context, size_t a, size_t b) {
    (void)context;
    return (struct dsl_relation){DSL_RELATION_SIMULTANEOUS, .simultaneous = {a, b}};
}

static struct dsl_relation dsl_build_exclusive(void *context, size_t winner, size_t loser) {
    (void)context;
    return (struct dsl_relation){DSL_RELATION_EXCLUSIVE, .exclusive = {winner, loser}};
}

static struct dsl_relation dsl_build_require_failure(void *context, size_t waiter, size_t dependency) {
    (void)context;
    return (struct dsl_relation){DSL_RELATION_REQUIRE_FAILURE, .require_failure = {waiter, dependency}};
}

// dsl.rs:90-102
bool gesture_dsl_shares_transform(const struct gesture_dsl *self, size_t i) {
    EACH (rel, self->relations) {
        if (rel->kind != DSL_RELATION_SIMULTANEOUS)
            continue;
        size_t other;
        if (rel->simultaneous.first == i)
            other = rel->simultaneous.second;
        else if (rel->simultaneous.second == i)
            other = rel->simultaneous.first;
        else
            continue;
        if (other < self->clauses.count && self->clauses.at[other].kind == GESTURE_CLAUSE_PROGRAM
            && self->clauses.at[other].program.kind == GESTURE_PROGRAM_TRANSFORM_PAIR)
            return true;
    }
    return false;
}

// dsl.rs:121-128
bool dsl_parse_gesture_dsl(struct slice input, struct gesture_dsl *out, struct gesture_error *error) {
    struct gesture_dsl parsed = {};
    TRY(dsl_parse_clauses(input, &parsed, error));
    if (parsed.relations.count) {
        // Validate combinators against the same recognizer groups the runtime installs.
        struct gesture_runtime runtime = gesture_runtime_new();
        struct program_id_list ids = {};
        TRY(gesture_runtime_register_clauses(&runtime, 1, &parsed, &ids, error));
    }
    *out = parsed;
    return true;
}

// dsl.rs:142-179
static bool dsl_parse_item(struct slice raw, struct gesture_dsl *dsl, struct slice_list *args,
                           struct gesture_error *error) {
    struct slice item = slice_trim(raw);
    if (!item.length)
        return dsl_invalid_spec(error, TEXT("empty clause in gesture declaration"));
    struct slice name;
    TRY(dsl_split_call_into(item, args, &name, error));
    if (slice_is(name, "swipe")) {
        struct gesture_program program = {};
        TRY(dsl_parse_swipe(*args, &program, error));
        PUSH(&dsl->clauses, dsl_program_clause(program));
    } else if (slice_is(name, "detents")) {
        struct gesture_program program = {};
        TRY(dsl_parse_detents(*args, &program, error));
        PUSH(&dsl->clauses, dsl_program_clause(program));
    } else if (slice_is(name, "height-drag")) {
        struct gesture_program program = {};
        TRY(dsl_parse_height_drag(*args, &program, error));
        PUSH(&dsl->clauses, dsl_program_clause(program));
    } else if (slice_is(name, "photo-transform")) {
        struct gesture_program program = {};
        TRY(dsl_parse_photo_transform(*args, &program, error));
        PUSH(&dsl->clauses, dsl_program_clause(program));
    } else if (slice_is(name, "tap")) {
        struct gesture_clause clause = {};
        TRY(dsl_parse_tap(*args, &clause, error));
        PUSH(&dsl->clauses, clause);
    } else if (slice_is(name, "long-press")) {
        struct gesture_clause clause = {};
        TRY(dsl_parse_long_press(*args, &clause, error));
        PUSH(&dsl->clauses, clause);
    } else if (slice_is(name, "pan")) {
        struct gesture_clause clause = {};
        TRY(dsl_parse_pan(*args, &clause, error));
        PUSH(&dsl->clauses, clause);
    } else if (slice_is(name, "pinch")) {
        struct gesture_clause clause = {};
        TRY(dsl_parse_pinch(*args, &clause, error));
        PUSH(&dsl->clauses, clause);
    } else if (slice_is(name, "rotate")) {
        struct gesture_clause clause = {};
        TRY(dsl_parse_rotate(*args, &clause, error));
        PUSH(&dsl->clauses, clause);
    } else if (slice_is(name, "simultaneous")) {
        struct dsl_relation relation = {};
        TRY(dsl_parse_rel_pair(*args, dsl_build_simultaneous, nullptr, &relation, error));
        PUSH(&dsl->relations, relation);
    } else if (slice_is(name, "exclusive")) {
        struct dsl_relation relation = {};
        TRY(dsl_parse_rel_pair(*args, dsl_build_exclusive, nullptr, &relation, error));
        PUSH(&dsl->relations, relation);
    } else if (slice_is(name, "sequence")) {
        struct dsl_relation relation = {};
        TRY(dsl_parse_sequence(*args, &relation, error));
        PUSH(&dsl->relations, relation);
    } else if (slice_is(name, "require-failure")) {
        struct dsl_relation relation = {};
        TRY(dsl_parse_rel_pair(*args, dsl_build_require_failure, nullptr, &relation, error));
        PUSH(&dsl->relations, relation);
    } else {
        return dsl_invalid_spec(error,
                                TEXT("unknown gesture clause (expected swipe, detents, height-drag, "
                                     "photo-transform, tap, long-press, pan, pinch, rotate, or combinator)"));
    }
    return true;
}

// dsl.rs:130-221
bool dsl_parse_clauses(struct slice input, struct gesture_dsl *out, struct gesture_error *error) {
    struct slice trimmed = slice_trim(input);
    if (!trimmed.length)
        return dsl_invalid_spec(error, TEXT("gesture declaration must not be empty"));
    struct gesture_dsl dsl = {};
    struct slice_list args = {};
    int32_t depth = 0;
    uint32_t start = 0;
    // The separators and parentheses are ASCII, so byte offsets are the character offsets of the text.
    for (uint32_t i = 0; i < trimmed.length; i++) {
        switch (trimmed.at[i]) {
        case '(':
            depth++;
            break;
        case ')':
            depth--;
            if (depth < 0)
                return dsl_invalid_spec(error, TEXT("unmatched ')' in gesture declaration"));
            break;
        case ';':
        case ',':
            if (depth == 0) {
                TRY(dsl_parse_item(slice_range(trimmed, start, i), &dsl, &args, error));
                start = i + 1;
            }
            break;
        }
    }
    if (depth != 0)
        return dsl_invalid_spec(error, TEXT("unclosed '(' in gesture declaration"));
    TRY(dsl_parse_item(slice_from(trimmed, start), &dsl, &args, error));

    if (!dsl.clauses.count)
        return dsl_invalid_spec(error,
                                TEXT("gesture declaration must contain at least one recognizer or program"));
    if (dsl.clauses.count > MAX_RECOGNIZERS) {
        *error = (struct gesture_error){GESTURE_ERROR_RECOGNIZER_LIMIT_EXCEEDED};
        return false;
    }

    EACH (clause, dsl.clauses) {
        if (clause->kind == GESTURE_CLAUSE_PROGRAM)
            TRY(gesture_program_validate(&clause->program, error));
        else
            TRY(gesture_spec_validate(&clause->recognizer.spec, error));
    }
    *out = dsl;
    return true;
}

static bool dsl_group(struct u32_range_list groups, size_t idx, const struct u32_range **out,
                      struct gesture_error *error) {
    if (idx >= groups.count)
        return dsl_invalid_spec(error, TEXT("combinator clause index out of bounds"));
    *out = &groups.at[idx];
    return true;
}

static bool dsl_lookup(struct u32_range_list groups, size_t idx, struct gesture_id *out,
                       struct gesture_error *error) {
    const struct u32_range *group;
    TRY(dsl_group(groups, idx, &group, error));
    *out = (struct gesture_id){group->start};
    return true;
}

// A photo's pinch and rotation coexist with the other clause just as its pan does. The second group is
// looked up only when the first has an id, as the Rust does.
static bool dsl_simultaneous(struct gesture_arena *arena, struct u32_range_list groups, size_t a, size_t b,
                             struct gesture_error *error) {
    const struct u32_range *first;
    TRY(dsl_group(groups, a, &first, error));
    for (uint64_t x = first->start; x <= first->end; x++) {
        const struct u32_range *second;
        TRY(dsl_group(groups, b, &second, error));
        for (uint64_t y = second->start; y <= second->end; y++)
            TRY(gesture_arena_add_relation(
                arena,
                (struct relation){RELATION_SIMULTANEOUS, .simultaneous = {{(uint32_t)x}, {(uint32_t)y}}},
                error));
    }
    return true;
}

// dsl.rs:223-267
bool dsl_add_relations(struct gesture_arena *arena, struct dsl_relation_list relations,
                       struct u32_range_list groups, struct gesture_error *error) {
    EACH (rel, relations) {
        struct relation arena_rel = {};
        switch (rel->kind) {
        case DSL_RELATION_SIMULTANEOUS:
            TRY(dsl_simultaneous(arena, groups, rel->simultaneous.first, rel->simultaneous.second, error));
            continue;
        case DSL_RELATION_EXCLUSIVE: {
            struct gesture_id winner, loser;
            TRY(dsl_lookup(groups, rel->exclusive.winner, &winner, error));
            TRY(dsl_lookup(groups, rel->exclusive.loser, &loser, error));
            arena_rel = (struct relation){RELATION_EXCLUSIVE, .exclusive = {winner, loser}};
            break;
        }
        case DSL_RELATION_SEQUENCE: {
            struct gesture_id first, second;
            TRY(dsl_lookup(groups, rel->sequence.first, &first, error));
            TRY(dsl_lookup(groups, rel->sequence.second, &second, error));
            arena_rel = (struct relation){RELATION_SEQUENCE, .sequence = {first, second, rel->sequence.mode}};
            break;
        }
        case DSL_RELATION_REQUIRE_FAILURE: {
            struct gesture_id waiter, dependency;
            TRY(dsl_lookup(groups, rel->require_failure.waiter, &waiter, error));
            TRY(dsl_lookup(groups, rel->require_failure.dependency, &dependency, error));
            arena_rel = (struct relation){RELATION_REQUIRE_FAILURE, .require_failure = {waiter, dependency}};
            break;
        }
        }
        TRY(gesture_arena_add_relation(arena, arena_rel, error));
    }
    return true;
}

// dsl.rs:269-286
static bool dsl_split_call_into(struct slice item, struct slice_list *args, struct slice *out,
                                struct gesture_error *error) {
    args->count = 0;
    uint32_t open = slice_find(item, TEXT("("), 0);
    if (open == NONE) {
        *out = slice_trim(item);
        return true;
    }
    if (!slice_ends(item, TEXT(")")))
        return dsl_invalid_spec(error, TEXT("gesture clause arguments must end with ')'"));
    *out = slice_trim(slice_to(item, open));
    struct slice inner = slice_trim(slice_range(item, open + 1, item.length - 1));
    if (inner.length) {
        struct slice_list parts = slice_split(inner, TEXT(","));
        EACH (part, parts)
            PUSH(args, slice_trim(*part));
    }
    return true;
}

// dsl.rs:288-298
bool dsl_parse_f64(struct slice raw, double *out, struct gesture_error *error) {
    struct parse_float_error parse_error = {};
    if (!num_parse_f64(raw, out, &parse_error))
        return dsl_invalid_spec(error, TEXT("expected finite numeric parameter"));
    if (!isfinite(*out))
        return dsl_invalid_spec(error, TEXT("numeric parameter must be finite"));
    return true;
}

// dsl.rs:300-303
bool dsl_parse_usize(struct slice raw, size_t *out, struct gesture_error *error) {
    if (!slice_size(raw, out))
        return dsl_invalid_spec(error, TEXT("expected non-negative integer index"));
    return true;
}

// dsl.rs:305-316
bool dsl_parse_scroll(struct slice raw, enum scroll_policy *out, struct gesture_error *error) {
    if (slice_is(raw, "yield"))
        *out = SCROLL_POLICY_YIELD_TO_SCROLL;
    else if (slice_is(raw, "block"))
        *out = SCROLL_POLICY_BLOCK_SCROLL;
    else if (slice_is(raw, "simultaneous"))
        *out = SCROLL_POLICY_SIMULTANEOUS_WITH_SCROLL;
    else if (slice_is(raw, "directional"))
        *out = SCROLL_POLICY_DIRECTIONAL_LOCK;
    else if (slice_is(raw, "handoff"))
        *out = SCROLL_POLICY_HANDOFF_SCROLL;
    else
        return dsl_invalid_spec(error, TEXT("scroll policy must be yield, block, simultaneous, directional, "
                                            "or handoff"));
    return true;
}

// dsl.rs:318-330
bool dsl_for_each_kv(struct slice_list args, struct slice expect,
                     bool (*f)(void *context, struct slice, struct slice, struct gesture_error *error),
                     void *context, struct gesture_error *error) {
    EACH (arg, args) {
        struct slice key, value;
        if (!slice_split_once(*arg, TEXT("="), &key, &value))
            return dsl_invalid_spec(error, expect);
        TRY(f(context, slice_trim(key), slice_trim(value), error));
    }
    return true;
}

// dsl.rs:332-338
struct gesture_program dsl_with_scroll(struct gesture_program prog, enum scroll_policy scroll) {
    switch (prog.kind) {
    case GESTURE_PROGRAM_SINGLE:
        prog.single.scroll = scroll;
        break;
    case GESTURE_PROGRAM_TRANSFORM_PAIR:
        prog.transform_pair.scroll = scroll;
        break;
    }
    return prog;
}

// dsl.rs:340-401
static bool dsl_parse_swipe(struct slice_list args, struct gesture_program *out,
                            struct gesture_error *error) {
    enum commit_direction dir = COMMIT_DIRECTION_POSITIVE;
    double knee = SWIPE_KNEE;
    struct f64_option percent = {};
    double resistance = SWIPE_RESISTANCE;
    struct f64_option committed_target = {};
    bool press_ends_at_knee = false;
    enum swipe_haptic haptic = SWIPE_HAPTIC_OUTWARD;
    enum scroll_policy scroll = SCROLL_POLICY_DIRECTIONAL_LOCK;

    for (uint32_t idx = 0; idx < args.count; idx++) {
        struct slice arg = args.at[idx];
        struct slice raw_key, raw_value;
        if (slice_split_once(arg, TEXT("="), &raw_key, &raw_value)) {
            struct slice key = slice_trim(raw_key);
            struct slice value = slice_trim(raw_value);
            if (slice_is(key, "knee")) {
                struct f64_f64_option_pair parsed = {};
                TRY(dsl_parse_knee(value, &parsed, error));
                knee = parsed.first;
                percent = parsed.second;
            } else if (slice_is(key, "resistance")) {
                TRY(dsl_parse_f64(value, &resistance, error));
            } else if (slice_is(key, "commit")) {
                double target;
                TRY(dsl_parse_f64(value, &target, error));
                committed_target = (struct f64_option){true, target};
            }
#if MOTION_CANCEL_PRESS
            else if (slice_is(key, "cancel-press")) {
                if (!slice_is(value, "knee"))
                    return dsl_invalid_spec(error, TEXT("cancel-press takes only knee"));
                press_ends_at_knee = true;
            }
#endif
#if MOTION_SWIPE_HAPTIC
            else if (slice_is(key, "haptic")) {
                if (slice_is(value, "outward"))
                    haptic = SWIPE_HAPTIC_OUTWARD;
                else if (slice_is(value, "both"))
                    haptic = SWIPE_HAPTIC_BOTH;
                else if (slice_is(value, "none"))
                    haptic = SWIPE_HAPTIC_NONE;
                else
                    return dsl_invalid_spec(error, TEXT("haptic must be outward, both, or none"));
            }
#endif
            else if (slice_is(key, "scroll")) {
                TRY(dsl_parse_scroll(value, &scroll, error));
            } else {
                return dsl_invalid_spec(error, TEXT("unknown swipe parameter"));
            }
        } else if (idx == 0) {
            if (slice_in(arg, "right", "positive"))
                dir = COMMIT_DIRECTION_POSITIVE;
            else if (slice_in(arg, "left", "negative"))
                dir = COMMIT_DIRECTION_NEGATIVE;
            else if (slice_in(arg, "both", "either"))
                dir = COMMIT_DIRECTION_EITHER;
            else
                return dsl_invalid_spec(error, TEXT("swipe direction must be right, left, or both"));
        } else {
            return dsl_invalid_spec(error, TEXT("unexpected positional argument in swipe()"));
        }
    }
    struct gesture_program program = gesture_program_swipe(0, dir, knee, resistance, committed_target);
    if (program.kind == GESTURE_PROGRAM_SINGLE) {
        program.single.knee_percent = percent;
        program.single.press_ends_at_knee = press_ends_at_knee;
        single_program_set_swipe_haptic(&program.single, haptic);
    }
    *out = dsl_with_scroll(program, scroll);
    return true;
}
