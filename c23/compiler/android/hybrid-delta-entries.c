// android/hybrid/src/entries_delta.rs. Predictive Back uses the visits of the displayed revision.
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_BACK_FENCE
#include "hybrid-delta-wire.h"
#include "../core-engine/dialogs.h"

void hybrid_snapshot_entries(struct hybrid_session *s) {
    struct hybrid_delta *delta = &s->delta;
    delta->back_popped.count = 0;
    if (!delta->snapshot.sides.entries.count) {
        delta->back_top = (struct u64_option){};
        delta->columns = (struct column_rect_list){};
        delta->back_guarded = false;
        return;
    }
    delta->back_top = core_engine_core_engine_back_top_visit(s->engine);
    EACH (visit, core_engine_core_engine_back_popped_visits(s->engine))
        u64_set_add(&delta->back_popped, *visit);
    delta->columns = core_engine_core_engine_column_rects(s->engine);
    delta->back_guarded = core_engine_core_engine_back_top_is_guarded(s->engine);
}

struct entry_row {
    struct scene_entry entry;
    float x, width;
    bool selected, placeholder, guarded, top, incoming, popped, own_window;
};
LIST(entry_rows, struct entry_row);

static void incoming(const struct hybrid_delta *delta, struct entry_rows rows) {
    if (!delta->back_popped.count)
        return;
    const struct entry_row *top = nullptr;
    EACH (row, rows) {
        if (!row->top)
            continue;
        if (top || !row->selected || row->placeholder || row->guarded || !row->popped)
            return;
        top = row;
    }
    if (!top)
        return;
    struct scene_entry_list before = {}, after = {};
    struct u32_set split = {};
    EACH (row, rows) {
        if (row->placeholder)
            continue;
        PUSH(&before, row->entry);
        if (!row->popped) {
            PUSH(&after, row->entry);
            if (row->selected && !row->entry.modal_group && row->width > 0)
                u32_set_add(&split, row->entry.outlet);
        }
    }
    struct u32_set was_covered = snapshot_snapshot_covered_entry_roots(before);
    struct u32_set now_covered = snapshot_snapshot_covered_entry_roots(after);
    uint8_t hidden = 0;
    EACH (rect, delta->columns)
        if (!rect->visible && rect->column < 8)
            hidden |= 1u << rect->column;
    EACH (row, rows) {
        const struct scene_entry *e = &row->entry;
        if (!row->selected || row->popped || row->placeholder || row->own_window || !e->node
            || e->node == top->entry.node)
            continue;
        if (!e->modal_group && ((e->column < 8 && (hidden & (1u << e->column)))
                                || (!row->width && u32_set_has(split, e->outlet))))
            continue;
        row->incoming = u32_set_has(was_covered, e->node) && !u32_set_has(now_covered, e->node);
    }
}

void hybrid_encode_entries(struct hybrid_session *s) {
    const struct hybrid_delta *delta = &s->delta;
    if (!delta->snapshot.sides.entries.count)
        return;
    struct scene_entry_slice_pair_ref_list entries = snapshot_snapshot_entries(&delta->snapshot);
    bool tabbed = false;
    EACH (item, entries)
        tabbed |= scene_entry_stack(&(*item)->first).some;
    struct entry_rows rows = {};
    EACH (item, entries) {
        const struct scene_entry *e = &(*item)->first;
        uint8_t column = e->column <= UINT8_MAX ? e->column : 0;
        uint8_t presentation = e->presentation <= UINT8_MAX ? e->presentation : 0;
        struct entry_row row = {};
        row.entry = scene_entry_new(e->visit, e->node, e->outlet, scene_entry_stack_order(e),
                                    presentation, 1, e->modal_group, column);
        row.selected = !tabbed || scene_entry_stack(e).some;
        row.entry.presented_stack = tabbed && row.selected;
        row.placeholder = e->visit & PLACEHOLDER_VISIT_BIT;
        row.popped = u64_set_has(delta->back_popped, e->visit);
#if EXACT_DIALOGS
        row.own_window = e->node && hybrid_dialog_window(s, e->node);
#endif
        row.top = !row.own_window && delta->back_top.some && delta->back_top.value == e->visit;
        row.guarded = row.top ? delta->back_guarded : scene_entry_back_guarded(e);
        if (delta->columns.count > 1 && !e->modal_group) {
            EACH (rect, delta->columns) {
                if (!rect->visible || rect->column != column)
                    continue;
                row.x = rect->x_px;
                row.width = rect->width_px;
                break;
            }
        }
        PUSH(&rows, row);
    }
    incoming(delta, rows);
    struct u8_list *buf = &s->delta.bytes;
    wire_word(buf, 0x454e5452);
    wire_word(buf, rows.count);
    EACH (row, rows) {
        const struct scene_entry *e = &row->entry;
        wire_bytes(buf, &e->visit, sizeof e->visit);
        wire_word(buf, e->node);
        wire_word(buf, e->outlet);
        wire_float(buf, row->x);
        wire_float(buf, row->width);
        wire_word(buf, e->order);
        wire_word(buf, e->modal_group);
        PUSH(buf, e->column);
        PUSH(buf, e->presentation);
        PUSH(buf, row->selected | (row->guarded << 1) | (row->placeholder << 2)
                  | (row->top << 3) | (row->incoming << 4));
        PUSH(buf, 0);
    }
    const struct u64_route_source_slice_pair_map sources = delta->snapshot.sides.route_sources;
    if (sources.count) {
        wire_word(buf, 0x5a535243);
        wire_word(buf, sources.count);
        EACH (source, sources) {
            wire_word(buf, source->value.first.node);
            wire_word(buf, source->value.first.source);
        }
    }
}
#endif
