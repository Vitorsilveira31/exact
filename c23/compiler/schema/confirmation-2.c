// kernel/schema/src/confirmation.rs
#include "schema.h"

// confirmation.rs:15-25
struct slice_option_slice_option_pair confirmation_alert_text(struct slice_option label,
                                                              struct slice_list lines) {
    struct slice_list rest = lines;
    struct slice_option title = {};
    if (label.some && label.value.length > 0) {
        title = (struct slice_option){true, label.value};
    } else if (rest.count > 0) {
        title = (struct slice_option){true, rest.at[0]};
        rest = SUBLIST(rest, 1, rest.count);
    }
    struct slice_option message = {};
    if (rest.count > 0)
        message = (struct slice_option){true, slice_join(rest, TEXT("\n"))};
    return (struct slice_option_slice_option_pair){title, message};
}
