// sdui/host/src/scene_project.rs and slot_delta.rs
#include "../base/flags.h"
#if EXACT_SDUI
#include "scene.h"
#include "scene-turn.h"

static struct slice semantic_tag(enum sdui_node_kind kind) {
    static const char *const tags[] = {
        [SDUI_COLUMN] = "column", [SDUI_ROW] = "row", [SDUI_CARD] = "card",
        [SDUI_GRID] = "grid", [SDUI_TEXT] = "text", [SDUI_KPI] = "kpi",
        [SDUI_BUTTON] = "button", [SDUI_SLIDER] = "slider", [SDUI_SWITCH] = "switch",
        [SDUI_INPUT] = "input", [SDUI_SELECT] = "select", [SDUI_TABS] = "tabs",
        [SDUI_TABLE_VIEW] = "table", [SDUI_EACH] = "each", [SDUI_CHART] = "chart",
        [SDUI_MATH] = "math", [SDUI_DIAGRAM] = "diagram", [SDUI_PREVIEW_CARD] = "preview-card",
        [SDUI_COMPONENT_ISLAND] = "component-island", [SDUI_DEFERRED_SLOT] = "deferred-slot",
    };
    return slice_of(tags[kind]);
}

static struct slice present(struct slice s) {
    return s.at ? s : TEXT("");
}

static struct sdui_projected *project(const struct sdui_skeleton *skeleton, uint16_t idx) {
    const struct sdui_node *wire = &skeleton->nodes.at[idx];
    uint16_t rule = wire->style_rule;
    struct sdui_projected *n = NEW(struct sdui_projected);
    n->node_idx = idx;
    n->parent_idx = wire->parent;
    n->kind = wire->kind;
    if (rule && rule <= skeleton->style_presets.count)
        n->style = skeleton->style_presets.at[rule - 1].word;
    n->action = wire->action.kind;
    if (n->action == SDUI_LOCAL)
        n->assignment_count = wire->action.assignments.count;
    if (n->action == SDUI_SERVER_ACTION || wire->action.emit)
        n->action_name = present(wire->action.action_name);
    return n;
}

static void set_sink(struct sdui_projected *node, uint8_t sink, struct sdui_scalar scalar) {
    struct slice value = present(sdui_display(scalar));
    switch (sink) {
    case 0: node->text = value; break;
    case 1: node->label = value; break;
    case 2: node->value = value; break;
    case 3: node->placeholder = value; break;
    case 4: node->aria_label = value; break;
    case 5:
        if (!node->text.length)
            node->text = value;
        break;
    }
}

static void bind_cell(struct sdui_projected *n, const struct sdui_graph *graph, uint16_t idx) {
    n->bound_cell = (struct u16_option){true, idx};
    const struct sdui_scalar *v = sdui_cell_value(graph, idx);
    if (!v)
        return;
    if (!n->value.at)
        n->value = present(sdui_display(*v));
    if (v->kind == SDUI_NUMBER && isfinite(v->number))
        n->number_value = (struct f64_option){true, v->number};
    if (v->kind == SDUI_BOOL)
        n->bool_value = (struct bool_option){true, v->boolean};
}

static int32_t widget_attrs(struct sdui_projected *n, const struct sdui_graph *graph,
                            struct sdui_attr_list attrs, uint32_t *chart_index) {
    EACH(a, attrs) {
        switch (a->kind) {
        case SDUI_TEXT_SINK: {
            struct sdui_scalar value;
            int32_t error = sdui_eval(graph, &a->expr, &value);
            if (error)
                return error;
            set_sink(n, a->sink, value);
            break;
        }
        case SDUI_NUMERIC_PROP:
            switch (a->prop) {
            case 0: n->min = (struct f64_option){true, a->value}; break;
            case 1: n->max = (struct f64_option){true, a->value}; break;
            case 2: n->step = (struct f64_option){true, a->value}; break;
            }
            break;
        case SDUI_BINDING_CELL:
            bind_cell(n, graph, a->cell_idx);
            break;
        case SDUI_FORMAT_HINT:
            n->fmt = a->fmt;
            break;
        case SDUI_CHART_SPEC:
            n->chart = true;
            n->mark = a->mark;
            n->series_idx = a->series_idx;
            break;
        default:
            break;
        }
    }
    if (n->chart) {
        n->chart_index = (*chart_index)++;
        n->series_hash = sdui_series_hash(graph, n->series_idx);
    }
    return EXACT_SDUI_OK;
}

bool sdui_append_projected(struct sdui_projected_list *list, struct sdui_projected *node) {
    if (list->count == SDUI_REMOTE_LIMIT)
        return false;
    if (!list->pages)
        list->pages = NEW(struct sdui_pages);
    uint32_t page = list->count / SDUI_NODE_PAGE;
    if (!list->pages->at[page])
        list->pages->at[page] = NEW(struct sdui_node_page);
    node->semantic_tag = semantic_tag(node->kind);
    list->pages->at[page]->at[list->count++ % SDUI_NODE_PAGE] = node;
    return true;
}

int32_t sdui_build_widget(ExactSduiHost *host, const struct sdui_skeleton *skeleton,
                          const struct sdui_graph *graph, uint32_t arena_id,
                          uint32_t revision, struct sdui_scene *out) {
    struct sdui_node_list nodes = skeleton->nodes;
    struct sdui_scene next = {.arena_id = arena_id, .revision = revision, .sandboxed = true};
    bool *visible = nodes.count ? allocate(nodes.count * sizeof(bool)) : nullptr;
    uint32_t chart_index = 0;
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct sdui_node *wire = &nodes.at[i];
        if (wire->parent != UINT16_MAX && (wire->parent >= i || !visible[wire->parent]))
            continue;
        visible[i] = true;
        EACH(a, wire->attrs) {
            if (a->kind == SDUI_VISIBILITY) {
                struct sdui_scalar result;
                int32_t error = sdui_eval(graph, &a->expr, &result);
                if (error)
                    return error;
                visible[i] = sdui_as_bool(result);
            }
        }
        if (!visible[i])
            continue;
        struct sdui_projected *node = project(skeleton, i);
        int32_t error = widget_attrs(node, graph, wire->attrs, &chart_index);
        if (error)
            return error;
        if (!sdui_append_projected(&next.nodes, node))
            return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    }
    host->revision = revision;
    return sdui_commit_scene(host, sdui_last_scene(host, arena_id), next, out);
}

enum { SLOT_TEXT = 1, SLOT_LABEL };
uint8_t sdui_slot_field(uint8_t kind) {
    switch (kind) {
    case SDUI_TEXT:
    case SDUI_KPI:
    case SDUI_DEFERRED_SLOT:
        return SLOT_TEXT;
    case SDUI_BUTTON:
        return SLOT_LABEL;
    default:
        return 0;
    }
}

static void write_slot(struct sdui_projected *node, uint8_t field, struct sdui_scalar value) {
    if (field == SLOT_TEXT)
        node->text = present(sdui_display(value));
    if (field == SLOT_LABEL)
        node->label = present(sdui_display(value));
}

static void remote_attrs(struct sdui_projected *node, struct sdui_attr_list attrs,
                         const struct slice_set *components, const struct sdui_slots *slots) {
    const struct sdui_scalar *slot = sdui_slots_get(*slots, node->node_idx);
    uint8_t field = slot ? sdui_slot_field(node->kind) : 0;
    if (slot)
        write_slot(node, field, *slot);
    EACH(a, attrs) {
        if (a->kind == SDUI_TEXT_SINK && a->expr.kind == SDUI_LIT) {
            if (a->sink == 0 && (field == SLOT_TEXT || node->text.length))
                continue;
            if (a->sink == 1 && node->label.at)
                continue;
            if (a->sink < 5)
                set_sink(node, a->sink, a->expr.literal);
        } else if (a->kind == SDUI_ISLAND_REF && slice_set_has(*components, a->component_id)) {
            node->component_id = present(a->component_id);
            node->slot_name = present(a->slot_name);
        }
    }
}

int32_t sdui_build_remote(ExactSduiHost *host, const struct sdui_skeleton *skeleton,
                          const struct slice_set *components, const struct sdui_slots *slot_values,
                          uint32_t arena_id, uint32_t revision, const struct sdui_scene *prev,
                          struct sdui_scene *out) {
    enum { OWNED = 1, ACTIVE = 2, HIDDEN = 4 };
    struct sdui_node_list nodes = skeleton->nodes;
    struct sdui_scene next = {.arena_id = arena_id, .revision = revision};
    uint8_t *fallback = nodes.count ? allocate(nodes.count) : nullptr;
    EACH(wire, nodes) {
        if (wire->kind != SDUI_COMPONENT_ISLAND)
            continue;
        EACH(a, wire->attrs) {
            if (a->kind != SDUI_ISLAND_REF || a->fallback_node >= nodes.count)
                continue;
            fallback[a->fallback_node] |= OWNED;
            if (!slice_set_has(*components, a->component_id))
                fallback[a->fallback_node] |= ACTIVE;
        }
    }
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct sdui_node *wire = &nodes.at[i];
        if (fallback[i] == OWNED || (wire->parent < i && (fallback[wire->parent] & HIDDEN))) {
            fallback[i] |= HIDDEN;
            continue;
        }
        struct sdui_projected *node = project(skeleton, i);
        remote_attrs(node, wire->attrs, components, slot_values);
        if (!sdui_append_projected(&next.nodes, node))
            return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    }
    return sdui_commit_scene(host, prev, next, out);
}

static uint32_t projected_position(struct sdui_projected_list nodes, uint16_t idx) {
    uint32_t lo = 0, hi = nodes.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (sdui_node_at(nodes, mid)->node_idx < idx)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < nodes.count && sdui_node_at(nodes, lo)->node_idx == idx ? lo : NONE;
}

static struct sdui_projected *edit_node(struct sdui_projected_list *nodes,
                                         struct sdui_projected_list previous, uint32_t pos) {
    if (nodes->pages == previous.pages)
        nodes->pages = BOX(*previous.pages);
    uint32_t page = pos / SDUI_NODE_PAGE;
    struct sdui_node_page **row = &nodes->pages->at[page];
    if (*row == previous.pages->at[page])
        *row = BOX(**row);
    struct sdui_projected **entry = &(*row)->at[pos % SDUI_NODE_PAGE];
    if (*entry == sdui_node_at(previous, pos))
        *entry = BOX(**entry);
    return *entry;
}

int32_t sdui_patch_scene(ExactSduiHost *host, const struct sdui_scene *prev,
                         struct sdui_patch_list patches, uint32_t revision, struct sdui_scene *out) {
    if (!prev || prev->sandboxed)
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (patches.count > SDUI_MAX_SLOT_DELTA_PATCHES)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    struct sdui_scene next = *prev;
    next.revision = revision;
    next.patch_base = prev->revision;
    next.changed = (struct u32_set){};
    EACH(p, patches) {
        uint32_t pos = projected_position(next.nodes, p->cell_idx);
        if (pos == NONE)
            continue; // Hidden fallback. The remote keeps the value for the next full projection.
        u32_set_add(&next.changed, pos);
        struct sdui_projected *node = edit_node(&next.nodes, prev->nodes, pos);
        uint8_t field = sdui_slot_field(node->kind);
        if (!field)
            return EXACT_SDUI_ERR_INVALID_DATA;
        write_slot(node, field, p->value);
    }
    int32_t error = sdui_commit_scene(host, prev, next, out);
    if (error)
        return error;
    // A push chunk can contain several deltas. Readers advance from the last
    // published revision, even if the last delta restores an earlier value.
    const struct sdui_scene *published = sdui_last_scene(host, prev->arena_id);
    if (published && prev->patch_base && published->revision == prev->patch_base) {
        out->patch_base = prev->patch_base;
        EACH(pos, prev->changed)
            u32_set_add(&out->changed, *pos);
    }
    return EXACT_SDUI_OK;
}

void sdui_replace(struct sdui_recorded *rec, struct sdui_scene *scene) {
    rec->prev = rec->cur;
    rec->cur = scene;
}
#endif
