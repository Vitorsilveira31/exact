// exact-plan/out/format.rs
#include "../plan.h"

// The little-endian number of four bytes at `at` in a row.
static uint32_t row_u32_le(struct u8_list bytes, uint32_t at) {
    return (uint32_t)bytes.at[at] | (uint32_t)bytes.at[at + 1] << 8 | (uint32_t)bytes.at[at + 2] << 16
           | (uint32_t)bytes.at[at + 3] << 24;
}

// The little-endian number of two bytes at `at` in a row.
static uint16_t row_u16_le(struct u8_list bytes, uint32_t at) {
    return (uint16_t)(bytes.at[at] | bytes.at[at + 1] << 8);
}

// format.rs:2998-3006
struct nodes_row nodes_row_read(struct u8_list bytes) {
    uint32_t parent = row_u32_le(bytes, 1), arm = row_u32_le(bytes, 5), surface = row_u32_le(bytes, 29);
    return (struct nodes_row){
        .node_type = bytes.at[0],
        .parent = {parent != UINT32_MAX, parent},
        .arm = {arm != UINT32_MAX, arm},
        .order = row_u32_le(bytes, 9),
        .bindings = {row_u32_le(bytes, 13), row_u32_le(bytes, 17)},
        .handlers = {row_u32_le(bytes, 21), row_u32_le(bytes, 25)},
        .surface = {surface != UINT32_MAX, surface},
    };
}

// format.rs:3054-3059
struct bindings_row bindings_row_read(struct u8_list bytes) {
    struct binding_kind_option kind = binding_kind_from_wire(bytes.at[0]);
    return (struct bindings_row){
        .kind = kind.some ? kind.value : BINDING_KIND_ALL.at[0],
        .id = row_u16_le(bytes, 1),
        .expr = {row_u32_le(bytes, 3), row_u32_le(bytes, 7)},
        .written = bytes.at[11] == 1,
    };
}

// format.rs:4367-4450
struct slice_size_pair_x82 plan_section_counts(const struct plan *self) {
    return (struct slice_size_pair_x82){
        {{TEXT("table.types"), self->types.count},
         {TEXT("table.fields"), self->fields.count},
         {TEXT("table.faces"), self->faces.count},
         {TEXT("table.families"), self->families.count},
         {TEXT("table.stacks"), self->stacks.count},
         {TEXT("table.stack_members"), self->stack_members.count},
         {TEXT("table.slots"), self->slots.count},
         {TEXT("table.derives"), self->derives.count},
         {TEXT("table.resources"), self->resources.count},
         {TEXT("table.mutations"), self->mutations.count},
         {TEXT("table.mutation_refreshes"), self->mutation_refreshes.count},
         {TEXT("table.args"), self->args.count},
         {TEXT("table.sources"), self->sources.count},
         {TEXT("table.modules"), self->modules.count},
         {TEXT("table.fetch_parts"), self->fetch_parts.count},
         {TEXT("table.fetches"), self->fetches.count},
         {TEXT("table.module_events"), self->module_events.count},
         {TEXT("table.tools"), self->tools.count},
         {TEXT("table.source_params"), self->source_params.count},
         {TEXT("table.actions"), self->actions.count},
         {TEXT("table.params"), self->params.count},
         {TEXT("table.writes"), self->writes.count},
         {TEXT("table.timers"), self->timers.count},
         {TEXT("table.sequences"), self->sequences.count},
         {TEXT("table.regions"), self->regions.count},
         {TEXT("table.arms"), self->arms.count},
         {TEXT("table.surface_args"), self->surface_args.count},
         {TEXT("table.surfaces"), self->surfaces.count},
         {TEXT("table.nodes"), self->nodes.count},
         {TEXT("table.activity_slots"), self->activity_slots.count},
         {TEXT("table.bindings"), self->bindings.count},
         {TEXT("table.looks"), self->looks.count},
         {TEXT("table.handlers"), self->handlers.count},
         {TEXT("table.routes"), self->routes.count},
         {TEXT("table.keyframes"), self->keyframes.count},
         {TEXT("table.sounds"), self->sounds.count},
         {TEXT("table.profiles"), self->profiles.count},
         {TEXT("table.theme"), self->theme.count},
         {TEXT("table.theme_slices"), self->theme_slices.count},
         {TEXT("table.axes"), self->axes.count},
         {TEXT("table.icons"), self->icons.count},
         {TEXT("table.hatches"), self->hatches.count},
         {TEXT("table.views"), self->views.count},
         {TEXT("table.texts"), self->texts.count},
         {TEXT("table.locales"), self->locales.count},
         {TEXT("table.query_params"), self->query_params.count},
         {TEXT("table.list_maxima"), self->list_maxima.count},
         {TEXT("table.component_defs"), self->component_defs.count},
         {TEXT("table.component_uses"), self->component_uses.count},
         {TEXT("table.route_params"), self->route_params.count},
         {TEXT("table.redirects"), self->redirects.count},
         {TEXT("table.route_guards"), self->route_guards.count},
         {TEXT("table.route_splits"), self->route_splits.count},
         {TEXT("table.route_windows"), self->route_windows.count},
         {TEXT("table.component_def_frames"), self->component_def_frames.count},
         {TEXT("table.component_use_actions"), self->component_use_actions.count},
         {TEXT("table.component_use_frames"), self->component_use_frames.count},
         {TEXT("table.component_slots"), self->component_slots.count},
         {TEXT("table.route_inspectors"), self->route_inspectors.count},
         {TEXT("table.resource_pages"), self->resource_pages.count},
         {TEXT("table.mutation_failures"), self->mutation_failures.count},
         {TEXT("table.timer_delays"), self->timer_delays.count},
         {TEXT("table.route_sheet_sizes"), self->route_sheet_sizes.count},
         {TEXT("table.route_sheet_options"), self->route_sheet_options.count},
         {TEXT("table.refusals"), self->refusals.count},
         {TEXT("table.component_def_timers"), self->component_def_timers.count},
         {TEXT("table.field_defaults"), self->field_defaults.count},
         {TEXT("table.visit_inputs"), self->visit_inputs.count},
         {TEXT("table.page_targets"), self->page_targets.count},
         {TEXT("table.functions"), self->functions.count},
         {TEXT("table.route_form_widths"), self->route_form_widths.count},
         {TEXT("table.lives"), self->lives.count},
         {TEXT("table.time_zones"), self->time_zones.count},
         {TEXT("table.timeouts"), self->timeouts.count},
         {TEXT("table.scalar_counts"), self->scalar_counts.count},
         {TEXT("table.date_styles"), self->date_styles.count},
         {TEXT("table.send_keys"), self->send_keys.count},
         {TEXT("table.route_results"), self->route_results.count},
         {TEXT("table.dials"), self->dials.count},
         {TEXT("pool.strings"), self->strings.count},
         {TEXT("pool.code"), self->code.count},
         {TEXT("pool.data"), self->data.count}}};
}
