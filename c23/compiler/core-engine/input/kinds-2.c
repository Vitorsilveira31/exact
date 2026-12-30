// engine/core-engine/src/input/kinds.rs
#include "../core-engine.h"

#if EXACT_READER_LINKS
static struct plan_value kinds_number(double n) {
    return (struct plan_value){PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value kinds_bool(bool b) {
    return (struct plan_value){PLAN_VALUE_BOOL, .bool_ = b};
}

// kinds.rs:5-23
struct plan_value kinds_reader_link(uint64_t request, struct slice destination) {
    return plan_value_record(
        LIST_OF(struct plan_value_list, plan_value_str(TEXT("about:blank")), plan_value_str(destination),
                kinds_number((double)request), plan_value_str(TEXT("push")), plan_value_str(TEXT("")),
                plan_value_list((struct plan_value_list){}), kinds_bool(false), kinds_bool(false),
                kinds_bool(false), kinds_bool(false), plan_value_str(TEXT("")), plan_value_str(TEXT("")),
                plan_value_str(TEXT("")), kinds_bool(false)));
}
#endif
