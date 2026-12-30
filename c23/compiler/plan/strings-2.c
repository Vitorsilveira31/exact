// plan/src/strings.rs
#include "plan.h"

static const struct slice DAYS_1[] = {TEXT("mon"), TEXT("tue"), TEXT("wed"), TEXT("thu"),
                                      TEXT("fri"), TEXT("sat"), TEXT("sun")};
static const struct slice_list DAYS = {(void *)DAYS_1, 7, 0};

// strings.rs:184-196
struct slice strings_with_first_day(struct slice tag, uint8_t day) {
    if (day < 1 || day > DAYS.count)
        return tag;
    struct slice name = DAYS.at[day - 1];
    if (strings_first_day_of_week(tag) == day)
        return tag;
    struct slice region, keys;
    if (!slice_split_once(tag, TEXT("-u-"), &region, &keys))
        return format("{}-u-fw-{}", tag, name);
    if (slice_starts(keys, TEXT("hc-")))
        return format("{}-u-fw-{}-{}", region, name, keys);
    return tag;
}

// Reads the code of one plan entry and records whether it has a `setLocale` command.
struct chooses_locale_scan {
    const struct plan *self;
    bool chooses;
};

static bool plan_has_set_locale_command(const struct plan *self, struct u8_list bytes) {
    struct bytecode_instruction_bytecode_decode_error_result_list steps = bytecode_instructions(bytes);
    for (uint32_t i = 0; i < steps.count; i++) {
        if (!steps.at[i].ok)
            continue;
        const struct bytecode_instruction *step = &steps.at[i].value;
        if (step->op == OPCODE_COMMAND
            && slice_is(plan_str(self, (struct str_id){.value = (uint32_t)step->args.at[0]}), "setLocale"))
            return true;
    }
    return false;
}

static void plan_chooses_locale_code(void *context, struct plan_code code) {
    struct chooses_locale_scan *scan = context;
    struct u8_list bytes = plan_read_code(scan->self, plan_code(scan->self, code)).first;
    scan->chooses = scan->chooses || plan_has_set_locale_command(scan->self, bytes);
}

// strings.rs:245-260
bool plan_chooses_locale(const struct plan *self) {
    // A host asks at launch. Without the name there is no code to read.
    struct chooses_locale_scan scan = {self, false};
    if (self->locale.some && slice_list_has(self->strings, TEXT("setLocale")))
        plan_each_code(self, plan_chooses_locale_code, &scan);
    return scan.chooses;
}
