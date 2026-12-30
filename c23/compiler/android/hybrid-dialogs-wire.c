// android/hybrid/src/dialogs.rs and route_sheets.rs
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_NATIVE && EXACT_DIALOGS
#include "hybrid-delta-wire.h"
#include "../core-engine/dialogs.h"
#include "../core-engine/revision-names.h"

void hybrid_dialog_clear(struct hybrid_session *s) {
    struct hybrid_dialogs *d = s->dialogs;
    d->hidden_roots.count = 0;
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    d->route_pages.count = 0;
    d->uncovered.count = 0;
#endif
    d->last_tail = (struct u8_list){};
    d->projection_dirty = true;
}

bool hybrid_dialog_window(const struct hybrid_session *s, uint32_t id) {
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    if (u32_set_has(s->dialogs->route_pages, id))
        return true;
#endif
    return u32_set_has(s->dialogs->hidden_roots, id);
}

static void update_root(struct hybrid_session *s, uint32_t id, struct hybrid_patch *patch) {
    struct hybrid_dialogs *d = s->dialogs;
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    const struct scene_dialog_slice_pair *row = u64_scene_dialog_slice_pair_map_get(scene->sides.dialogs, id);
    bool commanded = row && row->first.commanded;
    if (commanded == u32_set_has(d->hidden_roots, id))
        return;
    if (commanded)
        u32_set_add(&d->hidden_roots, id);
    else
        u32_set_remove(&d->hidden_roots, id);
    d->projection_dirty = true;
    hybrid_mark(patch, scene, id, GEOMETRY);
}

static bool edited_dialog(const struct hybrid_session *s, const struct scene_revision *rev) {
    EACH (node, rev->nodes)
        if (hybrid_dialog_root(s, node->node))
            return true;
    EACH (row, rev->texts)
        if (hybrid_dialog_root(s, row->node))
            return true;
    EACH (row, rev->labels)
        if (hybrid_dialog_root(s, row->node))
            return true;
    return false;
}

// A modal panel can change inertness without changing any scene row.
static void refresh_panels(struct hybrid_session *s, struct hybrid_patch *patch) {
    struct hybrid_dialogs *d = s->dialogs;
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    struct u32_list work = {};
    struct u32_set seen = {};
    if (!patch->whole)
        EACH (id, d->changed_panels)
            PUSH(&work, *id);
    d->changed_panels.count = 0;
    while (work.count) {
        uint32_t id = *POP(&work);
        if (!u32_set_add(&seen, id))
            continue;
        const struct scene_item *item = snapshot_snapshot_item(scene, id);
        if (!item)
            continue;
        const struct hybrid_sent *sent = hybrid_sent_map_get(s->delta.sent, id);
        if (!sent || sent->inert != snapshot_snapshot_authored_inert(scene, id))
            hybrid_mark(patch, scene, id, GEOMETRY);
        EXTEND(&work, item->children);
    }
}

void hybrid_dialog_follow(struct hybrid_session *s, const struct scene_revision *rev,
                          struct hybrid_patch *patch) {
    struct hybrid_dialogs *d = s->dialogs;
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    if (d->changed_panels.count)
        refresh_panels(s, patch);
    if (patch->whole) {
        d->hidden_roots.count = 0;
        EACH (row, scene->sides.dialogs)
            if (row->value.first.commanded && snapshot_snapshot_item(scene, row->key))
                u32_set_add(&d->hidden_roots, row->key);
        d->projection_dirty = true;
    } else if (rev) {
        d->projection_dirty |= rev->dialogs.count || rev->dialogparts.count;
        EACH (row, rev->dialogs)
            update_root(s, row->node, patch);
        EACH (rem, rev->removals) {
            if (rem->table == SCENE_TABLE_DIALOG || rem->table == SCENE_TABLE_DIALOG_PART)
                d->projection_dirty = true;
            else if (rem->table != SCENE_TABLE_NODE)
                continue;
            if (u32_set_has(d->hidden_roots, rem->key))
                update_root(s, rem->key, patch);
        }
        if (!d->projection_dirty && d->hidden_roots.count)
            d->projection_dirty = edited_dialog(s, rev);
    }
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    if (rev || patch->whole) {
        struct u32_set previous = d->uncovered;
        hybrid_routes_follow(s, patch);
        if (!patch->whole) {
            EACH (id, previous)
                if (!u32_set_has(d->uncovered, *id))
                    hybrid_mark(patch, scene, *id, GEOMETRY);
            EACH (id, d->uncovered)
                if (!u32_set_has(previous, *id))
                    hybrid_mark(patch, scene, *id, GEOMETRY);
        }
    }
#endif
}

#if EXACT_POPOVER_ANCHOR
static bool closing_anchor(struct hybrid_session *s, uint32_t id) {
    EACH (item, s->dialogs->deferred) {
        if (!hybrid_dialog_opens(s, item)) {
            if (item->target == id && (item->command == 2 || item->command == 5 || item->command == 6))
                return true;
        } else if (!hybrid_dialog_open(s, item->target)) {
            struct u32_option opener = {item->command != 1, item->opener.first};
            EACH (entry, hybrid_dialog_hidden_by(s, item->target, opener))
                if (entry->first == id)
                    return true;
        }
    }
    return false;
}

static bool popover_placement(struct hybrid_session *s, uint32_t id, uint32_t place[3]) {
    struct hybrid_dialogs *d = s->dialogs;
#if EXACT_CONTEXT_EVENTS
    const struct u32_u32_pair *point = u64_u32_u32_pair_map_get(d->points, id);
    if (point) {
        place[0] = UINT32_MAX - 1;
        place[1] = point->first;
        place[2] = point->second;
        return true;
    }
#endif
    struct u32_option area = core_engine_core_engine_popover_area(s->engine, id);
    if (!area.some)
        return false;
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    const struct dialog_part_slice_pair *part = u64_dialog_part_slice_pair_map_get(scene->sides.dialogparts, id);
    if (part && part->first.part == 5)
        place[0] = part->first.owner;
    else if (closing_anchor(s, id))
        place[0] = UINT32_MAX;
    const struct u32_u32_pair *opener = u64_u32_u32_pair_map_get(d->openers, id);
    if (opener) {
        const struct scene_item *item = snapshot_snapshot_item(scene, opener->first);
        if (item && item->node.generation == opener->second)
            place[1] = opener->first;
    }
    place[2] = area.value;
    u32_u32_map_put(&d->areas, id, area.value);
    return true;
}
#endif

static void action_row(struct hybrid_session *s, const struct scene_item *item, uint32_t style,
                       struct u8_list *actions) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    uint32_t id = item->node.node;
    bool enabled = !(item->node.flags & FLAG_DISABLED) && !snapshot_snapshot_inert(scene, id);
    struct slice_option title = snapshot_snapshot_name(scene, id);
    struct slice_option name = core_engine_core_engine_test_identifier(s->engine, id);
    wire_word(actions, id);
    wire_word(actions, item->node.generation);
    PUSH(actions, style > 2 ? 2 : style);
    PUSH(actions, enabled);
    wire_string(actions, title.some ? title.value : TEXT(""));
    wire_string(actions, name.some ? name.value : TEXT(""));
}

static void alert_content(struct hybrid_session *s, uint32_t root, struct u8_list *out) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    const struct scene_sides *sides = &scene->sides;
    struct builder message = {};
    struct u8_list actions = {};
    uint32_t count = 0;
    struct u32_list stack = {};
    struct u32_set seen = {};
    PUSH(&stack, root);
    while (stack.count) {
        uint32_t id = *POP(&stack);
        if (!u32_set_add(&seen, id) || (id != root && u64_scene_dialog_slice_pair_map_has(sides->dialogs, id)))
            continue;
        const struct scene_item *item = snapshot_snapshot_item(scene, id);
        if (!item)
            continue;
        const struct dialog_part_slice_pair *row = u64_dialog_part_slice_pair_map_get(sides->dialogparts, id);
        if (row && row->first.owner == root) {
            if (row->first.part == 2 && item->node.kind == SCENE_KIND_TEXT) {
                const struct scene_text_slice_pair *text = u64_scene_text_slice_pair_map_get(sides->texts, id);
                if (text && text->second.length) {
                    if (built(&message).length)
                        put_byte(&message, '\n');
                    put(&message, text->second);
                }
            } else if (row->first.part == 4) {
                action_row(s, item, row->first.style, &actions);
                count++;
                continue;
            }
        }
        EACH_BACK (child, item->children)
            PUSH(&stack, *child);
    }
    wire_string(out, built(&message));
    wire_word(out, count);
    EXTEND(out, actions);
}

static void dialog_row(struct hybrid_session *s, const struct scene_dialog_slice_pair *row,
                       uint32_t generation, struct u8_list *out) {
    const struct scene_dialog *dialog = &row->first;
    struct hybrid_dialogs *d = s->dialogs;
    uint32_t id = dialog->node;
    bool popover = u32_set_has(d->popovers, id);
    uint32_t policy = hybrid_dialog_closedby(s, dialog);
    uint8_t presentation = popover ? 2 : hybrid_dialog_open(s, id);
#if EXACT_POPOVER_ANCHOR
    uint32_t place[3] = {};
    if (popover && popover_placement(s, id, place))
        presentation = 3;
#endif
    wire_word(out, id);
    wire_word(out, generation);
    PUSH(out, dialog->kind > UINT8_MAX ? UINT8_MAX : dialog->kind);
    PUSH(out, 1 + u32_set_has(d->reopened, id));
    PUSH(out, policy > UINT8_MAX ? UINT8_MAX : policy);
    PUSH(out, presentation);
    PUSH(out, dialog->grabber > 2 ? 2 : dialog->grabber);
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    wire_word(out, 0);
#endif
#if EXACT_POPOVER_ANCHOR
    if (presentation == 3)
        wire_bytes(out, place, sizeof place);
#endif
    bool detents = dialog->kind == 1 && dialog->has_detents;
    wire_string(out, detents ? TEXT("") : row->second);
    wire_string(out, detents ? row->second : TEXT(""));
    if (dialog->kind == 0 || dialog->kind == 2)
        alert_content(s, id, out);
    else {
        wire_string(out, TEXT(""));
        wire_word(out, 0);
    }
}

#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
static void route_row(const struct hybrid_route_sheet *sheet, struct u8_list *out) {
    wire_word(out, sheet->page);
    wire_word(out, sheet->generation);
    PUSH(out, 1);
    PUSH(out, 1);
    PUSH(out, 2);
    PUSH(out, 1);
    PUSH(out, sheet->grabber);
    wire_word(out, sheet->root);
    wire_bytes(out, sheet->asked, sizeof sheet->asked);
    wire_string(out, TEXT(""));
    wire_string(out, sheet->stops);
    wire_string(out, TEXT(""));
    wire_word(out, 0);
}
#endif

static void write_tail(struct hybrid_session *s, bool whole) {
    struct hybrid_dialogs *d = s->dialogs;
    bool force = d->pending_tail_sync || whole;
    d->pending_tail_sync = false;
    bool empty = !d->hidden_roots.count && !d->open.count;
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    empty &= !d->routes.count;
#endif
    if (empty && !d->last_tail.count) {
        d->projection_dirty = false;
        return;
    }
#if EXACT_POPOVER_ANCHOR
    EACH (cached, d->areas) {
        struct u32_option current = core_engine_core_engine_popover_area(s->engine, cached->key);
        if (!current.some || current.value != cached->value) {
            d->projection_dirty = true;
            break;
        }
    }
#endif
    if (!force && !d->projection_dirty && d->last_tail.count)
        return;
#if EXACT_POPOVER_ANCHOR
    d->areas.count = 0;
#endif
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    struct u8_list tail = {};
    uint32_t count = 0;
    wire_word(&tail, 0x45584447);
    wire_word(&tail, 0);
    struct u32_set emitted = {};
    EACH (id, d->hidden_roots) {
        const struct scene_dialog_slice_pair *row = u64_scene_dialog_slice_pair_map_get(scene->sides.dialogs, *id);
        const struct scene_item *item = snapshot_snapshot_item(scene, *id);
        if (!row || !row->first.commanded || !item)
            continue;
        dialog_row(s, row, item->node.generation, &tail);
        u32_set_add(&emitted, *id);
        count++;
    }
    // The page's sheets are below dialogs even though their rows follow the dialog table.
    struct u32_list stack = {};
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    EACH (sheet, d->routes) {
        route_row(sheet, &tail);
        PUSH(&stack, sheet->page);
        count++;
    }
#endif
    EACH (entry, d->open)
        if (u32_set_has(emitted, entry->first))
            PUSH(&stack, entry->first);
    memcpy(tail.at + 4, &count, sizeof count);
    wire_ids(&tail, stack);
    d->projection_dirty = false;
    d->reopened.count = 0;
    if (!force && u8_list_equal(d->last_tail, tail))
        return;
    EXTEND(&s->delta.bytes, tail);
    d->last_tail = count || stack.count ? tail : (struct u8_list){};
}

void hybrid_dialog_encode(struct hybrid_session *s, bool whole) {
    write_tail(s, whole);
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    hybrid_routes_release(s);
#endif
}
#endif
