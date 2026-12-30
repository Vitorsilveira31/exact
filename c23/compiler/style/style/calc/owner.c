// kernel/style/src/style/calc/owner.rs
#include "../../style.h"

// owner.rs:5-10
bool owner_substitutes(struct slice text, bool *out, struct parse_refused *error) {
    bool substitutes = false;
    TRY(parse_substitutes(text, &substitutes, error));
    *out = substitutes || owner_expression(text, true).some;
    return true;
}

// owner.rs:12-25
struct calc_node_option owner_expression(struct slice text, bool bind_keyboard) {
    if (!slice_contains(text, KEYBOARD_BOTTOM) && !env_reads_bar_inset(text) && !env_reads_local_region(text)
        && !env_reads_window_insets(text) && !slice_contains(text, LOCAL_PREFIX))
        return (struct calc_node_option){};
    if (!parse_names_math(text))
        return (struct calc_node_option){};
    return parse_owner_tree(text, bind_keyboard);
}
