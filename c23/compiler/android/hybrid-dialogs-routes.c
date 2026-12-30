// android/hybrid/src/route_sheets.rs
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_DIALOGS && (EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT)
#include "hybrid-delta-wire.h"
#include "../core-engine/dialogs.h"

// Each modal group starts its own stack order.
static int stack_order(const void *left, const void *right) {
    const struct scene_entry *a = left, *b = right;
    int group = u32_order(&a->modal_group, &b->modal_group);
    if (group)
        return group;
    uint32_t x = scene_entry_stack_order(a), y = scene_entry_stack_order(b);
    return x != y ? u32_order(&x, &y) : (a->visit > b->visit) - (a->visit < b->visit);
}

static struct scene_entry_list stack_entries(const struct snapshot_snapshot *scene) {
    bool tabbed = false;
    EACH (row, scene->sides.entries) {
        if (scene_entry_stack(&row->value.first).some) {
            tabbed = true;
            break;
        }
    }
    struct scene_entry_list entries = {};
    EACH (row, scene->sides.entries) {
        const struct scene_entry *entry = &row->value.first;
        if (entry->node && (!tabbed || scene_entry_stack(entry).some))
            PUSH(&entries, *entry);
    }
    SORT(&entries, stack_order);
    return entries;
}

static struct hybrid_route_sheet first_page(const struct plan *plan, const struct snapshot_snapshot *scene,
                                            const struct scene_entry *entry, uint32_t depth) {
    struct hybrid_route_sheet sheet = {
        .visit = entry->visit, .group = entry->modal_group, .root = entry->node};
    if (depth && entry->presentation == SCENE_PRESENTATION_SHEET && entry->route
        && entry->route <= plan->routes.count) {
        const struct routes_row *route = &plan->routes.at[entry->route - 1];
        sheet.stops = slice_join(plan_sheet_stops(plan, route), TEXT(" "));
    }
    const struct chrome_slice_pair *chrome = u64_chrome_slice_pair_map_get(scene->sides.chrome, entry->node);
    if (chrome) {
        sheet.grabber = (uint8_t)chrome->first.sheet_grabber;
        sheet.asked[0] = chrome->first.selected_detent;
        sheet.asked[1] = chrome->first.detent_request;
    }
    return sheet;
}

static struct hybrid_route_sheets visible_sheets(const struct plan *plan,
                                                 const struct snapshot_snapshot *scene, uint32_t *filling) {
#if EXACT_VIDEO
    // Video surfaces sit behind the main canvas and cannot move into a sheet.
    struct u32_set around_video = {};
    EACH (row, scene->sides.videos) {
        struct u32_option node = {true, (uint32_t)row->key};
        while (node.some && node.value && u32_set_add(&around_video, node.value))
            node = snapshot_snapshot_parent(scene, node.value);
    }
#endif
    struct scene_entry_list stack = stack_entries(scene);
    struct hybrid_route_sheets sheets = {};
    for (uint32_t i = 0; i < stack.count; i++) {
        const struct scene_entry *entry = &stack.at[i];
        const struct scene_item *item = snapshot_snapshot_item(scene, entry->node);
        if (!entry->modal_group || !item)
            continue;
        if (!sheets.count || sheets.at[sheets.count - 1].group != entry->modal_group)
            PUSH(&sheets, first_page(plan, scene, entry, i));
        struct hybrid_route_sheet *sheet = &sheets.at[sheets.count - 1];
        sheet->page = entry->node;
        sheet->generation = item->node.generation;
#if EXACT_VIDEO
        if (u32_set_has(around_video, entry->node))
            sheet->stops = (struct slice){};
#endif
    }
    // A group filling the main window also hides every sheet below it.
    uint32_t first = 0;
    for (uint32_t i = 0; i < sheets.count; i++) {
        if (!sheets.at[i].stops.length) {
            *filling = sheets.at[i].group;
            first = i + 1;
        }
    }
    if (first) {
        sheets.count -= first;
        for (uint32_t i = 0; i < sheets.count; i++)
            sheets.at[i] = sheets.at[first + i];
    }
    return sheets;
}

static bool same_sheets(struct hybrid_route_sheets a, struct hybrid_route_sheets b) {
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++) {
        const struct hybrid_route_sheet *x = &a.at[i], *y = &b.at[i];
        if (x->visit != y->visit || x->group != y->group || x->root != y->root || x->page != y->page
            || x->generation != y->generation || x->grabber != y->grabber || x->asked[0] != y->asked[0]
            || x->asked[1] != y->asked[1] || slice_order(&x->stops, &y->stops))
            return false;
    }
    return true;
}

static bool has_group(struct hybrid_route_sheets sheets, uint32_t group) {
    EACH (sheet, sheets)
        if (sheet->group == group)
            return true;
    return false;
}

static void uncover_presenters(struct hybrid_dialogs *dialogs, const struct snapshot_snapshot *scene) {
    dialogs->uncovered = (struct u32_set){};
    if (!dialogs->routes.count)
        return;
    struct scene_entry_list below = {};
    EACH (row, scene->sides.entries)
        if (!u32_set_has(dialogs->route_pages, row->value.first.node))
            PUSH(&below, row->value.first);
    struct u32_set covered = snapshot_snapshot_covered_entry_roots(below);
    struct u32_set shown = {};
    EACH (sheet, dialogs->routes)
        u32_set_add(&shown, sheet->page);
    EACH (row, scene->sides.entries) {
        uint32_t id = row->value.first.node;
        bool visible =
            u32_set_has(dialogs->route_pages, id) ? u32_set_has(shown, id) : !u32_set_has(covered, id);
        const struct scene_covered_slice_pair *authored =
            u64_scene_covered_slice_pair_map_get(scene->sides.covered, id);
        if (visible && (!authored || !authored->first.whole))
            u32_set_add(&dialogs->uncovered, id);
    }
}

void hybrid_routes_follow(struct hybrid_session *s, struct hybrid_patch *patch) {
    struct hybrid_dialogs *dialogs = s->dialogs;
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    uint32_t filling = 0;
    struct hybrid_route_sheets next =
        visible_sheets(core_engine_core_engine_plan(s->engine), scene, &filling);
    if (filling && has_group(dialogs->routes, filling))
        dialogs->outgrown = (struct u32_option){true, filling};
    dialogs->projection_dirty |= !same_sheets(dialogs->routes, next);
    dialogs->routes = next;
    struct u32_set pages = {};
    EACH (row, scene->sides.entries) {
        const struct scene_entry *entry = &row->value.first;
        if (entry->node && has_group(next, entry->modal_group))
            u32_set_add(&pages, entry->node);
    }
    if (patch && !patch->whole) {
        EACH (id, pages)
            if (!u32_set_has(dialogs->route_pages, *id))
                hybrid_mark(patch, scene, *id, GEOMETRY);
        EACH (id, dialogs->route_pages)
            if (!u32_set_has(pages, *id))
                hybrid_mark(patch, scene, *id, GEOMETRY);
    }
    dialogs->route_pages = pages;
    uncover_presenters(dialogs, scene);
}

void hybrid_routes_release(struct hybrid_session *s) {
    struct u32_option group = s->dialogs->outgrown;
    if (group.some) {
        s->dialogs->outgrown = (struct u32_option){};
        core_engine_core_engine_set_modal_container_bounds(s->engine, group.value, 0, 0);
    }
}

static const struct hybrid_route_sheet *route_sheet(const struct hybrid_session *s, uint32_t page,
                                                    uint32_t generation) {
    EACH (sheet, s->dialogs->routes)
        if (sheet->page == page && sheet->generation == generation)
            return sheet;
    return nullptr;
}

struct bool_option hybrid_routes_resize(struct hybrid_session *s, uint32_t page, uint32_t generation,
                                        float width, float height) {
    const struct hybrid_route_sheet *sheet = route_sheet(s, page, generation);
    if (!sheet)
        return (struct bool_option){};
    enum verdict verdict =
        core_engine_core_engine_set_modal_container_bounds(s->engine, sheet->group, width, height);
    return (struct bool_option){true, verdict == VERDICT_ACCEPTED};
}

struct bool_option hybrid_routes_leave(struct hybrid_session *s, uint32_t page, uint32_t generation,
                                       bool whole, uint64_t now_ms) {
    const struct hybrid_route_sheet *sheet = route_sheet(s, page, generation);
    if (!sheet)
        return (struct bool_option){};
    struct hybrid_route_sheets routes = s->dialogs->routes;
    if (routes.at[routes.count - 1].page != page || !hybrid_no_dialogs(s))
        return (struct bool_option){true, false};
    bool guarded = core_engine_core_engine_back_top_is_guarded(s->engine);
    EACH (row, s->delta.snapshot.sides.entries) {
        const struct scene_entry *entry = &row->value.first;
        if (entry->modal_group == sheet->group && scene_entry_back_guarded(entry)) {
            guarded = true;
            break;
        }
    }
    if (!whole || guarded)
        return (struct bool_option){true, hybrid_back(s, now_ms, (struct u64_option){})};
    enum verdict verdict = core_engine_core_engine_dismiss_modal(s->engine, sheet->visit);
    hybrid_pump_loader(s, now_ms);
    return (struct bool_option){true, verdict == VERDICT_ACCEPTED};
}
#endif
