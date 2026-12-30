// engine/core-plan/src/state/rows/remade.rs
#include "../../core-plan.h"

static struct size_option core_plan_rows_rows_patched_position(const struct core_plan_rows_rows *self,
                                                               const struct rows_patch *patch,
                                                               struct slice id);
static bool core_plan_rows_rows_remake(const struct core_plan_rows_rows *self, struct rows_patch *patch,
                                       const struct rows_program *program, const struct plan *p,
                                       struct core_turn *turn, struct slot_id parent,
                                       struct core_eval_scope *scope,
                                       const struct instances_instances_plan_value *previous,
                                       struct slice_u32_plan_value_map_map writes, struct slice_list ids,
                                       bool *out, struct rows_failure *error);

// The arguments of a nested region's turn, passed through `template_within`.
struct remade_turn {
    const struct rows_program *program;
    const struct nested *n;
    const struct plan *p;
    struct core_turn *turn;
    struct slot_id parent;
    struct size_set changed;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
};

// The arguments of a nested region's remake, passed through `template_within`.
struct remade_nest {
    const struct nested *n;
    struct rows_patch *nested;
    const struct rows_program *program;
    const struct plan *p;
    struct core_turn *turn;
    struct slot_id at;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
    struct slice_list sites;
};

// An occurrence of a region rendered again: its kept record and the position it had in the patch.
struct remade_done {
    struct rows_kept kept;
    struct size_option at;
};
LIST(remade_done_list, struct remade_done);

// A nested region to turn again, with the sites under it.
struct remade_inner {
    struct slice id;
    size_t k;
    struct slice_list sites;
};
LIST(remade_inner_list, struct remade_inner);

// rows.rs:187-196
static struct slice_slice_pair_option remade_owner(struct slice path, struct slice address) {
    struct slice rest = {};
    if (!slice_strip_prefix(address, path, &rest) || !slice_strip_prefix(rest, TEXT(":"), &rest))
        return (struct slice_slice_pair_option){};
    struct slice len = {};
    if (!slice_split_once(rest, TEXT(":"), &len, &rest))
        return (struct slice_slice_pair_option){};
    bool numbered =
        (len.length == 1 && len.at[0] == '0') || (len.length && len.at[0] >= '1' && len.at[0] <= '9');
    if (!numbered)
        return (struct slice_slice_pair_option){};
    size_t size = 0;
    if (!slice_size(len, &size) || size > rest.length)
        return (struct slice_slice_pair_option){};
    // `split_at_checked` refuses a split inside a character: a continuation byte starts there.
    if (size < rest.length && (rest.at[size] & 0xC0) == 0x80)
        return (struct slice_slice_pair_option){};
    struct slice identity = slice_to(rest, size), tail = slice_from(rest, size);
    if (tail.length && tail.at[0] != '/')
        return (struct slice_slice_pair_option){};
    return (struct slice_slice_pair_option){true, {identity, tail}};
}

static bool remade_kept_by_patch(const struct rows_patch *patch, struct slice id) {
    for (uint32_t i = 0; i < patch->kept.count; i++)
        if (slice_equal(patch->kept.at[i].first, id))
            return true;
    return false;
}

static bool remade_turn_region(void *context, struct core_eval_scope *scope, struct rows_patch_option *out,
                               struct rows_failure *error) {
    const struct remade_turn *r = context;
    struct rows_program program = *r->program;
    program.enclosing = rows_program_window_frames(r->program, r->n->frames);
    return core_plan_rows_rows_turn(&r->n->rows, &program, r->p, r->turn, r->parent, scope, r->changed,
                                    r->previous, r->writes, out, error);
}

static bool remade_at_region(void *context, struct core_eval_scope *scope, bool *out,
                             struct rows_failure *error) {
    const struct remade_nest *r = context;
    struct rows_program program = *r->program;
    program.enclosing = rows_program_window_frames(r->program, r->n->frames);
    return core_plan_rows_rows_remake_at(&r->n->rows, r->nested, &program, r->p, r->turn, r->at, scope,
                                         r->previous, r->writes, r->sites, out, error);
}

static void remade_count_rows(void *context, struct table_counters *count) {
    count->rows_rendered += *(const uint64_t *)context;
}

// remade.rs:10-87
bool core_plan_rows_rows_turn_nested(const struct core_plan_rows_rows *self,
                                     const struct rows_program *program, const struct plan *p,
                                     struct core_turn *turn, struct core_eval_scope *scope,
                                     struct size_set changed,
                                     const struct instances_instances_plan_value *previous,
                                     struct slice_u32_plan_value_map_map writes, struct slice id,
                                     struct rows_patch *patch, bool *out, struct rows_failure *error) {
    const struct rows_kept *kept = &self->kept.at[core_plan_rows_rows_position(self, id)];
    bool whole = false;
    for (uint32_t k = 0; k < kept->nested.count; k++) {
        const struct nested *n = &kept->nested.at[k];
        // Each nested region turns with the writes under it alone, and one that neither a
        // write nor a change reaches stays as it is.
        struct slice_u32_plan_value_map_map local = {};
        EACH (entry, writes) {
            struct slice rest = {};
            if (slice_strip_prefix(entry->key, n->rows.path, &rest) && slice_starts(rest, TEXT(":")))
                slice_u32_plan_value_map_map_put(&local, entry->key, u32_plan_value_map_clone(entry->value));
        }
        if (!local.count
            && !core_plan_rows_rows_reads_any(&n->rows,
                                              (struct size_list){changed.at, changed.count, changed.room}))
            continue;
        if (!n->parent.some) {
            whole = true;
            break;
        }
        struct slot_id parent = n->parent.value;
        // The windows before this nested region are charged first, while the windows
        // its turn may close still hold their charges: a crossing there is decided by a
        // whole render, which visits every window as the turn leaves it.
        if (program->hook) {
            struct core_plan_rows_placement *placement = program->hook->borrow(program->hook->self);
            struct trap trap_error = {};
            if (!placement->before_kept(placement->self, p, parent, (struct u32_option){true, n->rows.before},
                                        scope, turn, &trap_error)) {
                whole = true;
                break;
            }
        }
        struct remade_turn region = {program, n, p, turn, parent, changed, previous, local};
        struct rows_patch_option nested = {};
        if (!template_within_rows_patch_option_rows_failure_result(n->frames, scope, remade_turn_region,
                                                                   &region, &nested, error))
            return false;
        if (!nested.some) {
            whole = true;
            break;
        }
        PUSH(&patch->nested, {id, k, nested.value});
    }
    if (whole) {
        struct slice_size_rows_patch_triple_list kept_nested = {};
        EACH (entry, patch->nested) {
            if (slice_equal(entry->first, id))
                rows_collect_dropped(&entry->third, &patch->dropped);
            else
                PUSH(&kept_nested, *entry);
        }
        patch->nested = kept_nested;
    }
    *out = !whole;
    return true;
}

// remade.rs:91-99
struct slice_list core_plan_rows_rows_identities(const struct core_plan_rows_rows *self,
                                                 const struct rows_patch *patch) {
    if (patch && patch->runs.some)
        return run_patch_identities(&patch->runs.value, self->kept);
    if (patch && patch->order.some)
        return patch->order.value;
    struct slice_list identities = {};
    EACH (k, self->kept)
        PUSH(&identities, k->identity);
    return identities;
}

// remade.rs:103-105
struct slice core_plan_rows_rows_address(const struct core_plan_rows_rows *self, struct slice identity) {
    return template_address(self->path, identity);
}

// remade.rs:107-113
static struct size_option core_plan_rows_rows_patched_position(const struct core_plan_rows_rows *self,
                                                               const struct rows_patch *patch,
                                                               struct slice id) {
    if (patch->runs.some)
        return run_patch_index_of(&patch->runs.value, id, &self->at);
    if (patch->order.some) {
        for (uint32_t i = 0; i < patch->order.value.count; i++)
            if (slice_equal(patch->order.value.at[i], id))
                return (struct size_option){true, i};
        return (struct size_option){};
    }
    return core_ordered_ordered_slice_size_get_slice(&self->at, id);
}

// remade.rs:115-118
struct slice_option core_plan_rows_rows_panel_owner(const struct core_plan_rows_rows *self,
                                                    const struct rows_patch *patch, struct slice site) {
    struct slice_slice_pair_option owned = remade_owner(self->path, site);
    if (!owned.some)
        return (struct slice_option){};
    struct slice id = owned.value.first;
    bool placed = owned.value.second.length && core_plan_rows_rows_patched_position(self, patch, id).some;
    return placed ? (struct slice_option){true, id} : (struct slice_option){};
}

// remade.rs:127-208
// Render the occurrences `ids` again after `patch`, each where the patch leaves it, and update
// their rows in place: `Ok(false)` where one is gone or its rows differ in number or key from
// those placed, and the region renders whole. A tab panel the selection makes is made this way,
// so its turn renders its own occurrence alone. An occurrence keeps the regions nested in it as
// its first render does.
static bool core_plan_rows_rows_remake(const struct core_plan_rows_rows *self, struct rows_patch *patch,
                                       const struct rows_program *program, const struct plan *p,
                                       struct core_turn *turn, struct slot_id parent,
                                       struct core_eval_scope *scope,
                                       const struct instances_instances_plan_value *previous,
                                       struct slice_u32_plan_value_map_map writes, struct slice_list ids,
                                       bool *out, struct rows_failure *error) {
    struct tree_placed_plan_value_list edits = {};
    struct instances_instances_plan_value fresh = instances_instances_plan_value_default();
    struct slot_id_list gone = {};
    struct remade_done_list done = {};
    EACH (id, ids) {
        struct size_option index = core_plan_rows_rows_patched_position(self, patch, *id);
        struct size_option at_patch = {};
        for (uint32_t i = 0; i < patch->kept.count; i++) {
            if (slice_equal(patch->kept.at[i].first, *id)) {
                at_patch = (struct size_option){true, i};
                break;
            }
        }
        const struct rows_kept *kept = nullptr;
        if (at_patch.some) {
            if (patch->kept.at[at_patch.value].second.some)
                kept = &patch->kept.at[at_patch.value].second.value;
        } else {
            kept = core_plan_rows_rows_get(self, *id);
        }
        if (!index.some || !kept) {
            *out = false;
            return true;
        }
        if (program->hook) {
            size_t bytes = kept->bytes;
            EACH (nested, patch->nested) {
                if (slice_equal(nested->first, *id))
                    bytes = bytes - kept->nested.at[nested->second].rows.bytes + nested->third.bytes;
            }
            struct core_plan_rows_placement *placement = program->hook->borrow(program->hook->self);
            placement->release_outer(placement->self, bytes);
        }
        struct template_keyed keyed = rows_kept_keyed(kept);
        struct rendered_nested_list_pair rendered = {};
        struct trap trap_error = {};
        if (!rows_program_render(program, p, self, scope, previous, writes, &fresh, &keyed, index.value, 0,
                                 &rendered, &trap_error)) {
            *error = rows_failure_from_trap(trap_error);
            return false;
        }
        // rendered_fields counts bindings only in debug builds, so no bindings are counted here.
        uint64_t rows_rendered = rendered.first.nodes.count;
        table_work_table_work_count(core_turn_table_work(turn), remade_count_rows, &rows_rendered);
        if (!rows_kept_same_keys(kept, turn, parent, rendered.first.nodes)) {
            *out = false;
            return true;
        }
        struct slot_id_list slots = slot_id_list_clone(kept->slots);
        for (uint32_t i = 0; i < slots.count && i < rendered.first.nodes.count; i++) {
            rows_subtree(turn, slots.at[i], &gone);
            PUSH(&edits, {.kind = TREE_PLACED_PLAN_VALUE_UPDATE,
                          .update = {slots.at[i], rendered.first.nodes.at[i]}});
        }
        struct rows_kept made = {
            .identity = kept->identity,
            .key = keyed.key,
            .item = keyed.item,
            .first_else = rendered.first.first_else,
            .reads = BOX(rendered.first.reads),
            .key_bytes = keyed.bytes,
            .own = keyed.own,
            .bytes = rendered.first.bytes,
            .slots = slots,
            .nested = rendered.second,
        };
        PUSH(&done, {made, at_patch});
    }
    // A nested region's own turn is superseded by its occurrence's render.
    RETAIN(nested_entry, &patch->nested, !slice_list_has(ids, nested_entry->first));
    struct slot_id_list placed = {};
    struct core_fault fault = {};
    if (!rows_program_place(program, turn, parent, edits, previous, &fresh, gone, &placed, &fault)) {
        *error = rows_failure_from_core_fault(fault);
        return false;
    }
    struct slice_list replaced = {};
    EACH (id, ids)
        PUSH(&replaced, core_plan_rows_rows_address(self, *id));
    instances_instances_plan_value_patch(&patch->live, replaced, gone, fresh);
    EXTEND(&patch->dropped, gone);
    EACH (address, replaced) {
        if (!slice_list_has(patch->replaced, *address))
            PUSH(&patch->replaced, *address);
    }
    EACH (d, done) {
        rows_nested_placed(turn, parent, d->kept.slots, &d->kept.nested);
        if (d->at.some)
            patch->kept.at[d->at.value].second = (struct rows_kept_option){true, d->kept};
        else
            PUSH(&patch->kept, {d->kept.identity, {true, d->kept}});
    }
    if (!core_plan_rows_rows_charged(self, patch, (struct slice_rows_kept_pair_list){}, error))
        return false;
    *out = true;
    return true;
}

// remade.rs:212-232
struct core_plan_rows_rows_ref_rows_patch_ref_pair_option core_plan_rows_rows_kept_under(
    const struct core_plan_rows_rows *self, const struct rows_patch *patch, struct slice identity,
    struct slice path) {
    const struct slice_rows_kept_option_pair *fresh = nullptr;
    for (uint32_t i = 0; patch && i < patch->kept.count && !fresh; i++)
        if (slice_equal(patch->kept.at[i].first, identity))
            fresh = &patch->kept.at[i];
    const struct rows_kept *kept = nullptr;
    if (fresh)
        kept = fresh->second.some ? &fresh->second.value : nullptr;
    else
        kept = core_plan_rows_rows_get(self, identity);
    if (!kept)
        return (struct core_plan_rows_rows_ref_rows_patch_ref_pair_option){};
    size_t k = 0;
    bool found = false;
    for (uint32_t i = 0; i < kept->nested.count && !found; i++) {
        if (slice_equal(kept->nested.at[i].rows.path, path)) {
            k = i;
            found = true;
        }
    }
    if (!found)
        return (struct core_plan_rows_rows_ref_rows_patch_ref_pair_option){};
    const struct rows_patch *turned = nullptr;
    if (patch && !fresh) {
        for (uint32_t i = 0; i < patch->nested.count; i++) {
            const struct slice_size_rows_patch_triple *entry = &patch->nested.at[i];
            if (slice_equal(entry->first, identity) && entry->second == k) {
                turned = &entry->third;
                break;
            }
        }
    }
    return (struct core_plan_rows_rows_ref_rows_patch_ref_pair_option){true,
                                                                       {&kept->nested.at[k].rows, turned}};
}

// remade.rs:240-326
bool core_plan_rows_rows_remake_at(const struct core_plan_rows_rows *self, struct rows_patch *patch,
                                   const struct rows_program *program, const struct plan *p,
                                   struct core_turn *turn, struct slot_id parent,
                                   struct core_eval_scope *scope,
                                   const struct instances_instances_plan_value *previous,
                                   struct slice_u32_plan_value_map_map writes, struct slice_list sites,
                                   bool *out, struct rows_failure *error) {
    struct slice_list own = {};
    struct remade_inner_list inner = {};
    EACH (site, sites) {
        struct slice_option owner_id = core_plan_rows_rows_panel_owner(self, patch, *site);
        if (!owner_id.some) {
            *out = false;
            return true;
        }
        struct slice id = owner_id.value;
        bool stays = !remade_kept_by_patch(patch, id);
        const struct rows_kept *kept = stays ? core_plan_rows_rows_get(self, id) : nullptr;
        struct size_option held = {};
        if (kept) {
            for (uint32_t k = 0; k < kept->nested.count; k++) {
                struct slice rest = {};
                if (slice_strip_prefix(*site, kept->nested.at[k].rows.path, &rest)
                    && slice_starts(rest, TEXT(":"))) {
                    held = (struct size_option){true, k};
                    break;
                }
            }
        }
        if (held.some) {
            struct remade_inner *found = nullptr;
            EACH (entry, inner) {
                if (slice_equal(entry->id, id) && entry->k == held.value) {
                    found = entry;
                    break;
                }
            }
            if (found)
                PUSH(&found->sites, *site);
            else
                PUSH(&inner, ((struct remade_inner){id, held.value, LIST_OF(struct slice_list, *site)}));
        } else {
            PUSH(&own, id);
        }
    }
    DEDUP(&own, slice_order);
    RETAIN(entry, &inner, !slice_list_has(own, entry->id));
    if (own.count) {
        bool made = false;
        if (!core_plan_rows_rows_remake(self, patch, program, p, turn, parent, scope, previous, writes, own,
                                        &made, error))
            return false;
        if (!made) {
            *out = false;
            return true;
        }
    }
    EACH (entry, inner) {
        DEDUP(&entry->sites, slice_order);
        const struct nested *n =
            &self->kept.at[core_plan_rows_rows_position(self, entry->id)].nested.at[entry->k];
        if (!n->parent.some) {
            *out = false;
            return true;
        }
        struct slot_id at = n->parent.value;
        size_t turned = 0;
        bool found_turned = false;
        for (uint32_t i = 0; i < patch->nested.count && !found_turned; i++) {
            if (slice_equal(patch->nested.at[i].first, entry->id) && patch->nested.at[i].second == entry->k) {
                turned = i;
                found_turned = true;
            }
        }
        struct rows_patch nested = {};
        if (found_turned) {
            nested = patch->nested.at[turned].third;
            REMOVE(&patch->nested, turned, 1);
        } else {
            nested = rows_patch_default();
            nested.bytes = n->rows.bytes;
        }
        struct remade_nest region = {n, &nested, program, p, turn, at, previous, writes, entry->sites};
        bool made = false;
        if (!template_within_bool_rows_failure_result(n->frames, scope, remade_at_region, &region, &made,
                                                      error))
            return false;
        PUSH(&patch->nested, {entry->id, entry->k, nested});
        if (!made) {
            *out = false;
            return true;
        }
    }
    if (!core_plan_rows_rows_charged(self, patch, (struct slice_rows_kept_pair_list){}, error))
        return false;
    *out = true;
    return true;
}
