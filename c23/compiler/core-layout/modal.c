// engine/core-layout/src/modal.rs
#include "core-layout.h"

static struct layout_interior_option modal_box_interior(const struct receipt_geometry *geometry,
                                                        enum layout_kind kind);
static struct scroll_bounds_option modal_scroll_bounds(struct scroll_geometry_option scroll,
                                                       struct i32_x4 padding);

// The node of a slot, or null when the slot is unknown.
static struct node_meta *modal_meta(const struct core_layout_driver *self, struct slot_id id) {
    return layout_pages_pages_node_meta_box_find((struct layout_pages_pages_node_meta_box *)&self->nodes,
                                                 node_key_slot(core_layout_slot_key(id)));
}

// The node of an optional slot, or null when the slot is absent or unknown.
static struct node_meta *modal_node(const struct core_layout_driver *self, struct slot_id_option id) {
    return id.some ? modal_meta(self, id.value) : nullptr;
}

static struct layout_job *modal_job(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

static struct simple_tree *modal_tree(struct core_layout_driver *self) {
    return layout_job_tree(modal_job(self));
}

// The owner of a slot's box, when the observations hold one.
static const struct owner_block *modal_owner(const struct core_layout_driver *self, struct slot_id slot) {
    return self->observations ? slot_id_owner_block_map_get(self->observations->owners, slot) : nullptr;
}

static struct length_value modal_px(float units) {
    return (struct length_value){.kind = LENGTH_VALUE_PX, .px = units};
}

static int32_t modal_saturating_add(int32_t a, int32_t b) {
    int64_t sum = (int64_t)a + b;
    if (sum > INT32_MAX)
        return INT32_MAX;
    if (sum < INT32_MIN)
        return INT32_MIN;
    return (int32_t)sum;
}

// The index of a slot among a list's slots, or the list's count when it is absent.
static uint32_t modal_slot_index(const struct slot_id_list *list, struct slot_id id) {
    for (uint32_t i = 0; i < list->count; i++) {
        if (slot_id_equal(list->at[i], id))
            return i;
    }
    return list->count;
}

// modal.rs:6-14
struct style_box_style modal_viewport_style(struct constraints space) {
    struct style_box_style style = style_box_style_default();
    style.display = STYLE_DISPLAY_BLOCK;
    style.position = STYLE_POSITION_RELATIVE;
    style.size =
        (struct length_value_x2){{modal_px((float)space.width / 64.f), modal_px((float)space.height / 64.f)}};
    return style;
}

// modal.rs:17-25
struct slot_id_constraints_pair_option core_layout_driver_document(struct core_layout_driver *self,
                                                                   struct slot_id id) {
    for (;;) {
        struct node_meta *meta = modal_meta(self, id);
        if (!meta)
            return (struct slot_id_constraints_pair_option){};
        if (!meta->parent.some) {
            struct constraints_option space = node_meta_root_space(meta);
            return (struct slot_id_constraints_pair_option){
                true, {id, space.some ? space.value : (struct constraints){}}};
        }
        id = meta->parent.value;
    }
}

// modal.rs:28-102
bool core_layout_driver_fit_top_layer(struct core_layout_driver *self, struct style_box_style *out,
                                      enum layout_kind kind, struct constraints space,
                                      struct core_fault *error) {
    bool positioned = out->position == STYLE_POSITION_ABSOLUTE;
    bool dialog = kind == LAYOUT_KIND_DIALOG;
    if (!dialog) {
        out->position = STYLE_POSITION_ABSOLUTE;
    } else if (out->position == STYLE_POSITION_STATIC) {
        out->position = STYLE_POSITION_RELATIVE;
    }
    // Pin both edges so an absolute Android sheet fills its viewport before
    // measuring its children. The solver still applies margins and max-width.
#if EXACT_DIALOGS
    if (dialog && out->position == STYLE_POSITION_ABSOLUTE && out->size.at[0].kind == LENGTH_VALUE_AUTO
        && out->inset.at[1].kind == LENGTH_VALUE_AUTO && out->inset.at[3].kind == LENGTH_VALUE_AUTO) {
        out->inset.at[1] = modal_px(0.f);
        out->inset.at[3] = modal_px(0.f);
    }
#endif
    const struct calc_table *calc = simple_tree_calc_table(modal_tree(self));
    struct layout_unit width = layout_unit_from_raw(space.width);
    struct layout_unit height = layout_unit_from_raw(space.height);
    struct layout_unit bases[2] = {width, height};
    for (size_t axis = 0; axis < 2; axis++) {
        struct layout_unit basis = bases[axis];
        if (axis == 0 && dialog)
            continue;
        // Axis 0 uses the left and right sides, axis 1 the top and bottom.
        size_t sides[2] = {1 - axis, 3 - axis};
        // Explicit insets and auto margins place the box in its document viewport.
        if (positioned
            && (out->inset.at[sides[0]].kind != LENGTH_VALUE_AUTO
                || out->inset.at[sides[1]].kind != LENGTH_VALUE_AUTO))
            continue;
        for (int s = 0; s < 2; s++) {
            size_t side = sides[s];
            out->inset.at[side] = (struct length_value){.kind = LENGTH_VALUE_AUTO};
            if (out->margin.at[side].kind == LENGTH_VALUE_AUTO)
                out->margin.at[side] = modal_px(0.f);
        }
        if (out->size.at[axis].kind == LENGTH_VALUE_AUTO) {
            struct layout_unit edges = LAYOUT_UNIT_ZERO;
            if (out->box_sizing == STYLE_BOX_SIZING_CONTENT_BOX) {
                struct layout_unit_x4_layout_unit_x2_pair pad_edges;
                enum unit_diagnostic diagnostic;
                if (!resolve_pad_and_edges(&out->padding, out->border,
                                           (struct layout_unit_option){true, width}, calc, &pad_edges,
                                           &diagnostic)) {
                    *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
                    return false;
                }
                edges = pad_edges.second.at[axis];
            }
            struct layout_unit limit =
                MAX_OF(layout_unit_compare, layout_unit_sub_sub(basis, edges), LAYOUT_UNIT_ZERO);
            struct layout_unit own;
            if (length_value_is_intrinsic_keyword(out->max_size.at[axis])) {
                // An automatic width is already at most its max-content width, and an
                // automatic height is its content's. Only min-content is a smaller limit.
                if (axis == 0 && out->max_size.at[0].kind == LENGTH_VALUE_KEYWORD
                    && out->max_size.at[0].keyword == SIZE_KEYWORD_MIN_CONTENT)
                    out->size.at[0] = out->max_size.at[0];
                own = limit;
            } else {
                struct layout_unit_option resolved;
                enum unit_diagnostic diagnostic;
                if (!resolve_length(out->max_size.at[axis], (struct layout_unit_option){true, basis}, calc,
                                    &resolved, &diagnostic)) {
                    *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
                    return false;
                }
                own = resolved.some ? resolved.value : limit;
            }
            struct layout_unit clamped = CLAMP_OF(layout_unit_compare, own, LAYOUT_UNIT_ZERO, limit);
            out->max_size.at[axis] = modal_px((float)layout_unit_to_f64(clamped));
        }
    }
    return true;
}

// modal.rs:104-116
bool core_layout_driver_styled_for(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind,
                                   const struct computed_style *style,
                                   struct computed_style_shared_style_box_style_shared_pair *out,
                                   struct core_fault *error) {
    struct constraints space = {};
    if (layout_kind_is_top_layer(kind)) {
        struct node_meta *meta = modal_meta(self, id);
        if (meta) {
            struct constraints_option root_space = node_meta_root_space(meta);
            if (root_space.some)
                space = root_space.value;
        }
    }
    return core_layout_driver_styled(self, id, kind, style, space, out, error);
}

// modal.rs:118-128
bool core_layout_driver_apply_covered(struct core_layout_driver *self, struct slot_id id, bool covered,
                                      struct core_fault *error) {
    if (!core_layout_set_member(&self->covered, id, covered))
        return true;
    if (self->txn_active)
        undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_COVERED, .covered = {id, !covered}});
    bool changed;
    if (!core_layout_driver_restyle_slot(self, id, &changed, error))
        return false;
#if EXACT_APPLE
    core_layout_driver_mark_spacing(self, id);
#endif
    return true;
}

// modal.rs:130-146
void core_layout_driver_set_viewport_space(struct core_layout_driver *self, struct constraints space) {
    if (self->viewport_space.width != space.width || self->viewport_space.height != space.height) {
        if (self->txn_active && !self->viewport_space_before.some)
            self->viewport_space_before = (struct constraints_option){true, self->viewport_space};
        self->viewport_space = space;
    }
    if (self->env) {
        struct env_layout_env *held = self->env;
        struct f32_x2 vp = {{(float)space.width / 64.f, (float)space.height / 64.f}};
        if (held->viewport.at[0] != vp.at[0] || held->viewport.at[1] != vp.at[1]) {
            if (self->txn_active && !self->env_before.some)
                self->env_before = (struct env_layout_env_box_option){true, BOX(*held)};
            held->viewport = vp;
        }
    }
}

// modal.rs:149-159
// The document size stays available for a fit-content height and for withdrawal.
struct style_box_style *core_layout_driver_dialog_viewport(struct core_layout_driver *self, struct slot_id id,
                                                           struct constraints space) {
    const struct i32_i32_option_pair *inner =
        self->observations ? slot_id_i32_i32_option_pair_map_get(self->observations->containers, id)
                           : nullptr;
    struct constraints size = space;
    if (inner)
        size = (struct constraints){inner->first, inner->second.some ? inner->second.value : space.height};
    return core_layout_driver_viewport_box_style(self, size);
}

// modal.rs:162-182
bool core_layout_driver_resize_root(struct core_layout_driver *self, struct slot_id id,
                                    struct constraints space, struct core_fault *error) {
    core_layout_driver_save_meta(self, id);
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!meta) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return false;
    }
    node_meta_root_mut(meta)->space = (struct constraints_option){true, space};
    bool is_top = layout_kind_is_top_layer(meta->kind);
    struct node_key_option viewport = node_meta_viewport(meta);
    if (viewport.some) {
        struct style_box_style *vp = is_top ? core_layout_driver_dialog_viewport(self, id, space)
                                            : core_layout_driver_viewport_box_style(self, space);
        layout_job_txn_set_shared_style(modal_job(self), viewport.value, vp);
    }
    if (is_top) {
        bool changed;
        if (!core_layout_driver_restyle_slot(self, id, &changed, error))
            return false;
    }
    return true;
}

// modal.rs:185-231
// Reparent a mounted non-root box when its kind enters or leaves a top-layer kind.
bool core_layout_driver_reparent_modal(struct core_layout_driver *self, struct slot_id id,
                                       struct node_key key, enum layout_kind old_kind,
                                       enum layout_kind new_kind, struct core_fault *error) {
    struct node_meta *meta = modal_meta(self, id);
    if (!meta)
        return true;
    if (!meta->parent.some)
        return true;
    struct slot_id parent = meta->parent.value;
    if (!layout_kind_is_top_layer(old_kind) && layout_kind_is_top_layer(new_kind)) {
        struct slot_id_constraints_pair_option document = core_layout_driver_document(self, parent);
        if (!document.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
            return false;
        }
        struct constraints space = document.value.second;
        struct style_box_style *vp = core_layout_driver_viewport_box_style(self, space);
        struct node_key viewport =
            layout_job_txn_insert_shared(modal_job(self), (struct node_key_option){}, vp);
        layout_job_txn_reparent(modal_job(self), key, viewport, 0);
        meta =
            layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(id)));
        meta->root = node_meta_root((struct constraints_option){true, space},
                                    (struct node_key_option){true, viewport});
        if (modal_slot_index(&self->roots, id) == self->roots.count) {
            PUSH(&self->top_layer, id);
            PUSH(&self->roots, id);
            if (self->txn_active)
                undo_log_push(&self->undo, (struct driver_undo){DRIVER_UNDO_ROOT_ADDED, .root_added = id});
        }
    } else if (layout_kind_is_top_layer(old_kind) && !layout_kind_is_top_layer(new_kind)) {
        struct node_key_option old_vp = node_meta_viewport(meta);
        struct node_key_option parent_key = core_layout_driver_key_of(self, parent);
        if (!parent_key.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
            return false;
        }
        size_t at = simple_tree_children(modal_tree(self), parent_key.value).count;
        layout_job_txn_reparent(modal_job(self), key, parent_key.value, at);
        if (old_vp.some) {
            layout_job_txn_remove_begin(modal_job(self), old_vp.value);
            layout_job_txn_remove_step(modal_job(self));
        }
        layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(id)))
            ->root = nullptr;
        uint32_t index = modal_slot_index(&self->roots, id);
        if (index != self->roots.count) {
            REMOVE(&self->roots, index, 1);
            if (self->txn_active)
                undo_log_push(&self->undo,
                              (struct driver_undo){DRIVER_UNDO_ROOT_REMOVED, .root_removed = {id, index}});
        }
    }
    return true;
}

// modal.rs:233-283
struct layout_point core_layout_driver_dom_offset(struct core_layout_driver *self, struct slot_id slot,
                                                  const struct node_meta *meta) {
    if (!meta->parent.some)
        return meta->placed_offset;
    struct slot_id parent = meta->parent.value;
    if (node_meta_viewport(meta).some) {
        struct layout_point at = meta->placed_offset;
        const struct owner_block *owner = modal_owner(self, slot);
        if (owner) {
            struct i32_x4 clearance = owner_block_clearance(owner);
            at.x = layout_unit_add_add(at.x, layout_unit_from_raw(clearance.at[3]));
            at.y = layout_unit_add_add(at.y, layout_unit_from_raw(clearance.at[0]));
            return at;
        }
        struct slot_id_option cur = {true, parent};
        for (;;) {
            struct node_meta *pm = modal_node(self, cur);
            if (!pm)
                break;
            struct slot_id p = cur.value;
            // A hidden box has no place to subtract. Nested top-layer boxes
            // share the document viewport, even when a sheet reports its own insets.
            if (!pm->participates || layout_kind_is_top_layer(pm->kind))
                return meta->placed_offset;
            struct layout_point step = core_layout_driver_dom_offset(self, p, pm);
            at.x = layout_unit_sub_sub(at.x, step.x);
            at.y = layout_unit_sub_sub(at.y, step.y);
            cur = node_meta_viewport(pm).some ? (struct slot_id_option){} : pm->parent;
        }
        return at;
    }
    struct node_key_option_layout_point_pair past = core_layout_driver_placement_past_tables(self, meta);
    struct node_key_option placed_parent = past.first;
    struct layout_point at = past.second;
    // A mounted controller already places the pane. Subtracting intervening
    // static boxes again moves its content outside the controller.
    struct node_key_option parent_key = core_layout_driver_key_of(self, parent);
    if (node_key_option_equal(placed_parent, parent_key) || modal_owner(self, slot))
        return at;
    struct slot_id_option cur = {true, parent};
    for (;;) {
        struct node_meta *pm = modal_node(self, cur);
        if (!pm || node_key_option_equal(pm->key, placed_parent))
            break;
        struct slot_id p = cur.value;
        struct node_key_option_layout_point_pair next = core_layout_driver_placement_past_tables(self, pm);
        struct node_key_option next_parent = next.first;
        struct layout_point step = next.second;
        struct slot_id_option above = {};
        if (next_parent.some)
            above = layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(next_parent.value));
        if (!pm->parent.some || node_meta_viewport(pm).some) {
            step = core_layout_driver_dom_offset(self, p, pm);
            above = (struct slot_id_option){};
        }
        at.x = layout_unit_sub_sub(at.x, step.x);
        at.y = layout_unit_sub_sub(at.y, step.y);
        if (node_key_option_equal(next_parent, placed_parent))
            break;
        cur = above.some ? above : pm->parent;
    }
    return at;
}

// modal.rs:285-288
struct slot_id_option core_layout_driver_scene_slot(struct core_layout_driver *self,
                                                    struct node_key_u32_pair key) {
    bool named = key.second == 0 && !node_key_is_anonymous_text(key.first);
    if (!named)
        return (struct slot_id_option){};
    return layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(key.first));
}

// modal.rs:290-346
struct slot_id_option_bool_pair core_layout_driver_apply_geometry_op(struct core_layout_driver *self,
                                                                     const struct receipt_op *op,
                                                                     struct node_key root, bool layout_root) {
    // A boundary receipt changes its contents. Its placement belongs to the parent.
    struct node_key_u32_pair key;
    const struct receipt_geometry *geometry = nullptr;
    bool has_placement = false;
    struct node_key_u32_pair_option placed_parent = {};
    struct layout_point placed_offset = {};
    bool places;
    switch (op->kind) {
    case RECEIPT_OP_INSERT:
        key = op->insert.key;
        geometry = &op->insert.record.geometry;
        places = layout_root || !node_key_equal(key.first, root);
        if (places) {
            has_placement = true;
            placed_parent = op->insert.record.placement.parent;
            placed_offset = op->insert.record.placement.offset;
        }
        break;
    case RECEIPT_OP_UPDATE:
        key = op->update.key;
        geometry = &op->update.geometry;
        break;
    case RECEIPT_OP_REPLACE:
        places = layout_root || !node_key_equal(op->replace.key.first, root);
        if (!places)
            return (struct slot_id_option_bool_pair){};
        key = op->replace.key;
        has_placement = true;
        placed_parent = op->replace.parent;
        placed_offset = op->replace.offset;
        break;
    default:
        return (struct slot_id_option_bool_pair){};
    }
    struct layout_point_option offset =
        has_placement ? (struct layout_point_option){true, placed_offset} : (struct layout_point_option){};
    struct slot_id_option slot_option = core_layout_driver_scene_slot(self, key);
    if (!slot_option.some) {
        bool moved = core_layout_driver_table_record_anon_placement(self, key.first, offset);
        return (struct slot_id_option_bool_pair){{}, moved && has_placement};
    }
    struct slot_id slot = slot_option.value;
    core_layout_driver_save_meta(self, slot);
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find_mut(&self->nodes, node_key_slot(core_layout_slot_key(slot)));
    if (meta) {
        if (geometry) {
            meta->participates = true;
            meta->size = geometry->size;
            meta->baseline =
                geometry->baselines.first.some ? geometry->baselines.first.value : geometry->size.height;
            struct layout_interior_option next_interior = modal_box_interior(geometry, meta->kind);
            struct layout_interior_option current =
                meta->interior ? (struct layout_interior_option){true, *meta->interior}
                               : (struct layout_interior_option){};
            if (!layout_interior_option_equal(current, next_interior))
                meta->interior = next_interior.some ? BOX(next_interior.value) : nullptr;
            meta->first_baseline = 0;
            if (core_layout_driver_is_measured_leaf(meta->kind) && meta->key.some) {
                struct measure_leaf *leaf = simple_tree_measured_leaf(modal_tree(self), meta->key.value);
                if (leaf)
                    meta->first_baseline = leaf->first_line(leaf->self);
            }
        }
        if (has_placement) {
            struct node_key_option placed = placed_parent.some
                                                ? (struct node_key_option){true, placed_parent.value.first}
                                                : (struct node_key_option){};
            meta->placed_parent = placed;
            meta->placed_offset = placed_offset;
            bool differs =
                meta->parent.some
                && !node_key_option_equal(core_layout_driver_key_of(self, meta->parent.value), placed);
            core_layout_driver_set_abs(self, slot, differs);
        }
    }
    if (geometry)
        core_layout_driver_record_inline_lines(self, slot, geometry->lines);
    return (struct slot_id_option_bool_pair){{true, slot}, has_placement};
}

// modal.rs:349-368
static struct layout_interior_option modal_box_interior(const struct receipt_geometry *geometry,
                                                        enum layout_kind kind) {
    struct layout_sides p = geometry->padding;
    // Text and absent text; fields and text areas in native builds or with field insets; selects in native
    // builds with the select control.
    if (kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT
        || ((EXACT_NATIVE || CORE_LAYOUT_FIELD_INSETS)
            && (kind == LAYOUT_KIND_FIELD || kind == LAYOUT_KIND_TEXT_AREA))
        || (EXACT_NATIVE && EXACT_SELECT_CONTROL && kind == LAYOUT_KIND_SELECT)) {
        struct layout_sides b = geometry->border;
        struct i32_x4 edges = {{
            layout_unit_raw(layout_unit_add_add(p.top, b.top)),
            layout_unit_raw(layout_unit_add_add(p.right, b.right)),
            layout_unit_raw(layout_unit_add_add(p.bottom, b.bottom)),
            layout_unit_raw(layout_unit_add_add(p.left, b.left)),
        }};
        // The OR of the edges is zero only when every edge is zero.
        if ((edges.at[0] | edges.at[1] | edges.at[2] | edges.at[3]) == 0)
            return (struct layout_interior_option){};
        return (struct layout_interior_option){true,
                                               {.kind = LAYOUT_INTERIOR_FIELD_INSETS, .field_insets = edges}};
    }
    struct i32_x4 padding = {{layout_unit_raw(p.top), layout_unit_raw(p.right), layout_unit_raw(p.bottom),
                              layout_unit_raw(p.left)}};
    struct scroll_geometry_option scroll = geometry->scroll
                                               ? (struct scroll_geometry_option){true, *geometry->scroll}
                                               : (struct scroll_geometry_option){};
    struct scroll_bounds_option bounds = modal_scroll_bounds(scroll, padding);
    if (!bounds.some)
        return (struct layout_interior_option){};
    return (struct layout_interior_option){true, {.kind = LAYOUT_INTERIOR_SCROLL, .scroll = bounds.value}};
}

// modal.rs:370-381
static struct scroll_bounds_option modal_scroll_bounds(struct scroll_geometry_option scroll,
                                                       struct i32_x4 padding) {
    if (!scroll.some)
        return (struct scroll_bounds_option){};
    struct scroll_geometry s = scroll.value;
    return (struct scroll_bounds_option){
        true,
        {
            .left = layout_unit_raw(s.port.x),
            .top = layout_unit_raw(s.port.y),
            .width = layout_unit_raw(s.port.width),
            .height = layout_unit_raw(s.port.height),
            .overflow_width = layout_unit_raw(s.overflow.width),
            .overflow_height = layout_unit_raw(s.overflow.height),
            .overflow_bottom =
                modal_saturating_add(layout_unit_raw(s.overflow.y), layout_unit_raw(s.overflow.height)),
            .padding = padding,
        }};
}

// modal.rs:384-402
struct core_fault modal_refused(struct layout_refusal refusal) {
    enum layout_refusal_key key;
    switch (refusal.kind) {
    case LAYOUT_REFUSAL_GRID_TRACK_LIMIT:
        key = LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT;
        break;
    case LAYOUT_REFUSAL_UNSUPPORTED_WRITING_MODE:
        key = LAYOUT_REFUSAL_KEY_WRITING_MODE;
        break;
    case LAYOUT_REFUSAL_UNLINKED_SOLVER:
        if (slice_is(refusal.unlinked_solver, "flex"))
            key = LAYOUT_REFUSAL_KEY_UNLINKED_FLEX;
        else if (slice_is(refusal.unlinked_solver, "grid"))
            key = LAYOUT_REFUSAL_KEY_UNLINKED_GRID;
        else if (slice_in(refusal.unlinked_solver, "inline", "shaping"))
            key = LAYOUT_REFUSAL_KEY_UNLINKED_INLINE;
        else if (slice_is(refusal.unlinked_solver, "columns"))
            key = LAYOUT_REFUSAL_KEY_UNLINKED_COLUMNS;
        else
            key = LAYOUT_REFUSAL_KEY_UNLINKED_SOLVER;
        break;
    case LAYOUT_REFUSAL_UNSUPPORTED_SPACE:
    case LAYOUT_REFUSAL_BUSY:
        key = LAYOUT_REFUSAL_KEY_SPACE;
        break;
    case LAYOUT_REFUSAL_UNSUPPORTED_FRAGMENTATION:
        key = LAYOUT_REFUSAL_KEY_FRAGMENTATION;
        break;
    // A sizing keyword only a flex container reads, on a box none reads it for, is a
    // size the box cannot take. The core's styles carry no such keyword.
    case LAYOUT_REFUSAL_INVALID_LENGTH:
    case LAYOUT_REFUSAL_MISPLACED_FLEX_ITEM_KEYWORDS:
        key = LAYOUT_REFUSAL_KEY_LENGTH;
        break;
    case LAYOUT_REFUSAL_LEAF:
        key = LAYOUT_REFUSAL_KEY_LEAF;
        break;
    case LAYOUT_REFUSAL_UNKNOWN_NODE:
        key = LAYOUT_REFUSAL_KEY_NODE;
        break;
    }
    return (struct core_fault){.kind = CORE_FAULT_LAYOUT_REFUSED, .layout_refused = key};
}
