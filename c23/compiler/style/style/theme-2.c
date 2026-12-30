// kernel/style/src/style/theme.rs
#include "../../core-plan/core-plan.h"

// theme.rs:77-86
thread_local struct style_style_theme_entry_list_option ENTRIES;

// theme.rs:77-86
// Inside an entry's own parse: what it stands for names no entry.
thread_local bool INSIDE;

// theme.rs:77-86
// Inside `recorded`: the entries parses read, by name.
thread_local struct slice_list_option RECORD;

// theme.rs:77-86
// The entries parses read since `take_named` last asked, by `name_bit`.
thread_local uint64_t THEME_NAMED;

// theme.rs:99-106
struct computed_declaration_option_slice_list_pair theme_recorded_computed_declaration_option(
    struct computed_declaration_option (*f)(void *context), void *context) {
    uint64_t named = THEME_NAMED;
    struct slice_list_option previous = RECORD;
    if (!RECORD.some)
        clear_at_end(&RECORD, sizeof RECORD);
    RECORD = (struct slice_list_option){true, {}};
    struct computed_declaration_option out = f(context);
    struct slice_list names = RECORD.some ? RECORD.value : (struct slice_list){};
    RECORD = previous;
    THEME_NAMED = named;
    return (struct computed_declaration_option_slice_list_pair){out, names};
}
