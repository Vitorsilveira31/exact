// vector/src/lower/motion.rs
// vector/src/lower/motion.rs
#include "../vector.h"

static bool motion_moves_dashes_alone(struct slice list);

// motion.rs:11-19
// Whether an element of a drawing has a `transition`, so that an outline without area keeps its place.
bool motion_may_move(const struct plan *plan, uint32_t site) {
    struct plan_code_option code = motion_declared(plan, site);
    if (!code.some)
        return false;
    // The engine asks this while the app runs, without the parser. Both spell an empty list.
    struct lower_value value = lower_value(plan, code.value);
    if (value.kind != LOWER_VALUE_STR)
        return true;
    struct slice trimmed = slice_trim(value.str);
    return trimmed.length > 0 && !slice_equal_ignore_case(trimmed, TEXT("none"))
           && !motion_moves_dashes_alone(value.str);
}

// Whether an entry of a list names the offset of the dashes.
static bool motion_entry_moves_dashes(struct slice entry) {
    struct slice_list words = slice_split_whitespace(entry);
    EACH (word, words)
        if (slice_equal_ignore_case(*word, TEXT("stroke-dashoffset")))
            return true;
    return false;
}

// motion.rs:22-29
// Whether each entry of a list names the offset of the dashes.
static bool motion_moves_dashes_alone(struct slice list) {
    // A comma splits the list only outside parentheses.
    int32_t depth = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i < list.length; i++) {
        depth += (list.at[i] == '(') - (list.at[i] == ')');
        if (list.at[i] == ',' && depth == 0) {
            if (!motion_entry_moves_dashes(slice_range(list, start, i)))
                return false;
            start = i + 1;
        }
    }
    return motion_entry_moves_dashes(slice_from(list, start));
}

// motion.rs:31-34
struct plan_code_option motion_declared(const struct plan *plan, uint32_t site) {
    struct nodes_row node = plan_node(plan, site);
    struct plan_code_option out = {};
    // The last `transition` binding of the node wins.
    for (uint32_t id = node.bindings.start; id < node.bindings.start + node.bindings.len; id++) {
        struct bindings_row b = plan_binding(plan, id);
        if (b.kind == BINDING_KIND_STYLE && b.id == IDS_STYLE_ID_TRANSITION)
            out = (struct plan_code_option){true, b.expr};
    }
    return out;
}
