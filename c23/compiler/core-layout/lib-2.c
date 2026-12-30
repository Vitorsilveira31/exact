// engine/core-layout/src/lib.rs
#include "core-layout.h"

enum : size_t { KEPT_STYLES = 8 };
enum : size_t { TURN_STYLES = 48 };

static bool core_layout_driver_solve_uncached(struct core_layout_driver *self, struct slot_id id,
                                              enum layout_kind kind, const struct computed_style *style,
                                              struct constraints space, struct style_box_style_option *out,
                                              struct core_fault *error);

static struct layout_job *job_of(struct core_layout_driver *self) {
    return live_job_simple_tree_layout_releases_deref(driver_job_deref(&self->job));
}

static bool stale_slot(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
    return false;
}

// Whether a styled entry was made for this kind and an equal style.
static bool styled_matches(
    const struct layout_kind_computed_style_shared_style_box_style_shared_triple *entry,
    enum layout_kind kind, const struct computed_style *style) {
    const struct computed_style *computed = entry->second;
    return entry->first == kind && core_layout_style_candidate(computed, style)
           && value_style_value_equal(computed->padding.at[0], style->padding.at[0])
           && computed->font_size == style->font_size && computed_style_equal(computed, style);
}

// lib.rs:607-620
void core_layout_driver_finish_turn(struct core_layout_driver *self) {
    self->txn_active = false;
    node_marks_reclaim(&self->meta_saved, layout_job_arena(job_of(self)));
    node_marks_reclaim(&self->text_saved, layout_job_arena(job_of(self)));
    undo_log_settle(&self->undo);
    core_layout_driver_poll_releases(self);
}

// lib.rs:622-630
struct style_box_style *core_layout_driver_viewport_box_style(struct core_layout_driver *self,
                                                              struct constraints space) {
    if (constraints_equal(space, (struct constraints){})) {
        if (!self->default_viewport)
            self->default_viewport = BOX(modal_viewport_style(space));
        return SHARE(self->default_viewport);
    }
    return BOX(modal_viewport_style(space));
}

// lib.rs:632-686
static bool core_layout_driver_solve_uncached(struct core_layout_driver *self, struct slot_id id,
                                              enum layout_kind kind, const struct computed_style *style,
                                              struct constraints space, struct style_box_style_option *out,
                                              struct core_fault *error) {
    self->math_slot = (struct slot_id_bool_pair_option){true, {id, style->direction == VALUE_DIRECTION_RTL}};
    bool is_math = core_layout_driver_track_math(self, id, style);
    if (self->covered.count && slot_id_set_has(self->covered, id)) {
        struct style_box_style hidden = style_box_style_default();
        hidden.display = STYLE_DISPLAY_NONE;
        *out = (struct style_box_style_option){true, hidden};
        return true;
    }
    struct u16_u16_x4_option_i16_x4_triple policy = computed_style_safe_area_policy(style);
    struct u16_x4_option padding = policy.second;
    struct expansion_option expansion = core_layout_driver_observe_expansion(self, id, policy.first);
    struct node_meta *node =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    bool symbol = kind == LAYOUT_KIND_IMAGE
                  && (ANDROID_IMAGE_SIZES || slot_id_f32_f32_pair_map_has(self->intrinsic, id)) && node
                  && slice_starts(driver_text_deref(&node->text), TEXT("symbol:"));
    bool asided = false;
    EACH (held, self->asides) {
        if (slot_id_equal(held->id, id))
            asided = true;
    }
    if (!(layout_kind_is_top_layer(kind) || symbol || expansion.some || padding.some
          || computed_style_reads_controller_margins(style) || computed_style_reads_list_margins(style)
          || is_math || asided)) {
        *out = (struct style_box_style_option){};
        return true;
    }
    struct style_box_style solved;
    TRY(core_layout_driver_box_style(self, kind, style, &solved, error));
    // A symbol's natural size is definite, as on a page, so nothing stretches it.
    symbol = symbol && solved.flex_grow == 0.0f;
    if (symbol) {
        for (size_t i = 0; i < 2; i++) {
            if (solved.size.at[i].kind == LENGTH_VALUE_AUTO)
                solved.size.at[i] =
                    (struct length_value){.kind = LENGTH_VALUE_KEYWORD, .keyword = SIZE_KEYWORD_MAX_CONTENT};
        }
    }
    if (padding.some) {
        for (size_t i = 0; i < 4; i++) {
            if (padding.value.at[i] != 0) {
                struct layout_unit edge = {padding.value.at[i]};
                solved.padding.at[i] =
                    layout_job_add_length(job_of(self), solved.padding.at[i], edge, (struct layout_unit){});
            }
        }
    }
    if (layout_kind_is_top_layer(kind)) {
        TRY(core_layout_driver_fit_top_layer(self, &solved, kind, space, error));
    } else if (expansion.some) {
        TRY(core_layout_driver_expand_box(self, &solved, style, expansion.value, error));
    }
    core_layout_driver_stand_aside(self, id, &solved);
    solved.overflow = overflow_computed_pair(solved.overflow);
    *out = (struct style_box_style_option){true, solved};
    return true;
}

// lib.rs:688-721
bool core_layout_driver_restyle_slot(struct core_layout_driver *self, struct slot_id id, bool *out,
                                     struct core_fault *error) {
    struct node_meta *meta =
        layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(id)));
    if (!meta || !meta->key.some) {
        *out = false;
        return true;
    }
    struct node_key key = meta->key.value;
    enum layout_kind kind = meta->kind;
    struct computed_style *style = SHARE(meta->style);
#if EXACT_APPLE
    style = core_layout_driver_spaced(self, id, style);
#endif
    struct constraints_option root_space = node_meta_root_space(meta);
    struct constraints space = root_space.some ? root_space.value : (struct constraints){};
    struct style_box_style_option solved = {};
    TRY(core_layout_driver_solve_uncached(self, id, kind, style, space, &solved, error));
    if (self->tables && layout_kind_is_table_part(kind)) {
        struct style_box_style out_box;
        if (solved.some) {
            out_box = solved.value;
        } else {
            TRY(core_layout_driver_box_style(self, kind, style, &out_box, error));
        }
        core_layout_driver_apply_table_style(self, id, kind, style, &out_box);
        out_box.overflow = overflow_computed_pair(out_box.overflow);
        solved = (struct style_box_style_option){true, out_box};
    }
    struct style_box_style *next;
    if (solved.some) {
        if (style_box_style_equal(simple_tree_style(layout_job_tree(job_of(self)), key), &solved.value)) {
            *out = false;
            return true;
        }
        next = BOX(solved.value);
    } else {
        struct computed_style_shared_style_box_style_shared_pair pair = {};
        TRY(core_layout_driver_styled_cached(self, kind, style, style, &pair, error));
        next = pair.second;
        if (style_box_style_equal(simple_tree_style(layout_job_tree(job_of(self)), key), next)) {
            *out = false;
            return true;
        }
    }
    core_layout_driver_update_button_registration(self, key, kind, next);
    core_layout_driver_set_solver_style(self, key, next);
    *out = true;
    return true;
}

// lib.rs:723-758
bool core_layout_driver_styled_cached(struct core_layout_driver *self, enum layout_kind kind,
                                      const struct computed_style *style, struct computed_style *existing,
                                      struct computed_style_shared_style_box_style_shared_pair *out,
                                      struct core_fault *error) {
    // Absolute rows often differ only in the top inset near the end of the style.
    bool hit = false;
    uint32_t at = 0;
    EACH_BACK (entry, self->styled) {
        if (styled_matches(entry, kind, style)) {
            at = (uint32_t)(entry - self->styled.at);
            hit = true;
            break;
        }
    }
    if (hit && self->styled.count - at <= KEPT_STYLES) {
        const struct layout_kind_computed_style_shared_style_box_style_shared_triple *entry =
            &self->styled.at[at];
        *out = (struct computed_style_shared_style_box_style_shared_pair){SHARE(entry->second),
                                                                          SHARE(entry->third)};
        return true;
    }
    if (self->txn_active && !self->styled_before.some) {
        self->styled_before =
            (struct layout_kind_computed_style_shared_style_box_style_shared_triple_list_option){
                true,
                layout_kind_computed_style_shared_style_box_style_shared_triple_list_clone(self->styled)};
    }
    if (hit) {
        struct layout_kind_computed_style_shared_style_box_style_shared_triple moved = self->styled.at[at];
        for (uint32_t i = at; i + 1 < self->styled.count; i++)
            self->styled.at[i] = self->styled.at[i + 1];
        self->styled.at[self->styled.count - 1] = moved;
    } else {
        struct style_box_style solved;
        TRY(core_layout_driver_box_style(self, kind, style, &solved, error));
        solved.overflow = overflow_computed_pair(solved.overflow);
        if (self->styled.count == TURN_STYLES)
            REMOVE(&self->styled, 0, 1);
        struct computed_style *shared = existing ? SHARE(existing) : BOX(computed_style_clone(style));
        PUSH(&self->styled, ((struct layout_kind_computed_style_shared_style_box_style_shared_triple){
                                kind, shared, BOX(solved)}));
    }
    const struct layout_kind_computed_style_shared_style_box_style_shared_triple *last = LAST(self->styled);
    *out =
        (struct computed_style_shared_style_box_style_shared_pair){SHARE(last->second), SHARE(last->third)};
    return true;
}

// lib.rs:763-779
bool core_layout_driver_styled(struct core_layout_driver *self, struct slot_id id, enum layout_kind kind,
                               const struct computed_style *style, struct constraints space,
                               struct computed_style_shared_style_box_style_shared_pair *out,
                               struct core_fault *error) {
    struct style_box_style_option solved = {};
    TRY(core_layout_driver_solve_uncached(self, id, kind, style, space, &solved, error));
    if (solved.some) {
        *out = (struct computed_style_shared_style_box_style_shared_pair){BOX(computed_style_clone(style)),
                                                                          BOX(solved.value)};
        return true;
    }
    if (kind == LAYOUT_KIND_CONTAINER && style->position == 2) {
        struct computed_style_shared_style_box_style_shared_pair_option pair = {};
        TRY(core_layout_driver_repositioned(self, id, style, &pair, error));
        if (pair.some) {
            *out = pair.value;
            return true;
        }
    }
    return core_layout_driver_styled_cached(self, kind, style, nullptr, out, error);
}

#if EXACT_LAYOUT_DIAGNOSTICS
// lib.rs:784-786
struct slot_id_size_i32_i32_tuple_list core_layout_driver_inset_changes(struct core_layout_driver *self) {
    return self->inset_changes.changes;
}
#endif

// lib.rs:788-795
struct slot_id_core_fault_slice_triple_option core_layout_driver_refused(struct core_layout_driver *self) {
    if (self->refused_style.some) {
        return (struct slot_id_core_fault_slice_triple_option){
            true, {self->refused_style.value.first, self->refused_style.value.second, TEXT("")}};
    }
    struct node_key_layout_refusal_pair_option refused = layout_job_refused(job_of(self));
    if (!refused.some)
        return (struct slot_id_core_fault_slice_triple_option){};
    struct slot_id_option id =
        layout_pages_pages_slot_id_find(&self->key_to_slot, node_key_slot(refused.value.first));
    if (!id.some)
        return (struct slot_id_core_fault_slice_triple_option){};
    return (struct slot_id_core_fault_slice_triple_option){
        true, {id.value, modal_refused(refused.value.second), layout_refusal_words(refused.value.second)}};
}

// lib.rs:796-799
static bool layout_driver_retire_step(void *context) {
    struct job_budget budget = job_budget_new(1);
    return layout_releases_step(context, &budget);
}

// lib.rs:796-799
struct pending_step core_layout_driver_layout_driver_retire(struct core_layout_driver *self) {
    struct layout_releases *owner = BOX(core_layout_driver_own_retire(*self));
    return (struct pending_step){layout_driver_retire_step, owner};
}

// lib.rs:801-805
void core_layout_driver_set_text_source(struct core_layout_driver *self, const struct text_source *source) {
    *self->measurer = text_source_clone(source);
}

// lib.rs:807-820
void core_layout_driver_begin(struct core_layout_driver *self) {
    self->inset_changes.changes.count = 0;
    self->refused_style = (struct slot_id_core_fault_pair_option){};
    self->observations_before = SHARE(self->observations);
    layout_job_begin_txn(job_of(self));
    self->txn_active = true;
    self->releafed.count = 0;
}

// lib.rs:822-824
void core_layout_driver_settle(struct core_layout_driver *self) {
    layout_job_settle(job_of(self));
}

// lib.rs:826-828
bool core_layout_driver_commit(struct core_layout_driver *self) {
    struct job_budget budget = job_budget_new(1);
    return core_layout_driver_commit_step(self, &budget);
}

// lib.rs:830-832
struct u64_option core_layout_driver_rollback(struct core_layout_driver *self) {
    struct job_budget budget = job_budget_new(1);
    return core_layout_driver_rollback_step(self, &budget);
}

// lib.rs:834-957
bool core_layout_driver_mount(struct core_layout_driver *self, struct slot_id id,
                              struct slot_id_option parent, enum layout_kind kind,
                              const struct computed_style *style, struct slice text,
                              struct constraints_option root_space, bool *out, struct core_fault *error) {
    bool is_caption = kind == LAYOUT_KIND_METADATA;
    if (!is_caption && parent.some) {
        const struct node_meta *p = layout_pages_pages_node_meta_box_find(
            &self->nodes, node_key_slot(core_layout_slot_key(parent.value)));
        is_caption = p
                     && (core_layout_captions_children(p->kind)
                         || ((p->kind == LAYOUT_KIND_TEXT || p->kind == LAYOUT_KIND_ABSENT_TEXT)
                             && (kind == LAYOUT_KIND_TEXT || kind == LAYOUT_KIND_ABSENT_TEXT
                                 || kind == LAYOUT_KIND_IMAGE))
                         || p->is_caption);
    }
    bool grid = !is_caption && core_layout_driver_keeps_line_lengths(self, kind, style);
    struct driver_text_option_option polled = {};
    TRY(text_edit_poll(&self->text_edit, TEXT("mount"), id, text, nullptr, grid, &polled, error));
    if (!polled.some) {
        *out = false;
        return true;
    }
    if (!polled.value.some)
        UNREACHABLE("a mount has no previous text");
    struct driver_text dtext = polled.value.value;
    struct node_key_option key = {};
    struct node_key_option parent_key = {};
    struct node_key_option viewport = {};
    struct computed_style *shared;
    struct constraints_option meta_space = root_space;
    if (is_caption) {
        shared = BOX(computed_style_clone(style));
    } else {
        if (parent.some) {
            parent_key = core_layout_driver_key_of(self, parent.value);
            if (!parent_key.some)
                return stale_slot(error);
        }
        if (parent.some && layout_kind_is_top_layer(kind)) {
            struct slot_id_constraints_pair_option document = core_layout_driver_document(self, parent.value);
            if (!document.some)
                return stale_slot(error);
            meta_space = (struct constraints_option){true, document.value.second};
        }
        struct constraints space = meta_space.some ? meta_space.value : (struct constraints){};
        if (!parent.some)
            core_layout_driver_set_viewport_space(self, space);
        struct node_key_node_key_option_computed_style_shared_triple created = {};
        TRY(core_layout_driver_new_box(self, id, kind, style, &dtext, false, parent_key, space, &created,
                                       error));
        key = (struct node_key_option){true, created.first};
        viewport = created.second;
        shared = created.third;
        if (viewport.some) {
            PUSH(&self->roots, id);
            if (parent.some)
                PUSH(&self->top_layer, id);
        }
        layout_pages_pages_slot_id_insert(&self->key_to_slot, node_key_slot(created.first), id);
    }
    bool was_root = viewport.some;
    layout_pages_pages_node_meta_box_insert(&self->nodes, node_key_slot(core_layout_slot_key(id)),
                                            BOX((struct node_meta){
                                                .key = key,
                                                .parent = parent,
                                                .kind = kind,
                                                .style = shared,
                                                .text = dtext,
                                                .root = node_meta_root(meta_space, viewport),
                                                .is_caption = is_caption,
                                                .markdown = false,
                                                .captions = nullptr,
                                                .placed_parent = {},
                                                .placed_offset = {},
                                                .size = {},
                                                .baseline = {},
                                                .interior = nullptr,
                                                .participates = false,
                                                .first_baseline = 0,
                                                .leaf_stale = false,
                                                .native_baseline = {},
                                                .last_delta = {},
                                            }));
    if (self->txn_active) {
        node_marks_insert(&self->meta_saved, core_layout_slot_key(id));
        undo_log_push(&self->undo,
                      (struct driver_undo){.kind = DRIVER_UNDO_INSERT, .insert = {id, key, was_root, false}});
    }
    if (is_caption) {
        if (parent.some) {
            struct slot_id_list *captions = nullptr;
            TRY(core_layout_driver_captions_mut(self, parent.value, &captions, error));
            PUSH(captions, id);
            core_layout_driver_mark_button_dirty(self, parent.value);
        }
    } else {
        if (kind == LAYOUT_KIND_BUTTON)
            core_layout_driver_mark_button_dirty(self, id);
        core_layout_driver_table_on_mount(self, id, parent, kind);
#if EXACT_APPLE
        core_layout_driver_mark_spacing(self, id);
#endif
    }
    *out = true;
    return true;
}

// lib.rs:959-963
bool core_layout_driver_unmount(struct core_layout_driver *self, struct slot_id id, bool *out,
                                struct core_fault *error) {
#if EXACT_APPLE
    core_layout_driver_unmount_spacing(self, id);
#endif
    return core_layout_driver_unmount_step(self, id, out, error);
}
