// sdui/host/src/scene_project.rs and engine/core/src/sub_arena.rs
#include "../base/flags.h"
#if EXACT_SDUI
#include "scene-turn.h"
#include "../core/core.h"

struct scene_turn {
    const struct sdui_scene *prev;
    struct sdui_scene *next;
    size_t byte_limit;
    uint32_t sandboxed_slots;
};

static uint32_t role(enum sdui_node_kind kind) {
    switch (kind) {
    case SDUI_TEXT:
    case SDUI_KPI: return 2;
    case SDUI_BUTTON: return 3;
    case SDUI_SLIDER: return 4;
    case SDUI_SWITCH: return 5;
    case SDUI_INPUT: return 6;
    case SDUI_SELECT: return 7;
    case SDUI_TABS: return 8;
    case SDUI_TABLE_VIEW: return 9;
    case SDUI_CHART:
    case SDUI_MATH:
    case SDUI_DIAGRAM: return 10;
    default: return 1;
    }
}

static struct slice primary_text(const struct sdui_projected *n) {
    return n->text.length ? n->text : n->label.at ? n->label : n->value;
}

static struct slice label(const struct sdui_projected *n) {
    return n->label.at ? n->label : n->aria_label;
}

static size_t usage(const struct sdui_projected *n) {
    size_t digits = 1;
    for (uint16_t index = n->node_idx; index >= 10; index /= 10)
        digits++;
    return primary_text(n).length + n->semantic_tag.length + 4 + digits
           + label(n).length + n->value.length + n->placeholder.length;
}

static bool exceeded(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_BUDGET_EXCEEDED};
    return false;
}

static bool charge(struct scene_turn *scope, struct slice old, struct slice value, struct core_fault *error) {
    size_t bytes = scope->next->bytes - old.length + value.length;
    if (bytes > scope->byte_limit)
        return exceeded(error);
    scope->next->bytes = bytes;
    return true;
}

static bool property(struct scene_turn *scope, struct core_turn *turn, struct slot_id slot,
                     enum string_property kind, struct slice old, struct slice value,
                     struct core_fault *error) {
    if (!!old.at == !!value.at && slice_equal(old, value))
        return true;
    TRY(charge(scope, old, value, error));
    if (!value.at)
        return core_turn_clear_string_property(turn, slot, kind, error);
    return core_turn_set_string_property(turn, slot, kind, value, error);
}

static bool write_node(struct scene_turn *scope, struct core_turn *turn, const struct sdui_projected *old,
                       struct sdui_projected *node, struct core_fault *error) {
    struct slot_id slot = {};
    struct slice primary = primary_text(node);
    if (old) {
        slot = (struct slot_id){old->slot, old->generation};
        if (!slice_equal(primary_text(old), primary)) {
            TRY(charge(scope, primary_text(old), primary, error));
            TRY(core_turn_set_text(turn, slot, primary, error));
        }
    } else {
        // Removed slots stay charged against the host until its reader acknowledges them.
        if (scope->next->sandboxed && scope->sandboxed_slots++ >= 8192)
            return exceeded(error);
        TRY(charge(scope, (struct slice){}, primary, error));
        TRY(core_turn_create_text(turn, primary, &slot, error));
    }
    node->slot = slot.slot;
    node->generation = slot.generation;
    if (!old || old->kind != node->kind) {
        TRY(property(scope, turn, slot, STRING_PROPERTY_SEMANTIC_TAG,
                     old ? old->semantic_tag : (struct slice){}, node->semantic_tag, error));
        struct slice id = format("x3n-{}", node->node_idx);
        if (!old)
            TRY(charge(scope, (struct slice){}, id, error));
        TRY(core_turn_set_string_property(turn, slot, STRING_PROPERTY_ID, id, error));
        if (old)
            TRY(core_turn_set_role(turn, slot, (struct u32_option){true, role(node->kind)}, error));
    }
    const struct sdui_projected empty = {};
    const struct sdui_projected *prior = old ? old : &empty;
    TRY(property(scope, turn, slot, STRING_PROPERTY_LABEL, label(prior), label(node), error));
    TRY(property(scope, turn, slot, STRING_PROPERTY_VALUE, prior->value, node->value, error));
    TRY(property(scope, turn, slot, STRING_PROPERTY_PLACEHOLDER, prior->placeholder, node->placeholder, error));
    if (!old)
        TRY(core_turn_set_role(turn, slot, (struct u32_option){true, role(node->kind)}, error));
    return true;
}

static bool stage_remove(void *context, struct core_session *session, struct core_fault *error) {
    const struct sdui_projected *node = context;
    // SDUI slots are independent text leaves, outside keyed collections and windows.
    struct journal_write write = {.kind = JOURNAL_WRITE_REMOVE, .remove = {node->slot, node->generation}};
    return core_session_stage(session, write, error);
}

static bool evict(void *context, struct core_turn *turn, struct core_fault *error) {
    const struct sdui_scene *scene = context;
    EACH_BACK(index, scene->slot_order) {
        TRY(core_turn_stage_unit(turn, stage_remove, sdui_node_at(scene->nodes, *index), error));
    }
    return true;
}

int32_t sdui_evict_scene(ExactSduiHost *host, const struct sdui_scene *scene) {
    if (!scene || !scene->nodes.count)
        return EXACT_SDUI_OK;
    struct core_verdict verdict;
    if (!core_session_turn_unit(host->session, evict, (void *)scene, &verdict))
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    return EXACT_SDUI_OK;
}

static bool project_turn(void *context, struct core_turn *turn, struct core_fault *error) {
    struct scene_turn *scope = context;
    struct sdui_scene *next = scope->next;
    const struct sdui_scene *prev = scope->prev;
    if (next->patch_base) {
        EACH(pos, next->changed) {
            TRY(write_node(scope, turn, sdui_node_at(prev->nodes, *pos), sdui_node_at(next->nodes, *pos), error));
        }
        return true;
    }

    // Projection order is by node index. The arena evicts in reverse allocation order,
    // exchanging each removed slot with the last slot as it goes.
    struct sdui_projected_list old = prev ? prev->nodes : (struct sdui_projected_list){};
    uint32_t *positions = old.count ? allocate(old.count * sizeof *positions) : nullptr;
    if (old.count) {
        next->slot_order = COPY(prev->slot_order);
        for (uint32_t i = 0; i < old.count; i++)
            positions[next->slot_order.at[i]] = i;
        next->bytes = prev->bytes;
    }
    uint32_t cursor = 0;
    for (uint32_t i = 0; i < old.count; i++) {
        struct sdui_projected *node = sdui_node_at(old, i);
        while (cursor < next->nodes.count && sdui_node_at(next->nodes, cursor)->node_idx < node->node_idx)
            cursor++;
        if (cursor < next->nodes.count && sdui_node_at(next->nodes, cursor)->node_idx == node->node_idx)
            continue;
        TRY(core_turn_stage_unit(turn, stage_remove, node, error));
        next->bytes -= usage(node);
        uint32_t moved = next->slot_order.at[--next->slot_order.count];
        next->slot_order.at[positions[i]] = moved;
        positions[moved] = positions[i];
    }

    cursor = 0;
    for (uint32_t i = 0; i < next->nodes.count; i++) {
        struct sdui_projected *node = sdui_node_at(next->nodes, i);
        while (cursor < old.count && sdui_node_at(old, cursor)->node_idx < node->node_idx)
            cursor++;
        bool reuse = cursor < old.count && sdui_node_at(old, cursor)->node_idx == node->node_idx;
        TRY(write_node(scope, turn, reuse ? sdui_node_at(old, cursor) : nullptr, node, error));
        if (reuse)
            next->slot_order.at[positions[cursor]] = i;
        else
            PUSH(&next->slot_order, i);
    }
    return true;
}

int32_t sdui_commit_scene(ExactSduiHost *host, const struct sdui_scene *prev,
                          struct sdui_scene next, struct sdui_scene *out) {
    if (prev && (prev->arena_id != next.arena_id || prev->sandboxed != next.sandboxed
                 || prev->slot_order.count != prev->nodes.count))
        return EXACT_SDUI_ERR_PROFILE_MISMATCH;
    if (!next.arena_id || next.nodes.count > (next.sandboxed ? SDUI_WIDGET_LIMIT : SDUI_REMOTE_LIMIT))
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    struct scene_turn scope = {prev, &next, next.sandboxed ? 262144 : 2097152, host->sandboxed_slots};
    struct core_verdict verdict;
    if (!core_session_turn_unit(host->session, project_turn, &scope, &verdict))
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    *out = next;
    return EXACT_SDUI_OK;
}
#endif
