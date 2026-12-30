// kernel/style/src/style/theme.rs
#include "../style.h"

// theme.rs:99-106
struct style_table_slice_result_slice_list_pair theme_recorded_style_table_slice_result(
    bool (*f)(void *context, struct style_table *out, struct slice *error), void *context) {
    uint64_t named = THEME_NAMED;
    struct slice_list_option previous = RECORD;
    if (!RECORD.some)
        clear_at_end(&RECORD, sizeof RECORD);
    RECORD = (struct slice_list_option){true, {}};
    struct style_table_slice_result out = {};
    out.ok = f(context, &out.value, &out.error);
    struct slice_list names = RECORD.some ? RECORD.value : (struct slice_list){};
    RECORD = previous;
    THEME_NAMED = named;
    return (struct style_table_slice_result_slice_list_pair){out, names};
}
