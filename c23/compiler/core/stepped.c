// engine/core/src/stepped.rs
#include "core.h"

// The settled row that `prior_row` compares with the new one: where the layout did not change, the
// new row keeps the layout of the prior row before they are compared.
struct settle_same {
    struct text_node_option *node;
    bool changed;
};

// stepped.rs:275-282
static bool settle_same_prior(void *context, const struct text_node *prior) {
    struct settle_same *same = context;
    if (!same->node->some)
        return false;
    struct text_node *node = &same->node->value;
    if (!same->changed)
        node->layout = prior->layout;
    return text_node_equal(node, prior);
}

// stepped.rs:240-324
bool core_session_settle_prepared_node(struct core_session *self, struct slot_id id,
                                       struct reader_projection *reader, struct scene_delta_pending *pending,
                                       bool *out, struct core_fault *error) {
    struct text_node_option new = {};
    const struct scene_delta_text_properties_properties_pair *row =
        paged_column_scene_delta_text_properties_properties_pair_get(&self->nodes, id);
    if (row) {
        new.some = true;
        new.value.id = id;
        new.value.number = slot_allocator_number(&self->arena, id);
        new.value.mount_generation = slot_allocator_mount(&self->arena, id);
        new.value.text = scene_delta_text_clone(&row->first);
        new.value.properties = properties_properties_clone(&row->second);
    }
    // Only a full layout inverse can change the published box. A text
    // inverse alone leaves the last accepted layout and paint intact.
    bool changed = txn_journal_layout_rows_len(&self->scratch.journal) != 0;
    struct extended_option extended = {};
    if (new.some) {
        if (changed) {
            struct layout_output_extended_option_pair_option found =
                layout_seam_output_and_extended(&self->layout, id, self->layout_links.borders);
            if (found.some) {
                new.value.layout = (struct layout_output_option){true, found.value.first};
                extended = found.value.second;
            }
        } else {
            extended = reader_projection_extended(&self->scene.reader, id);
        }
    }
    struct settle_same same_context = {&new, changed};
    struct bool_option same =
        reader_projection_prior_row_bool(&self->scene.reader, id, settle_same_prior, &same_context);
    bool unchanged = same.some ? same.value : !new.some;
    if (unchanged && extended_option_equal(extended, reader_projection_extended(&self->scene.reader, id))) {
        *out = false;
        return true;
    }
    bool directed = new.some && new.value.layout.some && new.value.layout.value.parent.some;
    if (changed || !same.some || !new.some) {
        if (!reader_projection_set_directed(reader, id, directed, error))
            return false;
        reader_projection_set_extended(reader, id, extended);
    }
    struct text_node *stored = nullptr;
    if (!reader_projection_set(reader, id.slot, new, &stored, error))
        return false;
    if (!scene_delta_pending_compose(pending, &self->scene.reader, id, stored, extended, directed, error))
        return false;
    *out = true;
    return true;
}
