// engine/core-link/src/android_admission.rs
#include "core-link.h"

struct android_command_check {
    bool fields, reveals, failed;
    struct slice error;
};

// Records the first command that the Android presenters refuse; the walk stops there.
static bool android_check_command(void *context, struct slice name, uint64_t arity) {
    struct android_command_check *check = context;
    bool field = (slice_is(name, "focus") && arity == 1) || (slice_is(name, "blur") && arity <= 1);
    bool reveal = slice_is(name, "scrollIntoView") && (arity == 4 || arity == 7);
    check->failed = false;
    if ((field && check->fields) || (reveal && check->reveals))
        return false;
    if (slice_in(name, "focus", "blur")) {
        check->error = TEXT("Use focus(id), blur() or blur(id) with --cfg exact_field_commands");
        check->failed = true;
    } else if (slice_is(name, "scrollIntoView")) {
        check->error = TEXT("Use element or keyed scrollIntoView with --cfg exact_list_reveals");
        check->failed = true;
    }
    return check->failed;
}

// android_admission.rs:146-167
bool android_check_android_commands(const struct plan *plan, bool fields, bool reveals, struct slice *error) {
    struct android_command_check check = {fields, reveals, false, {}};
    queries_any_command(plan, android_check_command, &check);
    if (check.failed) {
        *error = check.error;
        return false;
    }
    return true;
}
