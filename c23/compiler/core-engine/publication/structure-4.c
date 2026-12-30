// engine/core-engine/src/publication/structure.rs
#include "../core-engine.h"

#if EXACT_TIER2_TEXT
MAP(slot_id_text_node_map, struct slot_id, struct text_node, slot_id_order);

static int text_node_by_id(const void *a, const void *b) {
    return slot_id_order(&((const struct text_node *)a)->id, &((const struct text_node *)b)->id);
}

static bool publication_sites_text_site(struct publication_sites *self,
                                        const struct core_plan_paint_reader *core, struct slot_id id) {
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(self, core_plan_paint_reader_deref(core), id);
    return site.some && site.value.first == SCENE_KIND_TEXT;
}

// structure.rs:572-591
// Structural edits can append parents after the delta's sorted rows.
void publication_sites_add_text_ancestors(struct publication_sites *self,
                                          const struct core_plan_paint_reader *core,
                                          struct text_node_list *updates) {
    SORT(updates, text_node_by_id);
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    struct slot_id_text_node_map extras = {};
    EACH (row, *updates) {
        struct slot_id_option cur = row->layout.some ? row->layout.value.parent : (struct slot_id_option){};
        while (cur.some && publication_sites_text_site(self, core, cur.value)) {
            struct text_node_option found = reader_projection_get(&reader, cur.value);
            if (!found.some)
                break;
            struct text_node prow = found.value;
            cur = prow.layout.some ? prow.layout.value.parent : (struct slot_id_option){};
            if (!helpers_is_updated(core_plan_paint_reader_deref(core), *updates, prow.id))
                slot_id_text_node_map_put(&extras, prow.id, prow);
        }
    }
    EACH (e, extras)
        PUSH(updates, e->value);
}
#endif
