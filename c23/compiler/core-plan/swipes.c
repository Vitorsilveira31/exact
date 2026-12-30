// engine/core-plan/src/swipes.rs
#include "core-plan.h"

#define CARD_DELETE TEXT("delete")

// The policy word and the ids of a binding's direct text, split at its first space.
static bool swipes_split_policy(const struct plan *plan, struct bindings_row b, struct slice *policy,
                                struct slice *ids) {
    struct slice_option text = bindings_row_direct_text(b, plan);
    return text.some && slice_split_once(text.value, TEXT(" "), policy, ids);
}

// swipes.rs:12-15
bool swipes_authored_swipe_group(const struct plan *plan, struct bindings_row b) {
    if (!swipes_swipe_group(plan, b).some)
        return false;
    struct slice policy = {}, ids = {};
    bool has_policy = swipes_split_policy(plan, b, &policy, &ids);
    return !(has_policy && slice_equal(policy, CARD_DELETE));
}

// swipes.rs:17-31
struct u32_option swipes_swipe_group(const struct plan *plan, struct bindings_row b) {
    if (b.written
        || !(bindings_row_is_prop(b, GENERATED_PROP_ID_SWIPE_LEADING)
             || bindings_row_is_prop(b, GENERATED_PROP_ID_SWIPE_TRAILING)))
        return (struct u32_option){};
    // Lowering orders the buttons around the content. A list row's generated Delete
    // has a single id without a policy and keeps its own release rule.
    struct slice policy = {}, ids = {};
    if (!swipes_split_policy(plan, b, &policy, &ids))
        return (struct u32_option){};
    bool full = slice_is(policy, "full") || slice_equal(policy, CARD_DELETE);
    uint32_t edge;
    if (bindings_row_is_prop(b, GENERATED_PROP_ID_SWIPE_LEADING))
        edge = ((uint32_t)slice_split_whitespace(ids).count << 11) | ((uint32_t)full << 9);
    else
        edge = (uint32_t)full << 10;
    return (struct u32_option){true, 256 | edge};
}

// swipes.rs:34-36
bool swipes_has_swipe(const struct plan *plan, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(plan, node)) {
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_SWIPE_CONTENT))
            return true;
    }
    return false;
}

// swipes.rs:39-45
struct size_option swipes_swipe_content(const struct plan *plan, uint32_t id) {
    struct nodes_row node = plan_node(plan, id);
    if (!swipes_has_swipe(plan, &node))
        return (struct size_option){};
    size_t sum = 0;
    EACH (b, sites_node_bindings(plan, &node)) {
        struct u32_option group = swipes_swipe_group(plan, *b);
        if (group.some)
            sum += (size_t)group.value >> 11;
    }
    return (struct size_option){true, sum};
}
