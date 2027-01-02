// session/verify/src/properties.rs; provenance belongs to a walk and its session.
#ifndef EXACT_VERIFY_PROPERTIES_ARRIVAL_H
#define EXACT_VERIFY_PROPERTIES_ARRIVAL_H
#include "../cli-verify.h"
#include "../cli-verify-exact-state.h"
#include "../cli-verify-collection.h"
#include "../../syntax/syntax.h"

struct property_arrival_action { struct slice action_key, instance_id; };
LIST(property_arrival_action_list, struct property_arrival_action);
struct property_arrival_provenance {
    uint32_t parent_state, target_state;
    const struct verify_input *input;
    bool actions_complete;
    // Exact action keys committed by this input, produced by the walk's action dispatcher.
    struct property_arrival_action_list ran_actions;
};
LIST(property_arrival_provenance_list, struct property_arrival_provenance);
struct property_arrival_ref { const struct property_arrival_provenance *arrival; };
LIST(property_arrival_ref_list, struct property_arrival_ref);
struct property_arrival_selection {
    bool known;
    struct property_arrival_ref_list matches;
    struct slice obligation, detail;
};
struct property_arrival_selection properties_arrival_select_after(
    const struct property_arrival_provenance_list *, struct slice_list eligible_action_keys,
    struct slice component_name, struct slice instance_id, uint32_t matching_instances);
#endif
