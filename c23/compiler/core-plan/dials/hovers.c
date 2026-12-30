// engine/core-plan/src/dials/hovers.rs
#include "../core-plan.h"

// The places (parent, arm) where each arm's content sits: the bodies of component uses, and the slots that a use
// fills.
LIST(hovers_places, struct u32_option_u32_option_pair);
MAP(hovers_outer, uint32_t, struct hovers_places, u32_order);

struct u32_u32_list_map hovers_inside(const struct plan *p);

// A declaration that sets its own text colour, in a look or in its bindings, stops the inherited colour.
static bool hovers_writes(const struct plan *p, struct u32_u8_map inks, uint32_t id) {
    if (u32_u8_map_has(inks, id))
        return true;
    struct nodes_row node = plan_node(p, id);
    for (uint32_t b = node.bindings.start; b < node.bindings.start + node.bindings.len; b++) {
        if (bindings_row_is_style(plan_binding(p, b), GENERATED_STYLE_ID_TEXT_COLOR))
            return true;
    }
    return false;
}

#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
// Each declaration with the dials that its look reads. A text colour also reaches what is inside the element and
// has none of its own.
// hovers.rs:12-46
struct u32_u8_map hovers_of(const struct plan *p, const struct looks *looks) {
    struct u32_u8_map reads = {};
    struct u32_u8_map inks = {};
    EACH (d, looks_dials(looks)) {
        if (d->second)
            u32_u8_map_put(&reads, d->first, d->second);
        if (!d->third.some)
            continue;
        const struct theme_row *row = nullptr;
        if (d->third.value.kind == VALUE_STYLE_VALUE_MODE_COLOR && d->third.value.mode_color.first) {
            uint16_t at = d->third.value.mode_color.first - 1;
            if (at < p->theme.count)
                row = &p->theme.at[at];
        }
        u32_u8_map_put(&inks, d->first, row ? core_plan_modes_dialled(p, row) : 0);
    }
    bool lit = false;
    EACH (e, inks)
        lit |= e->value != 0;
    if (!lit)
        return reads;

    struct u32_u32_list_map inside = hovers_inside(p);
    EACH (e, inks) {
        if (!e->value)
            continue;
        struct u32_set seen = {};
        u32_set_add(&seen, e->key);
        struct u32_list pending = {};
        PUSH(&pending, e->key);
        while (pending.count) {
            uint32_t id = *POP(&pending);
            *u32_u8_map_entry(&reads, id, nullptr) |= e->value;
            struct u32_list *inner = u32_u32_list_map_get(inside, id);
            if (inner) {
                EACH (x, *inner) {
                    if (!hovers_writes(p, inks, *x) && u32_set_add(&seen, *x))
                        PUSH(&pending, *x);
                }
            }
        }
    }
    return reads;
}

// The declarations directly inside each one, in any mount of them. A component's outermost box is inside each
// element that uses it, and what fills a slot is inside the element around the slot.
// hovers.rs:50-83
struct u32_u32_list_map hovers_inside(const struct plan *p) {
    struct hovers_outer outer = {};
    EACH (site, p->component_uses) {
        uint32_t body = plan_component_def(p, site->def)->arm;
        struct hovers_places *places = hovers_outer_entry(&outer, body, nullptr);
        PUSH(places, {site->parent, site->arm});
    }
    EACH (frame, p->component_use_frames) {
        if (!frame->slot_arm.some)
            continue;
        uint32_t def = plan_component_use(p, frame->use_id)->def;
        struct hovers_places *places = hovers_outer_entry(&outer, frame->slot_arm.value, nullptr);
        EACH (slot, p->component_slots) {
            if (slot->def == def)
                PUSH(places, {slot->parent, slot->arm});
        }
    }

    struct u32_u32_list_map inside = {};
    for (uint32_t id = 0; id < p->nodes.count; id++) {
        struct nodes_row node = plan_node(p, id);
        struct u32_set seen = {};
        struct hovers_places pending = {};
        PUSH(&pending, {node.parent, node.arm});
        while (pending.count) {
            struct u32_option_u32_option_pair top = *POP(&pending);
            if (top.first.some) {
                struct u32_list *parents = u32_u32_list_map_entry(&inside, top.first.value, nullptr);
                PUSH(parents, id);
            } else if (top.second.some && u32_set_add(&seen, top.second.value)) {
                struct hovers_places *places = hovers_outer_get(outer, top.second.value);
                if (places) {
                    EXTEND(&pending, *places);
                } else {
                    const struct regions_row *region = plan_region(p, plan_arm(p, top.second.value)->region);
                    PUSH(&pending, {region->parent, region->arm});
                }
            }
        }
    }
    return inside;
}
#endif
