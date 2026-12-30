// engine/core-engine/src/draw_resources.rs
#include "draw-resources.h"
#if EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW

// engine/core-plan/src/queries.rs. A surface that observes pending state can draw
// before the call settles. Follow each derived expression only once.
static struct slice_set surface_resource_reads(const struct plan *plan, struct surface_args_range args) {
    struct u32_set reads = {}, observes_pending = {}, derives = {};
    struct plan_code_list bodies = {};
    for (uint32_t i = 0; i < args.len; i++)
        PUSH(&bodies, plan_surface_arg(plan, args.start + i)->expr);
    while (bodies.count) {
        struct plan_code body = *POP(&bodies);
        struct u8_list bytes = plan_read_code_at(plan, body).first;
        EACH (ins, code_scan_instructions(bytes)) {
            uint32_t at = (uint32_t)ins->args.at[0];
            switch (ins->op) {
            case OPCODE_LOAD_DERIVE:
                if (at < plan->derives.count && u32_set_add(&derives, at))
                    PUSH(&bodies, plan->derives.at[at].body);
                break;
            case OPCODE_LOAD_RESOURCE:
                u32_set_add(&reads, at);
                break;
            case OPCODE_PENDING_RESOURCE:
            case OPCODE_CURRENT_RESOURCE:
                u32_set_add(&observes_pending, at);
                break;
            default:
                break;
            }
        }
    }
    struct slice_set names = {};
    EACH (index, reads) {
        if (*index >= plan->resources.count || u32_set_has(observes_pending, *index))
            continue;
        const struct resources_row *row = plan_resource(plan, *index);
        if (!plan_resource_each(plan, row).some)
            slice_set_add(&names, plan_str(plan, row->name));
    }
    return names;
}

struct draw_resources_resources draw_resources_new(const struct plan *plan, struct slice_list drawers) {
    struct draw_resources_resources result = {};
    EACH (surface, plan->surfaces) {
        struct slice name = plan_str(plan, surface->name);
        if (!slice_list_has(drawers, name))
            continue;
        struct slice_set reads = surface_resource_reads(plan, surface->args);
        bool fresh;
        struct slice_set *kept = slice_slice_set_map_entry(&result.drawers, name, &fresh);
        if (fresh)
            *kept = reads;
        else
            RETAIN(item, kept, slice_set_has(reads, *item));
    }
    EACH (entry, result.drawers) {
        EACH (name, entry->value)
            slice_draw_resources_resource_map_entry(&result.resources, *name, nullptr);
    }
    return result;
}

void draw_resources_issued(struct draw_resources_resources *self, uint64_t ticket, struct slice target) {
    struct draw_resources_resource *resource = slice_draw_resources_resource_map_get(self->resources, target);
    if (!resource)
        return;
    if (self->issued == UINT64_MAX)
        UNREACHABLE("Canvas resource stamps exhausted");
    resource->stamp = ++self->issued;
    resource->pending++;
    u64_slice_map_put(&self->tickets, ticket, slice_copy(target));
}

void draw_resources_settled(struct draw_resources_resources *self, uint64_t ticket) {
    struct slice name;
    if (!u64_slice_map_remove(&self->tickets, ticket, &name))
        return;
    struct draw_resources_resource *resource = slice_draw_resources_resource_map_get(self->resources, name);
    if (!resource)
        return;
    if (resource->pending)
        resource->pending--;
    if (!resource->pending)
        slice_set_add(&self->ready, name);
}

struct u64_slice_option_pair draw_resources_status(const struct draw_resources_resources *self,
                                                   struct slice drawer) {
    struct u64_slice_option_pair result = {};
    const struct slice_set *names = slice_slice_set_map_get(self->drawers, drawer);
    if (!names)
        return result;
    EACH (name, *names) {
        const struct draw_resources_resource *resource =
            slice_draw_resources_resource_map_get(self->resources, *name);
        if (resource->stamp > result.first)
            result.first = resource->stamp;
        if (resource->pending && !result.second.some)
            result.second = (struct slice_option){true, *name};
    }
    return result;
}
#endif
