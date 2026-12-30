// The tables of pages (layout/api/src/pages.rs) whose values are types of the engine.
#include "core-layout.h"
#include "../layout/page-tables.h"

DEFAULT(node_meta_box)
GET_BOX(node_meta_box, find, struct node_meta)
GET_BOX(node_meta_box, find_mut, struct node_meta)
GET_BOX(node_meta_box, get, struct node_meta)
GET_BOX(node_meta_box, get_mut, struct node_meta)
INSERT_BOX(node_meta_box, insert, struct node_meta)
REMOVE_BOX(node_meta_box, remove, struct node_meta)
REMOVE_IF_BOX(node_meta_box, struct node_meta)
VACATE_BOX(node_meta_box, struct node_meta)
RETIRE(node_meta_box)

DEFAULT(slot_id)
GET(slot_id, find, struct slot_id_option)
GET(slot_id, get, struct slot_id_option)
GET_PLACE(slot_id, get_mut, struct slot_id, struct slot_id_option)
STORE(slot_id, insert, struct slot_id, struct slot_id_option)
REMOVE_KEY(slot_id, struct slot_id_option)
REMOVE_IF(slot_id, struct slot_id, struct slot_id_option, )
VACATE(slot_id, slot_id, struct slot_id_option, struct slot_id_option)
RETIRE(slot_id)

struct u128_node_meta_box_pair_list
layout_pages_pages_node_meta_box_iter(struct layout_pages_pages_node_meta_box *self) {
    ALL(BOXED, struct u128_node_meta_box_pair, key, *slot);
}
