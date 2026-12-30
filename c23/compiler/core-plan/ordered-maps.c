// The functions of ordered maps (engine/core/src/ordered.rs) that name types of this crate.
#include "core-plan.h"
#include "../core/ordered.h"

ORDERED_CLONED(slot_id_live_node, struct slot_id, slot_id, struct live_node, live_node_clone(from))
ORDERED_CLONE(slot_id_live_node)
ORDERED_DEFAULT(slot_id_live_node)
ORDERED_PTR_EQ(slot_id_live_node)
ORDERED_CONTAINS_KEY(slot_id_live_node, struct slot_id, slot_id)
ORDERED_ENTRY(ordered_ordered_slot_id_live_node_get_key_value_slot_id, slot_id_live_node, struct slot_id, struct live_node, struct slot_id_live_node_ref_pair_option, value)
ORDERED_GET_PLACE(ordered_ordered_slot_id_live_node_get_slot_id, slot_id_live_node, struct slot_id, struct live_node)
ORDERED_INSERT(slot_id_live_node, struct slot_id, struct live_node)
ORDERED_REMOVE(slot_id_live_node, struct slot_id, slot_id)
ORDERED_FOR_EACH(slot_id_live_node, struct slot_id, struct live_node, const struct live_node *, value)

ORDERED_SMALL_MAP(slice_forest_pending)
ORDERED_SMALL_MAP(slice_tabs_facts_ref_list)
