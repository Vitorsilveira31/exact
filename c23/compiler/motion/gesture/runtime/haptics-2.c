// motion/src/gesture/runtime/haptics.rs
#include "../../host-style.h"

static struct haptic_threshold_list_option haptics_swipe_cues(struct gesture_program program);
static struct gesture_dsl haptics_without_swipe_cues(struct gesture_dsl dsl);

// haptics.rs:112-143
// Give the swipes of `node`, registered from `from`, the cues of `to`. Returns `false` and
// changes nothing when the two declarations differ in more than the cues of a swipe.
//
// A held swipe goes on, and only what it crosses from here on plays a cue.
bool gesture_runtime_retune(struct gesture_runtime *self, uint64_t node, struct slice from, struct slice to) {
    struct gesture_dsl from_dsl, to_dsl;
    struct gesture_error from_error, to_error;
    bool from_ok = dsl_parse_clauses(from, &from_dsl, &from_error);
    bool to_ok = dsl_parse_clauses(to, &to_dsl, &to_error);
    if (!from_ok || !to_ok)
        return false;
    struct gesture_dsl from_plain = haptics_without_swipe_cues(from_dsl);
    struct gesture_dsl to_plain = haptics_without_swipe_cues(gesture_dsl_clone(&to_dsl));
    if (!gesture_dsl_equal(&from_plain, &to_plain))
        return false;

    // The cues of `to` come in the order of its clauses: each matching program takes the next
    // swipe clause, and the clauses that are not swipes are passed over.
    uint32_t next_clause = 0;
    // Programs stand in the order of their clauses.
    EACH (entry, self->programs) {
        struct registered_program *registered = &entry->value;
        if (registered->kind != REGISTERED_PROGRAM_SINGLE)
            continue;
        struct single_program *program = &registered->single.program;
        if (program->node != node || program->release.kind != RELEASE_RULE_COMMIT_THRESHOLD)
            continue;
        // The distance stays: a knee in percent has measured its element.
        struct haptic_threshold_list_option cues = {};
        while (!cues.some && next_clause < to_dsl.clauses.count) {
            struct gesture_clause *clause = &to_dsl.clauses.at[next_clause++];
            if (clause->kind == GESTURE_CLAUSE_PROGRAM)
                cues = haptics_swipe_cues(clause->program);
        }
        uint32_t n = program->haptics.count < cues.value.count ? program->haptics.count : cues.value.count;
        for (uint32_t i = 0; i < n; i++) {
            struct haptic_threshold *kept = &program->haptics.at[i];
            const struct haptic_threshold *fresh = &cues.value.at[i];
            kept->kind = fresh->kind;
            kept->direction = fresh->direction;
        }
    }
    return true;
}

// haptics.rs:146-153
static struct haptic_threshold_list_option haptics_swipe_cues(struct gesture_program program) {
    if (program.kind == GESTURE_PROGRAM_SINGLE
        && program.single.release.kind == RELEASE_RULE_COMMIT_THRESHOLD)
        return (struct haptic_threshold_list_option){true, program.single.haptics};
    return (struct haptic_threshold_list_option){};
}

// haptics.rs:155-164
static struct gesture_dsl haptics_without_swipe_cues(struct gesture_dsl dsl) {
    EACH (clause, dsl.clauses) {
        if (clause->kind != GESTURE_CLAUSE_PROGRAM || clause->program.kind != GESTURE_PROGRAM_SINGLE)
            continue;
        struct single_program *p = &clause->program.single;
        if (p->release.kind == RELEASE_RULE_COMMIT_THRESHOLD)
            p->haptics.count = 0;
    }
    return dsl;
}
