// engine/core-layout/src/observations.rs
#include "core-layout.h"

static void observations_read_guides(struct observations *self, struct slot_id_i32_x2_map lists);
static struct slot_id_option core_layout_driver_readable_list(struct core_layout_driver *self,
                                                              struct slot_id slot);
static bool core_layout_driver_first_content_child(struct core_layout_driver *self,
                                                   const struct node_meta *node);

// The layout job behind the driver's session.
static struct layout_job *driver_layout_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

static bool same_slot(struct slot_id a, struct slot_id b) {
    return a.slot == b.slot && a.generation == b.generation;
}

// `self.nodes.find(&slot_key(slot))`
static struct node_meta *driver_find_node(struct core_layout_driver *self, struct slot_id slot) {
    return layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
}

// An `Option<(SlotId, i32)>`.
struct slot_id_i32_pair {
    struct slot_id first;
    int32_t second;
};
struct slot_id_i32_pair_option {
    bool some;
    struct slot_id_i32_pair value;
};

// The `(query, port, local, first, opening)` cached for an ancestor of a slot.
struct ancestor_state {
    struct pane_query query;
    struct slot_id_option port;
    struct owner_block_option local;
    bool first;
    struct slot_id_i32_pair_option opening;
};
MAP(ancestor_cache, struct slot_id, struct ancestor_state, slot_id_order);

// The `(id, declared)` entries of the chain of containers above a slot.
struct container_entry {
    struct slot_id id;
    struct i32_i32_option_pair_option declared;
};
LIST(container_chain, struct container_entry);

// A `(slot, PaneQuery)` pair of the queries that changed.
struct slot_id_pane_query_pair {
    struct slot_id slot;
    struct pane_query query;
};
LIST(changed_queries, struct slot_id_pane_query_pair);

// observations.rs:45-50
bool observations_affects(const struct observations *self, struct slot_id id) {
    return slot_id_expansion_map_has(self->expansions, id) || slot_id_pane_query_map_has(self->queries, id)
           || slot_id_depths_map_has(self->readers, id) || slot_id_view_regions_map_has(self->views, id);
}

// observations.rs:53-63
static void observations_read_guides(struct observations *self, struct slot_id_i32_x2_map lists) {
    // `retain`: keep the views that read a guide or have edges, updating each one in place.
    struct slot_id_view_regions_map *views = &self->views;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < views->count; i++) {
        struct slot_id_view_regions_map_entry *e = &views->at[i];
        e->value.reads_guide = slot_id_i32_x2_map_has(lists, e->key);
        if (!e->value.reads_guide)
            e->value.guide = (struct i32_x4_option){};
        if (e->value.reads_guide || e->value.edges != 0)
            views->at[kept++] = *e;
    }
    views->count = kept;
    EACH (list, lists) {
        bool fresh;
        slot_id_view_regions_map_entry(views, list->key, &fresh)->reads_guide = true;
    }
    self->readable_lists = lists;
}

// observations.rs:69-82
// The list whose readable width `slot` keeps to. The scroll of a row's swipe moves sideways
// alone, so the row looks past it.
static struct slot_id_option core_layout_driver_readable_list(struct core_layout_driver *self,
                                                              struct slot_id slot) {
    struct node_meta *node = driver_find_node(self, slot);
    if (!node || !computed_style_reads_list_margins(node->style))
        return (struct slot_id_option){};
    for (;;) {
        if (!node->parent.some || layout_kind_is_top_layer(node->kind))
            return (struct slot_id_option){};
        struct slot_id id = node->parent.value;
        node = driver_find_node(self, id);
        if (!node)
            return (struct slot_id_option){};
        bool sideways = node->style->overflow.at[1] == 1;
        if (node->kind == LAYOUT_KIND_SCROLL && !sideways)
            return (struct slot_id_option){true, id};
    }
}

// observations.rs:84-99
void core_layout_driver_record_padding(struct core_layout_driver *self, struct slot_id slot,
                                       struct i32_option_x4 limits) {
    struct i32_option_x4 previous = {};
    if (self->observations) {
        struct i32_option_x4 *p = slot_id_i32_option_x4_map_get(self->observations->padding, slot);
        if (p)
            previous = *p;
    }
    if (i32_option_x4_equal(&previous, &limits))
        return;
    if (!self->observations)
        self->observations = BOX((struct observations){});
    OWN(&self->observations, observations_clone(self->observations));
    struct i32_option_x4 none = {};
    if (i32_option_x4_equal(&limits, &none))
        slot_id_i32_option_x4_map_remove(&self->observations->padding, slot, nullptr);
    else
        slot_id_i32_option_x4_map_put(&self->observations->padding, slot, limits);
}

// observations.rs:101-113
struct i32_x4_i32_option_x4_pair_option core_layout_driver_settled_padding(struct core_layout_driver *self,
                                                                           struct slot_id slot) {
    struct node_meta *meta = driver_find_node(self, slot);
    if (!meta || !meta->key.some)
        return (struct i32_x4_i32_option_x4_pair_option){};
    struct fragment_id_option fragment =
        layout_job_accepted_fragment(driver_layout_job(self), meta->key.value);
    if (!fragment.some)
        return (struct i32_x4_i32_option_x4_pair_option){};
    struct layout_sides p =
        fragment_arena_borrow(layout_job_arena(driver_layout_job(self)), fragment.value)->padding;
    struct i32_x4 used = {{
        layout_unit_raw(p.top) > 0 ? layout_unit_raw(p.top) : 0,
        layout_unit_raw(p.right) > 0 ? layout_unit_raw(p.right) : 0,
        layout_unit_raw(p.bottom) > 0 ? layout_unit_raw(p.bottom) : 0,
        layout_unit_raw(p.left) > 0 ? layout_unit_raw(p.left) : 0,
    }};
    struct i32_option_x4 limits = {};
    if (self->observations) {
        struct i32_option_x4 *stored = slot_id_i32_option_x4_map_get(self->observations->padding, slot);
        if (stored)
            limits = *stored;
    }
    return (struct i32_x4_i32_option_x4_pair_option){true, {used, limits}};
}

// observations.rs:115-122
void core_layout_driver_observe_query(struct core_layout_driver *self, struct slot_id slot) {
    if (self->observations && slot_id_pane_query_map_has(self->observations->queries, slot))
        return;
    if (!self->observations)
        self->observations = BOX((struct observations){});
    OWN(&self->observations, observations_clone(self->observations));
    slot_id_pane_query_map_put(&self->observations->queries, slot, (struct pane_query){});
}

// observations.rs:125-137
// A header projected into the native bar is absent from the content hierarchy.
static bool core_layout_driver_first_content_child(struct core_layout_driver *self,
                                                   const struct node_meta *node) {
    struct simple_tree *tree = layout_job_tree(driver_layout_job(self));
    struct size_option index =
        node->key.some ? simple_tree_child_index(tree, node->key.value) : (struct size_option){};
    if (index.some && index.value == 0)
        return true;
    if (index.some && index.value == 1 && self->covered.count) {
        if (!node->parent.some)
            return false;
        struct node_key_option parent = core_layout_driver_key_of(self, node->parent.value);
        if (!parent.some)
            return false;
        struct node_key_list children = simple_tree_children(tree, parent.value);
        if (!children.count)
            return false;
        struct slot_id_option first =
            layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(children.at[0]));
        return first.some && slot_id_set_has(self->covered, first.value);
    }
    return false;
}

// observations.rs:141-282
// Pane constraints are fixed before layout. A fitted axis reads the
// next fixed ancestor, even through an intervening scroll view.
bool core_layout_driver_refresh_queries(struct core_layout_driver *self, struct layout_checkpoints *slices,
                                        struct core_fault *error) {
    struct observations *state = self->observations;
    if (!state || (!state->queries.count && !state->card_ports.count && !state->readable_lists.count))
        return true;
    struct changed_queries changed = {};
    bool cache_ancestors = state->queries.count > 1;
    struct ancestor_cache cache = {};
    struct slot_id_i32_x2_map ports = {};
    struct slot_id_i32_x2_map lists = {};
    struct container_chain chain = {};
    for (uint32_t qi = 0; qi < state->queries.count; qi++) {
        struct slot_id slot = state->queries.at[qi].key;
        struct pane_query old = state->queries.at[qi].value;
        layout_checkpoints_charge(slices);
        struct pane_query query = {};
        struct slot_id_option port = {};
        struct owner_block_option local = {};
        bool first = false;
        struct slot_id_i32_pair_option opening = {};
        if (state->containers.count) {
            struct container_entry inline_[16];
            uint32_t len = 0;
            struct slot_id_option at = {true, slot};
            while (at.some) {
                struct slot_id id = at.value;
                layout_checkpoints_charge(slices);
                struct ancestor_state *known = ancestor_cache_get(cache, id);
                if (known) {
                    query = known->query;
                    port = known->port;
                    local = known->local;
                    first = known->first;
                    opening = known->opening;
                    break;
                }
                struct i32_i32_option_pair *found =
                    slot_id_i32_i32_option_pair_map_get(state->containers, id);
                struct i32_i32_option_pair_option declared =
                    found ? (struct i32_i32_option_pair_option){true, *found}
                          : (struct i32_i32_option_pair_option){};
                struct container_entry entry = {id, declared};
                if (!chain.count && len < 16) {
                    inline_[len++] = entry;
                } else {
                    PUSH(&chain, entry);
                }
                if (declared.some && declared.value.second.some)
                    break;
                struct node_meta *m = driver_find_node(self, id);
                at = m ? m->parent : (struct slot_id_option){};
            }
            // Cache only this pass. Reparenting and withdrawal need no invalidation.
            for (;;) {
                struct container_entry item;
                struct container_entry *top = POP(&chain);
                if (top) {
                    item = *top;
                } else {
                    if (!len)
                        break;
                    len--;
                    item = inline_[len];
                }
                layout_checkpoints_charge(slices);
                struct slot_id id = item.id;
                struct i32_i32_option_pair_option declared = item.declared;
                if (declared.some) {
                    query.size.at[0] = (struct i32_option){true, declared.value.first};
                    query.size.at[1] = declared.value.second.some ? declared.value.second : query.size.at[1];
                    // Only a fitted height can inherit through a nearer pane.
                    struct owner_block *owner = slot_id_owner_block_map_get(state->owners, id);
                    query.minimum_margins = (struct i32_x3_option){};
                    if (owner && owner->minimum_margins.some) {
                        query.minimum_margins.some = true;
                        query.minimum_margins.value =
                            (struct i32_x3){{owner->minimum_margins.value.at[0],
                                             owner->minimum_margins.value.at[1], OWNER_BLOCK_GROUPED_GAP}};
                    }
                    opening = (struct slot_id_i32_pair_option){};
                    local = (owner && owner->minimum_margins.some) ? (struct owner_block_option){true, *owner}
                                                                   : (struct owner_block_option){};
                    first =
                        local.some && local.value.first_section_top == 0 && !local.value.title_scroll.some;
                    port = (struct slot_id_option){};
                    query.bar = owner ? owner->bar : (struct i32_x2){};
                }
                if (local.some) {
                    struct node_meta *node = driver_find_node(self, id);
                    if (!node) {
                        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
                        return false;
                    }
                    if (first && !declared.some)
                        first = core_layout_driver_first_content_child(self, node);
                    if (node->kind == LAYOUT_KIND_SCROLL) {
                        // Repeated sections share a style. Only the first one in layout
                        // can take the opening gap, even after a keyed insertion.
                        opening = (struct slot_id_i32_pair_option){};
                        int32_t top_gap = owner_block_section_top(&local.value, id, first);
                        if (top_gap != OWNER_BLOCK_GROUPED_GAP) {
                            struct simple_tree *tree = layout_job_tree(driver_layout_job(self));
                            if (!node->key.some) {
                                *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
                                return false;
                            }
                            struct node_key_list kids = simple_tree_children(tree, node->key.value);
                            for (uint32_t ci = 0; ci < kids.count; ci++) {
                                const struct style_box_style *child_style =
                                    simple_tree_style(tree, kids.at[ci]);
                                if (child_style->display != STYLE_DISPLAY_NONE) {
                                    struct slot_id_option child_slot = layout_pages_pages_slot_id_find(
                                        &self->key_to_slot, node_key_slot(kids.at[ci]));
                                    if (child_slot.some)
                                        opening = (struct slot_id_i32_pair_option){
                                            true, {child_slot.value, top_gap}};
                                    break;
                                }
                                layout_checkpoints_charge(slices);
                            }
                        }
                        first = false;
                        port = local.value.grouped_card_floor.some ? (struct slot_id_option){true, id}
                                                                   : (struct slot_id_option){};
                    }
                }
                if (cache_ancestors) {
                    struct ancestor_state entry = {query, port, local, first, opening};
                    ancestor_cache_put(&cache, id, entry);
                }
            }
        }
        if (opening.some && query.minimum_margins.some) {
            // A window wraps each section in one row. A leading spacer
            // consumes the opening position when the first row is absent.
            struct slot_id section = opening.value.first;
            struct node_meta *node = driver_find_node(self, slot);
            if (same_slot(section, slot)
                || (node && node->parent.some && same_slot(node->parent.value, section)))
                query.minimum_margins.value.at[2] = opening.value.second;
        }
        if (port.some && query.minimum_margins.some) {
            struct node_meta *node = driver_find_node(self, slot);
            if (node && computed_style_reads_controller_margins(node->style)) {
                struct i32_x2 card = {};
                struct i32_x2 *stored = slot_id_i32_x2_map_get(state->card_ports, port.value);
                if (stored)
                    card = *stored;
                slot_id_i32_x2_map_put(&ports, port.value, card);
                int32_t left = query.minimum_margins.value.at[0] - card.at[0];
                int32_t right = query.minimum_margins.value.at[1] - card.at[1];
                query.minimum_margins.value.at[0] = left > 0 ? left : 0;
                query.minimum_margins.value.at[1] = right > 0 ? right : 0;
            }
        }
        struct slot_id_option readable = core_layout_driver_readable_list(self, slot);
        if (readable.some) {
            struct i32_x2 taken = {};
            struct i32_x2 *stored = slot_id_i32_x2_map_get(state->readable_lists, readable.value);
            if (stored)
                taken = *stored;
            slot_id_i32_x2_map_put(&lists, readable.value, taken);
            query.readable = taken;
        }
        if (!pane_query_equal(&query, &old))
            PUSH(&changed, ((struct slot_id_pane_query_pair){slot, query}));
    }
    if (!slot_id_i32_x2_map_equal(state->card_ports, ports)
        || !slot_id_i32_x2_map_equal(state->readable_lists, lists)) {
        OWN(&self->observations, observations_clone(self->observations));
        self->observations->card_ports = ports;
        observations_read_guides(self->observations, lists);
    }
    for (uint32_t i = 0; i < changed.count; i++) {
        layout_checkpoints_charge(slices);
        OWN(&self->observations, observations_clone(self->observations));
        slot_id_pane_query_map_put(&self->observations->queries, changed.at[i].slot, changed.at[i].query);
        bool ignored;
        if (!core_layout_driver_restyle_slot(self, changed.at[i].slot, &ignored, error))
            return false;
    }
    return true;
}

// observations.rs:284-322
void core_layout_driver_record_owner(struct core_layout_driver *self, struct slot_id id,
                                     struct owner_block_option owner,
                                     struct i32_i32_option_pair_option container) {
    if (!self->observations) {
        if (!owner.some && !container.some)
            return;
    } else {
        struct i32_i32_option_pair *c =
            slot_id_i32_i32_option_pair_map_get(self->observations->containers, id);
        struct i32_i32_option_pair_option stored_container =
            c ? (struct i32_i32_option_pair_option){true, *c} : (struct i32_i32_option_pair_option){};
        struct owner_block *o = slot_id_owner_block_map_get(self->observations->owners, id);
        struct owner_block_option stored_owner =
            o ? (struct owner_block_option){true, *o} : (struct owner_block_option){};
        if (i32_i32_option_pair_option_equal(stored_container, container)
            && owner_block_option_equal(stored_owner, owner))
            return;
    }
    if (!self->observations)
        self->observations = BOX((struct observations){});
    OWN(&self->observations, observations_clone(self->observations));
    struct observations *state = self->observations;
    if (container.some)
        slot_id_i32_i32_option_pair_map_put(&state->containers, id, container.value);
    else
        slot_id_i32_i32_option_pair_map_remove(&state->containers, id, nullptr);
    bool changed_space;
    if (owner.some) {
        changed_space = !slot_id_owner_block_map_has(state->owners, id);
        slot_id_owner_block_map_put(&state->owners, id, owner.value);
    } else {
        changed_space = slot_id_owner_block_map_remove(&state->owners, id, nullptr);
    }
    struct node_meta *meta = driver_find_node(self, id);
    if (meta && layout_kind_is_top_layer(meta->kind)) {
        struct node_key_option viewport = node_meta_viewport(meta);
        if (viewport.some) {
            struct constraints_option root = node_meta_root_space(meta);
            struct constraints space = root.some ? root.value : (struct constraints){};
            struct style_box_style *style = core_layout_driver_dialog_viewport(self, id, space);
            layout_job_txn_set_shared_style(driver_layout_job(self), viewport.value, style);
        }
        PUSH(&self->releafed, id);
    } else if (changed_space) {
        PUSH(&self->releafed, id);
    }
}
