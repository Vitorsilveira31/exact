// Copies, equality and order of the types of core-engine.h.
#include "core-engine.h"

struct data_capability data_capability_clone(const struct data_capability *x) {
    return *x;
}
bool data_capability_equal(const struct data_capability *a, const struct data_capability *b) {
    return core_data_capability_equal(&a->record, &b->record) && capability_info_equal(&a->info, &b->info) && reply_stamp_equal(a->stamp, b->stamp);
}
int data_capability_compare(const struct data_capability *a, const struct data_capability *b) {
    int order = core_data_capability_compare(&a->record, &b->record);
    if (!order) order = capability_info_compare(&a->info, &b->info);
    return order ? order : reply_stamp_compare(a->stamp, b->stamp);
}
struct api_work_data_capability api_work_data_capability_clone(const struct api_work_data_capability *x) {
    struct api_work_data_capability copy = *x;
    copy.headers = slice_slice_pair_list_clone(copy.headers);
    copy.body = u8_list_clone(copy.body);
    return copy;
}
bool api_work_data_capability_equal(const struct api_work_data_capability *a, const struct api_work_data_capability *b) {
    return data_capability_equal(&a->capability, &b->capability) && slice_equal(a->target, b->target) && slice_equal(a->method, b->method) && slice_equal(a->url, b->url) && slice_slice_pair_list_equal(a->headers, b->headers) && u8_list_equal(a->body, b->body) && a->forced == b->forced && a->cacheable == b->cacheable;
}
int api_work_data_capability_compare(const struct api_work_data_capability *a, const struct api_work_data_capability *b) {
    int order = data_capability_compare(&a->capability, &b->capability);
    if (!order) order = slice_compare(a->target, b->target);
    if (!order) order = slice_compare(a->method, b->method);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_slice_pair_list_compare(a->headers, b->headers);
    if (!order) order = u8_list_compare(a->body, b->body);
    if (!order) order = (a->forced > b->forced) - (a->forced < b->forced);
    return order ? order : (a->cacheable > b->cacheable) - (a->cacheable < b->cacheable);
}
struct api_call_data_capability api_call_data_capability_clone(const struct api_call_data_capability *x) {
    struct api_call_data_capability copy = *x;
    copy.args = u8_list_clone(copy.args);
    return copy;
}
bool api_call_data_capability_equal(const struct api_call_data_capability *a, const struct api_call_data_capability *b) {
    return data_capability_equal(&a->capability, &b->capability) && slice_equal(a->target, b->target) && slice_equal(a->source, b->source) && u8_list_equal(a->args, b->args);
}
int api_call_data_capability_compare(const struct api_call_data_capability *a, const struct api_call_data_capability *b) {
    int order = data_capability_compare(&a->capability, &b->capability);
    if (!order) order = slice_compare(a->target, b->target);
    if (!order) order = slice_compare(a->source, b->source);
    return order ? order : u8_list_compare(a->args, b->args);
}
struct drawing_door drawing_door_clone(const struct drawing_door *x) {
    struct drawing_door copy = *x;
    switch (copy.kind) {
    case DRAWING_DOOR_ORDINARY:
        copy.ordinary.second = draw_stamp_clone(&copy.ordinary.second);
        break;
    case DRAWING_DOOR_DRAW:
        copy.draw = draw_identity_clone(&copy.draw);
        break;
    default:
        break;
    }
    return copy;
}
bool drawing_door_equal(const struct drawing_door *a, const struct drawing_door *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DRAWING_DOOR_ORDINARY:
        return data_capability_equal(&a->ordinary.first, &b->ordinary.first) && draw_stamp_equal(&a->ordinary.second, &b->ordinary.second);
    case DRAWING_DOOR_DRAW:
        return draw_identity_equal(&a->draw, &b->draw);
    default:
        return true;
    }
}
int drawing_door_compare(const struct drawing_door *a, const struct drawing_door *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DRAWING_DOOR_ORDINARY: {
        int order = data_capability_compare(&a->ordinary.first, &b->ordinary.first);
        return order ? order : draw_stamp_compare(&a->ordinary.second, &b->ordinary.second);
    }
    case DRAWING_DOOR_DRAW: {
        return draw_identity_compare(&a->draw, &b->draw);
    }
    default:
        return 0;
    }
}
struct drawing_capability drawing_capability_clone(const struct drawing_capability *x) {
    struct drawing_capability copy = *x;
    copy.value = drawing_door_clone(&copy.value);
    return copy;
}
bool drawing_capability_equal(const struct drawing_capability *a, const struct drawing_capability *b) {
    return drawing_door_equal(&a->value, &b->value);
}
int drawing_capability_compare(const struct drawing_capability *a, const struct drawing_capability *b) {
    return drawing_door_compare(&a->value, &b->value);
}
struct api_call_drawing_capability api_call_drawing_capability_clone(const struct api_call_drawing_capability *x) {
    struct api_call_drawing_capability copy = *x;
    copy.capability = drawing_capability_clone(&copy.capability);
    copy.args = u8_list_clone(copy.args);
    return copy;
}
bool api_call_drawing_capability_equal(const struct api_call_drawing_capability *a, const struct api_call_drawing_capability *b) {
    return drawing_capability_equal(&a->capability, &b->capability) && slice_equal(a->target, b->target) && slice_equal(a->source, b->source) && u8_list_equal(a->args, b->args);
}
int api_call_drawing_capability_compare(const struct api_call_drawing_capability *a, const struct api_call_drawing_capability *b) {
    int order = drawing_capability_compare(&a->capability, &b->capability);
    if (!order) order = slice_compare(a->target, b->target);
    if (!order) order = slice_compare(a->source, b->source);
    return order ? order : u8_list_compare(a->args, b->args);
}
struct window_waker window_waker_clone(const struct window_waker *x) {
    return *x;
}
bool window_waker_equal(const struct window_waker *a, const struct window_waker *b) {
    return a->closed == b->closed && a->wake == b->wake;
}
int window_waker_compare(const struct window_waker *a, const struct window_waker *b) {
    int order = (a->closed > b->closed) - (a->closed < b->closed);
    return order ? order : 0;
}
struct auth_fence auth_fence_clone(const struct auth_fence *x) {
    return *x;
}
bool auth_fence_equal(const struct auth_fence *a, const struct auth_fence *b) {
    return a->epoch == b->epoch && slice_equal(a->url, b->url);
}
int auth_fence_compare(const struct auth_fence *a, const struct auth_fence *b) {
    int order = (a->epoch > b->epoch) - (a->epoch < b->epoch);
    return order ? order : slice_compare(a->url, b->url);
}
struct window_registration window_registration_clone(const struct window_registration *x) {
    struct window_registration copy = *x;
    copy.waker = SHARE(copy.waker);
    return copy;
}
bool window_registration_equal(const struct window_registration *a, const struct window_registration *b) {
    return slice_option_equal(a->target_id, b->target_id) && (a->waker == b->waker || (a->waker && b->waker && window_waker_equal(a->waker, b->waker)));
}
int window_registration_compare(const struct window_registration *a, const struct window_registration *b) {
    int order = slice_option_compare(a->target_id, b->target_id);
    return order ? order : (!a->waker || !b->waker ? !!a->waker - !!b->waker : window_waker_compare(a->waker, b->waker));
}
struct u64_window_registration_map u64_window_registration_map_clone(struct u64_window_registration_map x) {
    struct u64_window_registration_map copy = COPY(x);
    EACH (item, copy) {
        item->value = window_registration_clone(&item->value);
    }
    return copy;
}
bool u64_window_registration_map_equal(struct u64_window_registration_map a, struct u64_window_registration_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && window_registration_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_window_registration_map_compare(struct u64_window_registration_map a, struct u64_window_registration_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = window_registration_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct saves saves_clone(const struct saves *x) {
    struct saves copy = *x;
    copy.last = u32_u64_u64_pair_map_clone(copy.last);
    return copy;
}
bool saves_equal(const struct saves *a, const struct saves *b) {
    return a->epoch == b->epoch && u32_u64_u64_pair_map_equal(a->last, b->last);
}
int saves_compare(const struct saves *a, const struct saves *b) {
    int order = (a->epoch > b->epoch) - (a->epoch < b->epoch);
    return order ? order : u32_u64_u64_pair_map_compare(a->last, b->last);
}
struct exact_app exact_app_clone(const struct exact_app *x) {
    struct exact_app copy = *x;
    copy.input = plan_input_clone(&copy.input);
    copy.windows = u64_window_registration_map_clone(copy.windows);
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    copy.saves = saves_clone(&copy.saves);
#endif
    return copy;
}
bool exact_app_equal(const struct exact_app *a, const struct exact_app *b) {
    return plan_input_equal(&a->input, &b->input)
        && a->auth_epoch == b->auth_epoch
        && a->resets == b->resets
        && a->app_scheme == b->app_scheme
        && auth_fence_equal(&a->fence, &b->fence)
        && u64_window_registration_map_equal(a->windows, b->windows)
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
        && saves_equal(&a->saves, &b->saves)
#endif
        ;
}
int exact_app_compare(const struct exact_app *a, const struct exact_app *b) {
    int order = 0;
    if (!order) order = plan_input_compare(&a->input, &b->input);
    if (!order) order = (a->auth_epoch > b->auth_epoch) - (a->auth_epoch < b->auth_epoch);
    if (!order) order = (a->resets > b->resets) - (a->resets < b->resets);
    if (!order) order = (a->app_scheme > b->app_scheme) - (a->app_scheme < b->app_scheme);
    if (!order) order = auth_fence_compare(&a->fence, &b->fence);
    if (!order) order = u64_window_registration_map_compare(a->windows, b->windows);
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    if (!order) order = saves_compare(&a->saves, &b->saves);
#endif
    return order;
}
struct nav_snapshot nav_snapshot_clone(const struct nav_snapshot *x) {
    struct nav_snapshot copy = *x;
    copy.router = router_clone(&copy.router);
    return copy;
}
bool nav_snapshot_equal(const struct nav_snapshot *a, const struct nav_snapshot *b) {
    return a->schema_version == b->schema_version && a->plan_route_digest == b->plan_route_digest && a->auth_epoch == b->auth_epoch && router_equal(&a->router, &b->router);
}
int nav_snapshot_compare(const struct nav_snapshot *a, const struct nav_snapshot *b) {
    int order = (a->schema_version > b->schema_version) - (a->schema_version < b->schema_version);
    if (!order) order = (a->plan_route_digest > b->plan_route_digest) - (a->plan_route_digest < b->plan_route_digest);
    if (!order) order = (a->auth_epoch > b->auth_epoch) - (a->auth_epoch < b->auth_epoch);
    return order ? order : router_compare(&a->router, &b->router);
}
struct bar_node bar_node_clone(const struct bar_node *x) {
    return *x;
}
bool bar_node_equal(const struct bar_node *a, const struct bar_node *b) {
    return a->facts == b->facts && slice_option_equal(a->role, b->role) && slice_option_equal(a->bar, b->bar) && a->disabled == b->disabled && a->node_type == b->node_type && a->search_control == b->search_control && a->scopes_on_entry == b->scopes_on_entry && a->button_role == b->button_role;
}
int bar_node_compare(const struct bar_node *a, const struct bar_node *b) {
    int order = (a->facts > b->facts) - (a->facts < b->facts);
    if (!order) order = slice_option_compare(a->role, b->role);
    if (!order) order = slice_option_compare(a->bar, b->bar);
    if (!order) order = (a->disabled > b->disabled) - (a->disabled < b->disabled);
    if (!order) order = (a->node_type > b->node_type) - (a->node_type < b->node_type);
    if (!order) order = (a->search_control > b->search_control) - (a->search_control < b->search_control);
    if (!order) order = (a->scopes_on_entry > b->scopes_on_entry) - (a->scopes_on_entry < b->scopes_on_entry);
    return order ? order : (a->button_role > b->button_role) - (a->button_role < b->button_role);
}
struct vector_paint_data vector_paint_data_clone(const struct vector_paint_data *x) {
    return *x;
}
bool vector_paint_data_equal(const struct vector_paint_data *a, const struct vector_paint_data *b) {
    return a->site == b->site
        && u32_u32_u32_triple_equal(a->current, b->current)
        && u32_u32_u32_triple_equal(a->fill, b->fill)
        && u32_u32_u32_triple_equal(a->stroke, b->stroke)
#if EXACT_VECTORS
        && f32_x4_equal(&a->metrics, &b->metrics)
#endif
        ;
}
int vector_paint_data_compare(const struct vector_paint_data *a, const struct vector_paint_data *b) {
    int order = 0;
    if (!order) order = (a->site > b->site) - (a->site < b->site);
    if (!order) order = u32_u32_u32_triple_compare(a->current, b->current);
    if (!order) order = u32_u32_u32_triple_compare(a->fill, b->fill);
    if (!order) order = u32_u32_u32_triple_compare(a->stroke, b->stroke);
#if EXACT_VECTORS
    if (!order) order = f32_x4_compare(&a->metrics, &b->metrics);
#endif
    return order;
}
struct widget_facts widget_facts_clone(const struct widget_facts *x) {
    return *x;
}
bool widget_facts_equal(const struct widget_facts *a, const struct widget_facts *b) {
    return a->position == b->position && i32_option_equal(a->size, b->size) && i32_option_equal(a->rows, b->rows) && i32_option_equal(a->columns, b->columns) && a->row == b->row && a->column == b->column && bool_option_equal(a->multiselectable, b->multiselectable) && bool_option_equal(a->read_only, b->read_only) && slice_option_equal(a->role_description, b->role_description);
}
int widget_facts_compare(const struct widget_facts *a, const struct widget_facts *b) {
    int order = (a->position > b->position) - (a->position < b->position);
    if (!order) order = i32_option_compare(a->size, b->size);
    if (!order) order = i32_option_compare(a->rows, b->rows);
    if (!order) order = i32_option_compare(a->columns, b->columns);
    if (!order) order = (a->row > b->row) - (a->row < b->row);
    if (!order) order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = bool_option_compare(a->multiselectable, b->multiselectable);
    if (!order) order = bool_option_compare(a->read_only, b->read_only);
    return order ? order : slice_option_compare(a->role_description, b->role_description);
}
struct core_engine_atoms_reader core_engine_atoms_reader_clone(const struct core_engine_atoms_reader *x) {
    struct core_engine_atoms_reader copy = *x;
    copy.held = atom_source_atoms_shared_pair_option_clone(copy.held);
    return copy;
}
bool core_engine_atoms_reader_equal(const struct core_engine_atoms_reader *a, const struct core_engine_atoms_reader *b) {
    return atom_link_equal(&a->link, &b->link) && atom_source_atoms_shared_pair_option_equal(a->held, b->held);
}
int core_engine_atoms_reader_compare(const struct core_engine_atoms_reader *a, const struct core_engine_atoms_reader *b) {
    int order = atom_link_compare(&a->link, &b->link);
    return order ? order : atom_source_atoms_shared_pair_option_compare(a->held, b->held);
}
struct pills pills_clone(const struct pills *x) {
    struct pills copy = *x;
    copy.atoms = atom_piece_box_list_clone(copy.atoms);
#if EXACT_ATOM_PRESS
    copy.places = u32_x2_option_list_clone(copy.places);
#endif
    return copy;
}
bool pills_equal(const struct pills *a, const struct pills *b) {
    return (a->reader == b->reader || (a->reader && b->reader && core_engine_atoms_reader_equal(a->reader, b->reader)))
        && (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan)))
        && slice_equal(a->kinds, b->kinds)
        && slice_equal(a->styles, b->styles)
        && slice_option_equal(a->spoken, b->spoken)
        && atom_piece_box_list_equal(a->atoms, b->atoms)
#if EXACT_ATOM_PRESS
        && u32_x2_option_list_equal(a->places, b->places)
#endif
        && a->start == b->start
        && slice_equal(a->rows, b->rows);
}
int pills_compare(const struct pills *a, const struct pills *b) {
    int order = 0;
    if (!order) order = (!a->reader || !b->reader ? !!a->reader - !!b->reader : core_engine_atoms_reader_compare(a->reader, b->reader));
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = slice_compare(a->kinds, b->kinds);
    if (!order) order = slice_compare(a->styles, b->styles);
    if (!order) order = slice_option_compare(a->spoken, b->spoken);
    if (!order) order = atom_piece_box_list_compare(a->atoms, b->atoms);
#if EXACT_ATOM_PRESS
    if (!order) order = u32_x2_option_list_compare(a->places, b->places);
#endif
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = slice_compare(a->rows, b->rows);
    return order;
}
struct posted_order posted_order_clone(struct posted_order x) {
    return x;
}
bool posted_order_equal(struct posted_order a, struct posted_order b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case POSTED_ORDER_WORKER:
        return a.worker == b.worker;
    default:
        return true;
    }
}
int posted_order_compare(struct posted_order a, struct posted_order b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case POSTED_ORDER_WORKER: {
        return (a.worker > b.worker) - (a.worker < b.worker);
    }
    default:
        return 0;
    }
}
struct clock_arm clock_arm_clone(const struct clock_arm *x) {
    return *x;
}
bool clock_arm_equal(const struct clock_arm *a, const struct clock_arm *b) {
    return a->serial == b->serial && a->active == b->active && a->selected == b->selected && a->mode == b->mode && a->uncaptured_live == b->uncaptured_live && a->before_open == b->before_open && f64_option_equal(a->last_arrival, b->last_arrival) && f64_option_equal(a->turn_sample, b->turn_sample);
}
int clock_arm_compare(const struct clock_arm *a, const struct clock_arm *b) {
    int order = (a->serial > b->serial) - (a->serial < b->serial);
    if (!order) order = (a->active > b->active) - (a->active < b->active);
    if (!order) order = (a->selected > b->selected) - (a->selected < b->selected);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->uncaptured_live > b->uncaptured_live) - (a->uncaptured_live < b->uncaptured_live);
    if (!order) order = 0;
    if (!order) order = f64_option_compare(a->last_arrival, b->last_arrival);
    return order ? order : f64_option_compare(a->turn_sample, b->turn_sample);
}
struct covered_covered covered_covered_clone(const struct covered_covered *x) {
    struct covered_covered copy = *x;
    copy.held = u64_list_clone(copy.held);
#if EXACT_NATIVE
    copy.input = u64_producer_box_pair_option_clone(copy.input);
#endif
    return copy;
}
bool covered_covered_equal(const struct covered_covered *a, const struct covered_covered *b) {
    return u64_list_equal(a->held, b->held)
        && u64_bool_pair_option_equal(a->preserved, b->preserved)
#if EXACT_NATIVE
        && u64_producer_box_pair_option_equal(a->input, b->input)
#endif
        ;
}
int covered_covered_compare(const struct covered_covered *a, const struct covered_covered *b) {
    int order = 0;
    if (!order) order = u64_list_compare(a->held, b->held);
    if (!order) order = u64_bool_pair_option_compare(a->preserved, b->preserved);
#if EXACT_NATIVE
    if (!order) order = u64_producer_box_pair_option_compare(a->input, b->input);
#endif
    return order;
}
struct bar_reads bar_reads_clone(const struct bar_reads *x) {
    struct bar_reads copy = *x;
    copy.above = u32_set_clone(copy.above);
    copy.entries = u32_set_clone(copy.entries);
    return copy;
}
bool bar_reads_equal(const struct bar_reads *a, const struct bar_reads *b) {
    return (a->nav == b->nav || (a->nav && b->nav && core_engine_navigation_navigation_equal(a->nav, b->nav))) && (a->sides == b->sides || (a->sides && b->sides && scene_sides_equal(a->sides, b->sides))) && (a->scene == b->scene || (a->scene && b->scene && snapshot_snapshot_equal(a->scene, b->scene))) && u32_set_equal(a->above, b->above) && u32_set_equal(a->entries, b->entries);
}
int bar_reads_compare(const struct bar_reads *a, const struct bar_reads *b) {
    int order = (!a->nav || !b->nav ? !!a->nav - !!b->nav : core_engine_navigation_navigation_compare(a->nav, b->nav));
    if (!order) order = (!a->sides || !b->sides ? !!a->sides - !!b->sides : scene_sides_compare(a->sides, b->sides));
    if (!order) order = (!a->scene || !b->scene ? !!a->scene - !!b->scene : snapshot_snapshot_compare(a->scene, b->scene));
    if (!order) order = u32_set_compare(a->above, b->above);
    return order ? order : u32_set_compare(a->entries, b->entries);
}
struct bar_reads_option bar_reads_option_clone(struct bar_reads_option x) {
    struct bar_reads_option copy = x;
    if (copy.some) copy.value = bar_reads_clone(&copy.value);
    return copy;
}
bool bar_reads_option_equal(struct bar_reads_option a, struct bar_reads_option b) {
    return a.some == b.some && (!a.some || bar_reads_equal(&a.value, &b.value));
}
int bar_reads_option_compare(struct bar_reads_option a, struct bar_reads_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return bar_reads_compare(&a.value, &b.value);
}
struct pending_input pending_input_clone(const struct pending_input *x) {
    struct pending_input copy = *x;
#if EXACT_NATIVE
    copy.bars = bar_reads_option_clone(copy.bars);
#endif
    return copy;
}
bool pending_input_equal(const struct pending_input *a, const struct pending_input *b) {
    return (a->view == b->view || (a->view && b->view && publication_state_equal(a->view, b->view)))
        && (a->core == b->core || (a->core && b->core && core_plan_paint_reader_equal(a->core, b->core)))
        && (a->last == b->last || (a->last && b->last && helpers_projection_equal(a->last, b->last)))
        && (a->scene == b->scene || (a->scene && b->scene && snapshot_snapshot_equal(a->scene, b->scene)))
        && bool_option_equal(a->dup_keys, b->dup_keys)
#if EXACT_NATIVE
        && bar_reads_option_equal(a->bars, b->bars)
#endif
        ;
}
int pending_input_compare(const struct pending_input *a, const struct pending_input *b) {
    int order = 0;
    if (!order) order = (!a->view || !b->view ? !!a->view - !!b->view : publication_state_compare(a->view, b->view));
    if (!order) order = (!a->core || !b->core ? !!a->core - !!b->core : core_plan_paint_reader_compare(a->core, b->core));
    if (!order) order = (!a->last || !b->last ? !!a->last - !!b->last : helpers_projection_compare(a->last, b->last));
    if (!order) order = (!a->scene || !b->scene ? !!a->scene - !!b->scene : snapshot_snapshot_compare(a->scene, b->scene));
    if (!order) order = bool_option_compare(a->dup_keys, b->dup_keys);
#if EXACT_NATIVE
    if (!order) order = bar_reads_option_compare(a->bars, b->bars);
#endif
    return order;
}
struct surface_message surface_message_clone(const struct surface_message *x) {
    return *x;
}
bool surface_message_equal(const struct surface_message *a, const struct surface_message *b) {
    return slice_equal(a->target, b->target) && slice_equal(a->text, b->text);
}
int surface_message_compare(const struct surface_message *a, const struct surface_message *b) {
    int order = slice_compare(a->target, b->target);
    return order ? order : slice_compare(a->text, b->text);
}
struct event_decoder_decoder event_decoder_decoder_clone(const struct event_decoder_decoder *x) {
    struct event_decoder_decoder copy = *x;
    copy.line = u8_list_clone(copy.line);
    return copy;
}
bool event_decoder_decoder_equal(const struct event_decoder_decoder *a, const struct event_decoder_decoder *b) {
    return u8_list_equal(a->line, b->line) && slice_option_equal(a->data, b->data) && a->total == b->total && a->after_cr == b->after_cr && a->begun == b->begun && a->ndjson == b->ndjson;
}
int event_decoder_decoder_compare(const struct event_decoder_decoder *a, const struct event_decoder_decoder *b) {
    int order = u8_list_compare(a->line, b->line);
    if (!order) order = slice_option_compare(a->data, b->data);
    if (!order) order = (a->total > b->total) - (a->total < b->total);
    if (!order) order = (a->after_cr > b->after_cr) - (a->after_cr < b->after_cr);
    if (!order) order = (a->begun > b->begun) - (a->begun < b->begun);
    return order ? order : (a->ndjson > b->ndjson) - (a->ndjson < b->ndjson);
}
struct stream_turn stream_turn_clone(const struct stream_turn *x) {
    struct stream_turn copy = *x;
    switch (copy.kind) {
#if EXACT_ENGINE_DEVELOPMENT
    case STREAM_TURN_SAMPLE:
        copy.sample = plan_value_clone(&copy.sample);
        break;
#endif
    default:
        break;
    }
    return copy;
}
bool stream_turn_equal(const struct stream_turn *a, const struct stream_turn *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STREAM_TURN_OPEN:
        return a->open == b->open;
    case STREAM_TURN_EVENT:
        return slice_equal(a->event.first, b->event.first) && a->event.second == b->event.second;
#if EXACT_ENGINE_DEVELOPMENT
    case STREAM_TURN_SAMPLE:
        return plan_value_equal(&a->sample, &b->sample);
#endif
    case STREAM_TURN_END:
        return slice_slice_pair_option_equal(a->end.first, b->end.first) && u32_option_equal(a->end.second, b->end.second);
    default:
        return true;
    }
}
int stream_turn_compare(const struct stream_turn *a, const struct stream_turn *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STREAM_TURN_OPEN: {
        return (a->open > b->open) - (a->open < b->open);
    }
    case STREAM_TURN_EVENT: {
        int order = slice_compare(a->event.first, b->event.first);
        return order ? order : (a->event.second > b->event.second) - (a->event.second < b->event.second);
    }
#if EXACT_ENGINE_DEVELOPMENT
    case STREAM_TURN_SAMPLE: {
        return plan_value_compare(&a->sample, &b->sample);
    }
#endif
    case STREAM_TURN_END: {
        int order = slice_slice_pair_option_compare(a->end.first, b->end.first);
        return order ? order : u32_option_compare(a->end.second, b->end.second);
    }
    default:
        return 0;
    }
}
struct stream_command stream_command_clone(const struct stream_command *x) {
    struct stream_command copy = *x;
    switch (copy.kind) {
    case STREAM_COMMAND_START:
        copy.start.headers = slice_slice_pair_list_clone(copy.start.headers);
        break;
    default:
        break;
    }
    return copy;
}
bool stream_command_equal(const struct stream_command *a, const struct stream_command *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STREAM_COMMAND_START:
        return a->start.id == b->start.id && slice_equal(a->start.url, b->start.url) && slice_slice_pair_list_equal(a->start.headers, b->start.headers) && a->start.idle_ms == b->start.idle_ms && a->start.wait_ms == b->start.wait_ms;
    case STREAM_COMMAND_READ:
        return a->read == b->read;
    case STREAM_COMMAND_STOP:
        return a->stop == b->stop;
#if EXACT_SOCKET_STREAMS
    case STREAM_COMMAND_SEND:
        return a->send.first == b->send.first && slice_equal(a->send.second, b->send.second);
#endif
    default:
        return true;
    }
}
int stream_command_compare(const struct stream_command *a, const struct stream_command *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STREAM_COMMAND_START: {
        int order = (a->start.id > b->start.id) - (a->start.id < b->start.id);
        if (!order) order = slice_compare(a->start.url, b->start.url);
        if (!order) order = slice_slice_pair_list_compare(a->start.headers, b->start.headers);
        if (!order) order = (a->start.idle_ms > b->start.idle_ms) - (a->start.idle_ms < b->start.idle_ms);
        return order ? order : (a->start.wait_ms > b->start.wait_ms) - (a->start.wait_ms < b->start.wait_ms);
    }
    case STREAM_COMMAND_READ: {
        return (a->read > b->read) - (a->read < b->read);
    }
    case STREAM_COMMAND_STOP: {
        return (a->stop > b->stop) - (a->stop < b->stop);
    }
#if EXACT_SOCKET_STREAMS
    case STREAM_COMMAND_SEND: {
        int order = (a->send.first > b->send.first) - (a->send.first < b->send.first);
        return order ? order : slice_compare(a->send.second, b->send.second);
    }
#endif
    default:
        return 0;
    }
}
struct stream_input stream_input_clone(const struct stream_input *x) {
    struct stream_input copy = *x;
    switch (copy.kind) {
    case STREAM_INPUT_BYTES:
        copy.bytes = u8_list_clone(copy.bytes);
        break;
    default:
        break;
    }
    return copy;
}
bool stream_input_equal(const struct stream_input *a, const struct stream_input *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STREAM_INPUT_OPEN:
        return a->open.first == b->open.first && slice_equal(a->open.second, b->open.second);
    case STREAM_INPUT_BYTES:
        return u8_list_equal(a->bytes, b->bytes);
    case STREAM_INPUT_FAILED:
        return slice_equal(a->failed, b->failed);
#if EXACT_SOCKET_STREAMS
    case STREAM_INPUT_MESSAGE:
        return slice_equal(a->message, b->message);
    case STREAM_INPUT_REFUSED:
        return slice_equal(a->refused, b->refused);
    case STREAM_INPUT_SENT:
        return a->sent == b->sent;
#endif
    default:
        return true;
    }
}
int stream_input_compare(const struct stream_input *a, const struct stream_input *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STREAM_INPUT_OPEN: {
        int order = (a->open.first > b->open.first) - (a->open.first < b->open.first);
        return order ? order : slice_compare(a->open.second, b->open.second);
    }
    case STREAM_INPUT_BYTES: {
        return u8_list_compare(a->bytes, b->bytes);
    }
    case STREAM_INPUT_FAILED: {
        return slice_compare(a->failed, b->failed);
    }
#if EXACT_SOCKET_STREAMS
    case STREAM_INPUT_MESSAGE: {
        return slice_compare(a->message, b->message);
    }
    case STREAM_INPUT_REFUSED: {
        return slice_compare(a->refused, b->refused);
    }
    case STREAM_INPUT_SENT: {
        return (a->sent > b->sent) - (a->sent < b->sent);
    }
#endif
    default:
        return 0;
    }
}
struct spec spec_clone(const struct spec *x) {
    return *x;
}
bool spec_equal(const struct spec *a, const struct spec *b) {
    return a->on_event == b->on_event && u32_option_equal(a->on_open, b->on_open) && u32_option_equal(a->on_end, b->on_end) && a->idle_ms == b->idle_ms && a->reconnect == b->reconnect && a->ndjson == b->ndjson;
}
int spec_compare(const struct spec *a, const struct spec *b) {
    int order = (a->on_event > b->on_event) - (a->on_event < b->on_event);
    if (!order) order = u32_option_compare(a->on_open, b->on_open);
    if (!order) order = u32_option_compare(a->on_end, b->on_end);
    if (!order) order = (a->idle_ms > b->idle_ms) - (a->idle_ms < b->idle_ms);
    if (!order) order = (a->reconnect > b->reconnect) - (a->reconnect < b->reconnect);
    return order ? order : (a->ndjson > b->ndjson) - (a->ndjson < b->ndjson);
}
struct data_capability_size_pair_list data_capability_size_pair_list_clone(struct data_capability_size_pair_list x) {
    struct data_capability_size_pair_list copy = COPY(x);
    return copy;
}
bool data_capability_size_pair_list_equal(struct data_capability_size_pair_list a, struct data_capability_size_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(data_capability_size_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int data_capability_size_pair_list_compare(struct data_capability_size_pair_list a, struct data_capability_size_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = data_capability_size_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sends sends_clone(const struct sends *x) {
    struct sends copy = *x;
    copy.under_way = data_capability_size_pair_list_clone(copy.under_way);
    return copy;
}
bool sends_equal(const struct sends *a, const struct sends *b) {
    return data_capability_size_pair_list_equal(a->under_way, b->under_way) && a->bytes == b->bytes;
}
int sends_compare(const struct sends *a, const struct sends *b) {
    int order = data_capability_size_pair_list_compare(a->under_way, b->under_way);
    return order ? order : (a->bytes > b->bytes) - (a->bytes < b->bytes);
}
struct connection connection_clone(const struct connection *x) {
    struct connection copy = *x;
    copy.work = api_work_data_capability_clone(&copy.work);
    copy.decoder = event_decoder_decoder_clone(&copy.decoder);
#if EXACT_SOCKET_STREAMS
    copy.sends = sends_clone(&copy.sends);
#endif
    return copy;
}
bool connection_equal(const struct connection *a, const struct connection *b) {
    return api_work_data_capability_equal(&a->work, &b->work)
        && spec_equal(&a->spec, &b->spec)
        && event_decoder_decoder_equal(&a->decoder, &b->decoder)
        && f64_option_equal(a->opened, b->opened)
        && a->tries == b->tries
#if EXACT_SOCKET_STREAMS
        && sends_equal(&a->sends, &b->sends)
#endif
        ;
}
int connection_compare(const struct connection *a, const struct connection *b) {
    int order = 0;
    if (!order) order = api_work_data_capability_compare(&a->work, &b->work);
    if (!order) order = spec_compare(&a->spec, &b->spec);
    if (!order) order = event_decoder_decoder_compare(&a->decoder, &b->decoder);
    if (!order) order = f64_option_compare(a->opened, b->opened);
    if (!order) order = (a->tries > b->tries) - (a->tries < b->tries);
#if EXACT_SOCKET_STREAMS
    if (!order) order = sends_compare(&a->sends, &b->sends);
#endif
    return order;
}
struct stop stop_clone(const struct stop *x) {
    return *x;
}
bool stop_equal(const struct stop *a, const struct stop *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STOP_DROPPED:
        return slice_slice_pair_option_equal(a->dropped, b->dropped);
    case STOP_FAILED:
        return slice_slice_pair_equal(a->failed, b->failed);
    default:
        return true;
    }
}
int stop_compare(const struct stop *a, const struct stop *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STOP_DROPPED: {
        return slice_slice_pair_option_compare(a->dropped, b->dropped);
    }
    case STOP_FAILED: {
        return slice_slice_pair_compare(a->failed, b->failed);
    }
    default:
        return 0;
    }
}
struct connection_list connection_list_clone(struct connection_list x) {
    struct connection_list copy = COPY(x);
    EACH (item, copy) *item = connection_clone(item);
    return copy;
}
bool connection_list_equal(struct connection_list a, struct connection_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(connection_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int connection_list_compare(struct connection_list a, struct connection_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = connection_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_connection_map u64_connection_map_clone(struct u64_connection_map x) {
    struct u64_connection_map copy = COPY(x);
    EACH (item, copy) {
        item->value = connection_clone(&item->value);
    }
    return copy;
}
bool u64_connection_map_equal(struct u64_connection_map a, struct u64_connection_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && connection_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_connection_map_compare(struct u64_connection_map a, struct u64_connection_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = connection_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct stream_command_list stream_command_list_clone(struct stream_command_list x) {
    struct stream_command_list copy = COPY(x);
    EACH (item, copy) *item = stream_command_clone(item);
    return copy;
}
bool stream_command_list_equal(struct stream_command_list a, struct stream_command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(stream_command_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int stream_command_list_compare(struct stream_command_list a, struct stream_command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = stream_command_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct data_capability_slice_pair_list data_capability_slice_pair_list_clone(struct data_capability_slice_pair_list x) {
    struct data_capability_slice_pair_list copy = COPY(x);
    return copy;
}
bool data_capability_slice_pair_list_equal(struct data_capability_slice_pair_list a, struct data_capability_slice_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(data_capability_slice_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int data_capability_slice_pair_list_compare(struct data_capability_slice_pair_list a, struct data_capability_slice_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = data_capability_slice_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct events_live events_live_clone(const struct events_live *x) {
    struct events_live copy = *x;
    copy.issued = connection_list_clone(copy.issued);
    copy.open = u64_connection_map_clone(copy.open);
    copy.commands = stream_command_list_clone(copy.commands);
#if EXACT_SOCKET_STREAMS
    copy.refused = data_capability_slice_pair_list_clone(copy.refused);
#endif
    return copy;
}
bool events_live_equal(const struct events_live *a, const struct events_live *b) {
    return true
#if !EXACT_EVENT_STREAMS
        && slice_equal(a->declared, b->declared)
#endif
        && a->last == b->last
        && connection_list_equal(a->issued, b->issued)
        && u64_connection_map_equal(a->open, b->open)
        && stream_command_list_equal(a->commands, b->commands)
#if EXACT_SOCKET_STREAMS
        && data_capability_slice_pair_list_equal(a->refused, b->refused)
#endif
        ;
}
int events_live_compare(const struct events_live *a, const struct events_live *b) {
    int order = 0;
#if !EXACT_EVENT_STREAMS
    if (!order) order = slice_compare(a->declared, b->declared);
#endif
    if (!order) order = (a->last > b->last) - (a->last < b->last);
    if (!order) order = connection_list_compare(a->issued, b->issued);
    if (!order) order = u64_connection_map_compare(a->open, b->open);
    if (!order) order = stream_command_list_compare(a->commands, b->commands);
#if EXACT_SOCKET_STREAMS
    if (!order) order = data_capability_slice_pair_list_compare(a->refused, b->refused);
#endif
    return order;
}
struct core_engine_stream_record core_engine_stream_record_clone(const struct core_engine_stream_record *x) {
    struct core_engine_stream_record copy = *x;
    switch (copy.kind) {
    case CORE_ENGINE_STREAM_RECORD_JSON:
        copy.json = u8_list_clone(copy.json);
        break;
    default:
        break;
    }
    return copy;
}
bool core_engine_stream_record_equal(const struct core_engine_stream_record *a, const struct core_engine_stream_record *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_ENGINE_STREAM_RECORD_JSON:
        return u8_list_equal(a->json, b->json);
    default:
        return true;
    }
}
int core_engine_stream_record_compare(const struct core_engine_stream_record *a, const struct core_engine_stream_record *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_ENGINE_STREAM_RECORD_JSON: {
        return u8_list_compare(a->json, b->json);
    }
    default:
        return 0;
    }
}
struct size_data_capability_pair_list size_data_capability_pair_list_clone(struct size_data_capability_pair_list x) {
    struct size_data_capability_pair_list copy = COPY(x);
    return copy;
}
bool size_data_capability_pair_list_equal(struct size_data_capability_pair_list a, struct size_data_capability_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_data_capability_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_data_capability_pair_list_compare(struct size_data_capability_pair_list a, struct size_data_capability_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_data_capability_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct data_capability_list data_capability_list_clone(struct data_capability_list x) {
    struct data_capability_list copy = COPY(x);
    return copy;
}
bool data_capability_list_equal(struct data_capability_list a, struct data_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(data_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int data_capability_list_compare(struct data_capability_list a, struct data_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = data_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct subscriptions_shared subscriptions_shared_clone(const struct subscriptions_shared *x) {
    struct subscriptions_shared copy = *x;
    copy.args = u8_list_clone(copy.args);
    copy.latest = plan_value_option_clone(copy.latest);
    copy.readers = size_data_capability_pair_list_clone(copy.readers);
#if EXACT_ENGINE_DEVELOPMENT
    copy.joined = data_capability_list_clone(copy.joined);
#endif
    return copy;
}
bool subscriptions_shared_equal(const struct subscriptions_shared *a, const struct subscriptions_shared *b) {
    return slice_equal(a->source, b->source)
        && u8_list_equal(a->args, b->args)
        && data_capability_equal(&a->call, &b->call)
        && a->sequence == b->sequence
        && plan_value_option_equal(a->latest, b->latest)
        && size_data_capability_pair_list_equal(a->readers, b->readers)
#if EXACT_ENGINE_DEVELOPMENT
        && data_capability_list_equal(a->joined, b->joined)
#endif
        ;
}
int subscriptions_shared_compare(const struct subscriptions_shared *a, const struct subscriptions_shared *b) {
    int order = 0;
    if (!order) order = slice_compare(a->source, b->source);
    if (!order) order = u8_list_compare(a->args, b->args);
    if (!order) order = data_capability_compare(&a->call, &b->call);
    if (!order) order = (a->sequence > b->sequence) - (a->sequence < b->sequence);
    if (!order) order = plan_value_option_compare(a->latest, b->latest);
    if (!order) order = size_data_capability_pair_list_compare(a->readers, b->readers);
#if EXACT_ENGINE_DEVELOPMENT
    if (!order) order = data_capability_list_compare(a->joined, b->joined);
#endif
    return order;
}
struct subscriptions_shared_list subscriptions_shared_list_clone(struct subscriptions_shared_list x) {
    struct subscriptions_shared_list copy = COPY(x);
    EACH (item, copy) *item = subscriptions_shared_clone(item);
    return copy;
}
bool subscriptions_shared_list_equal(struct subscriptions_shared_list a, struct subscriptions_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(subscriptions_shared_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int subscriptions_shared_list_compare(struct subscriptions_shared_list a, struct subscriptions_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = subscriptions_shared_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct streams streams_clone(const struct streams *x) {
    struct streams copy = *x;
    copy.shared = subscriptions_shared_list_clone(copy.shared);
    copy.ended = u64_list_clone(copy.ended);
    return copy;
}
bool streams_equal(const struct streams *a, const struct streams *b) {
    return subscriptions_shared_list_equal(a->shared, b->shared) && u64_list_equal(a->ended, b->ended);
}
int streams_compare(const struct streams *a, const struct streams *b) {
    int order = subscriptions_shared_list_compare(a->shared, b->shared);
    return order ? order : u64_list_compare(a->ended, b->ended);
}
struct autofocus autofocus_clone(const struct autofocus *x) {
    struct autofocus copy = *x;
    copy.mounted = slot_id_u32_pair_set_clone(copy.mounted);
    return copy;
}
bool autofocus_equal(const struct autofocus *a, const struct autofocus *b) {
    return u64_option_equal(a->epoch, b->epoch) && slot_id_u32_pair_set_equal(a->mounted, b->mounted);
}
int autofocus_compare(const struct autofocus *a, const struct autofocus *b) {
    int order = u64_option_compare(a->epoch, b->epoch);
    return order ? order : slot_id_u32_pair_set_compare(a->mounted, b->mounted);
}
struct development_detail development_detail_clone(const struct development_detail *x) {
    struct development_detail copy = *x;
    copy.old = slice_option_list_clone(copy.old);
    return copy;
}
bool development_detail_equal(const struct development_detail *a, const struct development_detail *b) {
    return a->secure_input == b->secure_input && slice_option_equal(a->target, b->target) && slice_option_equal(a->handler, b->handler) && slice_option_equal(a->change_handler, b->change_handler) && a->skipped_action == b->skipped_action && slice_option_list_equal(a->old, b->old) && slice_option_equal(a->refusal, b->refusal);
}
int development_detail_compare(const struct development_detail *a, const struct development_detail *b) {
    int order = (a->secure_input > b->secure_input) - (a->secure_input < b->secure_input);
    if (!order) order = slice_option_compare(a->target, b->target);
    if (!order) order = slice_option_compare(a->handler, b->handler);
    if (!order) order = slice_option_compare(a->change_handler, b->change_handler);
    if (!order) order = (a->skipped_action > b->skipped_action) - (a->skipped_action < b->skipped_action);
    if (!order) order = slice_option_list_compare(a->old, b->old);
    return order ? order : slice_option_compare(a->refusal, b->refusal);
}
struct development_place development_place_clone(const struct development_place *x) {
    return *x;
}
bool development_place_equal(const struct development_place *a, const struct development_place *b) {
    return slice_equal(a->file, b->file) && a->line == b->line && a->col == b->col;
}
int development_place_compare(const struct development_place *a, const struct development_place *b) {
    int order = slice_compare(a->file, b->file);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->col > b->col) - (a->col < b->col);
}
struct locations locations_clone(const struct locations *x) {
    struct locations copy = *x;
    copy.table = development_table_clone(&copy.table);
    copy.uses = component_locations_option_clone(copy.uses);
    copy.presentations = u32_set_option_clone(copy.presentations);
    return copy;
}
bool locations_equal(const struct locations *a, const struct locations *b) {
    return development_table_equal(&a->table, &b->table) && component_locations_option_equal(a->uses, b->uses) && u32_set_option_equal(a->presentations, b->presentations);
}
int locations_compare(const struct locations *a, const struct locations *b) {
    int order = development_table_compare(&a->table, &b->table);
    if (!order) order = component_locations_option_compare(a->uses, b->uses);
    return order ? order : u32_set_option_compare(a->presentations, b->presentations);
}
struct u64_development_detail_map u64_development_detail_map_clone(struct u64_development_detail_map x) {
    struct u64_development_detail_map copy = COPY(x);
    EACH (item, copy) {
        item->value = development_detail_clone(&item->value);
    }
    return copy;
}
bool u64_development_detail_map_equal(struct u64_development_detail_map a, struct u64_development_detail_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && development_detail_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_development_detail_map_compare(struct u64_development_detail_map a, struct u64_development_detail_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = development_detail_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct unlaid_list unlaid_list_clone(struct unlaid_list x) {
    struct unlaid_list copy = COPY(x);
    EACH (item, copy) *item = unlaid_clone(item);
    return copy;
}
bool unlaid_list_equal(struct unlaid_list a, struct unlaid_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(unlaid_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int unlaid_list_compare(struct unlaid_list a, struct unlaid_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = unlaid_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dev_state dev_state_clone(const struct dev_state *x) {
    struct dev_state copy = *x;
    copy.views = SHARE(copy.views);
    copy.autofocus = copy.autofocus ? BOX(autofocus_clone(copy.autofocus)) : nullptr;
    copy.open_panels = slot_id_u32_pair_list_clone(copy.open_panels);
    copy.locations = SHARE(copy.locations);
    copy.map = SHARE(copy.map);
    copy.declarations = SHARE(copy.declarations);
    copy.files = slice_list_clone(copy.files);
    copy.details = u64_development_detail_map_clone(copy.details);
    copy.scroll_requests = slot_id_u64_option_x2_map_option_clone(copy.scroll_requests);
    copy.offline_images = copy.offline_images ? BOX(offline_images_images_clone(copy.offline_images)) : nullptr;
    copy.sizes = copy.sizes ? BOX(viewport_sizes_clone(copy.sizes)) : nullptr;
    copy.unlaid = unlaid_list_clone(copy.unlaid);
    return copy;
}
bool dev_state_equal(const struct dev_state *a, const struct dev_state *b) {
    return a->authored == b->authored && (a->views == b->views || (a->views && b->views && slice_views_view_map_equal((*a->views), (*b->views)))) && slot_id_u32_pair_option_equal(a->focused, b->focused) && (a->autofocus == b->autofocus || (a->autofocus && b->autofocus && autofocus_equal(a->autofocus, b->autofocus))) && a->tracks_context == b->tracks_context && slot_id_u32_pair_option_equal(a->open_menu, b->open_menu) && slot_id_u32_pair_list_equal(a->open_panels, b->open_panels) && slice_equal(a->directory, b->directory) && (a->locations == b->locations || (a->locations && b->locations && locations_equal(a->locations, b->locations))) && (a->map == b->map || (a->map && b->map && source_map_equal(a->map, b->map))) && (a->declarations == b->declarations || (a->declarations && b->declarations && map_declaration_slice_pair_development_place_map_equal((*a->declarations), (*b->declarations)))) && slice_list_equal(a->files, b->files) && u64_development_detail_map_equal(a->details, b->details) && api_viewport_equal(a->viewport, b->viewport) && slot_id_u64_option_x2_map_option_equal(a->scroll_requests, b->scroll_requests) && slice_option_equal(a->list_error, b->list_error) && (a->offline_images == b->offline_images || (a->offline_images && b->offline_images && offline_images_images_equal(a->offline_images, b->offline_images))) && (a->sizes == b->sizes || (a->sizes && b->sizes && viewport_sizes_equal(a->sizes, b->sizes))) && unlaid_list_equal(a->unlaid, b->unlaid);
}
int dev_state_compare(const struct dev_state *a, const struct dev_state *b) {
    int order = (a->authored > b->authored) - (a->authored < b->authored);
    if (!order) order = (!a->views || !b->views ? !!a->views - !!b->views : slice_views_view_map_compare((*a->views), (*b->views)));
    if (!order) order = slot_id_u32_pair_option_compare(a->focused, b->focused);
    if (!order) order = (!a->autofocus || !b->autofocus ? !!a->autofocus - !!b->autofocus : autofocus_compare(a->autofocus, b->autofocus));
    if (!order) order = (a->tracks_context > b->tracks_context) - (a->tracks_context < b->tracks_context);
    if (!order) order = slot_id_u32_pair_option_compare(a->open_menu, b->open_menu);
    if (!order) order = slot_id_u32_pair_list_compare(a->open_panels, b->open_panels);
    if (!order) order = slice_compare(a->directory, b->directory);
    if (!order) order = (!a->locations || !b->locations ? !!a->locations - !!b->locations : locations_compare(a->locations, b->locations));
    if (!order) order = (!a->map || !b->map ? !!a->map - !!b->map : source_map_compare(a->map, b->map));
    if (!order) order = (!a->declarations || !b->declarations ? !!a->declarations - !!b->declarations : map_declaration_slice_pair_development_place_map_compare((*a->declarations), (*b->declarations)));
    if (!order) order = slice_list_compare(a->files, b->files);
    if (!order) order = u64_development_detail_map_compare(a->details, b->details);
    if (!order) order = api_viewport_compare(a->viewport, b->viewport);
    if (!order) order = slot_id_u64_option_x2_map_option_compare(a->scroll_requests, b->scroll_requests);
    if (!order) order = slice_option_compare(a->list_error, b->list_error);
    if (!order) order = (!a->offline_images || !b->offline_images ? !!a->offline_images - !!b->offline_images : offline_images_images_compare(a->offline_images, b->offline_images));
    if (!order) order = (!a->sizes || !b->sizes ? !!a->sizes - !!b->sizes : viewport_sizes_compare(a->sizes, b->sizes));
    return order ? order : unlaid_list_compare(a->unlaid, b->unlaid);
}
struct offline_images_images offline_images_images_clone(const struct offline_images_images *x) {
    struct offline_images_images copy = *x;
    copy.reported = slot_id_u32_scene_delta_text_pair_map_clone(copy.reported);
    return copy;
}
bool offline_images_images_equal(const struct offline_images_images *a, const struct offline_images_images *b) {
    return u64_option_equal(a->epoch, b->epoch) && slot_id_u32_scene_delta_text_pair_map_equal(a->reported, b->reported);
}
int offline_images_images_compare(const struct offline_images_images *a, const struct offline_images_images *b) {
    int order = u64_option_compare(a->epoch, b->epoch);
    return order ? order : slot_id_u32_scene_delta_text_pair_map_compare(a->reported, b->reported);
}
struct unlaid unlaid_clone(const struct unlaid *x) {
    struct unlaid copy = *x;
    copy.nodes = u32_set_clone(copy.nodes);
    return copy;
}
bool unlaid_equal(const struct unlaid *a, const struct unlaid *b) {
    return u32_set_equal(a->nodes, b->nodes) && slice_equal(a->text, b->text);
}
int unlaid_compare(const struct unlaid *a, const struct unlaid *b) {
    int order = u32_set_compare(a->nodes, b->nodes);
    return order ? order : slice_compare(a->text, b->text);
}
struct viewport_sizes viewport_sizes_clone(const struct viewport_sizes *x) {
    struct viewport_sizes copy = *x;
    copy.reported = slot_id_u32_pair_f64_x2_map_clone(copy.reported);
    return copy;
}
bool viewport_sizes_equal(const struct viewport_sizes *a, const struct viewport_sizes *b) {
    return u64_option_equal(a->epoch, b->epoch) && slot_id_u32_pair_f64_x2_map_equal(a->reported, b->reported);
}
int viewport_sizes_compare(const struct viewport_sizes *a, const struct viewport_sizes *b) {
    int order = u64_option_compare(a->epoch, b->epoch);
    return order ? order : slot_id_u32_pair_f64_x2_map_compare(a->reported, b->reported);
}
struct binding binding_clone(const struct binding *x) {
    struct binding copy = *x;
    copy.args = json_list_clone(copy.args);
    return copy;
}
bool binding_equal(const struct binding *a, const struct binding *b) {
    return slice_equal(a->event, b->event) && json_list_equal(a->args, b->args);
}
int binding_compare(const struct binding *a, const struct binding *b) {
    int order = slice_compare(a->event, b->event);
    return order ? order : json_list_compare(a->args, b->args);
}
struct binding_option binding_option_clone(struct binding_option x) {
    struct binding_option copy = x;
    if (copy.some) copy.value = binding_clone(&copy.value);
    return copy;
}
bool binding_option_equal(struct binding_option a, struct binding_option b) {
    return a.some == b.some && (!a.some || binding_equal(&a.value, &b.value));
}
int binding_option_compare(struct binding_option a, struct binding_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return binding_compare(&a.value, &b.value);
}
struct views_view views_view_clone(const struct views_view *x) {
    struct views_view copy = *x;
    copy.tap = binding_option_clone(copy.tap);
    copy.down = binding_option_clone(copy.down);
    copy.movement = binding_option_clone(copy.movement);
    copy.up = binding_option_clone(copy.up);
    return copy;
}
bool views_view_equal(const struct views_view *a, const struct views_view *b) {
    return slice_option_equal(a->name, b->name) && binding_option_equal(a->tap, b->tap) && binding_option_equal(a->down, b->down) && binding_option_equal(a->movement, b->movement) && binding_option_equal(a->up, b->up);
}
int views_view_compare(const struct views_view *a, const struct views_view *b) {
    int order = slice_option_compare(a->name, b->name);
    if (!order) order = binding_option_compare(a->tap, b->tap);
    if (!order) order = binding_option_compare(a->down, b->down);
    if (!order) order = binding_option_compare(a->movement, b->movement);
    return order ? order : binding_option_compare(a->up, b->up);
}
struct opener opener_clone(const struct opener *x) {
    return *x;
}
bool opener_equal(const struct opener *a, const struct opener *b) {
    return u32_u32_pair_equal(a->source, b->source) && u32_u32_pair_option_equal(a->modal, b->modal) && a->after == b->after;
}
int opener_compare(const struct opener *a, const struct opener *b) {
    int order = u32_u32_pair_compare(a->source, b->source);
    if (!order) order = u32_u32_pair_option_compare(a->modal, b->modal);
    return order ? order : (a->after > b->after) - (a->after < b->after);
}
struct opener_list opener_list_clone(struct opener_list x) {
    struct opener_list copy = COPY(x);
    return copy;
}
bool opener_list_equal(struct opener_list a, struct opener_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(opener_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int opener_list_compare(struct opener_list a, struct opener_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = opener_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_turnover_pair_list u32_turnover_pair_list_clone(struct u32_turnover_pair_list x) {
    struct u32_turnover_pair_list copy = COPY(x);
    return copy;
}
bool u32_turnover_pair_list_equal(struct u32_turnover_pair_list a, struct u32_turnover_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_turnover_pair_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int u32_turnover_pair_list_compare(struct u32_turnover_pair_list a, struct u32_turnover_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_turnover_pair_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dialog_state dialog_state_clone(const struct dialog_state *x) {
    struct dialog_state copy = *x;
    copy.pending = dialog_command_list_clone(copy.pending);
#if EXACT_INVOKERS
    copy.openers = opener_list_clone(copy.openers);
#endif
    copy.in_flight = acknowledgement_dialog_command_list_pair_option_clone(copy.in_flight);
    copy.presented = u32_list_clone(copy.presented);
    copy.turnovers = u32_turnover_pair_list_clone(copy.turnovers);
#if EXACT_CANVAS_PANS && EXACT_DIALOGS
    copy.invoker_shows = u32_bool_pair_list_clone(copy.invoker_shows);
#endif
    return copy;
}
bool dialog_state_equal(const struct dialog_state *a, const struct dialog_state *b) {
    return a->selected == b->selected
        && a->binds == b->binds
        && dialog_command_list_equal(a->pending, b->pending)
#if EXACT_INVOKERS
        && opener_list_equal(a->openers, b->openers)
#endif
        && acknowledgement_dialog_command_list_pair_option_equal(a->in_flight, b->in_flight)
        && u32_list_equal(a->presented, b->presented)
        && u32_turnover_pair_list_equal(a->turnovers, b->turnovers)
#if EXACT_CANVAS_PANS && EXACT_DIALOGS
        && a->pan_interrupted == b->pan_interrupted
        && u32_bool_pair_list_equal(a->invoker_shows, b->invoker_shows)
        && u64_bool_pair_option_equal(a->live_request, b->live_request)
#endif
        ;
}
int dialog_state_compare(const struct dialog_state *a, const struct dialog_state *b) {
    int order = 0;
    if (!order) order = (a->selected > b->selected) - (a->selected < b->selected);
    if (!order) order = (a->binds > b->binds) - (a->binds < b->binds);
    if (!order) order = dialog_command_list_compare(a->pending, b->pending);
#if EXACT_INVOKERS
    if (!order) order = opener_list_compare(a->openers, b->openers);
#endif
    if (!order) order = acknowledgement_dialog_command_list_pair_option_compare(a->in_flight, b->in_flight);
    if (!order) order = u32_list_compare(a->presented, b->presented);
    if (!order) order = u32_turnover_pair_list_compare(a->turnovers, b->turnovers);
#if EXACT_CANVAS_PANS && EXACT_DIALOGS
    if (!order) order = (a->pan_interrupted > b->pan_interrupted) - (a->pan_interrupted < b->pan_interrupted);
    if (!order) order = u32_bool_pair_list_compare(a->invoker_shows, b->invoker_shows);
    if (!order) order = u64_bool_pair_option_compare(a->live_request, b->live_request);
#endif
    return order;
}
struct drag_owner drag_owner_clone(const struct drag_owner *x) {
    struct drag_owner copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int drag_owner_compare(const struct drag_owner *a, const struct drag_owner *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : 0);
}
struct drag_owner drag_owner_default(void) {
    return (struct drag_owner){.value = allocate(1)};
}
struct site site_clone(struct site x) {
    return x;
}
bool site_equal(struct site a, struct site b) {
    return a.node == b.node && a.generation == b.generation && slot_id_equal(a.slot, b.slot);
}
int site_compare(struct site a, struct site b) {
    int order = (a.node > b.node) - (a.node < b.node);
    if (!order) order = (a.generation > b.generation) - (a.generation < b.generation);
    return order ? order : slot_id_compare(a.slot, b.slot);
}
struct drag_mount drag_mount_clone(const struct drag_mount *x) {
    struct drag_mount copy = *x;
    copy.session = drag_owner_clone(&copy.session);
    return copy;
}
bool drag_mount_equal(const struct drag_mount *a, const struct drag_mount *b) {
    return drag_owner_equal(&a->session, &b->session) && site_equal(a->site, b->site);
}
int drag_mount_compare(const struct drag_mount *a, const struct drag_mount *b) {
    int order = drag_owner_compare(&a->session, &b->session);
    return order ? order : site_compare(a->site, b->site);
}
struct canvas_binding canvas_binding_clone(const struct canvas_binding *x) {
    struct canvas_binding copy = *x;
    copy.names = slice_list_clone(copy.names);
    copy.values = plan_value_list_clone(copy.values);
    return copy;
}
bool canvas_binding_equal(const struct canvas_binding *a, const struct canvas_binding *b) {
    return a->node == b->node && a->generation == b->generation && slice_equal(a->name, b->name) && slice_list_equal(a->names, b->names) && plan_value_list_equal(a->values, b->values);
}
int canvas_binding_compare(const struct canvas_binding *a, const struct canvas_binding *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = slice_list_compare(a->names, b->names);
    return order ? order : plan_value_list_compare(a->values, b->values);
}
struct sets sets_clone(const struct sets *x) {
    struct sets copy = *x;
    copy.due = u32_u32_pair_set_clone(copy.due);
    copy.retry = u32_u32_pair_set_clone(copy.retry);
    copy.ready = u32_u32_pair_set_clone(copy.ready);
    copy.cleared = u32_u32_pair_set_clone(copy.cleared);
    copy.retirements = u64_list_clone(copy.retirements);
#if EXACT_CANVAS_IMAGES
    copy.mounting = u32_u32_pair_set_clone(copy.mounting);
#endif
#if EXACT_APP_CALLS
    copy.waiting = slice_u32_u32_pair_set_map_clone(copy.waiting);
#endif
    return copy;
}
bool sets_equal(const struct sets *a, const struct sets *b) {
    return u32_u32_pair_set_equal(a->due, b->due)
        && u32_u32_pair_set_equal(a->retry, b->retry)
        && u32_u32_pair_set_equal(a->ready, b->ready)
        && u32_u32_pair_set_equal(a->cleared, b->cleared)
        && u64_list_equal(a->retirements, b->retirements)
#if EXACT_CANVAS_IMAGES
        && u32_u32_pair_set_equal(a->mounting, b->mounting)
#endif
#if EXACT_APP_CALLS
        && slice_u32_u32_pair_set_map_equal(a->waiting, b->waiting)
#endif
        ;
}
int sets_compare(const struct sets *a, const struct sets *b) {
    int order = 0;
    if (!order) order = u32_u32_pair_set_compare(a->due, b->due);
    if (!order) order = u32_u32_pair_set_compare(a->retry, b->retry);
    if (!order) order = u32_u32_pair_set_compare(a->ready, b->ready);
    if (!order) order = u32_u32_pair_set_compare(a->cleared, b->cleared);
    if (!order) order = u64_list_compare(a->retirements, b->retirements);
#if EXACT_CANVAS_IMAGES
    if (!order) order = u32_u32_pair_set_compare(a->mounting, b->mounting);
#endif
#if EXACT_APP_CALLS
    if (!order) order = slice_u32_u32_pair_set_map_compare(a->waiting, b->waiting);
#endif
    return order;
}
struct u32_u32_pair_record_map u32_u32_pair_record_map_clone(struct u32_u32_pair_record_map x) {
    struct u32_u32_pair_record_map copy = COPY(x);
    EACH (item, copy) {
        item->value = record_clone(&item->value);
    }
    return copy;
}
bool u32_u32_pair_record_map_equal(struct u32_u32_pair_record_map a, struct u32_u32_pair_record_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_u32_pair_equal(a.at[i].key, b.at[i].key) && record_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_u32_pair_record_map_compare(struct u32_u32_pair_record_map a, struct u32_u32_pair_record_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_u32_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = record_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct draw_records draw_records_clone(const struct draw_records *x) {
    struct draw_records copy = *x;
    copy.records = u32_u32_pair_record_map_clone(copy.records);
    copy.sets = sets_clone(&copy.sets);
    return copy;
}
bool draw_records_equal(const struct draw_records *a, const struct draw_records *b) {
    return u32_u32_pair_record_map_equal(a->records, b->records) && a->observe_epoch == b->observe_epoch && sets_equal(&a->sets, &b->sets) && a->room == b->room && a->rescaling == b->rescaling && a->sequence == b->sequence;
}
int draw_records_compare(const struct draw_records *a, const struct draw_records *b) {
    int order = u32_u32_pair_record_map_compare(a->records, b->records);
    if (!order) order = (a->observe_epoch > b->observe_epoch) - (a->observe_epoch < b->observe_epoch);
    if (!order) order = sets_compare(&a->sets, &b->sets);
    if (!order) order = (a->room > b->room) - (a->room < b->room);
    if (!order) order = (a->rescaling > b->rescaling) - (a->rescaling < b->rescaling);
    return order ? order : (a->sequence > b->sequence) - (a->sequence < b->sequence);
}
struct record record_clone(const struct record *x) {
    struct record copy = *x;
    copy.inputs = canvas_binding_clone(&copy.inputs);
    copy.list = draw_list_option_clone(copy.list);
    copy.gradients = u32_list_clone(copy.gradients);
    return copy;
}
bool record_equal(const struct record *a, const struct record *b) {
    return canvas_binding_equal(&a->inputs, &b->inputs)
        && draw_box_option_equal(a->content, b->content)
        && draw_environment_equal(a->environment, b->environment)
        && a->mounted == b->mounted
        && a->cause == b->cause
        && a->version == b->version
        && a->recorder == b->recorder
        && a->seen == b->seen
        && a->reset == b->reset
        && a->pending == b->pending
#if EXACT_CANVAS_IMAGES
        && a->first_draw == b->first_draw
#endif
        && draw_list_option_equal(a->list, b->list)
        && draw_failure_option_equal(a->failure, b->failure)
        && u32_list_equal(a->gradients, b->gradients)
#if EXACT_APP_CALLS
        && slice_option_equal(a->waiting, b->waiting)
        && a->resource_stamp == b->resource_stamp
#endif
        ;
}
int record_compare(const struct record *a, const struct record *b) {
    int order = 0;
    if (!order) order = canvas_binding_compare(&a->inputs, &b->inputs);
    if (!order) order = draw_box_option_compare(a->content, b->content);
    if (!order) order = draw_environment_compare(a->environment, b->environment);
    if (!order) order = (a->mounted > b->mounted) - (a->mounted < b->mounted);
    if (!order) order = (a->cause > b->cause) - (a->cause < b->cause);
    if (!order) order = (a->version > b->version) - (a->version < b->version);
    if (!order) order = (a->recorder > b->recorder) - (a->recorder < b->recorder);
    if (!order) order = (a->seen > b->seen) - (a->seen < b->seen);
    if (!order) order = (a->reset > b->reset) - (a->reset < b->reset);
    if (!order) order = (a->pending > b->pending) - (a->pending < b->pending);
#if EXACT_CANVAS_IMAGES
    if (!order) order = (a->first_draw > b->first_draw) - (a->first_draw < b->first_draw);
#endif
    if (!order) order = draw_list_option_compare(a->list, b->list);
    if (!order) order = draw_failure_option_compare(a->failure, b->failure);
    if (!order) order = u32_list_compare(a->gradients, b->gradients);
#if EXACT_APP_CALLS
    if (!order) order = slice_option_compare(a->waiting, b->waiting);
    if (!order) order = (a->resource_stamp > b->resource_stamp) - (a->resource_stamp < b->resource_stamp);
#endif
    return order;
}
struct slice_draw_resources_resource_map slice_draw_resources_resource_map_clone(struct slice_draw_resources_resource_map x) {
    struct slice_draw_resources_resource_map copy = COPY(x);
    return copy;
}
bool slice_draw_resources_resource_map_equal(struct slice_draw_resources_resource_map a, struct slice_draw_resources_resource_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && draw_resources_resource_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_draw_resources_resource_map_compare(struct slice_draw_resources_resource_map a, struct slice_draw_resources_resource_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = draw_resources_resource_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct draw_resources_resources draw_resources_resources_clone(const struct draw_resources_resources *x) {
    struct draw_resources_resources copy = *x;
    copy.drawers = slice_slice_set_map_clone(copy.drawers);
    copy.resources = slice_draw_resources_resource_map_clone(copy.resources);
    copy.tickets = u64_slice_map_clone(copy.tickets);
    copy.ready = slice_set_clone(copy.ready);
    return copy;
}
bool draw_resources_resources_equal(const struct draw_resources_resources *a, const struct draw_resources_resources *b) {
    return slice_slice_set_map_equal(a->drawers, b->drawers) && slice_draw_resources_resource_map_equal(a->resources, b->resources) && a->issued == b->issued && u64_slice_map_equal(a->tickets, b->tickets) && slice_set_equal(a->ready, b->ready);
}
int draw_resources_resources_compare(const struct draw_resources_resources *a, const struct draw_resources_resources *b) {
    int order = slice_slice_set_map_compare(a->drawers, b->drawers);
    if (!order) order = slice_draw_resources_resource_map_compare(a->resources, b->resources);
    if (!order) order = (a->issued > b->issued) - (a->issued < b->issued);
    if (!order) order = u64_slice_map_compare(a->tickets, b->tickets);
    return order ? order : slice_set_compare(a->ready, b->ready);
}
struct draw_resources_resource draw_resources_resource_clone(const struct draw_resources_resource *x) {
    return *x;
}
bool draw_resources_resource_equal(const struct draw_resources_resource *a, const struct draw_resources_resource *b) {
    return a->pending == b->pending && a->stamp == b->stamp;
}
int draw_resources_resource_compare(const struct draw_resources_resource *a, const struct draw_resources_resource *b) {
    int order = (a->pending > b->pending) - (a->pending < b->pending);
    return order ? order : (a->stamp > b->stamp) - (a->stamp < b->stamp);
}
struct scene_head scene_head_clone(const struct scene_head *x) {
    struct scene_head copy = *x;
    copy.roots = u32_list_clone(copy.roots);
    return copy;
}
bool scene_head_equal(const struct scene_head *a, const struct scene_head *b) {
    return scene_header_equal(&a->header, &b->header) && u32_list_equal(a->roots, b->roots);
}
int scene_head_compare(const struct scene_head *a, const struct scene_head *b) {
    int order = scene_header_compare(&a->header, &b->header);
    return order ? order : u32_list_compare(a->roots, b->roots);
}
struct publication_stamp publication_stamp_clone(struct publication_stamp x) {
    return x;
}
bool publication_stamp_equal(struct publication_stamp a, struct publication_stamp b) {
    return a.outer == b.outer && a.inner == b.inner;
}
int publication_stamp_compare(struct publication_stamp a, struct publication_stamp b) {
    int order = (a.outer > b.outer) - (a.outer < b.outer);
    return order ? order : (a.inner > b.inner) - (a.inner < b.inner);
}
struct flight flight_clone(const struct flight *x) {
    return *x;
}
bool flight_equal(const struct flight *a, const struct flight *b) {
    return publication_stamp_equal(a->stamp, b->stamp) && acknowledgement_option_equal(a->scene, b->scene);
}
int flight_compare(const struct flight *a, const struct flight *b) {
    int order = publication_stamp_compare(a->stamp, b->stamp);
    return order ? order : acknowledgement_option_compare(a->scene, b->scene);
}
struct core_stamp core_stamp_clone(const struct core_stamp *x) {
    return *x;
}
bool core_stamp_equal(const struct core_stamp *a, const struct core_stamp *b) {
    return a->plan == b->plan && journal_revision_dedup_stamp_pair_equal(a->clocks, b->clocks) && a->epoch == b->epoch && a->turn == b->turn && a->time == b->time && a->font == b->font && a->dark == b->dark && u32_option_equal(a->accent, b->accent) && constraints_equal(a->viewport, b->viewport) && i32_x4_equal(&a->insets, &b->insets);
}
int core_stamp_compare(const struct core_stamp *a, const struct core_stamp *b) {
    int order = (a->plan > b->plan) - (a->plan < b->plan);
    if (!order) order = journal_revision_dedup_stamp_pair_compare(a->clocks, b->clocks);
    if (!order) order = (a->epoch > b->epoch) - (a->epoch < b->epoch);
    if (!order) order = (a->turn > b->turn) - (a->turn < b->turn);
    if (!order) order = (a->time > b->time) - (a->time < b->time);
    if (!order) order = (a->font > b->font) - (a->font < b->font);
    if (!order) order = (a->dark > b->dark) - (a->dark < b->dark);
    if (!order) order = u32_option_compare(a->accent, b->accent);
    if (!order) order = constraints_compare(a->viewport, b->viewport);
    return order ? order : i32_x4_compare(&a->insets, &b->insets);
}
struct core_stamp_option core_stamp_option_clone(struct core_stamp_option x) {
    return x;
}
bool core_stamp_option_equal(struct core_stamp_option a, struct core_stamp_option b) {
    return a.some == b.some && (!a.some || core_stamp_equal(&a.value, &b.value));
}
int core_stamp_option_compare(struct core_stamp_option a, struct core_stamp_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_stamp_compare(&a.value, &b.value);
}
struct observe_cache observe_cache_clone(const struct observe_cache *x) {
    struct observe_cache copy = *x;
    copy.tracked = slot_id_u32_u32_triple_list_clone(copy.tracked);
    copy.arg_values = plan_value_option_list_clone(copy.arg_values);
    return copy;
}
bool observe_cache_equal(const struct observe_cache *a, const struct observe_cache *b) {
    return slot_id_u32_u32_triple_list_equal(a->tracked, b->tracked) && plan_value_option_list_equal(a->arg_values, b->arg_values) && core_stamp_option_equal(a->observed, b->observed) && a->laid_out == b->laid_out;
}
int observe_cache_compare(const struct observe_cache *a, const struct observe_cache *b) {
    int order = slot_id_u32_u32_triple_list_compare(a->tracked, b->tracked);
    if (!order) order = plan_value_option_list_compare(a->arg_values, b->arg_values);
    if (!order) order = core_stamp_option_compare(a->observed, b->observed);
    return order ? order : (a->laid_out > b->laid_out) - (a->laid_out < b->laid_out);
}
struct surface_plan_cache surface_plan_cache_clone(const struct surface_plan_cache *x) {
    struct surface_plan_cache copy = *x;
    copy.canvas_decls = u32_list_clone(copy.canvas_decls);
    copy.arg_dep_slots = u32_list_option_clone(copy.arg_dep_slots);
    return copy;
}
bool surface_plan_cache_equal(const struct surface_plan_cache *a, const struct surface_plan_cache *b) {
    return u32_list_equal(a->canvas_decls, b->canvas_decls) && u32_list_option_equal(a->arg_dep_slots, b->arg_dep_slots);
}
int surface_plan_cache_compare(const struct surface_plan_cache *a, const struct surface_plan_cache *b) {
    int order = u32_list_compare(a->canvas_decls, b->canvas_decls);
    return order ? order : u32_list_option_compare(a->arg_dep_slots, b->arg_dep_slots);
}
struct drag_owner_option drag_owner_option_clone(struct drag_owner_option x) {
    struct drag_owner_option copy = x;
    if (copy.some) copy.value = drag_owner_clone(&copy.value);
    return copy;
}
bool drag_owner_option_equal(struct drag_owner_option a, struct drag_owner_option b) {
    return a.some == b.some && (!a.some || drag_owner_equal(&a.value, &b.value));
}
int drag_owner_option_compare(struct drag_owner_option a, struct drag_owner_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return drag_owner_compare(&a.value, &b.value);
}
struct queued_input_list queued_input_list_clone(struct queued_input_list x) {
    struct queued_input_list copy = COPY(x);
    EACH (item, copy) *item = queued_input_clone(item);
    return copy;
}
bool queued_input_list_equal(struct queued_input_list a, struct queued_input_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(queued_input_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int queued_input_list_compare(struct queued_input_list a, struct queued_input_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = queued_input_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct readings readings_clone(const struct readings *x) {
    struct readings copy = *x;
    copy.resized = u32_set_clone(copy.resized);
    copy.feedback = u32_u64_u32_f32_f32_pair_triple_map_clone(copy.feedback);
    return copy;
}
bool readings_equal(const struct readings *a, const struct readings *b) {
    return a->revision == b->revision && u32_set_equal(a->resized, b->resized) && u32_u64_u32_f32_f32_pair_triple_map_equal(a->feedback, b->feedback);
}
int readings_compare(const struct readings *a, const struct readings *b) {
    int order = (a->revision > b->revision) - (a->revision < b->revision);
    if (!order) order = u32_set_compare(a->resized, b->resized);
    return order ? order : u32_u64_u32_f32_f32_pair_triple_map_compare(a->feedback, b->feedback);
}
struct submit_receiver submit_receiver_clone(const struct submit_receiver *x) {
    struct submit_receiver copy = *x;
#if EXACT_MAC_FOCUS
    copy.focus_out = slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option_clone(copy.focus_out);
#endif
#if EXACT_NATIVE && EXACT_ACCESS_FOCUS
    copy.access_focus = slot_id_list_clone(copy.access_focus);
#endif
#if EXACT_GEOMETRY_OBSERVERS
    copy.readings = readings_clone(&copy.readings);
#endif
#if EXACT_NATIVE
    copy.refused = u64_list_clone(copy.refused);
    copy.composing = u32_u32_u32_slice_option_triple_map_clone(copy.composing);
#endif
    return copy;
}
bool submit_receiver_equal(const struct submit_receiver *a, const struct submit_receiver *b) {
    return true
#if EXACT_MAC_FOCUS
        && slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option_equal(a->focus_out, b->focus_out)
#endif
#if EXACT_NATIVE && EXACT_ACCESS_FOCUS
        && slot_id_list_equal(a->access_focus, b->access_focus)
#endif
#if EXACT_GEOMETRY_OBSERVERS
        && readings_equal(&a->readings, &b->readings)
#endif
        && reply_epoch_equal(&a->epoch, &b->epoch)
        && a->captured == b->captured
#if EXACT_DISPATCH_RECEIPT
        && a->dispatched == b->dispatched
#endif
#if EXACT_NATIVE && EXACT_CANVAS_PANS
        && scene_target_slot_id_pair_option_equal(a->pan, b->pan)
#endif
#if EXACT_NATIVE && EXACT_SCROLL_DRAGS
        && u32_u32_pair_option_equal(a->scroll_drag, b->scroll_drag)
#endif
#if EXACT_NATIVE
        && u64_list_equal(a->refused, b->refused)
        && a->held_text == b->held_text
        && u32_u32_u32_slice_option_triple_map_equal(a->composing, b->composing)
#endif
        ;
}
int submit_receiver_compare(const struct submit_receiver *a, const struct submit_receiver *b) {
    int order = 0;
#if EXACT_MAC_FOCUS
    if (!order) order = slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option_compare(a->focus_out, b->focus_out);
#endif
#if EXACT_NATIVE && EXACT_ACCESS_FOCUS
    if (!order) order = slot_id_list_compare(a->access_focus, b->access_focus);
#endif
#if EXACT_GEOMETRY_OBSERVERS
    if (!order) order = readings_compare(&a->readings, &b->readings);
#endif
    if (!order) order = reply_epoch_compare(&a->epoch, &b->epoch);
    if (!order) order = (a->captured > b->captured) - (a->captured < b->captured);
#if EXACT_DISPATCH_RECEIPT
    if (!order) order = (a->dispatched > b->dispatched) - (a->dispatched < b->dispatched);
#endif
#if EXACT_NATIVE && EXACT_CANVAS_PANS
    if (!order) order = scene_target_slot_id_pair_option_compare(a->pan, b->pan);
#endif
#if EXACT_NATIVE && EXACT_SCROLL_DRAGS
    if (!order) order = u32_u32_pair_option_compare(a->scroll_drag, b->scroll_drag);
#endif
#if EXACT_NATIVE
    if (!order) order = u64_list_compare(a->refused, b->refused);
    if (!order) order = (a->held_text > b->held_text) - (a->held_text < b->held_text);
    if (!order) order = u32_u32_u32_slice_option_triple_map_compare(a->composing, b->composing);
#endif
    return order;
}
struct surface_message_list surface_message_list_clone(struct surface_message_list x) {
    struct surface_message_list copy = COPY(x);
    return copy;
}
bool surface_message_list_equal(struct surface_message_list a, struct surface_message_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(surface_message_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int surface_message_list_compare(struct surface_message_list a, struct surface_message_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = surface_message_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct host_command_slice_reveal_target_list host_command_slice_reveal_target_list_clone(struct host_command_slice_reveal_target_list x) {
    struct host_command_slice_reveal_target_list copy = COPY(x);
    EACH (item, copy) *item = host_command_slice_reveal_target_clone(item);
    return copy;
}
bool host_command_slice_reveal_target_list_equal(struct host_command_slice_reveal_target_list a, struct host_command_slice_reveal_target_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(host_command_slice_reveal_target_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int host_command_slice_reveal_target_list_compare(struct host_command_slice_reveal_target_list a, struct host_command_slice_reveal_target_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = host_command_slice_reveal_target_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct host_command_list host_command_list_clone(struct host_command_list x) {
    struct host_command_list copy = COPY(x);
    EACH (item, copy) *item = host_command_clone(item);
    return copy;
}
bool host_command_list_equal(struct host_command_list a, struct host_command_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(host_command_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int host_command_list_compare(struct host_command_list a, struct host_command_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = host_command_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct acknowledgement_host_command_list_pair acknowledgement_host_command_list_pair_clone(const struct acknowledgement_host_command_list_pair *x) {
    struct acknowledgement_host_command_list_pair copy = *x;
    copy.second = host_command_list_clone(copy.second);
    return copy;
}
bool acknowledgement_host_command_list_pair_equal(const struct acknowledgement_host_command_list_pair *a, const struct acknowledgement_host_command_list_pair *b) {
    return acknowledgement_equal(a->first, b->first) && host_command_list_equal(a->second, b->second);
}
int acknowledgement_host_command_list_pair_compare(const struct acknowledgement_host_command_list_pair *a, const struct acknowledgement_host_command_list_pair *b) {
    int order = acknowledgement_compare(a->first, b->first);
    return order ? order : host_command_list_compare(a->second, b->second);
}
struct acknowledgement_host_command_list_pair_option acknowledgement_host_command_list_pair_option_clone(struct acknowledgement_host_command_list_pair_option x) {
    struct acknowledgement_host_command_list_pair_option copy = x;
    if (copy.some) copy.value = acknowledgement_host_command_list_pair_clone(&copy.value);
    return copy;
}
bool acknowledgement_host_command_list_pair_option_equal(struct acknowledgement_host_command_list_pair_option a, struct acknowledgement_host_command_list_pair_option b) {
    return a.some == b.some && (!a.some || acknowledgement_host_command_list_pair_equal(&a.value, &b.value));
}
int acknowledgement_host_command_list_pair_option_compare(struct acknowledgement_host_command_list_pair_option a, struct acknowledgement_host_command_list_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return acknowledgement_host_command_list_pair_compare(&a.value, &b.value);
}
struct motion_results_motion_list motion_results_motion_list_clone(struct motion_results_motion_list x) {
    struct motion_results_motion_list copy = COPY(x);
    return copy;
}
bool motion_results_motion_list_equal(struct motion_results_motion_list a, struct motion_results_motion_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(motion_results_motion_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int motion_results_motion_list_compare(struct motion_results_motion_list a, struct motion_results_motion_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = motion_results_motion_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct window_state window_state_clone(const struct window_state *x) {
    struct window_state copy = *x;
    copy.env = copy.env ? BOX(boxed_env_clone(copy.env)) : nullptr;
    copy.intents = window_intent_list_clone(copy.intents);
    copy.surface_messages = surface_message_list_clone(copy.surface_messages);
    copy.app = SHARE(copy.app);
#if EXACT_ANDROID_OPEN_URL
    copy.android_launches = slice_list_clone(copy.android_launches);
#endif
    copy.pending_host_commands = host_command_slice_reveal_target_list_clone(copy.pending_host_commands);
    copy.resolved_host_commands = host_command_list_clone(copy.resolved_host_commands);
    copy.in_flight_host_commands = acknowledgement_host_command_list_pair_option_clone(copy.in_flight_host_commands);
#if EXACT_MOTION_RESULTS
    copy.motions = motion_results_motion_list_clone(copy.motions);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    copy.range_commits = data_capability_list_clone(copy.range_commits);
#endif
    return copy;
}
bool window_state_equal(const struct window_state *a, const struct window_state *b) {
    return constraints_equal(a->viewport, b->viewport)
#if CORE_ENGINE_DISPLAY_LIST_SEEK
        && a->display_list_seek == b->display_list_seek
#endif
        && (a->env == b->env || (a->env && b->env && boxed_env_equal(a->env, b->env)))
        && a->rooted == b->rooted
        && a->back_to_first_tab == b->back_to_first_tab
        && slice_option_equal(a->webpage_origin, b->webpage_origin)
        && window_intent_list_equal(a->intents, b->intents)
        && surface_message_list_equal(a->surface_messages, b->surface_messages)
        && (a->app == b->app || (a->app && b->app && exact_app_equal(a->app, b->app)))
        && a->seen_auth_epoch == b->seen_auth_epoch
        && a->seen_resets == b->seen_resets
#if EXACT_ANDROID_OPEN_URL
        && slice_list_equal(a->android_launches, b->android_launches)
#endif
#if EXACT_DATA_ACTOR || !EXACT_CORE_PRODUCT
        && a->navigation_epoch == b->navigation_epoch
#endif
        && a->is_primary == b->is_primary
        && a->local_app_scheme == b->local_app_scheme
#if EXACT_NATIVE && EXACT_HOST_APPKIT
        && u64_option_equal(a->prevented_key, b->prevented_key)
#endif
#if EXACT_MAC_TEXT_EXPORT
        && a->export_activation == b->export_activation
#endif
        && host_command_slice_reveal_target_list_equal(a->pending_host_commands, b->pending_host_commands)
        && host_command_list_equal(a->resolved_host_commands, b->resolved_host_commands)
#if EXACT_APPLE && EXACT_CORE_DYNAMIC
        && slice_option_equal(a->missed_reveal, b->missed_reveal)
#endif
        && acknowledgement_host_command_list_pair_option_equal(a->in_flight_host_commands, b->in_flight_host_commands)
#if EXACT_MOTION_RESULTS
        && motion_results_motion_list_equal(a->motions, b->motions)
#endif
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
        && data_capability_list_equal(a->range_commits, b->range_commits)
#endif
        && f32_x2_option_equal(a->points, b->points)
        && i32_x4_equal(&a->insets, &b->insets)
        && body_font_equal(a->body, b->body)
#if EXACT_MATERIAL_TYPE
        && body_font_option_equal(a->next_font, b->next_font)
#endif
        ;
}
int window_state_compare(const struct window_state *a, const struct window_state *b) {
    int order = 0;
    if (!order) order = constraints_compare(a->viewport, b->viewport);
#if CORE_ENGINE_DISPLAY_LIST_SEEK
    if (!order) order = (a->display_list_seek > b->display_list_seek) - (a->display_list_seek < b->display_list_seek);
#endif
    if (!order) order = (!a->env || !b->env ? !!a->env - !!b->env : boxed_env_compare(a->env, b->env));
    if (!order) order = (a->rooted > b->rooted) - (a->rooted < b->rooted);
    if (!order) order = (a->back_to_first_tab > b->back_to_first_tab) - (a->back_to_first_tab < b->back_to_first_tab);
    if (!order) order = slice_option_compare(a->webpage_origin, b->webpage_origin);
    if (!order) order = window_intent_list_compare(a->intents, b->intents);
    if (!order) order = surface_message_list_compare(a->surface_messages, b->surface_messages);
    if (!order) order = (!a->app || !b->app ? !!a->app - !!b->app : exact_app_compare(a->app, b->app));
    if (!order) order = (a->seen_auth_epoch > b->seen_auth_epoch) - (a->seen_auth_epoch < b->seen_auth_epoch);
    if (!order) order = (a->seen_resets > b->seen_resets) - (a->seen_resets < b->seen_resets);
#if EXACT_ANDROID_OPEN_URL
    if (!order) order = slice_list_compare(a->android_launches, b->android_launches);
#endif
#if EXACT_DATA_ACTOR || !EXACT_CORE_PRODUCT
    if (!order) order = (a->navigation_epoch > b->navigation_epoch) - (a->navigation_epoch < b->navigation_epoch);
#endif
    if (!order) order = (a->is_primary > b->is_primary) - (a->is_primary < b->is_primary);
    if (!order) order = (a->local_app_scheme > b->local_app_scheme) - (a->local_app_scheme < b->local_app_scheme);
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    if (!order) order = u64_option_compare(a->prevented_key, b->prevented_key);
#endif
#if EXACT_MAC_TEXT_EXPORT
    if (!order) order = (a->export_activation > b->export_activation) - (a->export_activation < b->export_activation);
#endif
    if (!order) order = host_command_slice_reveal_target_list_compare(a->pending_host_commands, b->pending_host_commands);
    if (!order) order = host_command_list_compare(a->resolved_host_commands, b->resolved_host_commands);
#if EXACT_APPLE && EXACT_CORE_DYNAMIC
    if (!order) order = slice_option_compare(a->missed_reveal, b->missed_reveal);
#endif
    if (!order) order = acknowledgement_host_command_list_pair_option_compare(a->in_flight_host_commands, b->in_flight_host_commands);
#if EXACT_MOTION_RESULTS
    if (!order) order = motion_results_motion_list_compare(a->motions, b->motions);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    if (!order) order = data_capability_list_compare(a->range_commits, b->range_commits);
#endif
    if (!order) order = f32_x2_option_compare(a->points, b->points);
    if (!order) order = i32_x4_compare(&a->insets, &b->insets);
    if (!order) order = body_font_compare(a->body, b->body);
#if EXACT_MATERIAL_TYPE
    if (!order) order = body_font_option_compare(a->next_font, b->next_font);
#endif
    return order;
}
struct window_state window_state_default(void) {
    return (struct window_state){.body = body_font_default()};
}
struct tier2_driver_hook tier2_driver_hook_clone(const struct tier2_driver_hook *x) {
    return *x;
}
bool tier2_driver_hook_equal(const struct tier2_driver_hook *a, const struct tier2_driver_hook *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case TIER2_DRIVER_HOOK_OVERRIDE:
        return a->override == b->override;
    case TIER2_DRIVER_HOOK_ATTACH:
        return a->attach == b->attach;
    default:
        return true;
    }
}
int tier2_driver_hook_compare(const struct tier2_driver_hook *a, const struct tier2_driver_hook *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case TIER2_DRIVER_HOOK_OVERRIDE: {
        return 0;
    }
    case TIER2_DRIVER_HOOK_ATTACH: {
        return 0;
    }
    default:
        return 0;
    }
}
struct tier2_driver_hook_option tier2_driver_hook_option_clone(struct tier2_driver_hook_option x) {
    return x;
}
bool tier2_driver_hook_option_equal(struct tier2_driver_hook_option a, struct tier2_driver_hook_option b) {
    return a.some == b.some && (!a.some || tier2_driver_hook_equal(&a.value, &b.value));
}
int tier2_driver_hook_option_compare(struct tier2_driver_hook_option a, struct tier2_driver_hook_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tier2_driver_hook_compare(&a.value, &b.value);
}
struct host_config host_config_clone(const struct host_config *x) {
    struct host_config copy = *x;
    copy.facts = copy.facts ? BOX(host_facts_clone(copy.facts)) : nullptr;
#if EXACT_HOST_APPKIT
    copy.text_scale = SHARE(copy.text_scale);
#endif
    copy.image_intrinsics = u32_u32_f32_f32_pair_pair_map_clone(copy.image_intrinsics);
#if EXACT_BUTTON_METRICS
    copy.buttons = SHARE(copy.buttons);
#endif
    return copy;
}
bool host_config_equal(const struct host_config *a, const struct host_config *b) {
    return (a->facts == b->facts || (a->facts && b->facts && host_facts_equal(a->facts, b->facts)))
        && a->measure == b->measure
#if EXACT_HOST_APPKIT
        && (a->text_scale == b->text_scale || (a->text_scale && b->text_scale && (*a->text_scale) == (*b->text_scale)))
#endif
#if EXACT_APPLE && !EXACT_HOST_APPKIT
        && a->display_scale == b->display_scale
#endif
#if EXACT_TIER2_TEXT
        && tier2_driver_hook_option_equal(a->tier2_driver, b->tier2_driver)
        && any_equal(a->tier2_handle, b->tier2_handle)
#endif
        && a->column == b->column
        && u32_u32_f32_f32_pair_pair_map_equal(a->image_intrinsics, b->image_intrinsics)
        && a->platform_dark == b->platform_dark
#if EXACT_BUTTON_METRICS
        && (a->buttons == b->buttons || (a->buttons && b->buttons && button_metrics_equal(a->buttons, b->buttons)))
#endif
#if EXACT_SWITCH_CONTROL
        && i32_x2_option_equal(a->switch_size, b->switch_size)
#endif
        && a->native_button_sizing == b->native_button_sizing
        && i32_option_equal(a->grouped_card_floor, b->grouped_card_floor)
        && border_grid_option_equal(a->border_grid, b->border_grid);
}
int host_config_compare(const struct host_config *a, const struct host_config *b) {
    int order = 0;
    if (!order) order = (!a->facts || !b->facts ? !!a->facts - !!b->facts : host_facts_compare(a->facts, b->facts));
    if (!order) order = 0;
#if EXACT_HOST_APPKIT
    if (!order) order = (!a->text_scale || !b->text_scale ? !!a->text_scale - !!b->text_scale : ((*a->text_scale) > (*b->text_scale)) - ((*a->text_scale) < (*b->text_scale)));
#endif
#if EXACT_APPLE && !EXACT_HOST_APPKIT
    if (!order) order = (a->display_scale > b->display_scale) - (a->display_scale < b->display_scale);
#endif
#if EXACT_TIER2_TEXT
    if (!order) order = tier2_driver_hook_option_compare(a->tier2_driver, b->tier2_driver);
    if (!order) order = any_compare(a->tier2_handle, b->tier2_handle);
#endif
    if (!order) order = (a->column > b->column) - (a->column < b->column);
    if (!order) order = u32_u32_f32_f32_pair_pair_map_compare(a->image_intrinsics, b->image_intrinsics);
    if (!order) order = (a->platform_dark > b->platform_dark) - (a->platform_dark < b->platform_dark);
#if EXACT_BUTTON_METRICS
    if (!order) order = (!a->buttons || !b->buttons ? !!a->buttons - !!b->buttons : button_metrics_compare(a->buttons, b->buttons));
#endif
#if EXACT_SWITCH_CONTROL
    if (!order) order = i32_x2_option_compare(a->switch_size, b->switch_size);
#endif
    if (!order) order = (a->native_button_sizing > b->native_button_sizing) - (a->native_button_sizing < b->native_button_sizing);
    if (!order) order = i32_option_compare(a->grouped_card_floor, b->grouped_card_floor);
    if (!order) order = border_grid_option_compare(a->border_grid, b->border_grid);
    return order;
}
struct u64_refusal_reason_pair_list u64_refusal_reason_pair_list_clone(struct u64_refusal_reason_pair_list x) {
    struct u64_refusal_reason_pair_list copy = COPY(x);
    EACH (item, copy) *item = u64_refusal_reason_pair_clone(item);
    return copy;
}
bool u64_refusal_reason_pair_list_equal(struct u64_refusal_reason_pair_list a, struct u64_refusal_reason_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_refusal_reason_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_refusal_reason_pair_list_compare(struct u64_refusal_reason_pair_list a, struct u64_refusal_reason_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_refusal_reason_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct turn_log turn_log_clone(const struct turn_log *x) {
    struct turn_log copy = *x;
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    copy.passwords = copy.passwords ? BOX(passwords_clone(copy.passwords)) : nullptr;
#endif
    copy.turns = api_turn_list_clone(copy.turns);
    copy.frames = copy.frames ? BOX(state_frames_clone(copy.frames)) : nullptr;
    copy.refused = u64_refusal_reason_pair_list_clone(copy.refused);
#if CORE_ENGINE_NAMES_ISSUERS || EXACT_ANDROID_DIAGNOSTICS
    copy.limits = slice_set_clone(copy.limits);
#endif
    return copy;
}
bool turn_log_equal(const struct turn_log *a, const struct turn_log *b) {
    return true
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
        && (a->passwords == b->passwords || (a->passwords && b->passwords && passwords_equal(a->passwords, b->passwords)))
#endif
        && api_turn_list_equal(a->turns, b->turns)
        && (a->frames == b->frames || (a->frames && b->frames && state_frames_equal(a->frames, b->frames)))
        && u64_refusal_reason_pair_list_equal(a->refused, b->refused)
#if CORE_ENGINE_NAMES_ISSUERS || EXACT_ANDROID_DIAGNOSTICS
        && slice_set_equal(a->limits, b->limits)
#endif
        && layout_refusal_key_option_equal(a->resize_refused, b->resize_refused)
#if CORE_ENGINE_NAMES_ISSUERS
        && slice_option_equal(a->measure_error, b->measure_error)
#endif
        ;
}
int turn_log_compare(const struct turn_log *a, const struct turn_log *b) {
    int order = 0;
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    if (!order) order = (!a->passwords || !b->passwords ? !!a->passwords - !!b->passwords : passwords_compare(a->passwords, b->passwords));
#endif
    if (!order) order = api_turn_list_compare(a->turns, b->turns);
    if (!order) order = (!a->frames || !b->frames ? !!a->frames - !!b->frames : state_frames_compare(a->frames, b->frames));
    if (!order) order = u64_refusal_reason_pair_list_compare(a->refused, b->refused);
#if CORE_ENGINE_NAMES_ISSUERS || EXACT_ANDROID_DIAGNOSTICS
    if (!order) order = slice_set_compare(a->limits, b->limits);
#endif
    if (!order) order = layout_refusal_key_option_compare(a->resize_refused, b->resize_refused);
#if CORE_ENGINE_NAMES_ISSUERS
    if (!order) order = slice_option_compare(a->measure_error, b->measure_error);
#endif
    return order;
}
struct clock_state clock_state_clone(const struct clock_state *x) {
    return *x;
}
bool clock_state_equal(const struct clock_state *a, const struct clock_state *b) {
    return true
#if EXACT_ENGINE_DEVELOPMENT
        && f64_size_pair_option_equal(a->seek, b->seek)
#endif
        && a->clock == b->clock
        && a->boot_clock == b->boot_clock
#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
        && a->wall_clock == b->wall_clock
#endif
        && clock_arm_equal(&a->arm, &b->arm);
}
int clock_state_compare(const struct clock_state *a, const struct clock_state *b) {
    int order = 0;
#if EXACT_ENGINE_DEVELOPMENT
    if (!order) order = f64_size_pair_option_compare(a->seek, b->seek);
#endif
    if (!order) order = 0;
    if (!order) order = (a->boot_clock > b->boot_clock) - (a->boot_clock < b->boot_clock);
#if EXACT_WALL_CLOCK || CORE_ENGINE_DEVELOPMENT
    if (!order) order = 0;
#endif
    if (!order) order = clock_arm_compare(&a->arm, &b->arm);
    return order;
}
struct behind behind_clone(const struct behind *x) {
    struct behind copy = *x;
    copy.parts = scene_revision_list_clone(copy.parts);
    return copy;
}
bool behind_equal(const struct behind *a, const struct behind *b) {
    return scene_revision_list_equal(a->parts, b->parts);
}
int behind_compare(const struct behind *a, const struct behind *b) {
    return scene_revision_list_compare(a->parts, b->parts);
}
struct snapshot_snapshot_behind_pair snapshot_snapshot_behind_pair_clone(const struct snapshot_snapshot_behind_pair *x) {
    struct snapshot_snapshot_behind_pair copy = *x;
    copy.first = snapshot_snapshot_clone(&copy.first);
    copy.second = behind_clone(&copy.second);
    return copy;
}
bool snapshot_snapshot_behind_pair_equal(const struct snapshot_snapshot_behind_pair *a, const struct snapshot_snapshot_behind_pair *b) {
    return snapshot_snapshot_equal(&a->first, &b->first) && behind_equal(&a->second, &b->second);
}
int snapshot_snapshot_behind_pair_compare(const struct snapshot_snapshot_behind_pair *a, const struct snapshot_snapshot_behind_pair *b) {
    int order = snapshot_snapshot_compare(&a->first, &b->first);
    return order ? order : behind_compare(&a->second, &b->second);
}
struct publisher publisher_clone(const struct publisher *x) {
    struct publisher copy = *x;
    copy.shown = snapshot_snapshot_behind_pair_clone(&copy.shown);
    return copy;
}
bool publisher_equal(const struct publisher *a, const struct publisher *b) {
    return a->session == b->session
        && a->generation == b->generation
        && a->revision == b->revision
        && a->acknowledged == b->acknowledged
        && u64_option_equal(a->flight, b->flight)
        && snapshot_snapshot_behind_pair_equal(&a->shown, &b->shown)
        && a->settle == b->settle
#if EXACT_ENGINE_DEVELOPMENT
        && a->input_stamp == b->input_stamp
#endif
        ;
}
int publisher_compare(const struct publisher *a, const struct publisher *b) {
    int order = 0;
    if (!order) order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->revision > b->revision) - (a->revision < b->revision);
    if (!order) order = (a->acknowledged > b->acknowledged) - (a->acknowledged < b->acknowledged);
    if (!order) order = u64_option_compare(a->flight, b->flight);
    if (!order) order = snapshot_snapshot_behind_pair_compare(&a->shown, &b->shown);
    if (!order) order = 0;
#if EXACT_ENGINE_DEVELOPMENT
    if (!order) order = (a->input_stamp > b->input_stamp) - (a->input_stamp < b->input_stamp);
#endif
    return order;
}
struct keyboard_policy_option keyboard_policy_option_clone(struct keyboard_policy_option x) {
    return x;
}
bool keyboard_policy_option_equal(struct keyboard_policy_option a, struct keyboard_policy_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int keyboard_policy_option_compare(struct keyboard_policy_option a, struct keyboard_policy_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct keyboard_policy_option_option keyboard_policy_option_option_clone(struct keyboard_policy_option_option x) {
    return x;
}
bool keyboard_policy_option_option_equal(struct keyboard_policy_option_option a, struct keyboard_policy_option_option b) {
    return a.some == b.some && (!a.some || keyboard_policy_option_equal(a.value, b.value));
}
int keyboard_policy_option_option_compare(struct keyboard_policy_option_option a, struct keyboard_policy_option_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return keyboard_policy_option_compare(a.value, b.value);
}
struct publication_sites publication_sites_clone(const struct publication_sites *x) {
    struct publication_sites copy = *x;
    copy.authored = scene_kind_sites_site_pair_list_clone(copy.authored);
#if EXACT_HOST_APPKIT || EXACT_LINUX
    copy.repeated = u32_scene_kind_sites_site_pair_option_map_clone(copy.repeated);
#endif
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_LINUX)
    copy.repeated = copy.repeated ? BOX(u32_scene_kind_sites_site_pair_option_map_clone(*copy.repeated)) : nullptr;
#endif
#if EXACT_INLINE_ATOMS
    copy.atoms = SHARE(copy.atoms);
#endif
#if EXACT_NATIVE
    copy.presentation = u32_presentation_presentation_pair_list_clone(copy.presentation);
#endif
    copy.roots = slot_id_list_clone(copy.roots);
    copy.stacking_written = SHARE(copy.stacking_written);
    copy.plan = SHARE(copy.plan);
#if CORE_ENGINE_DEVELOPMENT
    copy.unsupported_colours = u32_slice_slice_triple_list_clone(copy.unsupported_colours);
#endif
#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
    copy.hovers = copy.hovers ? BOX(looks_clone(copy.hovers)) : nullptr;
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
    copy.bubbling_keys = u32_set_clone(copy.bubbling_keys);
#endif
    copy.concentric = copy.concentric ? BOX(concentric_following_ref_slot_id_list_pair_clone(copy.concentric)) : nullptr;
    copy.accents = copy.accents ? BOX(accents_clone(copy.accents)) : nullptr;
    return copy;
}
bool publication_sites_equal(const struct publication_sites *a, const struct publication_sites *b) {
    return scene_kind_sites_site_pair_list_equal(a->authored, b->authored)
        && clip_unit_option_equal(a->clips, b->clips)
#if EXACT_HOST_APPKIT || EXACT_LINUX
        && u32_scene_kind_sites_site_pair_option_map_equal(a->repeated, b->repeated)
#endif
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_LINUX)
        && (a->repeated == b->repeated || (a->repeated && b->repeated && u32_scene_kind_sites_site_pair_option_map_equal((*a->repeated), (*b->repeated))))
#endif
        && (a->columns == b->columns || (a->columns && b->columns && column_link_equal(a->columns, b->columns)))
#if EXACT_INLINE_ATOMS
        && (a->atoms == b->atoms || (a->atoms && b->atoms && core_engine_atoms_reader_equal(a->atoms, b->atoms)))
#endif
#if EXACT_NATIVE
        && (a->native == b->native || (a->native && b->native && native_tables_equal(a->native, b->native)))
        && u32_presentation_presentation_pair_list_equal(a->presentation, b->presentation)
#endif
        && slot_id_list_equal(a->roots, b->roots)
        && a->root_font == b->root_font
        && a->hidden_text == b->hidden_text
        && a->stacking == b->stacking
        && (a->stacking_written == b->stacking_written || (a->stacking_written && b->stacking_written && (*a->stacking_written) == (*b->stacking_written)))
        && (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan)))
        && keyboard_policy_option_option_equal(a->keyboard_policy, b->keyboard_policy)
#if CORE_ENGINE_DEVELOPMENT
        && u32_slice_slice_triple_list_equal(a->unsupported_colours, b->unsupported_colours)
#endif
        && a->back_guards == b->back_guards
        && a->drawn_bars == b->drawn_bars
        && a->uikit == b->uikit
#if EXACT_DYNAMIC_SLIDER_TEXT
        && a->slider_text == b->slider_text
#endif
#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
        && (a->hovers == b->hovers || (a->hovers && b->hovers && looks_equal(a->hovers, b->hovers)))
#endif
#if EXACT_CANVAS_IMAGES
        && a->portable_symbols == b->portable_symbols
#endif
#if EXACT_NATIVE
        && a->navigation == b->navigation
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
        && a->history_policy == b->history_policy
#endif
#if EXACT_NATIVE
        && a->dialogs == b->dialogs
        && a->modal_back == b->modal_back
#endif
#if EXACT_NATIVE && EXACT_INVOKERS
        && a->invokers == b->invokers
#endif
#if EXACT_NATIVE
        && a->submit == b->submit
        && a->native_views == b->native_views
        && a->field_policy == b->field_policy
        && a->selectable_paragraphs == b->selectable_paragraphs
#endif
        && a->focus_bubbles == b->focus_bubbles
#if EXACT_NATIVE
        && a->hover == b->hover
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
        && a->key_capture == b->key_capture
        && a->key_release == b->key_release
        && u32_set_equal(a->bubbling_keys, b->bubbling_keys)
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
        && a->pointer == b->pointer
#endif
        && (a->concentric == b->concentric || (a->concentric && b->concentric && concentric_following_ref_slot_id_list_pair_equal(a->concentric, b->concentric)))
#if EXACT_NATIVE
        && u16_option_equal(a->moves, b->moves)
#endif
        && (a->accents == b->accents || (a->accents && b->accents && accents_equal(a->accents, b->accents)))
#if EXACT_NATIVE
        && a->snap == b->snap
        && a->snap_spacing == b->snap_spacing
        && a->reorder == b->reorder
        && a->refresh == b->refresh
#endif
        ;
}
int publication_sites_compare(const struct publication_sites *a, const struct publication_sites *b) {
    int order = 0;
    if (!order) order = scene_kind_sites_site_pair_list_compare(a->authored, b->authored);
    if (!order) order = clip_unit_option_compare(a->clips, b->clips);
#if EXACT_HOST_APPKIT || EXACT_LINUX
    if (!order) order = u32_scene_kind_sites_site_pair_option_map_compare(a->repeated, b->repeated);
#endif
#if EXACT_NATIVE && !(EXACT_HOST_APPKIT || EXACT_LINUX)
    if (!order) order = (!a->repeated || !b->repeated ? !!a->repeated - !!b->repeated : u32_scene_kind_sites_site_pair_option_map_compare((*a->repeated), (*b->repeated)));
#endif
    if (!order) order = (!a->columns || !b->columns ? !!a->columns - !!b->columns : column_link_compare(a->columns, b->columns));
#if EXACT_INLINE_ATOMS
    if (!order) order = (!a->atoms || !b->atoms ? !!a->atoms - !!b->atoms : core_engine_atoms_reader_compare(a->atoms, b->atoms));
#endif
#if EXACT_NATIVE
    if (!order) order = (!a->native || !b->native ? !!a->native - !!b->native : native_tables_compare(a->native, b->native));
    if (!order) order = u32_presentation_presentation_pair_list_compare(a->presentation, b->presentation);
#endif
    if (!order) order = slot_id_list_compare(a->roots, b->roots);
    if (!order) order = (a->root_font > b->root_font) - (a->root_font < b->root_font);
    if (!order) order = (a->hidden_text > b->hidden_text) - (a->hidden_text < b->hidden_text);
    if (!order) order = (a->stacking > b->stacking) - (a->stacking < b->stacking);
    if (!order) order = (!a->stacking_written || !b->stacking_written ? !!a->stacking_written - !!b->stacking_written : ((*a->stacking_written) > (*b->stacking_written)) - ((*a->stacking_written) < (*b->stacking_written)));
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = keyboard_policy_option_option_compare(a->keyboard_policy, b->keyboard_policy);
#if CORE_ENGINE_DEVELOPMENT
    if (!order) order = u32_slice_slice_triple_list_compare(a->unsupported_colours, b->unsupported_colours);
#endif
    if (!order) order = (a->back_guards > b->back_guards) - (a->back_guards < b->back_guards);
    if (!order) order = (a->drawn_bars > b->drawn_bars) - (a->drawn_bars < b->drawn_bars);
    if (!order) order = (a->uikit > b->uikit) - (a->uikit < b->uikit);
#if EXACT_DYNAMIC_SLIDER_TEXT
    if (!order) order = (a->slider_text > b->slider_text) - (a->slider_text < b->slider_text);
#endif
#if EXACT_HOVER_LOOK || !(EXACT_ANDROID || EXACT_IOS || EXACT_NO_SCENE_COLOURS)
    if (!order) order = (!a->hovers || !b->hovers ? !!a->hovers - !!b->hovers : looks_compare(a->hovers, b->hovers));
#endif
#if EXACT_CANVAS_IMAGES
    if (!order) order = (a->portable_symbols > b->portable_symbols) - (a->portable_symbols < b->portable_symbols);
#endif
#if EXACT_NATIVE
    if (!order) order = (a->navigation > b->navigation) - (a->navigation < b->navigation);
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    if (!order) order = (a->history_policy > b->history_policy) - (a->history_policy < b->history_policy);
#endif
#if EXACT_NATIVE
    if (!order) order = (a->dialogs > b->dialogs) - (a->dialogs < b->dialogs);
    if (!order) order = (a->modal_back > b->modal_back) - (a->modal_back < b->modal_back);
#endif
#if EXACT_NATIVE && EXACT_INVOKERS
    if (!order) order = (a->invokers > b->invokers) - (a->invokers < b->invokers);
#endif
#if EXACT_NATIVE
    if (!order) order = (a->submit > b->submit) - (a->submit < b->submit);
    if (!order) order = (a->native_views > b->native_views) - (a->native_views < b->native_views);
    if (!order) order = (a->field_policy > b->field_policy) - (a->field_policy < b->field_policy);
    if (!order) order = (a->selectable_paragraphs > b->selectable_paragraphs) - (a->selectable_paragraphs < b->selectable_paragraphs);
#endif
    if (!order) order = (a->focus_bubbles > b->focus_bubbles) - (a->focus_bubbles < b->focus_bubbles);
#if EXACT_NATIVE
    if (!order) order = (a->hover > b->hover) - (a->hover < b->hover);
#endif
#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_KEY_ROUTES)
    if (!order) order = (a->key_capture > b->key_capture) - (a->key_capture < b->key_capture);
    if (!order) order = (a->key_release > b->key_release) - (a->key_release < b->key_release);
    if (!order) order = u32_set_compare(a->bubbling_keys, b->bubbling_keys);
#endif
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    if (!order) order = (a->pointer > b->pointer) - (a->pointer < b->pointer);
#endif
    if (!order) order = (!a->concentric || !b->concentric ? !!a->concentric - !!b->concentric : concentric_following_ref_slot_id_list_pair_compare(a->concentric, b->concentric));
#if EXACT_NATIVE
    if (!order) order = u16_option_compare(a->moves, b->moves);
#endif
    if (!order) order = (!a->accents || !b->accents ? !!a->accents - !!b->accents : accents_compare(a->accents, b->accents));
#if EXACT_NATIVE
    if (!order) order = (a->snap > b->snap) - (a->snap < b->snap);
    if (!order) order = (a->snap_spacing > b->snap_spacing) - (a->snap_spacing < b->snap_spacing);
    if (!order) order = (a->reorder > b->reorder) - (a->reorder < b->reorder);
    if (!order) order = (a->refresh > b->refresh) - (a->refresh < b->refresh);
#endif
    return order;
}
struct helpers_keyed helpers_keyed_clone(const struct helpers_keyed *x) {
    struct helpers_keyed copy = *x;
    copy.backs = u32_set_clone(copy.backs);
    copy.nodes = u32_u64_u32_pair_map_clone(copy.nodes);
    copy.by_key = u64_u32_set_map_clone(copy.by_key);
    return copy;
}
bool helpers_keyed_equal(const struct helpers_keyed *a, const struct helpers_keyed *b) {
    return u32_set_equal(a->backs, b->backs) && u32_u64_u32_pair_map_equal(a->nodes, b->nodes) && u64_u32_set_map_equal(a->by_key, b->by_key);
}
int helpers_keyed_compare(const struct helpers_keyed *a, const struct helpers_keyed *b) {
    int order = u32_set_compare(a->backs, b->backs);
    if (!order) order = u32_u64_u32_pair_map_compare(a->nodes, b->nodes);
    return order ? order : u64_u32_set_map_compare(a->by_key, b->by_key);
}
struct u32_nav_node_map u32_nav_node_map_clone(struct u32_nav_node_map x) {
    struct u32_nav_node_map copy = COPY(x);
    EACH (item, copy) {
        item->value = nav_node_clone(&item->value);
    }
    return copy;
}
bool u32_nav_node_map_equal(struct u32_nav_node_map a, struct u32_nav_node_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && nav_node_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_nav_node_map_compare(struct u32_nav_node_map a, struct u32_nav_node_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = nav_node_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_nav_route_map u32_nav_route_map_clone(struct u32_nav_route_map x) {
    struct u32_nav_route_map copy = COPY(x);
    return copy;
}
bool u32_nav_route_map_equal(struct u32_nav_route_map a, struct u32_nav_route_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && nav_route_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_nav_route_map_compare(struct u32_nav_route_map a, struct u32_nav_route_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = nav_route_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct shared_names shared_names_clone(const struct shared_names *x) {
    struct shared_names copy = *x;
    copy.by_node = u32_slice_map_clone(copy.by_node);
    copy.nodes = slice_u32_set_map_clone(copy.nodes);
    return copy;
}
bool shared_names_equal(const struct shared_names *a, const struct shared_names *b) {
    return u32_slice_map_equal(a->by_node, b->by_node) && slice_u32_set_map_equal(a->nodes, b->nodes);
}
int shared_names_compare(const struct shared_names *a, const struct shared_names *b) {
    int order = u32_slice_map_compare(a->by_node, b->by_node);
    return order ? order : slice_u32_set_map_compare(a->nodes, b->nodes);
}
struct core_engine_navigation_navigation core_engine_navigation_navigation_clone(const struct core_engine_navigation_navigation *x) {
    struct core_engine_navigation_navigation copy = *x;
    copy.column_routes = u32_list_clone(copy.column_routes);
    copy.nodes = u32_nav_node_map_clone(copy.nodes);
    copy.routes = u32_nav_route_map_clone(copy.routes);
    copy.names = slice_u32_set_map_clone(copy.names);
#if EXACT_ROUTE_FLIGHTS
    copy.shared = shared_names_clone(&copy.shared);
#endif
    copy.last_pushed = u64_set_clone(copy.last_pushed);
    copy.watched_names = slice_set_clone(copy.watched_names);
    return copy;
}
bool core_engine_navigation_navigation_equal(const struct core_engine_navigation_navigation *a, const struct core_engine_navigation_navigation *b) {
    return u32_list_equal(a->column_routes, b->column_routes)
        && u32_nav_node_map_equal(a->nodes, b->nodes)
        && u32_nav_route_map_equal(a->routes, b->routes)
        && slice_u32_set_map_equal(a->names, b->names)
#if EXACT_ROUTE_FLIGHTS
        && shared_names_equal(&a->shared, &b->shared)
#endif
        && u64_set_equal(a->last_pushed, b->last_pushed)
        && slice_set_equal(a->watched_names, b->watched_names)
        && a->drawn_bars == b->drawn_bars
        && a->modal_back == b->modal_back
        && a->tabbed == b->tabbed;
}
int core_engine_navigation_navigation_compare(const struct core_engine_navigation_navigation *a, const struct core_engine_navigation_navigation *b) {
    int order = 0;
    if (!order) order = u32_list_compare(a->column_routes, b->column_routes);
    if (!order) order = u32_nav_node_map_compare(a->nodes, b->nodes);
    if (!order) order = u32_nav_route_map_compare(a->routes, b->routes);
    if (!order) order = slice_u32_set_map_compare(a->names, b->names);
#if EXACT_ROUTE_FLIGHTS
    if (!order) order = shared_names_compare(&a->shared, &b->shared);
#endif
    if (!order) order = u64_set_compare(a->last_pushed, b->last_pushed);
    if (!order) order = slice_set_compare(a->watched_names, b->watched_names);
    if (!order) order = (a->drawn_bars > b->drawn_bars) - (a->drawn_bars < b->drawn_bars);
    if (!order) order = (a->modal_back > b->modal_back) - (a->modal_back < b->modal_back);
    if (!order) order = (a->tabbed > b->tabbed) - (a->tabbed < b->tabbed);
    return order;
}
struct core_engine_navigation_navigation_option core_engine_navigation_navigation_option_clone(struct core_engine_navigation_navigation_option x) {
    struct core_engine_navigation_navigation_option copy = x;
    if (copy.some) copy.value = core_engine_navigation_navigation_clone(&copy.value);
    return copy;
}
bool core_engine_navigation_navigation_option_equal(struct core_engine_navigation_navigation_option a, struct core_engine_navigation_navigation_option b) {
    return a.some == b.some && (!a.some || core_engine_navigation_navigation_equal(&a.value, &b.value));
}
int core_engine_navigation_navigation_option_compare(struct core_engine_navigation_navigation_option a, struct core_engine_navigation_navigation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return core_engine_navigation_navigation_compare(&a.value, &b.value);
}
struct u32_dialog_root_map u32_dialog_root_map_clone(struct u32_dialog_root_map x) {
    struct u32_dialog_root_map copy = COPY(x);
    return copy;
}
bool u32_dialog_root_map_equal(struct u32_dialog_root_map a, struct u32_dialog_root_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && dialog_root_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u32_dialog_root_map_compare(struct u32_dialog_root_map a, struct u32_dialog_root_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = dialog_root_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct dialogs dialogs_clone(const struct dialogs *x) {
    struct dialogs copy = *x;
    copy.roots = u32_dialog_root_map_clone(copy.roots);
    copy.ids = u32_slice_map_clone(copy.ids);
    copy.targets = slice_u32_set_map_clone(copy.targets);
    copy.parts = u32_properties_properties_bool_pair_map_clone(copy.parts);
#if EXACT_INVOKERS
    copy.offers = slice_u32_set_map_clone(copy.offers);
#endif
#if EXACT_POPOVER_ANCHOR
    copy.names = u32_slice_option_x2_map_clone(copy.names);
#endif
    return copy;
}
bool dialogs_equal(const struct dialogs *a, const struct dialogs *b) {
    return u32_dialog_root_map_equal(a->roots, b->roots)
        && u32_slice_map_equal(a->ids, b->ids)
        && slice_u32_set_map_equal(a->targets, b->targets)
        && u32_properties_properties_bool_pair_map_equal(a->parts, b->parts)
#if EXACT_INVOKERS
        && slice_u32_set_map_equal(a->offers, b->offers)
#endif
#if EXACT_POPOVER_ANCHOR
        && u32_slice_option_x2_map_equal(a->names, b->names)
#endif
        ;
}
int dialogs_compare(const struct dialogs *a, const struct dialogs *b) {
    int order = 0;
    if (!order) order = u32_dialog_root_map_compare(a->roots, b->roots);
    if (!order) order = u32_slice_map_compare(a->ids, b->ids);
    if (!order) order = slice_u32_set_map_compare(a->targets, b->targets);
    if (!order) order = u32_properties_properties_bool_pair_map_compare(a->parts, b->parts);
#if EXACT_INVOKERS
    if (!order) order = slice_u32_set_map_compare(a->offers, b->offers);
#endif
#if EXACT_POPOVER_ANCHOR
    if (!order) order = u32_slice_option_x2_map_compare(a->names, b->names);
#endif
    return order;
}
struct helpers_projection helpers_projection_clone(const struct helpers_projection *x) {
    struct helpers_projection copy = *x;
    copy.rows = published_rows_clone(&copy.rows);
    copy.tables = scene_tables_clone(&copy.tables);
    copy.keyed = helpers_keyed_clone(&copy.keyed);
    copy.stacking_inputs = SHARE(copy.stacking_inputs);
#if EXACT_NATIVE
    copy.nav = core_engine_navigation_navigation_option_clone(copy.nav);
    copy.dialogs = dialogs_clone(&copy.dialogs);
#endif
    return copy;
}
bool helpers_projection_equal(const struct helpers_projection *a, const struct helpers_projection *b) {
    return published_rows_equal(&a->rows, &b->rows)
        && scene_tables_equal(&a->tables, &b->tables)
        && helpers_keyed_equal(&a->keyed, &b->keyed)
        && (a->stacking_inputs == b->stacking_inputs || (a->stacking_inputs && b->stacking_inputs && scene_stacking_retained_slot_id_equal(a->stacking_inputs, b->stacking_inputs)))
#if EXACT_NATIVE
        && core_engine_navigation_navigation_option_equal(a->nav, b->nav)
        && dialogs_equal(&a->dialogs, &b->dialogs)
#endif
        ;
}
int helpers_projection_compare(const struct helpers_projection *a, const struct helpers_projection *b) {
    int order = 0;
    if (!order) order = published_rows_compare(&a->rows, &b->rows);
    if (!order) order = scene_tables_compare(&a->tables, &b->tables);
    if (!order) order = helpers_keyed_compare(&a->keyed, &b->keyed);
    if (!order) order = (!a->stacking_inputs || !b->stacking_inputs ? !!a->stacking_inputs - !!b->stacking_inputs : scene_stacking_retained_slot_id_compare(a->stacking_inputs, b->stacking_inputs));
#if EXACT_NATIVE
    if (!order) order = core_engine_navigation_navigation_option_compare(a->nav, b->nav);
    if (!order) order = dialogs_compare(&a->dialogs, &b->dialogs);
#endif
    return order;
}
struct helpers_projection_option helpers_projection_option_clone(struct helpers_projection_option x) {
    struct helpers_projection_option copy = x;
    if (copy.some) copy.value = helpers_projection_clone(&copy.value);
    return copy;
}
bool helpers_projection_option_equal(struct helpers_projection_option a, struct helpers_projection_option b) {
    return a.some == b.some && (!a.some || helpers_projection_equal(&a.value, &b.value));
}
int helpers_projection_option_compare(struct helpers_projection_option a, struct helpers_projection_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return helpers_projection_compare(&a.value, &b.value);
}
struct visit_placement visit_placement_clone(struct visit_placement x) {
    return x;
}
bool visit_placement_equal(struct visit_placement a, struct visit_placement b) {
    return a.visit == b.visit && a.source == b.source && slot_id_equal(a.slot, b.slot);
}
int visit_placement_compare(struct visit_placement a, struct visit_placement b) {
    int order = (a.visit > b.visit) - (a.visit < b.visit);
    if (!order) order = (a.source > b.source) - (a.source < b.source);
    return order ? order : slot_id_compare(a.slot, b.slot);
}
struct visit_placement_option visit_placement_option_clone(struct visit_placement_option x) {
    return x;
}
bool visit_placement_option_equal(struct visit_placement_option a, struct visit_placement_option b) {
    return a.some == b.some && (!a.some || visit_placement_equal(a.value, b.value));
}
int visit_placement_option_compare(struct visit_placement_option a, struct visit_placement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return visit_placement_compare(a.value, b.value);
}
struct routing_entries routing_entries_clone(const struct routing_entries *x) {
    struct routing_entries copy = *x;
    copy.rows = u64_scene_entry_slice_pair_map_clone(copy.rows);
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    copy.history = copy.history ? BOX(history_clone(copy.history)) : nullptr;
#endif
    copy.undimmed = u64_slot_id_pair_list_clone(copy.undimmed);
#if EXACT_NATIVE
    copy.pushed = u64_set_clone(copy.pushed);
#endif
    return copy;
}
bool routing_entries_equal(const struct routing_entries *a, const struct routing_entries *b) {
    return u64_scene_entry_slice_pair_map_equal(a->rows, b->rows)
#if EXACT_NATIVE && EXACT_HOST_APPKIT
        && (a->history == b->history || (a->history && b->history && history_equal(a->history, b->history)))
#endif
        && visit_placement_option_equal(a->inspector, b->inspector)
#if EXACT_NATIVE
        && visit_placement_option_equal(a->search, b->search)
#endif
        && u64_slot_id_pair_list_equal(a->undimmed, b->undimmed)
#if EXACT_HOST_APPKIT
        && column_rect_option_equal(a->inspector_column, b->inspector_column)
#endif
#if EXACT_NATIVE
        && u64_set_equal(a->pushed, b->pushed)
#endif
        ;
}
int routing_entries_compare(const struct routing_entries *a, const struct routing_entries *b) {
    int order = 0;
    if (!order) order = u64_scene_entry_slice_pair_map_compare(a->rows, b->rows);
#if EXACT_NATIVE && EXACT_HOST_APPKIT
    if (!order) order = (!a->history || !b->history ? !!a->history - !!b->history : history_compare(a->history, b->history));
#endif
    if (!order) order = visit_placement_option_compare(a->inspector, b->inspector);
#if EXACT_NATIVE
    if (!order) order = visit_placement_option_compare(a->search, b->search);
#endif
    if (!order) order = u64_slot_id_pair_list_compare(a->undimmed, b->undimmed);
#if EXACT_HOST_APPKIT
    if (!order) order = column_rect_option_compare(a->inspector_column, b->inspector_column);
#endif
#if EXACT_NATIVE
    if (!order) order = u64_set_compare(a->pushed, b->pushed);
#endif
    return order;
}
struct row_pair_config row_pair_config_clone(struct row_pair_config x) {
    return x;
}
bool row_pair_config_equal(struct row_pair_config a, struct row_pair_config b) {
    return a.collect == b.collect;
}
int row_pair_config_compare(struct row_pair_config a, struct row_pair_config b) {
    return 0;
}
struct row_pair_config_option row_pair_config_option_clone(struct row_pair_config_option x) {
    return x;
}
bool row_pair_config_option_equal(struct row_pair_config_option a, struct row_pair_config_option b) {
    return a.some == b.some && (!a.some || row_pair_config_equal(a.value, b.value));
}
int row_pair_config_option_compare(struct row_pair_config_option a, struct row_pair_config_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return row_pair_config_compare(a.value, b.value);
}
struct publication_state publication_state_clone(const struct publication_state *x) {
    struct publication_state copy = *x;
#if EXACT_NATIVE
    copy.scene = producer_clone(&copy.scene);
#else
    copy.scene = publisher_clone(&copy.scene);
#endif
    copy.sites = publication_sites_clone(&copy.sites);
    copy.numbers = node_numbers_clone(&copy.numbers);
    copy.last = helpers_projection_option_clone(copy.last);
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT || EXACT_RANGE_FRAMES
    copy.measured = copy.measured ? BOX(state_measured_clone(copy.measured)) : nullptr;
#endif
    copy.entries = routing_entries_clone(&copy.entries);
    copy.covered = covered_covered_clone(&copy.covered);
#if EXACT_NATIVE
    copy.covered_headers = slot_id_set_clone(copy.covered_headers);
    copy.dialogs = dialog_state_clone(&copy.dialogs);
#endif
    return copy;
}
bool publication_state_equal(const struct publication_state *a, const struct publication_state *b) {
    return true
#if EXACT_NATIVE
        && producer_equal(&a->scene, &b->scene)
#else
        && publisher_equal(&a->scene, &b->scene)
#endif
        && a->generation == b->generation
        && a->moves == b->moves
        && a->fades == b->fades
        && publication_sites_equal(&a->sites, &b->sites)
        && node_numbers_equal(&a->numbers, &b->numbers)
        && helpers_projection_option_equal(a->last, b->last)
        && u64_option_equal(a->frame_epoch, b->frame_epoch)
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT || EXACT_RANGE_FRAMES
        && (a->measured == b->measured || (a->measured && b->measured && state_measured_equal(a->measured, b->measured)))
#endif
        && routing_entries_equal(&a->entries, &b->entries)
        && covered_covered_equal(&a->covered, &b->covered)
#if EXACT_NATIVE
        && slot_id_set_equal(a->covered_headers, b->covered_headers)
#endif
        && host_publication_equal(&a->status, &b->status)
#if EXACT_NATIVE
        && u64_u64_pair_equal(a->held, b->held)
        && native_decision_equal(a->native_decision, b->native_decision)
        && a->key_receiver_installed == b->key_receiver_installed
        && a->scroll_live == b->scroll_live
        && f64_option_equal(a->places_lists, b->places_lists)
        && dialog_state_equal(&a->dialogs, &b->dialogs)
#endif
#if !EXACT_ANDROID
        && row_pair_config_option_equal(a->row_pairs, b->row_pairs)
#endif
        ;
}
int publication_state_compare(const struct publication_state *a, const struct publication_state *b) {
    int order = 0;
#if EXACT_NATIVE
    if (!order) order = producer_compare(&a->scene, &b->scene);
#else
    if (!order) order = publisher_compare(&a->scene, &b->scene);
#endif
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->moves > b->moves) - (a->moves < b->moves);
    if (!order) order = (a->fades > b->fades) - (a->fades < b->fades);
    if (!order) order = publication_sites_compare(&a->sites, &b->sites);
    if (!order) order = node_numbers_compare(&a->numbers, &b->numbers);
    if (!order) order = helpers_projection_option_compare(a->last, b->last);
    if (!order) order = u64_option_compare(a->frame_epoch, b->frame_epoch);
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT || EXACT_RANGE_FRAMES
    if (!order) order = (!a->measured || !b->measured ? !!a->measured - !!b->measured : state_measured_compare(a->measured, b->measured));
#endif
    if (!order) order = routing_entries_compare(&a->entries, &b->entries);
    if (!order) order = covered_covered_compare(&a->covered, &b->covered);
#if EXACT_NATIVE
    if (!order) order = slot_id_set_compare(a->covered_headers, b->covered_headers);
#endif
    if (!order) order = host_publication_compare(&a->status, &b->status);
#if EXACT_NATIVE
    if (!order) order = u64_u64_pair_compare(a->held, b->held);
    if (!order) order = native_decision_compare(a->native_decision, b->native_decision);
    if (!order) order = (a->key_receiver_installed > b->key_receiver_installed) - (a->key_receiver_installed < b->key_receiver_installed);
    if (!order) order = (a->scroll_live > b->scroll_live) - (a->scroll_live < b->scroll_live);
    if (!order) order = f64_option_compare(a->places_lists, b->places_lists);
    if (!order) order = dialog_state_compare(&a->dialogs, &b->dialogs);
#endif
#if !EXACT_ANDROID
    if (!order) order = row_pair_config_option_compare(a->row_pairs, b->row_pairs);
#endif
    return order;
}
struct slot_id_wake_holder_map slot_id_wake_holder_map_clone(struct slot_id_wake_holder_map x) {
    struct slot_id_wake_holder_map copy = COPY(x);
    EACH (item, copy) {
        item->value = wake_holder_clone(&item->value);
    }
    return copy;
}
bool slot_id_wake_holder_map_equal(struct slot_id_wake_holder_map a, struct slot_id_wake_holder_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && wake_holder_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_wake_holder_map_compare(struct slot_id_wake_holder_map a, struct slot_id_wake_holder_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = wake_holder_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_chain_node_map slot_id_chain_node_map_clone(struct slot_id_chain_node_map x) {
    struct slot_id_chain_node_map copy = COPY(x);
    EACH (item, copy) {
        item->value = chain_node_clone(&item->value);
    }
    return copy;
}
bool slot_id_chain_node_map_equal(struct slot_id_chain_node_map a, struct slot_id_chain_node_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && chain_node_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_chain_node_map_compare(struct slot_id_chain_node_map a, struct slot_id_chain_node_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = chain_node_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct wake_holders wake_holders_clone(const struct wake_holders *x) {
    struct wake_holders copy = *x;
    copy.holders = slot_id_wake_holder_map_clone(copy.holders);
    copy.chain = slot_id_chain_node_map_clone(copy.chain);
    copy.seen = slot_id_list_clone(copy.seen);
    copy.open = slice_list_clone(copy.open);
    return copy;
}
bool wake_holders_equal(const struct wake_holders *a, const struct wake_holders *b) {
    return slot_id_wake_holder_map_equal(a->holders, b->holders) && slot_id_chain_node_map_equal(a->chain, b->chain) && a->contributing == b->contributing && wakelock_equal(a->state, b->state) && a->bound == b->bound && a->cold == b->cold && slot_id_list_equal(a->seen, b->seen) && slice_list_equal(a->open, b->open) && a->visits == b->visits;
}
int wake_holders_compare(const struct wake_holders *a, const struct wake_holders *b) {
    int order = slot_id_wake_holder_map_compare(a->holders, b->holders);
    if (!order) order = slot_id_chain_node_map_compare(a->chain, b->chain);
    if (!order) order = (a->contributing > b->contributing) - (a->contributing < b->contributing);
    if (!order) order = wakelock_compare(a->state, b->state);
    if (!order) order = (a->bound > b->bound) - (a->bound < b->bound);
    if (!order) order = (a->cold > b->cold) - (a->cold < b->cold);
    if (!order) order = slot_id_list_compare(a->seen, b->seen);
    if (!order) order = slice_list_compare(a->open, b->open);
    return order ? order : (a->visits > b->visits) - (a->visits < b->visits);
}
struct orientation orientation_clone(struct orientation x) {
    return x;
}
bool orientation_equal(struct orientation a, struct orientation b) {
    return a.incarnation == b.incarnation && a.revision == b.revision && a.mask == b.mask;
}
int orientation_compare(struct orientation a, struct orientation b) {
    int order = (a.incarnation > b.incarnation) - (a.incarnation < b.incarnation);
    if (!order) order = (a.revision > b.revision) - (a.revision < b.revision);
    return order ? order : (a.mask > b.mask) - (a.mask < b.mask);
}
struct slot_id_orientation_holder_map slot_id_orientation_holder_map_clone(struct slot_id_orientation_holder_map x) {
    struct slot_id_orientation_holder_map copy = COPY(x);
    EACH (item, copy) {
        item->value = orientation_holder_clone(&item->value);
    }
    return copy;
}
bool slot_id_orientation_holder_map_equal(struct slot_id_orientation_holder_map a, struct slot_id_orientation_holder_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && orientation_holder_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_orientation_holder_map_compare(struct slot_id_orientation_holder_map a, struct slot_id_orientation_holder_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = orientation_holder_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_orientation_ancestor_map slot_id_orientation_ancestor_map_clone(struct slot_id_orientation_ancestor_map x) {
    struct slot_id_orientation_ancestor_map copy = COPY(x);
    EACH (item, copy) {
        item->value = orientation_ancestor_clone(&item->value);
    }
    return copy;
}
bool slot_id_orientation_ancestor_map_equal(struct slot_id_orientation_ancestor_map a, struct slot_id_orientation_ancestor_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_equal(a.at[i].key, b.at[i].key) && orientation_ancestor_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slot_id_orientation_ancestor_map_compare(struct slot_id_orientation_ancestor_map a, struct slot_id_orientation_ancestor_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_compare(a.at[i].key, b.at[i].key);
        if (!order) order = orientation_ancestor_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct orientation_holders orientation_holders_clone(const struct orientation_holders *x) {
    struct orientation_holders copy = *x;
    copy.holders = slot_id_orientation_holder_map_clone(copy.holders);
    copy.ancestors = slot_id_orientation_ancestor_map_clone(copy.ancestors);
    copy.seen = slot_id_list_clone(copy.seen);
    copy.open = slice_list_clone(copy.open);
    copy.constraints = u32_u8_pair_size_map_clone(copy.constraints);
    copy.conflicts = u32_u8_pair_list_set_clone(copy.conflicts);
    copy.pending = slot_id_set_clone(copy.pending);
    return copy;
}
bool orientation_holders_equal(const struct orientation_holders *a, const struct orientation_holders *b) {
    return a->bound == b->bound && a->cold == b->cold && orientation_equal(a->state, b->state) && a->base == b->base && a->natural == b->natural && a->observed == b->observed && slot_id_orientation_holder_map_equal(a->holders, b->holders) && slot_id_orientation_ancestor_map_equal(a->ancestors, b->ancestors) && slot_id_list_equal(a->seen, b->seen) && slice_list_equal(a->open, b->open) && size_x4_equal(&a->excluded, &b->excluded) && u32_u8_pair_size_map_equal(a->constraints, b->constraints) && u32_u8_pair_list_set_equal(a->conflicts, b->conflicts) && slot_id_set_equal(a->pending, b->pending);
}
int orientation_holders_compare(const struct orientation_holders *a, const struct orientation_holders *b) {
    int order = (a->bound > b->bound) - (a->bound < b->bound);
    if (!order) order = (a->cold > b->cold) - (a->cold < b->cold);
    if (!order) order = orientation_compare(a->state, b->state);
    if (!order) order = (a->base > b->base) - (a->base < b->base);
    if (!order) order = (a->natural > b->natural) - (a->natural < b->natural);
    if (!order) order = (a->observed > b->observed) - (a->observed < b->observed);
    if (!order) order = slot_id_orientation_holder_map_compare(a->holders, b->holders);
    if (!order) order = slot_id_orientation_ancestor_map_compare(a->ancestors, b->ancestors);
    if (!order) order = slot_id_list_compare(a->seen, b->seen);
    if (!order) order = slice_list_compare(a->open, b->open);
    if (!order) order = size_x4_compare(&a->excluded, &b->excluded);
    if (!order) order = u32_u8_pair_size_map_compare(a->constraints, b->constraints);
    if (!order) order = u32_u8_pair_list_set_compare(a->conflicts, b->conflicts);
    return order ? order : slot_id_set_compare(a->pending, b->pending);
}
struct call_metrics call_metrics_clone(const struct call_metrics *x) {
    struct call_metrics copy = *x;
#if CORE_ENGINE_APP_MODULES
    copy.activated = u64_content_owner_id_map_clone(copy.activated);
#endif
#if CORE_ENGINE_NAMES_ISSUERS
    copy.issuers = u64_str_id_map_clone(copy.issuers);
#endif
#if CORE_ENGINE_APP_MODULES
    copy.streams = streams_clone(&copy.streams);
#endif
#if EXACT_LIVE_STREAMS
    copy.live = events_live_clone(&copy.live);
#endif
    copy.refusals = u64_slice_map_clone(copy.refusals);
    return copy;
}
bool call_metrics_equal(const struct call_metrics *a, const struct call_metrics *b) {
    return true
#if CORE_ENGINE_APP_MODULES
        && u64_content_owner_id_map_equal(a->activated, b->activated)
#endif
#if CORE_ENGINE_NAMES_ISSUERS
        && u64_str_id_map_equal(a->issuers, b->issuers)
#endif
#if CORE_ENGINE_APP_MODULES
        && streams_equal(&a->streams, &b->streams)
#endif
#if EXACT_LIVE_STREAMS
        && events_live_equal(&a->live, &b->live)
#endif
        && u64_slice_map_equal(a->refusals, b->refusals)
        && a->keep_finished == b->keep_finished
        && a->settled == b->settled
        && a->ticket_visits == b->ticket_visits;
}
int call_metrics_compare(const struct call_metrics *a, const struct call_metrics *b) {
    int order = 0;
#if CORE_ENGINE_APP_MODULES
    if (!order) order = u64_content_owner_id_map_compare(a->activated, b->activated);
#endif
#if CORE_ENGINE_NAMES_ISSUERS
    if (!order) order = u64_str_id_map_compare(a->issuers, b->issuers);
#endif
#if CORE_ENGINE_APP_MODULES
    if (!order) order = streams_compare(&a->streams, &b->streams);
#endif
#if EXACT_LIVE_STREAMS
    if (!order) order = events_live_compare(&a->live, &b->live);
#endif
    if (!order) order = u64_slice_map_compare(a->refusals, b->refusals);
    if (!order) order = (a->keep_finished > b->keep_finished) - (a->keep_finished < b->keep_finished);
    if (!order) order = (a->settled > b->settled) - (a->settled < b->settled);
    if (!order) order = (a->ticket_visits > b->ticket_visits) - (a->ticket_visits < b->ticket_visits);
    return order;
}
struct development_sites development_sites_clone(const struct development_sites *x) {
    struct development_sites copy = *x;
    copy.entries = u8_u64_pair_slice_u32_x2_pair_map_clone(copy.entries);
    copy.files = slice_list_clone(copy.files);
    return copy;
}
bool development_sites_equal(const struct development_sites *a, const struct development_sites *b) {
    return u8_u64_pair_slice_u32_x2_pair_map_equal(a->entries, b->entries) && slice_list_equal(a->files, b->files);
}
int development_sites_compare(const struct development_sites *a, const struct development_sites *b) {
    int order = u8_u64_pair_slice_u32_x2_pair_map_compare(a->entries, b->entries);
    return order ? order : slice_list_compare(a->files, b->files);
}
struct development_sites_option development_sites_option_clone(struct development_sites_option x) {
    struct development_sites_option copy = x;
    if (copy.some) copy.value = development_sites_clone(&copy.value);
    return copy;
}
bool development_sites_option_equal(struct development_sites_option a, struct development_sites_option b) {
    return a.some == b.some && (!a.some || development_sites_equal(&a.value, &b.value));
}
int development_sites_option_compare(struct development_sites_option a, struct development_sites_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return development_sites_compare(&a.value, &b.value);
}
struct inspection_state inspection_state_clone(const struct inspection_state *x) {
    struct inspection_state copy = *x;
    copy.sites = development_sites_option_clone(copy.sites);
#if EXACT_ENGINE_DEVELOPMENT
    copy.dev = copy.dev ? BOX(dev_state_clone(copy.dev)) : nullptr;
#endif
    return copy;
}
bool inspection_state_equal(const struct inspection_state *a, const struct inspection_state *b) {
    return development_sites_option_equal(a->sites, b->sites)
#if EXACT_ENGINE_DEVELOPMENT
        && (a->dev == b->dev || (a->dev && b->dev && dev_state_equal(a->dev, b->dev)))
#endif
        ;
}
int inspection_state_compare(const struct inspection_state *a, const struct inspection_state *b) {
    int order = 0;
    if (!order) order = development_sites_option_compare(a->sites, b->sites);
#if EXACT_ENGINE_DEVELOPMENT
    if (!order) order = (!a->dev || !b->dev ? !!a->dev - !!b->dev : dev_state_compare(a->dev, b->dev));
#endif
    return order;
}
struct core_engine_core_engine core_engine_core_engine_clone(const struct core_engine_core_engine *x) {
    struct core_engine_core_engine copy = *x;
    copy.plan = SHARE(copy.plan);
    copy.admitted = boot_admitted_clone(&copy.admitted);
    copy.session = state_session_option_clone(copy.session);
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    copy.shared_settings = SHARE(copy.shared_settings);
#endif
#if CORE_ENGINE_TYPED_DRAG
    copy.drag_owner = drag_owner_option_clone(copy.drag_owner);
#endif
    copy.queue = queued_input_list_clone(copy.queue);
#if EXACT_BACK_FENCE_ACTIVE
    copy.back_fences = u64_u64_u64_option_pair_list_pair_clone(&copy.back_fences);
#endif
    copy.receiver = submit_receiver_clone(&copy.receiver);
    copy.window = window_state_clone(&copy.window);
    copy.host = host_config_clone(&copy.host);
    copy.log = turn_log_clone(&copy.log);
    copy.view = publication_state_clone(&copy.view);
    copy.kept = copy.kept ? BOX(kept_store_clone(copy.kept)) : nullptr;
#if CORE_ENGINE_SSR
    copy.reply_failure = core_data_failure_option_clone(copy.reply_failure);
#endif
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
    copy.wake = wake_holders_clone(&copy.wake);
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
    copy.orientation = orientation_holders_clone(&copy.orientation);
#endif
    copy.calls = call_metrics_clone(&copy.calls);
    copy.inspect = inspection_state_clone(&copy.inspect);
    return copy;
}
bool core_engine_core_engine_equal(const struct core_engine_core_engine *a, const struct core_engine_core_engine *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan)))
        && boot_admitted_equal(&a->admitted, &b->admitted)
        && state_session_option_equal(a->session, b->session)
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
        && (a->shared_settings == b->shared_settings || (a->shared_settings && b->shared_settings && shared_settings_shared_equal(a->shared_settings, b->shared_settings)))
#endif
#if CORE_ENGINE_TYPED_DRAG
        && drag_owner_option_equal(a->drag_owner, b->drag_owner)
#endif
        && a->closed == b->closed
        && a->retired == b->retired
        && slice_equal(a->url, b->url)
        && queued_input_list_equal(a->queue, b->queue)
#if EXACT_BACK_FENCE_ACTIVE
        && u64_u64_u64_option_pair_list_pair_equal(&a->back_fences, &b->back_fences)
#endif
        && submit_receiver_equal(&a->receiver, &b->receiver)
        && reply_epoch_option_equal(a->reply_epoch, b->reply_epoch)
        && window_state_equal(&a->window, &b->window)
        && host_config_equal(&a->host, &b->host)
        && turn_log_equal(&a->log, &b->log)
        && clock_state_equal(&a->timing, &b->timing)
        && publication_state_equal(&a->view, &b->view)
        && (a->kept == b->kept || (a->kept && b->kept && kept_store_equal(a->kept, b->kept)))
#if CORE_ENGINE_SSR
        && core_data_failure_option_equal(a->reply_failure, b->reply_failure)
#endif
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
        && wake_holders_equal(&a->wake, &b->wake)
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
        && orientation_holders_equal(&a->orientation, &b->orientation)
#endif
        && call_metrics_equal(&a->calls, &b->calls)
        && inspection_state_equal(&a->inspect, &b->inspect);
}
int core_engine_core_engine_compare(const struct core_engine_core_engine *a, const struct core_engine_core_engine *b) {
    int order = 0;
    if (!order) order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = boot_admitted_compare(&a->admitted, &b->admitted);
    if (!order) order = state_session_option_compare(a->session, b->session);
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    if (!order) order = (!a->shared_settings || !b->shared_settings ? !!a->shared_settings - !!b->shared_settings : shared_settings_shared_compare(a->shared_settings, b->shared_settings));
#endif
#if CORE_ENGINE_TYPED_DRAG
    if (!order) order = drag_owner_option_compare(a->drag_owner, b->drag_owner);
#endif
    if (!order) order = 0;
    if (!order) order = (a->retired > b->retired) - (a->retired < b->retired);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = queued_input_list_compare(a->queue, b->queue);
#if EXACT_BACK_FENCE_ACTIVE
    if (!order) order = u64_u64_u64_option_pair_list_pair_compare(&a->back_fences, &b->back_fences);
#endif
    if (!order) order = submit_receiver_compare(&a->receiver, &b->receiver);
    if (!order) order = reply_epoch_option_compare(a->reply_epoch, b->reply_epoch);
    if (!order) order = window_state_compare(&a->window, &b->window);
    if (!order) order = host_config_compare(&a->host, &b->host);
    if (!order) order = turn_log_compare(&a->log, &b->log);
    if (!order) order = clock_state_compare(&a->timing, &b->timing);
    if (!order) order = publication_state_compare(&a->view, &b->view);
    if (!order) order = (!a->kept || !b->kept ? !!a->kept - !!b->kept : kept_store_compare(a->kept, b->kept));
#if CORE_ENGINE_SSR
    if (!order) order = core_data_failure_option_compare(a->reply_failure, b->reply_failure);
#endif
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
    if (!order) order = wake_holders_compare(&a->wake, &b->wake);
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
    if (!order) order = orientation_holders_compare(&a->orientation, &b->orientation);
#endif
    if (!order) order = call_metrics_compare(&a->calls, &b->calls);
    if (!order) order = inspection_state_compare(&a->inspect, &b->inspect);
    return order;
}
struct scene_head_option scene_head_option_clone(struct scene_head_option x) {
    struct scene_head_option copy = x;
    if (copy.some) copy.value = scene_head_clone(&copy.value);
    return copy;
}
bool scene_head_option_equal(struct scene_head_option a, struct scene_head_option b) {
    return a.some == b.some && (!a.some || scene_head_equal(&a.value, &b.value));
}
int scene_head_option_compare(struct scene_head_option a, struct scene_head_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scene_head_compare(&a.value, &b.value);
}
struct publication_stamp_option publication_stamp_option_clone(struct publication_stamp_option x) {
    return x;
}
bool publication_stamp_option_equal(struct publication_stamp_option a, struct publication_stamp_option b) {
    return a.some == b.some && (!a.some || publication_stamp_equal(a.value, b.value));
}
int publication_stamp_option_compare(struct publication_stamp_option a, struct publication_stamp_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return publication_stamp_compare(a.value, b.value);
}
struct flight_option flight_option_clone(struct flight_option x) {
    return x;
}
bool flight_option_equal(struct flight_option a, struct flight_option b) {
    return a.some == b.some && (!a.some || flight_equal(&a.value, &b.value));
}
int flight_option_compare(struct flight_option a, struct flight_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return flight_compare(&a.value, &b.value);
}
struct core_drawing core_drawing_clone(const struct core_drawing *x) {
    struct core_drawing copy = *x;
    copy.core = core_engine_core_engine_clone(&copy.core);
    copy.drawers = slice_set_clone(copy.drawers);
    copy.incarnation = draw_incarnation_clone(&copy.incarnation);
    copy.draws = draw_records_clone(&copy.draws);
    copy.scene = scene_head_option_clone(copy.scene);
#if EXACT_APP_CALLS
    copy.resources = draw_resources_resources_clone(&copy.resources);
#endif
    copy.surface_cache = surface_plan_cache_clone(&copy.surface_cache);
    copy.observe = observe_cache_clone(&copy.observe);
    return copy;
}
bool core_drawing_equal(const struct core_drawing *a, const struct core_drawing *b) {
    return core_engine_core_engine_equal(&a->core, &b->core)
        && slice_set_equal(a->drawers, b->drawers)
        && draw_incarnation_equal(&a->incarnation, &b->incarnation)
        && a->scale == b->scale
        && u32_option_equal(a->platform_accent, b->platform_accent)
        && draw_records_equal(&a->draws, &b->draws)
        && scene_head_option_equal(a->scene, b->scene)
        && a->issued == b->issued
        && publication_stamp_option_equal(a->shown, b->shown)
#if EXACT_NATIVE
        && publication_stamp_option_equal(a->previous, b->previous)
#endif
        && flight_option_equal(a->flight, b->flight)
        && a->whole == b->whole
#if EXACT_APP_CALLS
        && draw_resources_resources_equal(&a->resources, &b->resources)
#endif
        && surface_plan_cache_equal(&a->surface_cache, &b->surface_cache)
        && observe_cache_equal(&a->observe, &b->observe);
}
int core_drawing_compare(const struct core_drawing *a, const struct core_drawing *b) {
    int order = 0;
    if (!order) order = core_engine_core_engine_compare(&a->core, &b->core);
    if (!order) order = slice_set_compare(a->drawers, b->drawers);
    if (!order) order = draw_incarnation_compare(&a->incarnation, &b->incarnation);
    if (!order) order = (a->scale > b->scale) - (a->scale < b->scale);
    if (!order) order = u32_option_compare(a->platform_accent, b->platform_accent);
    if (!order) order = draw_records_compare(&a->draws, &b->draws);
    if (!order) order = scene_head_option_compare(a->scene, b->scene);
    if (!order) order = (a->issued > b->issued) - (a->issued < b->issued);
    if (!order) order = publication_stamp_option_compare(a->shown, b->shown);
#if EXACT_NATIVE
    if (!order) order = publication_stamp_option_compare(a->previous, b->previous);
#endif
    if (!order) order = flight_option_compare(a->flight, b->flight);
    if (!order) order = (a->whole > b->whole) - (a->whole < b->whole);
#if EXACT_APP_CALLS
    if (!order) order = draw_resources_resources_compare(&a->resources, &b->resources);
#endif
    if (!order) order = surface_plan_cache_compare(&a->surface_cache, &b->surface_cache);
    if (!order) order = observe_cache_compare(&a->observe, &b->observe);
    return order;
}
struct feeds_reading feeds_reading_clone(const struct feeds_reading *x) {
    struct feeds_reading copy = *x;
    copy.body = u8_list_option_clone(copy.body);
    return copy;
}
bool feeds_reading_equal(const struct feeds_reading *a, const struct feeds_reading *b) {
    return core_data_target_equal(&a->target, &b->target) && u8_list_option_equal(a->body, b->body) && slice_option_equal(a->tag, b->tag) && a->quiet == b->quiet && a->passing == b->passing && a->changed == b->changed;
}
int feeds_reading_compare(const struct feeds_reading *a, const struct feeds_reading *b) {
    int order = core_data_target_compare(&a->target, &b->target);
    if (!order) order = u8_list_option_compare(a->body, b->body);
    if (!order) order = slice_option_compare(a->tag, b->tag);
    if (!order) order = (a->quiet > b->quiet) - (a->quiet < b->quiet);
    if (!order) order = (a->passing > b->passing) - (a->passing < b->passing);
    return order ? order : (a->changed > b->changed) - (a->changed < b->changed);
}
struct option_group_list option_group_list_clone(struct option_group_list x) {
    struct option_group_list copy = COPY(x);
    return copy;
}
bool option_group_list_equal(struct option_group_list a, struct option_group_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(option_group_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int option_group_list_compare(struct option_group_list a, struct option_group_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = option_group_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct desktop_choices desktop_choices_clone(const struct desktop_choices *x) {
    struct desktop_choices copy = *x;
    copy.options = field_choice_list_clone(copy.options);
#if !EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS
    copy.groups = option_group_list_clone(copy.groups);
#endif
    return copy;
}
bool desktop_choices_equal(const struct desktop_choices *a, const struct desktop_choices *b) {
    return field_choice_list_equal(a->options, b->options)
        && size_option_equal(a->selected, b->selected)
#if !EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS
        && option_group_list_equal(a->groups, b->groups)
#endif
        ;
}
int desktop_choices_compare(const struct desktop_choices *a, const struct desktop_choices *b) {
    int order = 0;
    if (!order) order = field_choice_list_compare(a->options, b->options);
    if (!order) order = size_option_compare(a->selected, b->selected);
#if !EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS
    if (!order) order = option_group_list_compare(a->groups, b->groups);
#endif
    return order;
}
struct option_group option_group_clone(const struct option_group *x) {
    return *x;
}
bool option_group_equal(const struct option_group *a, const struct option_group *b) {
    return slice_equal(a->label, b->label) && size_range_equal(a->options, b->options);
}
int option_group_compare(const struct option_group *a, const struct option_group *b) {
    int order = slice_compare(a->label, b->label);
    return order ? order : size_range_compare(a->options, b->options);
}
struct menu_row menu_row_clone(struct menu_row x) {
    return x;
}
bool menu_row_equal(struct menu_row a, struct menu_row b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case MENU_ROW_HEADING:
        return slice_equal(a.heading, b.heading);
    case MENU_ROW_OPTION:
        return a.option.first == b.option.first && (a.option.second == b.option.second || (a.option.second && b.option.second && field_choice_equal(a.option.second, b.option.second)));
    default:
        return true;
    }
}
int menu_row_compare(struct menu_row a, struct menu_row b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case MENU_ROW_HEADING: {
        return slice_compare(a.heading, b.heading);
    }
    case MENU_ROW_OPTION: {
        int order = (a.option.first > b.option.first) - (a.option.first < b.option.first);
        return order ? order : (!a.option.second || !b.option.second ? !!a.option.second - !!b.option.second : field_choice_compare(a.option.second, b.option.second));
    }
    default:
        return 0;
    }
}
struct form_state form_state_clone(const struct form_state *x) {
    return *x;
}
bool form_state_equal(const struct form_state *a, const struct form_state *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FORM_STATE_TOGGLE:
        return a->toggle.checked == b->toggle.checked && a->toggle.mixed == b->toggle.mixed;
    case FORM_STATE_RANGE:
        return a->range.value == b->range.value && a->range.min == b->range.min && a->range.max == b->range.max && f64_option_equal(a->range.step, b->range.step);
    default:
        return true;
    }
}
int form_state_compare(const struct form_state *a, const struct form_state *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FORM_STATE_TOGGLE: {
        int order = (a->toggle.checked > b->toggle.checked) - (a->toggle.checked < b->toggle.checked);
        return order ? order : (a->toggle.mixed > b->toggle.mixed) - (a->toggle.mixed < b->toggle.mixed);
    }
    case FORM_STATE_RANGE: {
        int order = (a->range.value > b->range.value) - (a->range.value < b->range.value);
        if (!order) order = (a->range.min > b->range.min) - (a->range.min < b->range.min);
        if (!order) order = (a->range.max > b->range.max) - (a->range.max < b->range.max);
        return order ? order : f64_option_compare(a->range.step, b->range.step);
    }
    default:
        return 0;
    }
}
struct share_request_slice share_request_slice_clone(const struct share_request_slice *x) {
    struct share_request_slice copy = *x;
    copy.pictures = slice_list_clone(copy.pictures);
    return copy;
}
bool share_request_slice_equal(const struct share_request_slice *a, const struct share_request_slice *b) {
    return u32_option_equal(a->origin, b->origin)
        && slice_equal(a->title, b->title)
        && slice_equal(a->text, b->text)
        && slice_option_equal(a->url, b->url)
        && slice_list_equal(a->pictures, b->pictures)
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
        && slice_equal(a->html, b->html)
#endif
        ;
}
int share_request_slice_compare(const struct share_request_slice *a, const struct share_request_slice *b) {
    int order = 0;
    if (!order) order = u32_option_compare(a->origin, b->origin);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = slice_option_compare(a->url, b->url);
    if (!order) order = slice_list_compare(a->pictures, b->pictures);
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
    if (!order) order = slice_compare(a->html, b->html);
#endif
    return order;
}
struct share_request_u32 share_request_u32_clone(const struct share_request_u32 *x) {
    struct share_request_u32 copy = *x;
    copy.pictures = u32_list_clone(copy.pictures);
    return copy;
}
bool share_request_u32_equal(const struct share_request_u32 *a, const struct share_request_u32 *b) {
    return u32_option_equal(a->origin, b->origin)
        && slice_equal(a->title, b->title)
        && slice_equal(a->text, b->text)
        && slice_option_equal(a->url, b->url)
        && u32_list_equal(a->pictures, b->pictures)
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
        && slice_equal(a->html, b->html)
#endif
        ;
}
int share_request_u32_compare(const struct share_request_u32 *a, const struct share_request_u32 *b) {
    int order = 0;
    if (!order) order = u32_option_compare(a->origin, b->origin);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = slice_compare(a->text, b->text);
    if (!order) order = slice_option_compare(a->url, b->url);
    if (!order) order = u32_list_compare(a->pictures, b->pictures);
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
    if (!order) order = slice_compare(a->html, b->html);
#endif
    return order;
}
struct host_commands_text_replacement host_commands_text_replacement_clone(const struct host_commands_text_replacement *x) {
    return *x;
}
bool host_commands_text_replacement_equal(const struct host_commands_text_replacement *a, const struct host_commands_text_replacement *b) {
    return slice_equal(a->text, b->text) && u32_x2_option_equal(a->range, b->range) && a->selection == b->selection;
}
int host_commands_text_replacement_compare(const struct host_commands_text_replacement *a, const struct host_commands_text_replacement *b) {
    int order = slice_compare(a->text, b->text);
    if (!order) order = u32_x2_option_compare(a->range, b->range);
    return order ? order : (a->selection > b->selection) - (a->selection < b->selection);
}
struct frame_command frame_command_clone(const struct frame_command *x) {
    return *x;
}
bool frame_command_equal(const struct frame_command *a, const struct frame_command *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
#if EXACT_ANDROID_FRAMES
    case FRAME_COMMAND_NAVIGATE:
        return slice_equal(a->navigate, b->navigate);
    case FRAME_COMMAND_TRAVERSE:
        return a->traverse == b->traverse;
    case FRAME_COMMAND_REPLY:
        return a->reply.first == b->reply.first && slice_equal(a->reply.second, b->reply.second);
#endif
#if EXACT_DOCUMENT_COMMANDS
    case FRAME_COMMAND_POST:
        return slice_equal(a->post, b->post);
#endif
    default:
        return true;
    }
}
int frame_command_compare(const struct frame_command *a, const struct frame_command *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
#if EXACT_ANDROID_FRAMES
    case FRAME_COMMAND_NAVIGATE: {
        return slice_compare(a->navigate, b->navigate);
    }
    case FRAME_COMMAND_TRAVERSE: {
        return (a->traverse > b->traverse) - (a->traverse < b->traverse);
    }
    case FRAME_COMMAND_REPLY: {
        int order = (a->reply.first > b->reply.first) - (a->reply.first < b->reply.first);
        return order ? order : slice_compare(a->reply.second, b->reply.second);
    }
#endif
#if EXACT_DOCUMENT_COMMANDS
    case FRAME_COMMAND_POST: {
        return slice_compare(a->post, b->post);
    }
#endif
    default:
        return 0;
    }
}
struct reveal_target reveal_target_clone(const struct reveal_target *x) {
    return *x;
}
bool reveal_target_equal(const struct reveal_target *a, const struct reveal_target *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REVEAL_TARGET_ELEMENT:
        return slice_equal(a->element, b->element);
    case REVEAL_TARGET_ROW:
        return slot_id_equal(a->row, b->row);
    default:
        return true;
    }
}
int reveal_target_compare(const struct reveal_target *a, const struct reveal_target *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REVEAL_TARGET_ELEMENT: {
        return slice_compare(a->element, b->element);
    }
    case REVEAL_TARGET_ROW: {
        return slot_id_compare(a->row, b->row);
    }
    default:
        return 0;
    }
}
struct reveal_position reveal_position_clone(struct reveal_position x) {
    return x;
}
bool reveal_position_equal(struct reveal_position a, struct reveal_position b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case REVEAL_POSITION_ALIGN:
        return a.align.block == b.align.block && a.align.inline_ == b.align.inline_ && a.align.smooth == b.align.smooth;
    case REVEAL_POSITION_OFFSET:
        return a.offset == b.offset;
    default:
        return true;
    }
}
int reveal_position_compare(struct reveal_position a, struct reveal_position b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case REVEAL_POSITION_ALIGN: {
        int order = (a.align.block > b.align.block) - (a.align.block < b.align.block);
        if (!order) order = (a.align.inline_ > b.align.inline_) - (a.align.inline_ < b.align.inline_);
        return order ? order : (a.align.smooth > b.align.smooth) - (a.align.smooth < b.align.smooth);
    }
    case REVEAL_POSITION_OFFSET: {
        return (a.offset > b.offset) - (a.offset < b.offset);
    }
    default:
        return 0;
    }
}
struct host_command_slice_reveal_target host_command_slice_reveal_target_clone(const struct host_command_slice_reveal_target *x) {
    struct host_command_slice_reveal_target copy = *x;
    switch (copy.kind) {
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REPLACE_TEXT:
        copy.replace_text.second = copy.replace_text.second ? BOX(*copy.replace_text.second) : nullptr;
        break;
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FORMAT:
        copy.format.second = copy.format.second ? BOX(*copy.format.second) : nullptr;
        break;
    case HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE:
        copy.text_range.second = copy.text_range.second ? BOX(*copy.text_range.second) : nullptr;
        break;
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    case HOST_COMMAND_SLICE_REVEAL_TARGET_COMMIT_RANGE:
        copy.commit_range = copy.commit_range ? BOX(*copy.commit_range) : nullptr;
        break;
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SHARE:
        copy.share = copy.share ? BOX(share_request_slice_clone(copy.share)) : nullptr;
        break;
#if EXACT_MAC_TEXT_EXPORT
    case HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_EXPORT:
        copy.text_export.second = copy.text_export.second ? BOX(*copy.text_export.second) : nullptr;
        break;
#endif
    default:
        break;
    }
    return copy;
}
bool host_command_slice_reveal_target_equal(const struct host_command_slice_reveal_target *a, const struct host_command_slice_reveal_target *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_SCHEME:
        return a->set_scheme == b->set_scheme;
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FOCUS:
        return slice_equal(a->focus, b->focus);
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FRAME:
        return slice_equal(a->frame.first, b->frame.first) && frame_command_equal(&a->frame.second, &b->frame.second);
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SELECT_TEXT:
        return slice_equal(a->select_text, b->select_text);
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REPLACE_TEXT:
        return slice_equal(a->replace_text.first, b->replace_text.first) && (a->replace_text.second == b->replace_text.second || (a->replace_text.second && b->replace_text.second && host_commands_text_replacement_equal(a->replace_text.second, b->replace_text.second)));
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FORMAT:
        return slice_equal(a->format.first, b->format.first) && (a->format.second == b->format.second || (a->format.second && b->format.second && slice_x2_equal(a->format.second, b->format.second)));
    case HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE:
        return slice_equal(a->text_range.first, b->text_range.first) && (a->text_range.second == b->text_range.second || (a->text_range.second && b->text_range.second && text_range_equal(a->text_range.second, b->text_range.second)));
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    case HOST_COMMAND_SLICE_REVEAL_TARGET_COMMIT_RANGE:
        return (a->commit_range == b->commit_range || (a->commit_range && b->commit_range && range_commit_equal(a->commit_range, b->commit_range)));
#endif
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    case HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_BEFORE_MODAL:
        return slice_equal(a->blur_before_modal, b->blur_before_modal);
#endif
#if EXACT_FIELD_COMMANDS
    case HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_FIELD:
        return slice_equal(a->blur_field, b->blur_field);
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_WINDOW_OPACITY:
        return a->set_window_opacity == b->set_window_opacity;
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_PAGE_ZOOM:
        return a->set_page_zoom == b->set_page_zoom;
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FULLSCREEN:
        return a->fullscreen == b->fullscreen;
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_INSETS:
        return reveal_target_equal(&a->reveal_insets.first, &b->reveal_insets.first) && i32_x4_equal(&a->reveal_insets.second, &b->reveal_insets.second);
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL:
        return reveal_target_equal(&a->reveal.first, &b->reveal.first) && reveal_position_equal(a->reveal.second, b->reveal.second);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_TICKET:
        return a->reveal_ticket.first == b->reveal_ticket.first && a->reveal_ticket.second == b->reveal_ticket.second;
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SHARE:
        return (a->share == b->share || (a->share && b->share && share_request_slice_equal(a->share, b->share)));
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SCROLL_BY:
        return slice_equal(a->scroll_by.first, b->scroll_by.first) && u32_x2_equal(&a->scroll_by.second, &b->scroll_by.second);
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SEEK_MEDIA:
        return slice_equal(a->seek_media.first, b->seek_media.first) && a->seek_media.second == b->seek_media.second;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FLOAT_VIDEO:
        return slice_option_equal(a->float_video, b->float_video);
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_OPEN_URL:
        return slice_equal(a->open_url, b->open_url);
#if EXACT_MAC_TEXT_EXPORT
    case HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_EXPORT:
        return a->text_export.first == b->text_export.first && (a->text_export.second == b->text_export.second || (a->text_export.second && b->text_export.second && slice_slice_pair_equal((*a->text_export.second), (*b->text_export.second))));
#endif
#if EXACT_MOTION_RESULTS
    case HOST_COMMAND_SLICE_REVEAL_TARGET_AWAIT_MOTION:
        return a->await_motion.first == b->await_motion.first && slice_equal(a->await_motion.second, b->await_motion.second);
#endif
    default:
        return true;
    }
}
int host_command_slice_reveal_target_compare(const struct host_command_slice_reveal_target *a, const struct host_command_slice_reveal_target *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_SCHEME: {
        return (a->set_scheme > b->set_scheme) - (a->set_scheme < b->set_scheme);
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FOCUS: {
        return slice_compare(a->focus, b->focus);
    }
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FRAME: {
        int order = slice_compare(a->frame.first, b->frame.first);
        return order ? order : frame_command_compare(&a->frame.second, &b->frame.second);
    }
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SELECT_TEXT: {
        return slice_compare(a->select_text, b->select_text);
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REPLACE_TEXT: {
        int order = slice_compare(a->replace_text.first, b->replace_text.first);
        return order ? order : (!a->replace_text.second || !b->replace_text.second ? !!a->replace_text.second - !!b->replace_text.second : host_commands_text_replacement_compare(a->replace_text.second, b->replace_text.second));
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FORMAT: {
        int order = slice_compare(a->format.first, b->format.first);
        return order ? order : (!a->format.second || !b->format.second ? !!a->format.second - !!b->format.second : slice_x2_compare(a->format.second, b->format.second));
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE: {
        int order = slice_compare(a->text_range.first, b->text_range.first);
        return order ? order : (!a->text_range.second || !b->text_range.second ? !!a->text_range.second - !!b->text_range.second : text_range_compare(a->text_range.second, b->text_range.second));
    }
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    case HOST_COMMAND_SLICE_REVEAL_TARGET_COMMIT_RANGE: {
        return (!a->commit_range || !b->commit_range ? !!a->commit_range - !!b->commit_range : range_commit_compare(a->commit_range, b->commit_range));
    }
#endif
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    case HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_BEFORE_MODAL: {
        return slice_compare(a->blur_before_modal, b->blur_before_modal);
    }
#endif
#if EXACT_FIELD_COMMANDS
    case HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_FIELD: {
        return slice_compare(a->blur_field, b->blur_field);
    }
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_WINDOW_OPACITY: {
        return (a->set_window_opacity > b->set_window_opacity) - (a->set_window_opacity < b->set_window_opacity);
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_PAGE_ZOOM: {
        return (a->set_page_zoom > b->set_page_zoom) - (a->set_page_zoom < b->set_page_zoom);
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FULLSCREEN: {
        return (a->fullscreen > b->fullscreen) - (a->fullscreen < b->fullscreen);
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_INSETS: {
        int order = reveal_target_compare(&a->reveal_insets.first, &b->reveal_insets.first);
        return order ? order : i32_x4_compare(&a->reveal_insets.second, &b->reveal_insets.second);
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL: {
        int order = reveal_target_compare(&a->reveal.first, &b->reveal.first);
        return order ? order : reveal_position_compare(a->reveal.second, b->reveal.second);
    }
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_TICKET: {
        int order = (a->reveal_ticket.first > b->reveal_ticket.first) - (a->reveal_ticket.first < b->reveal_ticket.first);
        return order ? order : (a->reveal_ticket.second > b->reveal_ticket.second) - (a->reveal_ticket.second < b->reveal_ticket.second);
    }
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SHARE: {
        return (!a->share || !b->share ? !!a->share - !!b->share : share_request_slice_compare(a->share, b->share));
    }
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SCROLL_BY: {
        int order = slice_compare(a->scroll_by.first, b->scroll_by.first);
        return order ? order : u32_x2_compare(&a->scroll_by.second, &b->scroll_by.second);
    }
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
    case HOST_COMMAND_SLICE_REVEAL_TARGET_SEEK_MEDIA: {
        int order = slice_compare(a->seek_media.first, b->seek_media.first);
        return order ? order : (a->seek_media.second > b->seek_media.second) - (a->seek_media.second < b->seek_media.second);
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    case HOST_COMMAND_SLICE_REVEAL_TARGET_FLOAT_VIDEO: {
        return slice_option_compare(a->float_video, b->float_video);
    }
#endif
    case HOST_COMMAND_SLICE_REVEAL_TARGET_OPEN_URL: {
        return slice_compare(a->open_url, b->open_url);
    }
#if EXACT_MAC_TEXT_EXPORT
    case HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_EXPORT: {
        int order = (a->text_export.first > b->text_export.first) - (a->text_export.first < b->text_export.first);
        return order ? order : (!a->text_export.second || !b->text_export.second ? !!a->text_export.second - !!b->text_export.second : slice_slice_pair_compare((*a->text_export.second), (*b->text_export.second)));
    }
#endif
#if EXACT_MOTION_RESULTS
    case HOST_COMMAND_SLICE_REVEAL_TARGET_AWAIT_MOTION: {
        int order = (a->await_motion.first > b->await_motion.first) - (a->await_motion.first < b->await_motion.first);
        return order ? order : slice_compare(a->await_motion.second, b->await_motion.second);
    }
#endif
    default:
        return 0;
    }
}
struct host_command host_command_clone(const struct host_command *x) {
    struct host_command copy = *x;
    switch (copy.kind) {
    case HOST_COMMAND_REPLACE_TEXT:
        copy.replace_text.second = copy.replace_text.second ? BOX(*copy.replace_text.second) : nullptr;
        break;
    case HOST_COMMAND_FORMAT:
        copy.format.second = copy.format.second ? BOX(*copy.format.second) : nullptr;
        break;
    case HOST_COMMAND_TEXT_RANGE:
        copy.text_range.second = copy.text_range.second ? BOX(*copy.text_range.second) : nullptr;
        break;
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    case HOST_COMMAND_COMMIT_RANGE:
        copy.commit_range = copy.commit_range ? BOX(*copy.commit_range) : nullptr;
        break;
#endif
    case HOST_COMMAND_SHARE:
        copy.share = copy.share ? BOX(share_request_u32_clone(copy.share)) : nullptr;
        break;
#if EXACT_MAC_TEXT_EXPORT
    case HOST_COMMAND_TEXT_EXPORT:
        copy.text_export.second = copy.text_export.second ? BOX(*copy.text_export.second) : nullptr;
        break;
#endif
    default:
        break;
    }
    return copy;
}
bool host_command_equal(const struct host_command *a, const struct host_command *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case HOST_COMMAND_SET_SCHEME:
        return a->set_scheme == b->set_scheme;
    case HOST_COMMAND_FOCUS:
        return a->focus == b->focus;
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
    case HOST_COMMAND_FRAME:
        return a->frame.first == b->frame.first && frame_command_equal(&a->frame.second, &b->frame.second);
#endif
    case HOST_COMMAND_SELECT_TEXT:
        return a->select_text == b->select_text;
    case HOST_COMMAND_REPLACE_TEXT:
        return a->replace_text.first == b->replace_text.first && (a->replace_text.second == b->replace_text.second || (a->replace_text.second && b->replace_text.second && host_commands_text_replacement_equal(a->replace_text.second, b->replace_text.second)));
    case HOST_COMMAND_FORMAT:
        return a->format.first == b->format.first && (a->format.second == b->format.second || (a->format.second && b->format.second && slice_x2_equal(a->format.second, b->format.second)));
    case HOST_COMMAND_TEXT_RANGE:
        return a->text_range.first == b->text_range.first && (a->text_range.second == b->text_range.second || (a->text_range.second && b->text_range.second && text_range_equal(a->text_range.second, b->text_range.second)));
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    case HOST_COMMAND_COMMIT_RANGE:
        return (a->commit_range == b->commit_range || (a->commit_range && b->commit_range && range_commit_equal(a->commit_range, b->commit_range)));
#endif
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    case HOST_COMMAND_BLUR_BEFORE_MODAL:
        return a->blur_before_modal == b->blur_before_modal;
#endif
#if EXACT_FIELD_COMMANDS
    case HOST_COMMAND_BLUR_FIELD:
        return a->blur_field == b->blur_field;
#endif
    case HOST_COMMAND_SET_WINDOW_OPACITY:
        return a->set_window_opacity == b->set_window_opacity;
    case HOST_COMMAND_SET_PAGE_ZOOM:
        return a->set_page_zoom == b->set_page_zoom;
    case HOST_COMMAND_FULLSCREEN:
        return a->fullscreen == b->fullscreen;
    case HOST_COMMAND_REVEAL_INSETS:
        return a->reveal_insets.first == b->reveal_insets.first && i32_x4_equal(&a->reveal_insets.second, &b->reveal_insets.second);
    case HOST_COMMAND_REVEAL:
        return a->reveal.first == b->reveal.first && reveal_position_equal(a->reveal.second, b->reveal.second);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    case HOST_COMMAND_REVEAL_TICKET:
        return a->reveal_ticket.first == b->reveal_ticket.first && a->reveal_ticket.second == b->reveal_ticket.second;
#endif
    case HOST_COMMAND_SHARE:
        return (a->share == b->share || (a->share && b->share && share_request_u32_equal(a->share, b->share)));
    case HOST_COMMAND_SCROLL_BY:
        return a->scroll_by.first == b->scroll_by.first && u32_x2_equal(&a->scroll_by.second, &b->scroll_by.second);
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
    case HOST_COMMAND_SEEK_MEDIA:
        return a->seek_media.first == b->seek_media.first && a->seek_media.second == b->seek_media.second;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    case HOST_COMMAND_FLOAT_VIDEO:
        return u32_option_equal(a->float_video, b->float_video);
#endif
    case HOST_COMMAND_OPEN_URL:
        return slice_equal(a->open_url, b->open_url);
#if EXACT_MAC_TEXT_EXPORT
    case HOST_COMMAND_TEXT_EXPORT:
        return a->text_export.first == b->text_export.first && (a->text_export.second == b->text_export.second || (a->text_export.second && b->text_export.second && slice_slice_pair_equal((*a->text_export.second), (*b->text_export.second))));
#endif
#if EXACT_MOTION_RESULTS
    case HOST_COMMAND_AWAIT_MOTION:
        return a->await_motion.first == b->await_motion.first && a->await_motion.second == b->await_motion.second;
#endif
    default:
        return true;
    }
}
int host_command_compare(const struct host_command *a, const struct host_command *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case HOST_COMMAND_SET_SCHEME: {
        return (a->set_scheme > b->set_scheme) - (a->set_scheme < b->set_scheme);
    }
    case HOST_COMMAND_FOCUS: {
        return (a->focus > b->focus) - (a->focus < b->focus);
    }
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
    case HOST_COMMAND_FRAME: {
        int order = (a->frame.first > b->frame.first) - (a->frame.first < b->frame.first);
        return order ? order : frame_command_compare(&a->frame.second, &b->frame.second);
    }
#endif
    case HOST_COMMAND_SELECT_TEXT: {
        return (a->select_text > b->select_text) - (a->select_text < b->select_text);
    }
    case HOST_COMMAND_REPLACE_TEXT: {
        int order = (a->replace_text.first > b->replace_text.first) - (a->replace_text.first < b->replace_text.first);
        return order ? order : (!a->replace_text.second || !b->replace_text.second ? !!a->replace_text.second - !!b->replace_text.second : host_commands_text_replacement_compare(a->replace_text.second, b->replace_text.second));
    }
    case HOST_COMMAND_FORMAT: {
        int order = (a->format.first > b->format.first) - (a->format.first < b->format.first);
        return order ? order : (!a->format.second || !b->format.second ? !!a->format.second - !!b->format.second : slice_x2_compare(a->format.second, b->format.second));
    }
    case HOST_COMMAND_TEXT_RANGE: {
        int order = (a->text_range.first > b->text_range.first) - (a->text_range.first < b->text_range.first);
        return order ? order : (!a->text_range.second || !b->text_range.second ? !!a->text_range.second - !!b->text_range.second : text_range_compare(a->text_range.second, b->text_range.second));
    }
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    case HOST_COMMAND_COMMIT_RANGE: {
        return (!a->commit_range || !b->commit_range ? !!a->commit_range - !!b->commit_range : range_commit_compare(a->commit_range, b->commit_range));
    }
#endif
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    case HOST_COMMAND_BLUR_BEFORE_MODAL: {
        return (a->blur_before_modal > b->blur_before_modal) - (a->blur_before_modal < b->blur_before_modal);
    }
#endif
#if EXACT_FIELD_COMMANDS
    case HOST_COMMAND_BLUR_FIELD: {
        return (a->blur_field > b->blur_field) - (a->blur_field < b->blur_field);
    }
#endif
    case HOST_COMMAND_SET_WINDOW_OPACITY: {
        return (a->set_window_opacity > b->set_window_opacity) - (a->set_window_opacity < b->set_window_opacity);
    }
    case HOST_COMMAND_SET_PAGE_ZOOM: {
        return (a->set_page_zoom > b->set_page_zoom) - (a->set_page_zoom < b->set_page_zoom);
    }
    case HOST_COMMAND_FULLSCREEN: {
        return (a->fullscreen > b->fullscreen) - (a->fullscreen < b->fullscreen);
    }
    case HOST_COMMAND_REVEAL_INSETS: {
        int order = (a->reveal_insets.first > b->reveal_insets.first) - (a->reveal_insets.first < b->reveal_insets.first);
        return order ? order : i32_x4_compare(&a->reveal_insets.second, &b->reveal_insets.second);
    }
    case HOST_COMMAND_REVEAL: {
        int order = (a->reveal.first > b->reveal.first) - (a->reveal.first < b->reveal.first);
        return order ? order : reveal_position_compare(a->reveal.second, b->reveal.second);
    }
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    case HOST_COMMAND_REVEAL_TICKET: {
        int order = (a->reveal_ticket.first > b->reveal_ticket.first) - (a->reveal_ticket.first < b->reveal_ticket.first);
        return order ? order : (a->reveal_ticket.second > b->reveal_ticket.second) - (a->reveal_ticket.second < b->reveal_ticket.second);
    }
#endif
    case HOST_COMMAND_SHARE: {
        return (!a->share || !b->share ? !!a->share - !!b->share : share_request_u32_compare(a->share, b->share));
    }
    case HOST_COMMAND_SCROLL_BY: {
        int order = (a->scroll_by.first > b->scroll_by.first) - (a->scroll_by.first < b->scroll_by.first);
        return order ? order : u32_x2_compare(&a->scroll_by.second, &b->scroll_by.second);
    }
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
    case HOST_COMMAND_SEEK_MEDIA: {
        int order = (a->seek_media.first > b->seek_media.first) - (a->seek_media.first < b->seek_media.first);
        return order ? order : (a->seek_media.second > b->seek_media.second) - (a->seek_media.second < b->seek_media.second);
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    case HOST_COMMAND_FLOAT_VIDEO: {
        return u32_option_compare(a->float_video, b->float_video);
    }
#endif
    case HOST_COMMAND_OPEN_URL: {
        return slice_compare(a->open_url, b->open_url);
    }
#if EXACT_MAC_TEXT_EXPORT
    case HOST_COMMAND_TEXT_EXPORT: {
        int order = (a->text_export.first > b->text_export.first) - (a->text_export.first < b->text_export.first);
        return order ? order : (!a->text_export.second || !b->text_export.second ? !!a->text_export.second - !!b->text_export.second : slice_slice_pair_compare((*a->text_export.second), (*b->text_export.second)));
    }
#endif
#if EXACT_MOTION_RESULTS
    case HOST_COMMAND_AWAIT_MOTION: {
        int order = (a->await_motion.first > b->await_motion.first) - (a->await_motion.first < b->await_motion.first);
        return order ? order : (a->await_motion.second > b->await_motion.second) - (a->await_motion.second < b->await_motion.second);
    }
#endif
    default:
        return 0;
    }
}
struct text_range text_range_clone(const struct text_range *x) {
    return *x;
}
bool text_range_equal(const struct text_range *a, const struct text_range *b) {
    return u32_x2_equal(&a->offsets, &b->offsets)
        && a->mode == b->mode
        && a->generation == b->generation
        && a->revision == b->revision
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        && a->ticket == b->ticket
#endif
        ;
}
int text_range_compare(const struct text_range *a, const struct text_range *b) {
    int order = 0;
    if (!order) order = u32_x2_compare(&a->offsets, &b->offsets);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = (a->revision > b->revision) - (a->revision < b->revision);
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    if (!order) order = (a->ticket > b->ticket) - (a->ticket < b->ticket);
#endif
    return order;
}
struct command_target command_target_clone(const struct command_target *x) {
    return *x;
}
bool command_target_equal(const struct command_target *a, const struct command_target *b) {
    return a->node == b->node && slot_id_equal(a->slot, b->slot) && a->unique == b->unique;
}
int command_target_compare(const struct command_target *a, const struct command_target *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = slot_id_compare(a->slot, b->slot);
    return order ? order : (a->unique > b->unique) - (a->unique < b->unique);
}
struct back_guard back_guard_clone(const struct back_guard *x) {
    return *x;
}
bool back_guard_equal(const struct back_guard *a, const struct back_guard *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case BACK_GUARD_PRESS:
        return slot_id_equal(a->press, b->press);
#if EXACT_NATIVE && EXACT_INVOKERS
    case BACK_GUARD_MODAL:
        return u32_u32_pair_equal(a->modal.source, b->modal.source) && u32_u32_pair_equal(a->modal.target, b->modal.target);
#endif
    default:
        return true;
    }
}
int back_guard_compare(const struct back_guard *a, const struct back_guard *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case BACK_GUARD_PRESS: {
        return slot_id_compare(a->press, b->press);
    }
#if EXACT_NATIVE && EXACT_INVOKERS
    case BACK_GUARD_MODAL: {
        int order = u32_u32_pair_compare(a->modal.source, b->modal.source);
        return order ? order : u32_u32_pair_compare(a->modal.target, b->modal.target);
    }
#endif
    default:
        return 0;
    }
}
struct password password_clone(const struct password *x) {
    struct password copy = *x;
    copy.path = size_list_clone(copy.path);
    return copy;
}
bool password_equal(const struct password *a, const struct password *b) {
    return a->declaration == b->declaration && a->fixed == b->fixed && a->slot == b->slot && size_list_equal(a->path, b->path);
}
int password_compare(const struct password *a, const struct password *b) {
    int order = (a->declaration > b->declaration) - (a->declaration < b->declaration);
    if (!order) order = (a->fixed > b->fixed) - (a->fixed < b->fixed);
    if (!order) order = (a->slot > b->slot) - (a->slot < b->slot);
    return order ? order : size_list_compare(a->path, b->path);
}
struct secure_edit_option secure_edit_option_clone(struct secure_edit_option x) {
    return x;
}
bool secure_edit_option_equal(struct secure_edit_option a, struct secure_edit_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}
int secure_edit_option_compare(struct secure_edit_option a, struct secure_edit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return (a.value > b.value) - (a.value < b.value);
}
struct password_list password_list_clone(struct password_list x) {
    struct password_list copy = COPY(x);
    EACH (item, copy) *item = password_clone(item);
    return copy;
}
bool password_list_equal(struct password_list a, struct password_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(password_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int password_list_compare(struct password_list a, struct password_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = password_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct passwords passwords_clone(const struct passwords *x) {
    struct passwords copy = *x;
#if EXACT_ENGINE_DEVELOPMENT
    copy.records = slice_slice_pair_list_clone(copy.records);
    copy.masked = slice_u64_set_map_clone(copy.masked);
#endif
    copy.fields = password_list_clone(copy.fields);
    copy.texts = slice_list_clone(copy.texts);
    return copy;
}
bool passwords_equal(const struct passwords *a, const struct passwords *b) {
    return secure_edit_option_equal(a->edit, b->edit)
#if EXACT_ENGINE_DEVELOPMENT
        && slice_slice_pair_list_equal(a->records, b->records)
        && slice_u64_set_map_equal(a->masked, b->masked)
#endif
        && password_list_equal(a->fields, b->fields)
        && slice_list_equal(a->texts, b->texts)
        && a->recording == b->recording;
}
int passwords_compare(const struct passwords *a, const struct passwords *b) {
    int order = 0;
    if (!order) order = secure_edit_option_compare(a->edit, b->edit);
#if EXACT_ENGINE_DEVELOPMENT
    if (!order) order = slice_slice_pair_list_compare(a->records, b->records);
    if (!order) order = slice_u64_set_map_compare(a->masked, b->masked);
#endif
    if (!order) order = password_list_compare(a->fields, b->fields);
    if (!order) order = slice_list_compare(a->texts, b->texts);
    if (!order) order = (a->recording > b->recording) - (a->recording < b->recording);
    return order;
}
struct history history_clone(const struct history *x) {
    struct history copy = *x;
    copy.stack = u64_slice_pair_list_clone(copy.stack);
    copy.ahead = slice_list_clone(copy.ahead);
    return copy;
}
bool history_equal(const struct history *a, const struct history *b) {
    return u64_slice_pair_list_equal(a->stack, b->stack) && slice_list_equal(a->ahead, b->ahead) && scene_target_u32_pair_option_equal(a->active, b->active);
}
int history_compare(const struct history *a, const struct history *b) {
    int order = u64_slice_pair_list_compare(a->stack, b->stack);
    if (!order) order = slice_list_compare(a->ahead, b->ahead);
    return order ? order : scene_target_u32_pair_option_compare(a->active, b->active);
}
struct windows_asked_list windows_asked_list_clone(struct windows_asked_list x) {
    struct windows_asked_list copy = COPY(x);
    return copy;
}
bool windows_asked_list_equal(struct windows_asked_list a, struct windows_asked_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(windows_asked_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int windows_asked_list_compare(struct windows_asked_list a, struct windows_asked_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = windows_asked_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct window_commit window_commit_clone(const struct window_commit *x) {
    struct window_commit copy = *x;
    copy.asked = windows_asked_list_clone(copy.asked);
    return copy;
}
bool window_commit_equal(const struct window_commit *a, const struct window_commit *b) {
    return a->routed == b->routed && a->reset == b->reset && windows_asked_list_equal(a->asked, b->asked);
}
int window_commit_compare(const struct window_commit *a, const struct window_commit *b) {
    int order = (a->routed > b->routed) - (a->routed < b->routed);
    if (!order) order = (a->reset > b->reset) - (a->reset < b->reset);
    return order ? order : windows_asked_list_compare(a->asked, b->asked);
}
struct windows_asked windows_asked_clone(const struct windows_asked *x) {
    return *x;
}
bool windows_asked_equal(const struct windows_asked *a, const struct windows_asked *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case WINDOWS_ASKED_OPEN:
        return slice_equal(a->open.first, b->open.first) && slice_option_equal(a->open.second, b->open.second) && a->open.third == b->open.third;
    default:
        return true;
    }
}
int windows_asked_compare(const struct windows_asked *a, const struct windows_asked *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case WINDOWS_ASKED_OPEN: {
        int order = slice_compare(a->open.first, b->open.first);
        if (!order) order = slice_option_compare(a->open.second, b->open.second);
        return order ? order : (a->open.third > b->open.third) - (a->open.third < b->open.third);
    }
    default:
        return 0;
    }
}
struct scroll_outcome scroll_outcome_clone(struct scroll_outcome x) {
    return x;
}
bool scroll_outcome_equal(struct scroll_outcome a, struct scroll_outcome b) {
    return api_scroll_position_equal(a.position, b.position)
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
        && u32_bool_pair_option_equal(a.scrollend, b.scrollend)
#endif
        ;
}
int scroll_outcome_compare(struct scroll_outcome a, struct scroll_outcome b) {
    int order = 0;
    if (!order) order = api_scroll_position_compare(a.position, b.position);
#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
    if (!order) order = u32_bool_pair_option_compare(a.scrollend, b.scrollend);
#endif
    return order;
}
struct along along_clone(struct along x) {
    return x;
}
bool along_equal(struct along a, struct along b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ALONG_ROW:
        return a.row.left == b.row.left;
    default:
        return true;
    }
}
int along_compare(struct along a, struct along b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ALONG_ROW: {
        return (a.row.left > b.row.left) - (a.row.left < b.row.left);
    }
    default:
        return 0;
    }
}
struct http_owner http_owner_clone(struct http_owner x) {
    return x;
}
bool http_owner_equal(struct http_owner a, struct http_owner b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case HTTP_OWNER_RESOURCE:
        return slice_equal(a.resource, b.resource);
    case HTTP_OWNER_MUTATION:
        return slice_equal(a.mutation, b.mutation);
    default:
        return true;
    }
}
int http_owner_compare(struct http_owner a, struct http_owner b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case HTTP_OWNER_RESOURCE: {
        return slice_compare(a.resource, b.resource);
    }
    case HTTP_OWNER_MUTATION: {
        return slice_compare(a.mutation, b.mutation);
    }
    default:
        return 0;
    }
}
struct queued_input queued_input_clone(const struct queued_input *x) {
    struct queued_input copy = *x;
    copy.event = api_event_clone(&copy.event);
    return copy;
}
bool queued_input_equal(const struct queued_input *a, const struct queued_input *b) {
    return f64_option_equal(a->arrival_ms, b->arrival_ms)
        && api_event_equal(&a->event, &b->event)
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
        && a->secure == b->secure
#endif
        && a->captured == b->captured
#if EXACT_NATIVE
        && a->delivery == b->delivery
#endif
        && armed_deadline_f64_pair_option_equal(a->wake, b->wake)
        && arrival_option_equal(a->arrival, b->arrival)
        && posted_order_equal(a->order, b->order);
}
int queued_input_compare(const struct queued_input *a, const struct queued_input *b) {
    int order = 0;
    if (!order) order = f64_option_compare(a->arrival_ms, b->arrival_ms);
    if (!order) order = api_event_compare(&a->event, &b->event);
#if EXACT_NATIVE || EXACT_ENGINE_DEVELOPMENT
    if (!order) order = (a->secure > b->secure) - (a->secure < b->secure);
#endif
    if (!order) order = (a->captured > b->captured) - (a->captured < b->captured);
#if EXACT_NATIVE
    if (!order) order = (a->delivery > b->delivery) - (a->delivery < b->delivery);
#endif
    if (!order) order = armed_deadline_f64_pair_option_compare(a->wake, b->wake);
    if (!order) order = arrival_option_compare(a->arrival, b->arrival);
    if (!order) order = posted_order_compare(a->order, b->order);
    return order;
}
struct host_inputs host_inputs_clone(const struct host_inputs *x) {
    return *x;
}
bool host_inputs_equal(const struct host_inputs *a, const struct host_inputs *b) {
    return api_viewport_equal(a->viewport, b->viewport) && a->platform == b->platform && a->column == b->column;
}
int host_inputs_compare(const struct host_inputs *a, const struct host_inputs *b) {
    int order = api_viewport_compare(a->viewport, b->viewport);
    if (!order) order = 0;
    return order ? order : (a->column > b->column) - (a->column < b->column);
}
struct motion_results_motion motion_results_motion_clone(const struct motion_results_motion *x) {
    return *x;
}
bool motion_results_motion_equal(const struct motion_results_motion *a, const struct motion_results_motion *b) {
    return a->ticket == b->ticket && a->node == b->node && a->generation == b->generation && a->changed == b->changed;
}
int motion_results_motion_compare(const struct motion_results_motion *a, const struct motion_results_motion *b) {
    int order = (a->ticket > b->ticket) - (a->ticket < b->ticket);
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    return order ? order : (a->changed > b->changed) - (a->changed < b->changed);
}
struct rewrites rewrites_clone(const struct rewrites *x) {
    return *x;
}
bool rewrites_equal(const struct rewrites *a, const struct rewrites *b) {
    return (a->revision == b->revision || (a->revision && b->revision && scene_revision_equal(a->revision, b->revision))) && a->node == b->node && a->found == b->found;
}
int rewrites_compare(const struct rewrites *a, const struct rewrites *b) {
    int order = (!a->revision || !b->revision ? !!a->revision - !!b->revision : scene_revision_compare(a->revision, b->revision));
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    return order ? order : (a->found > b->found) - (a->found < b->found);
}
struct dialog_root dialog_root_clone(const struct dialog_root *x) {
    return *x;
}
bool dialog_root_equal(const struct dialog_root *a, const struct dialog_root *b) {
    return scene_delta_text_option_equal(a->id, b->id)
        && slice_option_equal(a->label, b->label)
        && a->kind == b->kind
        && a->accepts_modal == b->accepts_modal
        && a->closes == b->closes
        && slice_equal(a->detents, b->detents)
        && a->grabber == b->grabber
#if EXACT_POPOVER_SIDE
        && a->side == b->side
#endif
        && a->popover == b->popover;
}
int dialog_root_compare(const struct dialog_root *a, const struct dialog_root *b) {
    int order = 0;
    if (!order) order = scene_delta_text_option_compare(a->id, b->id);
    if (!order) order = slice_option_compare(a->label, b->label);
    if (!order) order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = (a->accepts_modal > b->accepts_modal) - (a->accepts_modal < b->accepts_modal);
    if (!order) order = (a->closes > b->closes) - (a->closes < b->closes);
    if (!order) order = slice_compare(a->detents, b->detents);
    if (!order) order = (a->grabber > b->grabber) - (a->grabber < b->grabber);
#if EXACT_POPOVER_SIDE
    if (!order) order = (a->side > b->side) - (a->side < b->side);
#endif
    if (!order) order = (a->popover > b->popover) - (a->popover < b->popover);
    return order;
}
struct dialog_root_option dialog_root_option_clone(struct dialog_root_option x) {
    return x;
}
bool dialog_root_option_equal(struct dialog_root_option a, struct dialog_root_option b) {
    return a.some == b.some && (!a.some || dialog_root_equal(&a.value, &b.value));
}
int dialog_root_option_compare(struct dialog_root_option a, struct dialog_root_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return dialog_root_compare(&a.value, &b.value);
}
struct dialog_entry dialog_entry_clone(const struct dialog_entry *x) {
    struct dialog_entry copy = *x;
    copy.part = properties_properties_bool_pair_option_clone(copy.part);
    return copy;
}
bool dialog_entry_equal(const struct dialog_entry *a, const struct dialog_entry *b) {
    return dialog_root_option_equal(a->root, b->root)
        && slice_option_equal(a->id, b->id)
        && properties_properties_bool_pair_option_equal(a->part, b->part)
#if EXACT_POPOVER_ANCHOR
        && slice_option_x2_option_equal(a->names, b->names)
#endif
        ;
}
int dialog_entry_compare(const struct dialog_entry *a, const struct dialog_entry *b) {
    int order = 0;
    if (!order) order = dialog_root_option_compare(a->root, b->root);
    if (!order) order = slice_option_compare(a->id, b->id);
    if (!order) order = properties_properties_bool_pair_option_compare(a->part, b->part);
#if EXACT_POPOVER_ANCHOR
    if (!order) order = slice_option_x2_option_compare(a->names, b->names);
#endif
    return order;
}
struct details_group details_group_clone(const struct details_group *x) {
    struct details_group copy = *x;
    copy.terms = slice_list_clone(copy.terms);
    copy.descriptions = slice_list_clone(copy.descriptions);
    return copy;
}
bool details_group_equal(const struct details_group *a, const struct details_group *b) {
    return slice_list_equal(a->terms, b->terms) && slice_list_equal(a->descriptions, b->descriptions);
}
int details_group_compare(const struct details_group *a, const struct details_group *b) {
    int order = slice_list_compare(a->terms, b->terms);
    return order ? order : slice_list_compare(a->descriptions, b->descriptions);
}
struct nav_props nav_props_clone(const struct nav_props *x) {
    return *x;
}
bool nav_props_equal(const struct nav_props *a, const struct nav_props *b) {
    return a->facts == b->facts && slice_option_equal(a->name, b->name) && a->bottom_toolbar == b->bottom_toolbar && a->search_control == b->search_control && a->scopes_on_entry == b->scopes_on_entry && a->button_role == b->button_role && a->scrolls == b->scrolls && a->implicit_background == b->implicit_background && a->disabled == b->disabled && a->readout_kind == b->readout_kind && a->leading_title == b->leading_title && slice_option_equal(a->symbol, b->symbol);
}
int nav_props_compare(const struct nav_props *a, const struct nav_props *b) {
    int order = (a->facts > b->facts) - (a->facts < b->facts);
    if (!order) order = slice_option_compare(a->name, b->name);
    if (!order) order = (a->bottom_toolbar > b->bottom_toolbar) - (a->bottom_toolbar < b->bottom_toolbar);
    if (!order) order = (a->search_control > b->search_control) - (a->search_control < b->search_control);
    if (!order) order = (a->scopes_on_entry > b->scopes_on_entry) - (a->scopes_on_entry < b->scopes_on_entry);
    if (!order) order = (a->button_role > b->button_role) - (a->button_role < b->button_role);
    if (!order) order = (a->scrolls > b->scrolls) - (a->scrolls < b->scrolls);
    if (!order) order = (a->implicit_background > b->implicit_background) - (a->implicit_background < b->implicit_background);
    if (!order) order = (a->disabled > b->disabled) - (a->disabled < b->disabled);
    if (!order) order = (a->readout_kind > b->readout_kind) - (a->readout_kind < b->readout_kind);
    if (!order) order = (a->leading_title > b->leading_title) - (a->leading_title < b->leading_title);
    return order ? order : slice_option_compare(a->symbol, b->symbol);
}
struct nav_node nav_node_clone(const struct nav_node *x) {
    struct nav_node copy = *x;
    copy.children = u32_list_clone(copy.children);
    return copy;
}
bool nav_node_equal(const struct nav_node *a, const struct nav_node *b) {
    return nav_props_equal(&a->props, &b->props) && u32_list_equal(a->children, b->children);
}
int nav_node_compare(const struct nav_node *a, const struct nav_node *b) {
    int order = nav_props_compare(&a->props, &b->props);
    return order ? order : u32_list_compare(a->children, b->children);
}
struct nav_route nav_route_clone(const struct nav_route *x) {
    return *x;
}
bool nav_route_equal(const struct nav_route *a, const struct nav_route *b) {
    return a->node == b->node && u64_option_equal(a->key, b->key) && slice_option_equal(a->back, b->back) && a->mode == b->mode && slice_option_equal(a->scroll_selector, b->scroll_selector) && slice_option_equal(a->source_selector, b->source_selector);
}
int nav_route_compare(const struct nav_route *a, const struct nav_route *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = u64_option_compare(a->key, b->key);
    if (!order) order = slice_option_compare(a->back, b->back);
    if (!order) order = (a->mode > b->mode) - (a->mode < b->mode);
    if (!order) order = slice_option_compare(a->scroll_selector, b->scroll_selector);
    return order ? order : slice_option_compare(a->source_selector, b->source_selector);
}
struct nav_route_option nav_route_option_clone(struct nav_route_option x) {
    return x;
}
bool nav_route_option_equal(struct nav_route_option a, struct nav_route_option b) {
    return a.some == b.some && (!a.some || nav_route_equal(&a.value, &b.value));
}
int nav_route_option_compare(struct nav_route_option a, struct nav_route_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return nav_route_compare(&a.value, &b.value);
}
struct nav_update nav_update_clone(const struct nav_update *x) {
    struct nav_update copy = *x;
    copy.children = u32_list_option_clone(copy.children);
    return copy;
}
bool nav_update_equal(const struct nav_update *a, const struct nav_update *b) {
    return nav_props_equal(&a->props, &b->props)
        && u32_list_option_equal(a->children, b->children)
        && nav_route_option_equal(a->route, b->route)
#if EXACT_ROUTE_FLIGHTS
        && slice_option_equal(a->shared, b->shared)
#endif
        ;
}
int nav_update_compare(const struct nav_update *a, const struct nav_update *b) {
    int order = 0;
    if (!order) order = nav_props_compare(&a->props, &b->props);
    if (!order) order = u32_list_option_compare(a->children, b->children);
    if (!order) order = nav_route_option_compare(a->route, b->route);
#if EXACT_ROUTE_FLIGHTS
    if (!order) order = slice_option_compare(a->shared, b->shared);
#endif
    return order;
}
struct route_tree route_tree_clone(const struct route_tree *x) {
    struct route_tree copy = *x;
    copy.first = u32_nav_node_map_clone(copy.first);
    return copy;
}
bool route_tree_equal(const struct route_tree *a, const struct route_tree *b) {
    return u32_nav_node_map_equal(a->first, b->first) && slice_option_equal(a->second, b->second);
}
int route_tree_compare(const struct route_tree *a, const struct route_tree *b) {
    int order = u32_nav_node_map_compare(a->first, b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct menus_menus menus_menus_clone(const struct menus_menus *x) {
    struct menus_menus copy = *x;
    copy.panels = u32_set_clone(copy.panels);
    copy.openers = u32_u32_map_clone(copy.openers);
    copy.actions = u32_set_clone(copy.actions);
    copy.dialogs = u32_set_clone(copy.dialogs);
    copy.holds = u32_u32_map_clone(copy.holds);
    copy.entries = u32_option_slice_u32_option_map_map_clone(copy.entries);
    return copy;
}
bool menus_menus_equal(const struct menus_menus *a, const struct menus_menus *b) {
    return u32_set_equal(a->panels, b->panels) && u32_u32_map_equal(a->openers, b->openers) && u32_set_equal(a->actions, b->actions) && u32_set_equal(a->dialogs, b->dialogs) && u32_u32_map_equal(a->holds, b->holds) && u32_option_slice_u32_option_map_map_equal(a->entries, b->entries);
}
int menus_menus_compare(const struct menus_menus *a, const struct menus_menus *b) {
    int order = u32_set_compare(a->panels, b->panels);
    if (!order) order = u32_u32_map_compare(a->openers, b->openers);
    if (!order) order = u32_set_compare(a->actions, b->actions);
    if (!order) order = u32_set_compare(a->dialogs, b->dialogs);
    if (!order) order = u32_u32_map_compare(a->holds, b->holds);
    return order ? order : u32_option_slice_u32_option_map_map_compare(a->entries, b->entries);
}
struct orientation_request orientation_request_clone(struct orientation_request x) {
    return x;
}
bool orientation_request_equal(struct orientation_request a, struct orientation_request b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ORIENTATION_REQUEST_FIXED:
        return a.fixed == b.fixed;
    default:
        return true;
    }
}
int orientation_request_compare(struct orientation_request a, struct orientation_request b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ORIENTATION_REQUEST_FIXED: {
        return (a.fixed > b.fixed) - (a.fixed < b.fixed);
    }
    default:
        return 0;
    }
}
struct orientation_link orientation_link_clone(struct orientation_link x) {
    return x;
}
bool orientation_link_equal(struct orientation_link a, struct orientation_link b) {
    return slot_id_option_equal(a.parent, b.parent) && a.hidden == b.hidden && a.modal == b.modal;
}
int orientation_link_compare(struct orientation_link a, struct orientation_link b) {
    int order = slot_id_option_compare(a.parent, b.parent);
    if (!order) order = (a.hidden > b.hidden) - (a.hidden < b.hidden);
    return order ? order : (a.modal > b.modal) - (a.modal < b.modal);
}
struct orientation_ancestor orientation_ancestor_clone(const struct orientation_ancestor *x) {
    struct orientation_ancestor copy = *x;
    copy.holders = slot_id_set_clone(copy.holders);
    return copy;
}
bool orientation_ancestor_equal(const struct orientation_ancestor *a, const struct orientation_ancestor *b) {
    return orientation_link_equal(a->link, b->link) && slot_id_set_equal(a->holders, b->holders);
}
int orientation_ancestor_compare(const struct orientation_ancestor *a, const struct orientation_ancestor *b) {
    int order = orientation_link_compare(a->link, b->link);
    return order ? order : slot_id_set_compare(a->holders, b->holders);
}
struct activation activation_clone(struct activation x) {
    return x;
}
bool activation_equal(struct activation a, struct activation b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case ACTIVATION_MASK:
        return a.mask == b.mask;
    default:
        return true;
    }
}
int activation_compare(struct activation a, struct activation b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case ACTIVATION_MASK: {
        return (a.mask > b.mask) - (a.mask < b.mask);
    }
    default:
        return 0;
    }
}
struct orientation_holder orientation_holder_clone(const struct orientation_holder *x) {
    struct orientation_holder copy = *x;
    copy.chain = slot_id_list_clone(copy.chain);
    return copy;
}
bool orientation_holder_equal(const struct orientation_holder *a, const struct orientation_holder *b) {
    return a->mount == b->mount && a->site == b->site && orientation_request_equal(a->request, b->request) && activation_equal(a->active, b->active) && slot_id_list_equal(a->chain, b->chain);
}
int orientation_holder_compare(const struct orientation_holder *a, const struct orientation_holder *b) {
    int order = (a->mount > b->mount) - (a->mount < b->mount);
    if (!order) order = (a->site > b->site) - (a->site < b->site);
    if (!order) order = orientation_request_compare(a->request, b->request);
    if (!order) order = activation_compare(a->active, b->active);
    return order ? order : slot_id_list_compare(a->chain, b->chain);
}
struct accents accents_clone(const struct accents *x) {
    struct accents copy = *x;
    copy.scopes = u32_list_clone(copy.scopes);
    copy.shown = u32_slot_id_map_clone(copy.shown);
    return copy;
}
bool accents_equal(const struct accents *a, const struct accents *b) {
    return a->pairs == b->pairs && u32_list_equal(a->scopes, b->scopes) && u32_slot_id_map_equal(a->shown, b->shown);
}
int accents_compare(const struct accents *a, const struct accents *b) {
    int order = 0;
    if (!order) order = u32_list_compare(a->scopes, b->scopes);
    return order ? order : u32_slot_id_map_compare(a->shown, b->shown);
}
struct accented accented_clone(const struct accented *x) {
    struct accented copy = *x;
    copy.row = text_node_clone(&copy.row);
    return copy;
}
bool accented_equal(const struct accented *a, const struct accented *b) {
    return text_node_equal(&a->row, &b->row) && u32_x2_equal(&a->ink, &b->ink);
}
int accented_compare(const struct accented *a, const struct accented *b) {
    int order = text_node_compare(&a->row, &b->row);
    return order ? order : u32_x2_compare(&a->ink, &b->ink);
}
struct structure_part structure_part_clone(const struct structure_part *x) {
    return *x;
}
bool structure_part_equal(const struct structure_part *a, const struct structure_part *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STRUCTURE_PART_HELD:
        return size_range_equal(a->held, b->held);
    case STRUCTURE_PART_FRESH:
        return size_range_equal(a->fresh, b->fresh);
    default:
        return true;
    }
}
int structure_part_compare(const struct structure_part *a, const struct structure_part *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STRUCTURE_PART_HELD: {
        return size_range_compare(a->held, b->held);
    }
    case STRUCTURE_PART_FRESH: {
        return size_range_compare(a->fresh, b->fresh);
    }
    default:
        return 0;
    }
}
struct structure_part_list structure_part_list_clone(struct structure_part_list x) {
    struct structure_part_list copy = COPY(x);
    return copy;
}
bool structure_part_list_equal(struct structure_part_list a, struct structure_part_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(structure_part_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int structure_part_list_compare(struct structure_part_list a, struct structure_part_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = structure_part_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct structure_splice structure_splice_clone(const struct structure_splice *x) {
    struct structure_splice copy = *x;
    copy.parts = structure_part_list_clone(copy.parts);
    copy.held = size_size_size_triple_list_clone(copy.held);
    return copy;
}
bool structure_splice_equal(const struct structure_splice *a, const struct structure_splice *b) {
    return a->at == b->at && a->end == b->end && a->depth == b->depth && structure_part_list_equal(a->parts, b->parts) && size_size_size_triple_list_equal(a->held, b->held);
}
int structure_splice_compare(const struct structure_splice *a, const struct structure_splice *b) {
    int order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = structure_part_list_compare(a->parts, b->parts);
    return order ? order : size_size_size_triple_list_compare(a->held, b->held);
}
struct size_size_structure_slot_list_triple_list size_size_structure_slot_list_triple_list_clone(struct size_size_structure_slot_list_triple_list x) {
    struct size_size_structure_slot_list_triple_list copy = COPY(x);
    EACH (item, copy) *item = size_size_structure_slot_list_triple_clone(item);
    return copy;
}
bool size_size_structure_slot_list_triple_list_equal(struct size_size_structure_slot_list_triple_list a, struct size_size_structure_slot_list_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_size_structure_slot_list_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_size_structure_slot_list_triple_list_compare(struct size_size_structure_slot_list_triple_list a, struct size_size_structure_slot_list_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_size_structure_slot_list_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct structure_run structure_run_clone(const struct structure_run *x) {
    struct structure_run copy = *x;
    copy.ids = slot_id_list_clone(copy.ids);
    copy.staged_children = u32_list_option_clone(copy.staged_children);
    copy.splices = size_size_structure_slot_list_triple_list_clone(copy.splices);
    return copy;
}
bool structure_run_equal(const struct structure_run *a, const struct structure_run *b) {
    return slot_id_equal(a->x, b->x) && a->ix == b->ix && a->depth == b->depth && slot_id_list_equal(a->ids, b->ids) && u32_list_option_equal(a->staged_children, b->staged_children) && size_size_structure_slot_list_triple_list_equal(a->splices, b->splices);
}
int structure_run_compare(const struct structure_run *a, const struct structure_run *b) {
    int order = slot_id_compare(a->x, b->x);
    if (!order) order = (a->ix > b->ix) - (a->ix < b->ix);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = slot_id_list_compare(a->ids, b->ids);
    if (!order) order = u32_list_option_compare(a->staged_children, b->staged_children);
    return order ? order : size_size_structure_slot_list_triple_list_compare(a->splices, b->splices);
}
struct structure_slot structure_slot_clone(const struct structure_slot *x) {
    return *x;
}
bool structure_slot_equal(const struct structure_slot *a, const struct structure_slot *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case STRUCTURE_SLOT_HELD:
        return size_range_equal(a->held, b->held);
    case STRUCTURE_SLOT_CREATED:
        return slot_id_equal(a->created, b->created);
    case STRUCTURE_SLOT_FRESH:
        return size_range_equal(a->fresh, b->fresh);
    default:
        return true;
    }
}
int structure_slot_compare(const struct structure_slot *a, const struct structure_slot *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case STRUCTURE_SLOT_HELD: {
        return size_range_compare(a->held, b->held);
    }
    case STRUCTURE_SLOT_CREATED: {
        return slot_id_compare(a->created, b->created);
    }
    case STRUCTURE_SLOT_FRESH: {
        return size_range_compare(a->fresh, b->fresh);
    }
    default:
        return 0;
    }
}
struct structure_fresh structure_fresh_clone(const struct structure_fresh *x) {
    struct structure_fresh copy = *x;
    copy.item = scene_item_clone(&copy.item);
    return copy;
}
bool structure_fresh_equal(const struct structure_fresh *a, const struct structure_fresh *b) {
    return slot_id_equal(a->id, b->id) && scene_item_equal(&a->item, &b->item);
}
int structure_fresh_compare(const struct structure_fresh *a, const struct structure_fresh *b) {
    int order = slot_id_compare(a->id, b->id);
    return order ? order : scene_item_compare(&a->item, &b->item);
}
struct structure_splice_list structure_splice_list_clone(struct structure_splice_list x) {
    struct structure_splice_list copy = COPY(x);
    EACH (item, copy) *item = structure_splice_clone(item);
    return copy;
}
bool structure_splice_list_equal(struct structure_splice_list a, struct structure_splice_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(structure_splice_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int structure_splice_list_compare(struct structure_splice_list a, struct structure_splice_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = structure_splice_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct structure_fresh_list structure_fresh_list_clone(struct structure_fresh_list x) {
    struct structure_fresh_list copy = COPY(x);
    EACH (item, copy) *item = structure_fresh_clone(item);
    return copy;
}
bool structure_fresh_list_equal(struct structure_fresh_list a, struct structure_fresh_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(structure_fresh_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int structure_fresh_list_compare(struct structure_fresh_list a, struct structure_fresh_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = structure_fresh_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_nav_update_pair_list u32_nav_update_pair_list_clone(struct u32_nav_update_pair_list x) {
    struct u32_nav_update_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_nav_update_pair_clone(item);
    return copy;
}
bool u32_nav_update_pair_list_equal(struct u32_nav_update_pair_list a, struct u32_nav_update_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_nav_update_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_nav_update_pair_list_compare(struct u32_nav_update_pair_list a, struct u32_nav_update_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_nav_update_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_dialog_entry_pair_list u32_dialog_entry_pair_list_clone(struct u32_dialog_entry_pair_list x) {
    struct u32_dialog_entry_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_dialog_entry_pair_clone(item);
    return copy;
}
bool u32_dialog_entry_pair_list_equal(struct u32_dialog_entry_pair_list a, struct u32_dialog_entry_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_dialog_entry_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_dialog_entry_pair_list_compare(struct u32_dialog_entry_pair_list a, struct u32_dialog_entry_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_dialog_entry_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct structure_built structure_built_clone(const struct structure_built *x) {
    struct structure_built copy = *x;
    copy.numbers = staged_numbers_clone(&copy.numbers);
    copy.splices = structure_splice_list_clone(copy.splices);
    copy.fresh = structure_fresh_list_clone(copy.fresh);
    copy.fresh_rows = copy.fresh_rows ? BOX(scene_sides_clone(copy.fresh_rows)) : nullptr;
    copy.rebuilt = size_u32_scene_node_u32_list_option_tuple_list_clone(copy.rebuilt);
    copy.rebuilt_removals = removal_list_clone(copy.rebuilt_removals);
    copy.removed = size_u32_u64_triple_list_clone(copy.removed);
    copy.entries = u64_scene_entry_slice_pair_map_clone(copy.entries);
    copy.keyed = u32_u64_u32_pair_option_map_clone(copy.keyed);
    copy.backs = u32_bool_pair_list_clone(copy.backs);
    copy.items = size_scene_item_pair_list_clone(copy.items);
    copy.rows = scene_sides_clone(&copy.rows);
    copy.removals = removal_list_clone(copy.removals);
    copy.held = size_size_size_size_tuple_list_clone(copy.held);
#if EXACT_NATIVE
    copy.nav_updates = u32_nav_update_pair_list_clone(copy.nav_updates);
    copy.dialog_updates = u32_dialog_entry_pair_list_clone(copy.dialog_updates);
    copy.staged_menus = context_menu_list_option_clone(copy.staged_menus);
#endif
    return copy;
}
bool structure_built_equal(const struct structure_built *a, const struct structure_built *b) {
    return staged_numbers_equal(&a->numbers, &b->numbers)
        && structure_splice_list_equal(a->splices, b->splices)
        && structure_fresh_list_equal(a->fresh, b->fresh)
        && (a->fresh_rows == b->fresh_rows || (a->fresh_rows && b->fresh_rows && scene_sides_equal(a->fresh_rows, b->fresh_rows)))
        && size_u32_scene_node_u32_list_option_tuple_list_equal(a->rebuilt, b->rebuilt)
        && removal_list_equal(a->rebuilt_removals, b->rebuilt_removals)
        && size_u32_u64_triple_list_equal(a->removed, b->removed)
        && u64_scene_entry_slice_pair_map_equal(a->entries, b->entries)
        && u32_u64_u32_pair_option_map_equal(a->keyed, b->keyed)
        && u32_bool_pair_list_equal(a->backs, b->backs)
        && size_scene_item_pair_list_equal(a->items, b->items)
        && scene_sides_equal(&a->rows, &b->rows)
        && removal_list_equal(a->removals, b->removals)
        && size_size_size_size_tuple_list_equal(a->held, b->held)
#if EXACT_NATIVE
        && u32_nav_update_pair_list_equal(a->nav_updates, b->nav_updates)
        && a->nav_unchanged == b->nav_unchanged
        && u32_dialog_entry_pair_list_equal(a->dialog_updates, b->dialog_updates)
        && a->has_dialogs == b->has_dialogs
        && context_menu_list_option_equal(a->staged_menus, b->staged_menus)
        && native_tables_option_equal(a->links, b->links)
        && a->list_changed == b->list_changed
#endif
        ;
}
int structure_built_compare(const struct structure_built *a, const struct structure_built *b) {
    int order = 0;
    if (!order) order = staged_numbers_compare(&a->numbers, &b->numbers);
    if (!order) order = structure_splice_list_compare(a->splices, b->splices);
    if (!order) order = structure_fresh_list_compare(a->fresh, b->fresh);
    if (!order) order = (!a->fresh_rows || !b->fresh_rows ? !!a->fresh_rows - !!b->fresh_rows : scene_sides_compare(a->fresh_rows, b->fresh_rows));
    if (!order) order = size_u32_scene_node_u32_list_option_tuple_list_compare(a->rebuilt, b->rebuilt);
    if (!order) order = removal_list_compare(a->rebuilt_removals, b->rebuilt_removals);
    if (!order) order = size_u32_u64_triple_list_compare(a->removed, b->removed);
    if (!order) order = u64_scene_entry_slice_pair_map_compare(a->entries, b->entries);
    if (!order) order = u32_u64_u32_pair_option_map_compare(a->keyed, b->keyed);
    if (!order) order = u32_bool_pair_list_compare(a->backs, b->backs);
    if (!order) order = size_scene_item_pair_list_compare(a->items, b->items);
    if (!order) order = scene_sides_compare(&a->rows, &b->rows);
    if (!order) order = removal_list_compare(a->removals, b->removals);
    if (!order) order = size_size_size_size_tuple_list_compare(a->held, b->held);
#if EXACT_NATIVE
    if (!order) order = u32_nav_update_pair_list_compare(a->nav_updates, b->nav_updates);
    if (!order) order = (a->nav_unchanged > b->nav_unchanged) - (a->nav_unchanged < b->nav_unchanged);
    if (!order) order = u32_dialog_entry_pair_list_compare(a->dialog_updates, b->dialog_updates);
    if (!order) order = (a->has_dialogs > b->has_dialogs) - (a->has_dialogs < b->has_dialogs);
    if (!order) order = context_menu_list_option_compare(a->staged_menus, b->staged_menus);
    if (!order) order = native_tables_option_compare(a->links, b->links);
    if (!order) order = (a->list_changed > b->list_changed) - (a->list_changed < b->list_changed);
#endif
    return order;
}
struct helpers_staged helpers_staged_clone(const struct helpers_staged *x) {
    struct helpers_staged copy = *x;
#if EXACT_NATIVE
    copy.dialog_updates = u32_dialog_entry_pair_list_clone(copy.dialog_updates);
#endif
    copy.stacking_updates = slot_id_stacking_inputs_pair_list_clone(copy.stacking_updates);
    copy.items = size_scene_item_pair_list_clone(copy.items);
    copy.rows = scene_sides_clone(&copy.rows);
    copy.removals = removal_list_clone(copy.removals);
    return copy;
}
bool helpers_staged_equal(const struct helpers_staged *a, const struct helpers_staged *b) {
    return true
#if EXACT_NATIVE
        && u32_dialog_entry_pair_list_equal(a->dialog_updates, b->dialog_updates)
#endif
        && slot_id_stacking_inputs_pair_list_equal(a->stacking_updates, b->stacking_updates)
        && size_scene_item_pair_list_equal(a->items, b->items)
        && scene_sides_equal(&a->rows, &b->rows)
        && removal_list_equal(a->removals, b->removals);
}
int helpers_staged_compare(const struct helpers_staged *a, const struct helpers_staged *b) {
    int order = 0;
#if EXACT_NATIVE
    if (!order) order = u32_dialog_entry_pair_list_compare(a->dialog_updates, b->dialog_updates);
#endif
    if (!order) order = slot_id_stacking_inputs_pair_list_compare(a->stacking_updates, b->stacking_updates);
    if (!order) order = size_scene_item_pair_list_compare(a->items, b->items);
    if (!order) order = scene_sides_compare(&a->rows, &b->rows);
    if (!order) order = removal_list_compare(a->removals, b->removals);
    return order;
}
struct publisher_change publisher_change_clone(const struct publisher_change *x) {
    struct publisher_change copy = *x;
    copy.items = scene_item_ref_list_clone(copy.items);
    copy.rows = scene_sides_clone(&copy.rows);
    copy.removals = removal_list_clone(copy.removals);
    return copy;
}
bool publisher_change_equal(const struct publisher_change *a, const struct publisher_change *b) {
    return scene_item_ref_list_equal(a->items, b->items) && scene_sides_equal(&a->rows, &b->rows) && removal_list_equal(a->removals, b->removals);
}
int publisher_change_compare(const struct publisher_change *a, const struct publisher_change *b) {
    int order = scene_item_ref_list_compare(a->items, b->items);
    if (!order) order = scene_sides_compare(&a->rows, &b->rows);
    return order ? order : removal_list_compare(a->removals, b->removals);
}
struct range_commit range_commit_clone(const struct range_commit *x) {
    return *x;
}
bool range_commit_equal(const struct range_commit *a, const struct range_commit *b) {
    return a->ticket == b->ticket && u32_x3_equal(&a->text, &b->text) && u32_x2_equal(&a->offsets, &b->offsets) && slice_option_equal(a->replacement, b->replacement);
}
int range_commit_compare(const struct range_commit *a, const struct range_commit *b) {
    int order = (a->ticket > b->ticket) - (a->ticket < b->ticket);
    if (!order) order = u32_x3_compare(&a->text, &b->text);
    if (!order) order = u32_x2_compare(&a->offsets, &b->offsets);
    return order ? order : slice_option_compare(a->replacement, b->replacement);
}
struct action_refusal action_refusal_clone(const struct action_refusal *x) {
    struct action_refusal copy = *x;
    copy.error = action_fault_u32_event_error_trap_clone(&copy.error);
    return copy;
}
bool action_refusal_equal(const struct action_refusal *a, const struct action_refusal *b) {
    return u32_option_equal(a->action, b->action)
        && action_fault_u32_event_error_trap_equal(&a->error, &b->error)
        && a->retry == b->retry
#if CORE_ENGINE_DEVELOPMENT
        && slice_option_equal(a->detail, b->detail)
#endif
        ;
}
int action_refusal_compare(const struct action_refusal *a, const struct action_refusal *b) {
    int order = 0;
    if (!order) order = u32_option_compare(a->action, b->action);
    if (!order) order = action_fault_u32_event_error_trap_compare(&a->error, &b->error);
    if (!order) order = (a->retry > b->retry) - (a->retry < b->retry);
#if CORE_ENGINE_DEVELOPMENT
    if (!order) order = slice_option_compare(a->detail, b->detail);
#endif
    return order;
}
struct refusal_reason refusal_reason_clone(const struct refusal_reason *x) {
    struct refusal_reason copy = *x;
    switch (copy.kind) {
    case REFUSAL_REASON_ACTION:
        copy.action = action_refusal_clone(&copy.action);
        break;
    default:
        break;
    }
    return copy;
}
bool refusal_reason_equal(const struct refusal_reason *a, const struct refusal_reason *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REFUSAL_REASON_NAMED:
        return slice_equal(a->named, b->named);
    case REFUSAL_REASON_MESSAGE:
        return slice_equal(a->message, b->message);
    case REFUSAL_REASON_ACTION:
        return action_refusal_equal(&a->action, &b->action);
    default:
        return true;
    }
}
int refusal_reason_compare(const struct refusal_reason *a, const struct refusal_reason *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REFUSAL_REASON_NAMED: {
        return slice_compare(a->named, b->named);
    }
    case REFUSAL_REASON_MESSAGE: {
        return slice_compare(a->message, b->message);
    }
    case REFUSAL_REASON_ACTION: {
        return action_refusal_compare(&a->action, &b->action);
    }
    default:
        return 0;
    }
}
struct list_destination list_destination_clone(const struct list_destination *x) {
    return *x;
}
bool list_destination_equal(const struct list_destination *a, const struct list_destination *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LIST_DESTINATION_CONTROL:
        return scene_target_equal(a->control, b->control);
    case LIST_DESTINATION_REVEAL:
        return scene_target_equal(a->reveal.first, b->reveal.first) && a->reveal.second == b->reveal.second;
    case LIST_DESTINATION_HEADING:
        return scene_target_equal(a->heading, b->heading);
    default:
        return true;
    }
}
int list_destination_compare(const struct list_destination *a, const struct list_destination *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LIST_DESTINATION_CONTROL: {
        return scene_target_compare(a->control, b->control);
    }
    case LIST_DESTINATION_REVEAL: {
        int order = scene_target_compare(a->reveal.first, b->reveal.first);
        return order ? order : (a->reveal.second > b->reveal.second) - (a->reveal.second < b->reveal.second);
    }
    case LIST_DESTINATION_HEADING: {
        return scene_target_compare(a->heading, b->heading);
    }
    default:
        return 0;
    }
}
struct section_row section_row_clone(const struct section_row *x) {
    return *x;
}
bool section_row_equal(const struct section_row *a, const struct section_row *b) {
    return slot_id_equal(a->row, b->row) && slot_id_equal(a->grip, b->grip) && slice_equal(a->key, b->key) && a->disabled == b->disabled;
}
int section_row_compare(const struct section_row *a, const struct section_row *b) {
    int order = slot_id_compare(a->row, b->row);
    if (!order) order = slot_id_compare(a->grip, b->grip);
    if (!order) order = slice_compare(a->key, b->key);
    return order ? order : (a->disabled > b->disabled) - (a->disabled < b->disabled);
}
struct reorder_part reorder_part_clone(const struct reorder_part *x) {
    return *x;
}
bool reorder_part_equal(const struct reorder_part *a, const struct reorder_part *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case REORDER_PART_LIST:
        return a->list.node == b->list.node && a->list.count == b->list.count && a->list.first_y == b->list.first_y && slice_equal(a->list.id, b->list.id) && slice_equal(a->list.group, b->list.group);
    case REORDER_PART_ROW:
        return a->row.node == b->row.node && a->row.list == b->row.list && a->row.index == b->row.index && slice_equal(a->row.key, b->row.key);
    case REORDER_PART_HANDLE:
        return a->handle.node == b->handle.node && a->handle.list == b->handle.list && a->handle.row == b->handle.row && a->handle.disabled == b->handle.disabled && slice_equal(a->handle.id, b->handle.id);
    default:
        return true;
    }
}
int reorder_part_compare(const struct reorder_part *a, const struct reorder_part *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case REORDER_PART_LIST: {
        int order = (a->list.node > b->list.node) - (a->list.node < b->list.node);
        if (!order) order = (a->list.count > b->list.count) - (a->list.count < b->list.count);
        if (!order) order = (a->list.first_y > b->list.first_y) - (a->list.first_y < b->list.first_y);
        if (!order) order = slice_compare(a->list.id, b->list.id);
        return order ? order : slice_compare(a->list.group, b->list.group);
    }
    case REORDER_PART_ROW: {
        int order = (a->row.node > b->row.node) - (a->row.node < b->row.node);
        if (!order) order = (a->row.list > b->row.list) - (a->row.list < b->row.list);
        if (!order) order = (a->row.index > b->row.index) - (a->row.index < b->row.index);
        return order ? order : slice_compare(a->row.key, b->row.key);
    }
    case REORDER_PART_HANDLE: {
        int order = (a->handle.node > b->handle.node) - (a->handle.node < b->handle.node);
        if (!order) order = (a->handle.list > b->handle.list) - (a->handle.list < b->handle.list);
        if (!order) order = (a->handle.row > b->handle.row) - (a->handle.row < b->handle.row);
        if (!order) order = (a->handle.disabled > b->handle.disabled) - (a->handle.disabled < b->handle.disabled);
        return order ? order : slice_compare(a->handle.id, b->handle.id);
    }
    default:
        return 0;
    }
}
struct list_anchor list_anchor_clone(const struct list_anchor *x) {
    struct list_anchor copy = *x;
    copy.path = keyed_scalar_list_clone(copy.path);
    return copy;
}
bool list_anchor_equal(const struct list_anchor *a, const struct list_anchor *b) {
    return slot_id_equal(a->list, b->list) && keyed_scalar_list_equal(a->path, b->path) && slice_option_equal(a->item, b->item);
}
int list_anchor_compare(const struct list_anchor *a, const struct list_anchor *b) {
    int order = slot_id_compare(a->list, b->list);
    if (!order) order = keyed_scalar_list_compare(a->path, b->path);
    return order ? order : slice_option_compare(a->item, b->item);
}
struct screen_shown screen_shown_clone(const struct screen_shown *x) {
    struct screen_shown copy = *x;
    copy.routes = u64_set_option_clone(copy.routes);
    copy.open = slice_list_clone(copy.open);
    return copy;
}
bool screen_shown_equal(const struct screen_shown *a, const struct screen_shown *b) {
    return u64_set_option_equal(a->routes, b->routes) && slice_list_equal(a->open, b->open);
}
int screen_shown_compare(const struct screen_shown *a, const struct screen_shown *b) {
    int order = u64_set_option_compare(a->routes, b->routes);
    return order ? order : slice_list_compare(a->open, b->open);
}
struct shared_settings_shared shared_settings_shared_clone(const struct shared_settings_shared *x) {
    struct shared_settings_shared copy = *x;
    copy.app = SHARE(copy.app);
    copy.adopting = u32_list_clone(copy.adopting);
    return copy;
}
bool shared_settings_shared_equal(const struct shared_settings_shared *a, const struct shared_settings_shared *b) {
    return a->store == b->store && (a->app == b->app || (a->app && b->app && exact_app_equal(a->app, b->app))) && a->session == b->session && a->seen == b->seen && u32_list_equal(a->adopting, b->adopting) && a->adopted == b->adopted;
}
int shared_settings_shared_compare(const struct shared_settings_shared *a, const struct shared_settings_shared *b) {
    int order = 0;
    if (!order) order = (!a->app || !b->app ? !!a->app - !!b->app : exact_app_compare(a->app, b->app));
    if (!order) order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = (a->seen > b->seen) - (a->seen < b->seen);
    if (!order) order = u32_list_compare(a->adopting, b->adopting);
    return order ? order : (a->adopted > b->adopted) - (a->adopted < b->adopted);
}
struct core_engine_sounds_op core_engine_sounds_op_clone(const struct core_engine_sounds_op *x) {
    return *x;
}
bool core_engine_sounds_op_equal(const struct core_engine_sounds_op *a, const struct core_engine_sounds_op *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case CORE_ENGINE_SOUNDS_OP_PLAY:
        return a->play.id == b->play.id && slice_equal(a->play.src, b->play.src) && a->play.at == b->play.at && a->play.gain == b->play.gain && a->play.rate == b->play.rate && a->play.pan == b->play.pan && a->play.looped == b->play.looped;
    case CORE_ENGINE_SOUNDS_OP_SET:
        return a->set.id == b->set.id && f64_option_equal(a->set.gain, b->set.gain) && f64_option_equal(a->set.rate, b->set.rate) && f64_option_equal(a->set.pan, b->set.pan) && a->set.ramp == b->set.ramp;
    case CORE_ENGINE_SOUNDS_OP_END:
        return a->end.id == b->end.id && a->end.at == b->end.at;
    case CORE_ENGINE_SOUNDS_OP_DROPPED:
        return slice_equal(a->dropped, b->dropped);
    default:
        return true;
    }
}
int core_engine_sounds_op_compare(const struct core_engine_sounds_op *a, const struct core_engine_sounds_op *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case CORE_ENGINE_SOUNDS_OP_PLAY: {
        int order = (a->play.id > b->play.id) - (a->play.id < b->play.id);
        if (!order) order = slice_compare(a->play.src, b->play.src);
        if (!order) order = (a->play.at > b->play.at) - (a->play.at < b->play.at);
        if (!order) order = (a->play.gain > b->play.gain) - (a->play.gain < b->play.gain);
        if (!order) order = (a->play.rate > b->play.rate) - (a->play.rate < b->play.rate);
        if (!order) order = (a->play.pan > b->play.pan) - (a->play.pan < b->play.pan);
        return order ? order : (a->play.looped > b->play.looped) - (a->play.looped < b->play.looped);
    }
    case CORE_ENGINE_SOUNDS_OP_SET: {
        int order = (a->set.id > b->set.id) - (a->set.id < b->set.id);
        if (!order) order = f64_option_compare(a->set.gain, b->set.gain);
        if (!order) order = f64_option_compare(a->set.rate, b->set.rate);
        if (!order) order = f64_option_compare(a->set.pan, b->set.pan);
        return order ? order : (a->set.ramp > b->set.ramp) - (a->set.ramp < b->set.ramp);
    }
    case CORE_ENGINE_SOUNDS_OP_END: {
        int order = (a->end.id > b->end.id) - (a->end.id < b->end.id);
        return order ? order : (a->end.at > b->end.at) - (a->end.at < b->end.at);
    }
    case CORE_ENGINE_SOUNDS_OP_DROPPED: {
        return slice_compare(a->dropped, b->dropped);
    }
    default:
        return 0;
    }
}
struct voice_list voice_list_clone(struct voice_list x) {
    struct voice_list copy = COPY(x);
    return copy;
}
bool voice_list_equal(struct voice_list a, struct voice_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(voice_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int voice_list_compare(struct voice_list a, struct voice_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = voice_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct voices voices_clone(const struct voices *x) {
    struct voices copy = *x;
    copy.voices = voice_list_clone(copy.voices);
    return copy;
}
bool voices_equal(const struct voices *a, const struct voices *b) {
    return a->next == b->next && voice_list_equal(a->voices, b->voices);
}
int voices_compare(const struct voices *a, const struct voices *b) {
    int order = (a->next > b->next) - (a->next < b->next);
    return order ? order : voice_list_compare(a->voices, b->voices);
}
struct voice voice_clone(const struct voice *x) {
    return *x;
}
bool voice_equal(const struct voice *a, const struct voice *b) {
    return a->id == b->id && slice_equal(a->group, b->group) && a->start == b->start && a->cut == b->cut && a->anchor == b->anchor && a->left == b->left && a->from == b->from && a->rate == b->rate && a->ramp == b->ramp && u64_option_equal(a->page, b->page);
}
int voice_compare(const struct voice *a, const struct voice *b) {
    int order = (a->id > b->id) - (a->id < b->id);
    if (!order) order = slice_compare(a->group, b->group);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->cut > b->cut) - (a->cut < b->cut);
    if (!order) order = (a->anchor > b->anchor) - (a->anchor < b->anchor);
    if (!order) order = (a->left > b->left) - (a->left < b->left);
    if (!order) order = (a->from > b->from) - (a->from < b->from);
    if (!order) order = (a->rate > b->rate) - (a->rate < b->rate);
    if (!order) order = (a->ramp > b->ramp) - (a->ramp < b->ramp);
    return order ? order : u64_option_compare(a->page, b->page);
}
struct boxed_env boxed_env_clone(const struct boxed_env *x) {
    struct boxed_env copy = *x;
    copy.chain = native_snapshot_option_clone(copy.chain);
    return copy;
}
bool boxed_env_equal(const struct boxed_env *a, const struct boxed_env *b) {
    return native_snapshot_option_equal(a->chain, b->chain) && a->keyboard_reported == b->keyboard_reported && a->announced_keyboard == b->announced_keyboard && a->preferences == b->preferences && env_layout_env_equal(&a->env, &b->env) && a->font == b->font;
}
int boxed_env_compare(const struct boxed_env *a, const struct boxed_env *b) {
    int order = native_snapshot_option_compare(a->chain, b->chain);
    if (!order) order = (a->keyboard_reported > b->keyboard_reported) - (a->keyboard_reported < b->keyboard_reported);
    if (!order) order = (a->announced_keyboard > b->announced_keyboard) - (a->announced_keyboard < b->announced_keyboard);
    if (!order) order = (a->preferences > b->preferences) - (a->preferences < b->preferences);
    if (!order) order = env_layout_env_compare(&a->env, &b->env);
    return order ? order : (a->font > b->font) - (a->font < b->font);
}
struct kept_store kept_store_clone(const struct kept_store *x) {
    struct kept_store copy = *x;
    copy.image = kept_image_clone(&copy.image);
    copy.sizes = size_kept_measured_map_clone(copy.sizes);
    copy.conditional = u64_size_u8_x32_pair_map_clone(copy.conditional);
    return copy;
}
bool kept_store_equal(const struct kept_store *a, const struct kept_store *b) {
    return kept_image_equal(&a->image, &b->image) && a->dirty == b->dirty && size_kept_measured_map_equal(a->sizes, b->sizes) && u64_size_u8_x32_pair_map_equal(a->conditional, b->conditional);
}
int kept_store_compare(const struct kept_store *a, const struct kept_store *b) {
    int order = kept_image_compare(&a->image, &b->image);
    if (!order) order = (a->dirty > b->dirty) - (a->dirty < b->dirty);
    if (!order) order = size_kept_measured_map_compare(a->sizes, b->sizes);
    return order ? order : u64_size_u8_x32_pair_map_compare(a->conditional, b->conditional);
}
struct state_frames state_frames_clone(const struct state_frames *x) {
    struct state_frames copy = *x;
    copy.held = u64_u32_plan_value_pair_list_pair_list_clone(copy.held);
    return copy;
}
bool state_frames_equal(const struct state_frames *a, const struct state_frames *b) {
    return a->interval_ms == b->interval_ms && u64_u32_plan_value_pair_list_pair_list_equal(a->held, b->held);
}
int state_frames_compare(const struct state_frames *a, const struct state_frames *b) {
    int order = (a->interval_ms > b->interval_ms) - (a->interval_ms < b->interval_ms);
    return order ? order : u64_u32_plan_value_pair_list_pair_list_compare(a->held, b->held);
}
struct state_measured state_measured_clone(const struct state_measured *x) {
    struct state_measured copy = *x;
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    copy.insets = slot_id_u32_f32_x4_pair_map_clone(copy.insets);
#endif
    return copy;
}
bool state_measured_equal(const struct state_measured *a, const struct state_measured *b) {
    (void)a;
    (void)b;
    return true
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
        && slot_id_u32_f32_x4_pair_map_equal(a->insets, b->insets)
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
        && a->ranges == b->ranges
#endif
        ;
}
int state_measured_compare(const struct state_measured *a, const struct state_measured *b) {
    (void)a;
    (void)b;
    int order = 0;
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
    if (!order) order = slot_id_u32_f32_x4_pair_map_compare(a->insets, b->insets);
#endif
#if EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT
    if (!order) order = 0;
#endif
    return order;
}
struct pending_projection pending_projection_clone(const struct pending_projection *x) {
    struct pending_projection copy = *x;
    copy.change = pending_change_option_clone(copy.change);
    copy.stacking = slot_id_stacking_inputs_pair_list_option_clone(copy.stacking);
#if EXACT_NATIVE
    copy.moves = scene_sides_clone(&copy.moves);
#endif
    return copy;
}
bool pending_projection_equal(const struct pending_projection *a, const struct pending_projection *b) {
    return pending_change_option_equal(a->change, b->change)
        && a->structural == b->structural
        && a->stand == b->stand
        && slot_id_stacking_inputs_pair_list_option_equal(a->stacking, b->stacking)
#if EXACT_NATIVE
        && scene_sides_equal(&a->moves, &b->moves)
#endif
        ;
}
int pending_projection_compare(const struct pending_projection *a, const struct pending_projection *b) {
    int order = 0;
    if (!order) order = pending_change_option_compare(a->change, b->change);
    if (!order) order = (a->structural > b->structural) - (a->structural < b->structural);
    if (!order) order = (a->stand > b->stand) - (a->stand < b->stand);
    if (!order) order = slot_id_stacking_inputs_pair_list_option_compare(a->stacking, b->stacking);
#if EXACT_NATIVE
    if (!order) order = scene_sides_compare(&a->moves, &b->moves);
#endif
    return order;
}
struct external_href_outcome external_href_outcome_clone(const struct external_href_outcome *x) {
    return *x;
}
bool external_href_outcome_equal(const struct external_href_outcome *a, const struct external_href_outcome *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EXTERNAL_HREF_OUTCOME_EXTERNAL:
        return slice_equal(a->external, b->external);
    default:
        return true;
    }
}
int external_href_outcome_compare(const struct external_href_outcome *a, const struct external_href_outcome *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EXTERNAL_HREF_OUTCOME_EXTERNAL: {
        return slice_compare(a->external, b->external);
    }
    default:
        return 0;
    }
}
struct tab_spec tab_spec_clone(const struct tab_spec *x) {
    return *x;
}
bool tab_spec_equal(const struct tab_spec *a, const struct tab_spec *b) {
    return a->node == b->node
        && slice_equal(a->title, b->title)
        && slice_equal(a->symbol, b->symbol)
        && slice_equal(a->badge, b->badge)
        && a->selected == b->selected
        && a->disabled == b->disabled
        && a->is_search == b->is_search
        && a->untitled == b->untitled
        && a->inert == b->inert
#if EXACT_TAB_IMAGES
        && u32_option_equal(a->image, b->image)
#endif
        ;
}
int tab_spec_compare(const struct tab_spec *a, const struct tab_spec *b) {
    int order = 0;
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = slice_compare(a->symbol, b->symbol);
    if (!order) order = slice_compare(a->badge, b->badge);
    if (!order) order = (a->selected > b->selected) - (a->selected < b->selected);
    if (!order) order = (a->disabled > b->disabled) - (a->disabled < b->disabled);
    if (!order) order = (a->is_search > b->is_search) - (a->is_search < b->is_search);
    if (!order) order = (a->untitled > b->untitled) - (a->untitled < b->untitled);
    if (!order) order = (a->inert > b->inert) - (a->inert < b->inert);
#if EXACT_TAB_IMAGES
    if (!order) order = u32_option_compare(a->image, b->image);
#endif
    return order;
}
struct terminal_menus_occurrence terminal_menus_occurrence_clone(const struct terminal_menus_occurrence *x) {
    return *x;
}
int terminal_menus_occurrence_compare(const struct terminal_menus_occurrence *a, const struct terminal_menus_occurrence *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = u64_option_compare(a->visit, b->visit);
    return order ? order : u32_option_compare(a->surface, b->surface);
}
struct terminal_height_binding terminal_height_binding_clone(const struct terminal_height_binding *x) {
    return *x;
}
bool terminal_height_binding_equal(const struct terminal_height_binding *a, const struct terminal_height_binding *b) {
    return terminal_menus_occurrence_equal(&a->handle, &b->handle) && terminal_menus_occurrence_equal(&a->owner, &b->owner) && slice_option_equal(a->transition, b->transition) && slot_id_equal(a->slot, b->slot) && slot_id_equal(a->handle_slot, b->handle_slot) && a->site == b->site;
}
int terminal_height_binding_compare(const struct terminal_height_binding *a, const struct terminal_height_binding *b) {
    int order = terminal_menus_occurrence_compare(&a->handle, &b->handle);
    if (!order) order = terminal_menus_occurrence_compare(&a->owner, &b->owner);
    if (!order) order = slice_option_compare(a->transition, b->transition);
    if (!order) order = slot_id_compare(a->slot, b->slot);
    if (!order) order = slot_id_compare(a->handle_slot, b->handle_slot);
    return order ? order : (a->site > b->site) - (a->site < b->site);
}
struct popover popover_clone(const struct popover *x) {
    return *x;
}
bool popover_equal(const struct popover *a, const struct popover *b) {
    return a->site == b->site && slice_option_equal(a->target, b->target) && a->hide == b->hide && a->area == b->area && u32_option_equal(a->anchor, b->anchor);
}
int popover_compare(const struct popover *a, const struct popover *b) {
    int order = (a->site > b->site) - (a->site < b->site);
    if (!order) order = slice_option_compare(a->target, b->target);
    if (!order) order = (a->hide > b->hide) - (a->hide < b->hide);
    if (!order) order = (a->area > b->area) - (a->area < b->area);
    return order ? order : u32_option_compare(a->anchor, b->anchor);
}
struct terminal_menus_binding terminal_menus_binding_clone(const struct terminal_menus_binding *x) {
    return *x;
}
bool terminal_menus_binding_equal(const struct terminal_menus_binding *a, const struct terminal_menus_binding *b) {
    return terminal_menus_occurrence_equal(&a->opener, &b->opener) && terminal_menus_occurrence_equal(&a->root, &b->root) && a->area == b->area && a->rtl == b->rtl && a->hide == b->hide && i32_x4_option_equal(a->anchor, b->anchor) && slice_equal(a->name, b->name) && a->site == b->site && u32_option_equal(a->parent, b->parent) && slice_equal(a->label, b->label);
}
int terminal_menus_binding_compare(const struct terminal_menus_binding *a, const struct terminal_menus_binding *b) {
    int order = terminal_menus_occurrence_compare(&a->opener, &b->opener);
    if (!order) order = terminal_menus_occurrence_compare(&a->root, &b->root);
    if (!order) order = (a->area > b->area) - (a->area < b->area);
    if (!order) order = (a->rtl > b->rtl) - (a->rtl < b->rtl);
    if (!order) order = (a->hide > b->hide) - (a->hide < b->hide);
    if (!order) order = i32_x4_option_compare(a->anchor, b->anchor);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = (a->site > b->site) - (a->site < b->site);
    if (!order) order = u32_option_compare(a->parent, b->parent);
    return order ? order : slice_compare(a->label, b->label);
}
struct terminal_menus_binding_list terminal_menus_binding_list_clone(struct terminal_menus_binding_list x) {
    struct terminal_menus_binding_list copy = COPY(x);
    return copy;
}
bool terminal_menus_binding_list_equal(struct terminal_menus_binding_list a, struct terminal_menus_binding_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(terminal_menus_binding_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int terminal_menus_binding_list_compare(struct terminal_menus_binding_list a, struct terminal_menus_binding_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = terminal_menus_binding_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct terminal_menus_menus terminal_menus_menus_clone(const struct terminal_menus_menus *x) {
    struct terminal_menus_menus copy = *x;
    copy.stack = terminal_menus_binding_list_clone(copy.stack);
    copy.hint = copy.hint ? BOX(*copy.hint) : nullptr;
    return copy;
}
bool terminal_menus_menus_equal(const struct terminal_menus_menus *a, const struct terminal_menus_menus *b) {
    return terminal_menus_binding_list_equal(a->stack, b->stack) && a->serial == b->serial && (a->hint == b->hint || (a->hint && b->hint && terminal_menus_binding_equal(a->hint, b->hint)));
}
int terminal_menus_menus_compare(const struct terminal_menus_menus *a, const struct terminal_menus_menus *b) {
    int order = terminal_menus_binding_list_compare(a->stack, b->stack);
    if (!order) order = (a->serial > b->serial) - (a->serial < b->serial);
    return order ? order : (!a->hint || !b->hint ? !!a->hint - !!b->hint : terminal_menus_binding_compare(a->hint, b->hint));
}
struct lift_style lift_style_clone(struct lift_style x) {
    return x;
}
bool lift_style_equal(struct lift_style a, struct lift_style b) {
    return f32_f32_pair_option_equal(a.shape, b.shape) && a.background == b.background;
}
int lift_style_compare(struct lift_style a, struct lift_style b) {
    int order = f32_f32_pair_option_compare(a.shape, b.shape);
    return order ? order : (a.background > b.background) - (a.background < b.background);
}
struct offer offer_clone(const struct offer *x) {
    return *x;
}
bool offer_equal(const struct offer *a, const struct offer *b) {
    return slice_equal(a->payload, b->payload) && a->plain_end == b->plain_end && a->html_end == b->html_end && a->type_end == b->type_end && a->data_end == b->data_end && a->assets_end == b->assets_end && a->pictures == b->pictures && a->files == b->files;
}
int offer_compare(const struct offer *a, const struct offer *b) {
    int order = slice_compare(a->payload, b->payload);
    if (!order) order = (a->plain_end > b->plain_end) - (a->plain_end < b->plain_end);
    if (!order) order = (a->html_end > b->html_end) - (a->html_end < b->html_end);
    if (!order) order = (a->type_end > b->type_end) - (a->type_end < b->type_end);
    if (!order) order = (a->data_end > b->data_end) - (a->data_end < b->data_end);
    if (!order) order = (a->assets_end > b->assets_end) - (a->assets_end < b->assets_end);
    if (!order) order = (a->pictures > b->pictures) - (a->pictures < b->pictures);
    return order ? order : (a->files > b->files) - (a->files < b->files);
}
struct wake_judged wake_judged_clone(const struct wake_judged *x) {
    struct wake_judged copy = *x;
    copy.chain = slot_id_bool_slot_id_option_triple_list_clone(copy.chain);
    return copy;
}
bool wake_judged_equal(const struct wake_judged *a, const struct wake_judged *b) {
    return a->mount == b->mount && a->eligible == b->eligible && slot_id_bool_slot_id_option_triple_list_equal(a->chain, b->chain);
}
int wake_judged_compare(const struct wake_judged *a, const struct wake_judged *b) {
    int order = (a->mount > b->mount) - (a->mount < b->mount);
    if (!order) order = (a->eligible > b->eligible) - (a->eligible < b->eligible);
    return order ? order : slot_id_bool_slot_id_option_triple_list_compare(a->chain, b->chain);
}
struct wake_holder wake_holder_clone(const struct wake_holder *x) {
    struct wake_holder copy = *x;
    copy.chain = slot_id_list_clone(copy.chain);
    return copy;
}
bool wake_holder_equal(const struct wake_holder *a, const struct wake_holder *b) {
    return a->mount == b->mount && a->eligible == b->eligible && slot_id_list_equal(a->chain, b->chain);
}
int wake_holder_compare(const struct wake_holder *a, const struct wake_holder *b) {
    int order = (a->mount > b->mount) - (a->mount < b->mount);
    if (!order) order = (a->eligible > b->eligible) - (a->eligible < b->eligible);
    return order ? order : slot_id_list_compare(a->chain, b->chain);
}
struct chain_node chain_node_clone(const struct chain_node *x) {
    struct chain_node copy = *x;
    copy.holders = slot_id_list_clone(copy.holders);
    return copy;
}
bool chain_node_equal(const struct chain_node *a, const struct chain_node *b) {
    return a->hidden == b->hidden && slot_id_option_equal(a->parent, b->parent) && slot_id_list_equal(a->holders, b->holders);
}
int chain_node_compare(const struct chain_node *a, const struct chain_node *b) {
    int order = (a->hidden > b->hidden) - (a->hidden < b->hidden);
    if (!order) order = slot_id_option_compare(a->parent, b->parent);
    return order ? order : slot_id_list_compare(a->holders, b->holders);
}
struct wake_change wake_change_clone(const struct wake_change *x) {
    struct wake_change copy = *x;
    switch (copy.kind) {
    case WAKE_CHANGE_ROWS:
        copy.rows.change = pending_change_clone(&copy.rows.change);
        break;
    default:
        break;
    }
    return copy;
}
bool wake_change_equal(const struct wake_change *a, const struct wake_change *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case WAKE_CHANGE_ROWS:
        return pending_change_equal(&a->rows.change, &b->rows.change) && a->rows.routed == b->rows.routed;
    default:
        return true;
    }
}
int wake_change_compare(const struct wake_change *a, const struct wake_change *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case WAKE_CHANGE_ROWS: {
        int order = pending_change_compare(&a->rows.change, &b->rows.change);
        return order ? order : (a->rows.routed > b->rows.routed) - (a->rows.routed < b->rows.routed);
    }
    default:
        return 0;
    }
}
struct waiter_data_capability waiter_data_capability_clone(const struct waiter_data_capability *x) {
    struct waiter_data_capability copy = *x;
    copy.exchange = exchange_clone(&copy.exchange);
    return copy;
}
bool waiter_data_capability_equal(const struct waiter_data_capability *a, const struct waiter_data_capability *b) {
    return exchange_equal(&a->exchange, &b->exchange) && data_capability_equal(&a->capability, &b->capability);
}
int waiter_data_capability_compare(const struct waiter_data_capability *a, const struct waiter_data_capability *b) {
    int order = exchange_compare(&a->exchange, &b->exchange);
    return order ? order : data_capability_compare(&a->capability, &b->capability);
}
struct waiter_drawing_capability waiter_drawing_capability_clone(const struct waiter_drawing_capability *x) {
    struct waiter_drawing_capability copy = *x;
    copy.exchange = exchange_clone(&copy.exchange);
    copy.capability = drawing_capability_clone(&copy.capability);
    return copy;
}
bool waiter_drawing_capability_equal(const struct waiter_drawing_capability *a, const struct waiter_drawing_capability *b) {
    return exchange_equal(&a->exchange, &b->exchange) && drawing_capability_equal(&a->capability, &b->capability);
}
int waiter_drawing_capability_compare(const struct waiter_drawing_capability *a, const struct waiter_drawing_capability *b) {
    int order = exchange_compare(&a->exchange, &b->exchange);
    return order ? order : drawing_capability_compare(&a->capability, &b->capability);
}
struct waiter_data_capability_list waiter_data_capability_list_clone(struct waiter_data_capability_list x) {
    struct waiter_data_capability_list copy = COPY(x);
    EACH (item, copy) *item = waiter_data_capability_clone(item);
    return copy;
}
bool waiter_data_capability_list_equal(struct waiter_data_capability_list a, struct waiter_data_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(waiter_data_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int waiter_data_capability_list_compare(struct waiter_data_capability_list a, struct waiter_data_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = waiter_data_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct wire_group_data_capability wire_group_data_capability_clone(const struct wire_group_data_capability *x) {
    struct wire_group_data_capability copy = *x;
    copy.wire_exchange = exchange_clone(&copy.wire_exchange);
    copy.key = canonical_key_clone(&copy.key);
    copy.request = api_work_unit_clone(&copy.request);
    copy.revalidating = stored_option_clone(copy.revalidating);
    copy.waiters = waiter_data_capability_list_clone(copy.waiters);
    copy.phase = group_phase_clone(&copy.phase);
    copy.invalidation_headers = slice_slice_pair_list_clone(copy.invalidation_headers);
    return copy;
}
bool wire_group_data_capability_equal(const struct wire_group_data_capability *a, const struct wire_group_data_capability *b) {
    return a->wire_id == b->wire_id && exchange_equal(&a->wire_exchange, &b->wire_exchange) && canonical_key_equal(&a->key, &b->key) && api_work_unit_equal(&a->request, &b->request) && stored_option_equal(a->revalidating, b->revalidating) && waiter_data_capability_list_equal(a->waiters, b->waiters) && a->background_swr == b->background_swr && a->shareable == b->shareable && a->caller_conditional == b->caller_conditional && group_phase_equal(&a->phase, &b->phase) && a->invalidates == b->invalidates && slice_slice_pair_list_equal(a->invalidation_headers, b->invalidation_headers) && a->from_cache == b->from_cache;
}
int wire_group_data_capability_compare(const struct wire_group_data_capability *a, const struct wire_group_data_capability *b) {
    int order = (a->wire_id > b->wire_id) - (a->wire_id < b->wire_id);
    if (!order) order = exchange_compare(&a->wire_exchange, &b->wire_exchange);
    if (!order) order = canonical_key_compare(&a->key, &b->key);
    if (!order) order = api_work_unit_compare(&a->request, &b->request);
    if (!order) order = stored_option_compare(a->revalidating, b->revalidating);
    if (!order) order = waiter_data_capability_list_compare(a->waiters, b->waiters);
    if (!order) order = (a->background_swr > b->background_swr) - (a->background_swr < b->background_swr);
    if (!order) order = (a->shareable > b->shareable) - (a->shareable < b->shareable);
    if (!order) order = (a->caller_conditional > b->caller_conditional) - (a->caller_conditional < b->caller_conditional);
    if (!order) order = group_phase_compare(&a->phase, &b->phase);
    if (!order) order = (a->invalidates > b->invalidates) - (a->invalidates < b->invalidates);
    if (!order) order = slice_slice_pair_list_compare(a->invalidation_headers, b->invalidation_headers);
    return order ? order : (a->from_cache > b->from_cache) - (a->from_cache < b->from_cache);
}
struct waiter_drawing_capability_list waiter_drawing_capability_list_clone(struct waiter_drawing_capability_list x) {
    struct waiter_drawing_capability_list copy = COPY(x);
    EACH (item, copy) *item = waiter_drawing_capability_clone(item);
    return copy;
}
bool waiter_drawing_capability_list_equal(struct waiter_drawing_capability_list a, struct waiter_drawing_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(waiter_drawing_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int waiter_drawing_capability_list_compare(struct waiter_drawing_capability_list a, struct waiter_drawing_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = waiter_drawing_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct wire_group_drawing_capability wire_group_drawing_capability_clone(const struct wire_group_drawing_capability *x) {
    struct wire_group_drawing_capability copy = *x;
    copy.wire_exchange = exchange_clone(&copy.wire_exchange);
    copy.key = canonical_key_clone(&copy.key);
    copy.request = api_work_unit_clone(&copy.request);
    copy.revalidating = stored_option_clone(copy.revalidating);
    copy.waiters = waiter_drawing_capability_list_clone(copy.waiters);
    copy.phase = group_phase_clone(&copy.phase);
    copy.invalidation_headers = slice_slice_pair_list_clone(copy.invalidation_headers);
    return copy;
}
bool wire_group_drawing_capability_equal(const struct wire_group_drawing_capability *a, const struct wire_group_drawing_capability *b) {
    return a->wire_id == b->wire_id && exchange_equal(&a->wire_exchange, &b->wire_exchange) && canonical_key_equal(&a->key, &b->key) && api_work_unit_equal(&a->request, &b->request) && stored_option_equal(a->revalidating, b->revalidating) && waiter_drawing_capability_list_equal(a->waiters, b->waiters) && a->background_swr == b->background_swr && a->shareable == b->shareable && a->caller_conditional == b->caller_conditional && group_phase_equal(&a->phase, &b->phase) && a->invalidates == b->invalidates && slice_slice_pair_list_equal(a->invalidation_headers, b->invalidation_headers) && a->from_cache == b->from_cache;
}
int wire_group_drawing_capability_compare(const struct wire_group_drawing_capability *a, const struct wire_group_drawing_capability *b) {
    int order = (a->wire_id > b->wire_id) - (a->wire_id < b->wire_id);
    if (!order) order = exchange_compare(&a->wire_exchange, &b->wire_exchange);
    if (!order) order = canonical_key_compare(&a->key, &b->key);
    if (!order) order = api_work_unit_compare(&a->request, &b->request);
    if (!order) order = stored_option_compare(a->revalidating, b->revalidating);
    if (!order) order = waiter_drawing_capability_list_compare(a->waiters, b->waiters);
    if (!order) order = (a->background_swr > b->background_swr) - (a->background_swr < b->background_swr);
    if (!order) order = (a->shareable > b->shareable) - (a->shareable < b->shareable);
    if (!order) order = (a->caller_conditional > b->caller_conditional) - (a->caller_conditional < b->caller_conditional);
    if (!order) order = group_phase_compare(&a->phase, &b->phase);
    if (!order) order = (a->invalidates > b->invalidates) - (a->invalidates < b->invalidates);
    if (!order) order = slice_slice_pair_list_compare(a->invalidation_headers, b->invalidation_headers);
    return order ? order : (a->from_cache > b->from_cache) - (a->from_cache < b->from_cache);
}
struct u64_wire_group_data_capability_map u64_wire_group_data_capability_map_clone(struct u64_wire_group_data_capability_map x) {
    struct u64_wire_group_data_capability_map copy = COPY(x);
    EACH (item, copy) {
        item->value = wire_group_data_capability_clone(&item->value);
    }
    return copy;
}
bool u64_wire_group_data_capability_map_equal(struct u64_wire_group_data_capability_map a, struct u64_wire_group_data_capability_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && wire_group_data_capability_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_wire_group_data_capability_map_compare(struct u64_wire_group_data_capability_map a, struct u64_wire_group_data_capability_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = wire_group_data_capability_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_state_data_capability core_state_data_capability_clone(const struct core_state_data_capability *x) {
    struct core_state_data_capability copy = *x;
    copy.origin = SHARE(copy.origin);
    copy.groups = u64_wire_group_data_capability_map_clone(copy.groups);
    copy.wire_index = copy.wire_index ? BOX(canonical_key_u64_map_clone(*copy.wire_index)) : nullptr;
    copy.cache = copy.cache ? BOX(cache_cache_clone(copy.cache)) : nullptr;
    copy.ready = u64_list_clone(copy.ready);
    return copy;
}
bool core_state_data_capability_equal(const struct core_state_data_capability *a, const struct core_state_data_capability *b) {
    return (a->origin == b->origin || (a->origin && b->origin && true)) && a->next == b->next && a->next_swr == b->next_swr && a->bound == b->bound && a->cache_cap == b->cache_cap && a->closed == b->closed && u64_wire_group_data_capability_map_equal(a->groups, b->groups) && (a->wire_index == b->wire_index || (a->wire_index && b->wire_index && canonical_key_u64_map_equal((*a->wire_index), (*b->wire_index)))) && (a->cache == b->cache || (a->cache && b->cache && cache_cache_equal(a->cache, b->cache))) && u64_list_equal(a->ready, b->ready);
}
int core_state_data_capability_compare(const struct core_state_data_capability *a, const struct core_state_data_capability *b) {
    int order = (!a->origin || !b->origin ? !!a->origin - !!b->origin : 0);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->next_swr > b->next_swr) - (a->next_swr < b->next_swr);
    if (!order) order = (a->bound > b->bound) - (a->bound < b->bound);
    if (!order) order = (a->cache_cap > b->cache_cap) - (a->cache_cap < b->cache_cap);
    if (!order) order = (a->closed > b->closed) - (a->closed < b->closed);
    if (!order) order = u64_wire_group_data_capability_map_compare(a->groups, b->groups);
    if (!order) order = (!a->wire_index || !b->wire_index ? !!a->wire_index - !!b->wire_index : canonical_key_u64_map_compare((*a->wire_index), (*b->wire_index)));
    if (!order) order = (!a->cache || !b->cache ? !!a->cache - !!b->cache : cache_cache_compare(a->cache, b->cache));
    return order ? order : u64_list_compare(a->ready, b->ready);
}
struct u64_wire_group_drawing_capability_map u64_wire_group_drawing_capability_map_clone(struct u64_wire_group_drawing_capability_map x) {
    struct u64_wire_group_drawing_capability_map copy = COPY(x);
    EACH (item, copy) {
        item->value = wire_group_drawing_capability_clone(&item->value);
    }
    return copy;
}
bool u64_wire_group_drawing_capability_map_equal(struct u64_wire_group_drawing_capability_map a, struct u64_wire_group_drawing_capability_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && wire_group_drawing_capability_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int u64_wire_group_drawing_capability_map_compare(struct u64_wire_group_drawing_capability_map a, struct u64_wire_group_drawing_capability_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = wire_group_drawing_capability_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct core_state_drawing_capability core_state_drawing_capability_clone(const struct core_state_drawing_capability *x) {
    struct core_state_drawing_capability copy = *x;
    copy.origin = SHARE(copy.origin);
    copy.groups = u64_wire_group_drawing_capability_map_clone(copy.groups);
    copy.wire_index = copy.wire_index ? BOX(canonical_key_u64_map_clone(*copy.wire_index)) : nullptr;
    copy.cache = copy.cache ? BOX(cache_cache_clone(copy.cache)) : nullptr;
    copy.ready = u64_list_clone(copy.ready);
    return copy;
}
bool core_state_drawing_capability_equal(const struct core_state_drawing_capability *a, const struct core_state_drawing_capability *b) {
    return (a->origin == b->origin || (a->origin && b->origin && true)) && a->next == b->next && a->next_swr == b->next_swr && a->bound == b->bound && a->cache_cap == b->cache_cap && a->closed == b->closed && u64_wire_group_drawing_capability_map_equal(a->groups, b->groups) && (a->wire_index == b->wire_index || (a->wire_index && b->wire_index && canonical_key_u64_map_equal((*a->wire_index), (*b->wire_index)))) && (a->cache == b->cache || (a->cache && b->cache && cache_cache_equal(a->cache, b->cache))) && u64_list_equal(a->ready, b->ready);
}
int core_state_drawing_capability_compare(const struct core_state_drawing_capability *a, const struct core_state_drawing_capability *b) {
    int order = (!a->origin || !b->origin ? !!a->origin - !!b->origin : 0);
    if (!order) order = (a->next > b->next) - (a->next < b->next);
    if (!order) order = (a->next_swr > b->next_swr) - (a->next_swr < b->next_swr);
    if (!order) order = (a->bound > b->bound) - (a->bound < b->bound);
    if (!order) order = (a->cache_cap > b->cache_cap) - (a->cache_cap < b->cache_cap);
    if (!order) order = (a->closed > b->closed) - (a->closed < b->closed);
    if (!order) order = u64_wire_group_drawing_capability_map_compare(a->groups, b->groups);
    if (!order) order = (!a->wire_index || !b->wire_index ? !!a->wire_index - !!b->wire_index : canonical_key_u64_map_compare((*a->wire_index), (*b->wire_index)));
    if (!order) order = (!a->cache || !b->cache ? !!a->cache - !!b->cache : cache_cache_compare(a->cache, b->cache));
    return order ? order : u64_list_compare(a->ready, b->ready);
}
struct loader_loader_data_capability loader_loader_data_capability_clone(const struct loader_loader_data_capability *x) {
    struct loader_loader_data_capability copy = *x;
    copy.state = core_state_data_capability_clone(&copy.state);
    return copy;
}
bool loader_loader_data_capability_equal(const struct loader_loader_data_capability *a, const struct loader_loader_data_capability *b) {
    return core_state_data_capability_equal(&a->state, &b->state);
}
int loader_loader_data_capability_compare(const struct loader_loader_data_capability *a, const struct loader_loader_data_capability *b) {
    return core_state_data_capability_compare(&a->state, &b->state);
}
struct loader_loader_drawing_capability loader_loader_drawing_capability_clone(const struct loader_loader_drawing_capability *x) {
    struct loader_loader_drawing_capability copy = *x;
    copy.state = core_state_drawing_capability_clone(&copy.state);
    return copy;
}
bool loader_loader_drawing_capability_equal(const struct loader_loader_drawing_capability *a, const struct loader_loader_drawing_capability *b) {
    return core_state_drawing_capability_equal(&a->state, &b->state);
}
int loader_loader_drawing_capability_compare(const struct loader_loader_drawing_capability *a, const struct loader_loader_drawing_capability *b) {
    return core_state_drawing_capability_compare(&a->state, &b->state);
}
struct loaded_loaded_core_engine_core_engine_callback loaded_loaded_core_engine_core_engine_callback_clone(const struct loaded_loaded_core_engine_core_engine_callback *x) {
    struct loaded_loaded_core_engine_core_engine_callback copy = *x;
    copy.engine = core_engine_core_engine_clone(&copy.engine);
    copy.loader = loader_loader_data_capability_clone(&copy.loader);
    copy.faults = faults_clone(&copy.faults);
    copy.refused = u64_api_turn_pair_list_clone(copy.refused);
    return copy;
}
bool loaded_loaded_core_engine_core_engine_callback_equal(const struct loaded_loaded_core_engine_core_engine_callback *a, const struct loaded_loaded_core_engine_core_engine_callback *b) {
    return core_engine_core_engine_equal(&a->engine, &b->engine) && loader_loader_data_capability_equal(&a->loader, &b->loader) && faults_equal(&a->faults, &b->faults) && a->now == b->now && u64_api_turn_pair_list_equal(a->refused, b->refused) && a->pruned_before == b->pruned_before && a->pruned_before_at == b->pruned_before_at && u64_u64_pair_option_equal(a->pruned_tail, b->pruned_tail) && a->forgotten_merged == b->forgotten_merged && a->turn_count == b->turn_count;
}
int loaded_loaded_core_engine_core_engine_callback_compare(const struct loaded_loaded_core_engine_core_engine_callback *a, const struct loaded_loaded_core_engine_core_engine_callback *b) {
    int order = core_engine_core_engine_compare(&a->engine, &b->engine);
    if (!order) order = loader_loader_data_capability_compare(&a->loader, &b->loader);
    if (!order) order = faults_compare(&a->faults, &b->faults);
    if (!order) order = (a->now > b->now) - (a->now < b->now);
    if (!order) order = u64_api_turn_pair_list_compare(a->refused, b->refused);
    if (!order) order = (a->pruned_before > b->pruned_before) - (a->pruned_before < b->pruned_before);
    if (!order) order = (a->pruned_before_at > b->pruned_before_at) - (a->pruned_before_at < b->pruned_before_at);
    if (!order) order = u64_u64_pair_option_compare(a->pruned_tail, b->pruned_tail);
    if (!order) order = (a->forgotten_merged > b->forgotten_merged) - (a->forgotten_merged < b->forgotten_merged);
    return order ? order : 0;
}
struct loaded_loaded_core_drawing_callback loaded_loaded_core_drawing_callback_clone(const struct loaded_loaded_core_drawing_callback *x) {
    struct loaded_loaded_core_drawing_callback copy = *x;
    copy.engine = core_drawing_clone(&copy.engine);
    copy.loader = loader_loader_drawing_capability_clone(&copy.loader);
    copy.faults = faults_clone(&copy.faults);
    copy.refused = u64_api_turn_pair_list_clone(copy.refused);
    return copy;
}
bool loaded_loaded_core_drawing_callback_equal(const struct loaded_loaded_core_drawing_callback *a, const struct loaded_loaded_core_drawing_callback *b) {
    return core_drawing_equal(&a->engine, &b->engine) && loader_loader_drawing_capability_equal(&a->loader, &b->loader) && faults_equal(&a->faults, &b->faults) && a->now == b->now && u64_api_turn_pair_list_equal(a->refused, b->refused) && a->pruned_before == b->pruned_before && a->pruned_before_at == b->pruned_before_at && u64_u64_pair_option_equal(a->pruned_tail, b->pruned_tail) && a->forgotten_merged == b->forgotten_merged && a->turn_count == b->turn_count;
}
int loaded_loaded_core_drawing_callback_compare(const struct loaded_loaded_core_drawing_callback *a, const struct loaded_loaded_core_drawing_callback *b) {
    int order = core_drawing_compare(&a->engine, &b->engine);
    if (!order) order = loader_loader_drawing_capability_compare(&a->loader, &b->loader);
    if (!order) order = faults_compare(&a->faults, &b->faults);
    if (!order) order = (a->now > b->now) - (a->now < b->now);
    if (!order) order = u64_api_turn_pair_list_compare(a->refused, b->refused);
    if (!order) order = (a->pruned_before > b->pruned_before) - (a->pruned_before < b->pruned_before);
    if (!order) order = (a->pruned_before_at > b->pruned_before_at) - (a->pruned_before_at < b->pruned_before_at);
    if (!order) order = u64_u64_pair_option_compare(a->pruned_tail, b->pruned_tail);
    if (!order) order = (a->forgotten_merged > b->forgotten_merged) - (a->forgotten_merged < b->forgotten_merged);
    return order ? order : 0;
}
struct u32_dialog_entry_pair u32_dialog_entry_pair_clone(const struct u32_dialog_entry_pair *x) {
    struct u32_dialog_entry_pair copy = *x;
    copy.second = dialog_entry_clone(&copy.second);
    return copy;
}
bool u32_dialog_entry_pair_equal(const struct u32_dialog_entry_pair *a, const struct u32_dialog_entry_pair *b) {
    return a->first == b->first && dialog_entry_equal(&a->second, &b->second);
}
int u32_dialog_entry_pair_compare(const struct u32_dialog_entry_pair *a, const struct u32_dialog_entry_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : dialog_entry_compare(&a->second, &b->second);
}
struct u32_nav_update_pair u32_nav_update_pair_clone(const struct u32_nav_update_pair *x) {
    struct u32_nav_update_pair copy = *x;
    copy.second = nav_update_clone(&copy.second);
    return copy;
}
bool u32_nav_update_pair_equal(const struct u32_nav_update_pair *a, const struct u32_nav_update_pair *b) {
    return a->first == b->first && nav_update_equal(&a->second, &b->second);
}
int u32_nav_update_pair_compare(const struct u32_nav_update_pair *a, const struct u32_nav_update_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : nav_update_compare(&a->second, &b->second);
}
struct orientation_request_option orientation_request_option_clone(struct orientation_request_option x) {
    return x;
}
bool orientation_request_option_equal(struct orientation_request_option a, struct orientation_request_option b) {
    return a.some == b.some && (!a.some || orientation_request_equal(a.value, b.value));
}
int orientation_request_option_compare(struct orientation_request_option a, struct orientation_request_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return orientation_request_compare(a.value, b.value);
}
struct u64_refusal_reason_pair u64_refusal_reason_pair_clone(const struct u64_refusal_reason_pair *x) {
    struct u64_refusal_reason_pair copy = *x;
    copy.second = refusal_reason_clone(&copy.second);
    return copy;
}
bool u64_refusal_reason_pair_equal(const struct u64_refusal_reason_pair *a, const struct u64_refusal_reason_pair *b) {
    return a->first == b->first && refusal_reason_equal(&a->second, &b->second);
}
int u64_refusal_reason_pair_compare(const struct u64_refusal_reason_pair *a, const struct u64_refusal_reason_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : refusal_reason_compare(&a->second, &b->second);
}
struct u32_turnover_pair u32_turnover_pair_clone(struct u32_turnover_pair x) {
    return x;
}
bool u32_turnover_pair_equal(struct u32_turnover_pair a, struct u32_turnover_pair b) {
    return a.first == b.first && a.second == b.second;
}
int u32_turnover_pair_compare(struct u32_turnover_pair a, struct u32_turnover_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct size_data_capability_pair size_data_capability_pair_clone(const struct size_data_capability_pair *x) {
    return *x;
}
bool size_data_capability_pair_equal(const struct size_data_capability_pair *a, const struct size_data_capability_pair *b) {
    return a->first == b->first && data_capability_equal(&a->second, &b->second);
}
int size_data_capability_pair_compare(const struct size_data_capability_pair *a, const struct size_data_capability_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : data_capability_compare(&a->second, &b->second);
}
struct data_capability_size_pair data_capability_size_pair_clone(const struct data_capability_size_pair *x) {
    return *x;
}
bool data_capability_size_pair_equal(const struct data_capability_size_pair *a, const struct data_capability_size_pair *b) {
    return data_capability_equal(&a->first, &b->first) && a->second == b->second;
}
int data_capability_size_pair_compare(const struct data_capability_size_pair *a, const struct data_capability_size_pair *b) {
    int order = data_capability_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct data_capability_slice_pair data_capability_slice_pair_clone(const struct data_capability_slice_pair *x) {
    return *x;
}
bool data_capability_slice_pair_equal(const struct data_capability_slice_pair *a, const struct data_capability_slice_pair *b) {
    return data_capability_equal(&a->first, &b->first) && slice_equal(a->second, b->second);
}
int data_capability_slice_pair_compare(const struct data_capability_slice_pair *a, const struct data_capability_slice_pair *b) {
    int order = data_capability_compare(&a->first, &b->first);
    return order ? order : slice_compare(a->second, b->second);
}
struct slice_views_view_map slice_views_view_map_clone(struct slice_views_view_map x) {
    struct slice_views_view_map copy = COPY(x);
    EACH (item, copy) {
        item->value = views_view_clone(&item->value);
    }
    return copy;
}
bool slice_views_view_map_equal(struct slice_views_view_map a, struct slice_views_view_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && views_view_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_views_view_map_compare(struct slice_views_view_map a, struct slice_views_view_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = views_view_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct map_declaration_slice_pair_development_place_map map_declaration_slice_pair_development_place_map_clone(struct map_declaration_slice_pair_development_place_map x) {
    struct map_declaration_slice_pair_development_place_map copy = COPY(x);
    return copy;
}
bool map_declaration_slice_pair_development_place_map_equal(struct map_declaration_slice_pair_development_place_map a, struct map_declaration_slice_pair_development_place_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(map_declaration_slice_pair_equal(a.at[i].key, b.at[i].key) && development_place_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int map_declaration_slice_pair_development_place_map_compare(struct map_declaration_slice_pair_development_place_map a, struct map_declaration_slice_pair_development_place_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = map_declaration_slice_pair_compare(a.at[i].key, b.at[i].key);
        if (!order) order = development_place_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct host_command_slice_reveal_target_option host_command_slice_reveal_target_option_clone(struct host_command_slice_reveal_target_option x) {
    struct host_command_slice_reveal_target_option copy = x;
    if (copy.some) copy.value = host_command_slice_reveal_target_clone(&copy.value);
    return copy;
}
bool host_command_slice_reveal_target_option_equal(struct host_command_slice_reveal_target_option a, struct host_command_slice_reveal_target_option b) {
    return a.some == b.some && (!a.some || host_command_slice_reveal_target_equal(&a.value, &b.value));
}
int host_command_slice_reveal_target_option_compare(struct host_command_slice_reveal_target_option a, struct host_command_slice_reveal_target_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return host_command_slice_reveal_target_compare(&a.value, &b.value);
}
struct section_row_list section_row_list_clone(struct section_row_list x) {
    struct section_row_list copy = COPY(x);
    return copy;
}
bool section_row_list_equal(struct section_row_list a, struct section_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(section_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int section_row_list_compare(struct section_row_list a, struct section_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = section_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct section_row_list_option section_row_list_option_clone(struct section_row_list_option x) {
    struct section_row_list_option copy = x;
    if (copy.some) copy.value = section_row_list_clone(copy.value);
    return copy;
}
bool section_row_list_option_equal(struct section_row_list_option a, struct section_row_list_option b) {
    return a.some == b.some && (!a.some || section_row_list_equal(a.value, b.value));
}
int section_row_list_option_compare(struct section_row_list_option a, struct section_row_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return section_row_list_compare(a.value, b.value);
}
struct lift_style_option lift_style_option_clone(struct lift_style_option x) {
    return x;
}
bool lift_style_option_equal(struct lift_style_option a, struct lift_style_option b) {
    return a.some == b.some && (!a.some || lift_style_equal(a.value, b.value));
}
int lift_style_option_compare(struct lift_style_option a, struct lift_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lift_style_compare(a.value, b.value);
}
struct offer_option offer_option_clone(struct offer_option x) {
    return x;
}
bool offer_option_equal(struct offer_option a, struct offer_option b) {
    return a.some == b.some && (!a.some || offer_equal(&a.value, &b.value));
}
int offer_option_compare(struct offer_option a, struct offer_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return offer_compare(&a.value, &b.value);
}
struct back_guard_option back_guard_option_clone(struct back_guard_option x) {
    return x;
}
bool back_guard_option_equal(struct back_guard_option a, struct back_guard_option b) {
    return a.some == b.some && (!a.some || back_guard_equal(&a.value, &b.value));
}
int back_guard_option_compare(struct back_guard_option a, struct back_guard_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return back_guard_compare(&a.value, &b.value);
}
struct tab_spec_list tab_spec_list_clone(struct tab_spec_list x) {
    struct tab_spec_list copy = COPY(x);
    return copy;
}
bool tab_spec_list_equal(struct tab_spec_list a, struct tab_spec_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(tab_spec_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int tab_spec_list_compare(struct tab_spec_list a, struct tab_spec_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = tab_spec_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tab_spec_list_option tab_spec_list_option_clone(struct tab_spec_list_option x) {
    struct tab_spec_list_option copy = x;
    if (copy.some) copy.value = tab_spec_list_clone(copy.value);
    return copy;
}
bool tab_spec_list_option_equal(struct tab_spec_list_option a, struct tab_spec_list_option b) {
    return a.some == b.some && (!a.some || tab_spec_list_equal(a.value, b.value));
}
int tab_spec_list_option_compare(struct tab_spec_list_option a, struct tab_spec_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return tab_spec_list_compare(a.value, b.value);
}
struct slice_routing_entries_pair slice_routing_entries_pair_clone(const struct slice_routing_entries_pair *x) {
    struct slice_routing_entries_pair copy = *x;
    copy.second = routing_entries_clone(&copy.second);
    return copy;
}
bool slice_routing_entries_pair_equal(const struct slice_routing_entries_pair *a, const struct slice_routing_entries_pair *b) {
    return slice_equal(a->first, b->first) && routing_entries_equal(&a->second, &b->second);
}
int slice_routing_entries_pair_compare(const struct slice_routing_entries_pair *a, const struct slice_routing_entries_pair *b) {
    int order = slice_compare(a->first, b->first);
    return order ? order : routing_entries_compare(&a->second, &b->second);
}
struct slice_routing_entries_pair_option slice_routing_entries_pair_option_clone(struct slice_routing_entries_pair_option x) {
    struct slice_routing_entries_pair_option copy = x;
    if (copy.some) copy.value = slice_routing_entries_pair_clone(&copy.value);
    return copy;
}
bool slice_routing_entries_pair_option_equal(struct slice_routing_entries_pair_option a, struct slice_routing_entries_pair_option b) {
    return a.some == b.some && (!a.some || slice_routing_entries_pair_equal(&a.value, &b.value));
}
int slice_routing_entries_pair_option_compare(struct slice_routing_entries_pair_option a, struct slice_routing_entries_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slice_routing_entries_pair_compare(&a.value, &b.value);
}
struct scroll_outcome_option scroll_outcome_option_clone(struct scroll_outcome_option x) {
    return x;
}
bool scroll_outcome_option_equal(struct scroll_outcome_option a, struct scroll_outcome_option b) {
    return a.some == b.some && (!a.some || scroll_outcome_equal(a.value, b.value));
}
int scroll_outcome_option_compare(struct scroll_outcome_option a, struct scroll_outcome_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_outcome_compare(a.value, b.value);
}
struct api_work_data_capability_list api_work_data_capability_list_clone(struct api_work_data_capability_list x) {
    struct api_work_data_capability_list copy = COPY(x);
    EACH (item, copy) *item = api_work_data_capability_clone(item);
    return copy;
}
bool api_work_data_capability_list_equal(struct api_work_data_capability_list a, struct api_work_data_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_work_data_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_work_data_capability_list_compare(struct api_work_data_capability_list a, struct api_work_data_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_work_data_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct orientation_holder_option orientation_holder_option_clone(struct orientation_holder_option x) {
    struct orientation_holder_option copy = x;
    if (copy.some) copy.value = orientation_holder_clone(&copy.value);
    return copy;
}
bool orientation_holder_option_equal(struct orientation_holder_option a, struct orientation_holder_option b) {
    return a.some == b.some && (!a.some || orientation_holder_equal(&a.value, &b.value));
}
int orientation_holder_option_compare(struct orientation_holder_option a, struct orientation_holder_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return orientation_holder_compare(&a.value, &b.value);
}
struct core_engine_sounds_op_list core_engine_sounds_op_list_clone(struct core_engine_sounds_op_list x) {
    struct core_engine_sounds_op_list copy = COPY(x);
    return copy;
}
bool core_engine_sounds_op_list_equal(struct core_engine_sounds_op_list a, struct core_engine_sounds_op_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_engine_sounds_op_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_engine_sounds_op_list_compare(struct core_engine_sounds_op_list a, struct core_engine_sounds_op_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_engine_sounds_op_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct api_call_data_capability_list api_call_data_capability_list_clone(struct api_call_data_capability_list x) {
    struct api_call_data_capability_list copy = COPY(x);
    EACH (item, copy) *item = api_call_data_capability_clone(item);
    return copy;
}
bool api_call_data_capability_list_equal(struct api_call_data_capability_list a, struct api_call_data_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_call_data_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_call_data_capability_list_compare(struct api_call_data_capability_list a, struct api_call_data_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_call_data_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct api_call_data_capability_bool_content_owner_id_option_triple_list api_call_data_capability_bool_content_owner_id_option_triple_list_clone(struct api_call_data_capability_bool_content_owner_id_option_triple_list x) {
    struct api_call_data_capability_bool_content_owner_id_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = api_call_data_capability_bool_content_owner_id_option_triple_clone(item);
    return copy;
}
bool api_call_data_capability_bool_content_owner_id_option_triple_list_equal(struct api_call_data_capability_bool_content_owner_id_option_triple_list a, struct api_call_data_capability_bool_content_owner_id_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_call_data_capability_bool_content_owner_id_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_call_data_capability_bool_content_owner_id_option_triple_list_compare(struct api_call_data_capability_bool_content_owner_id_option_triple_list a, struct api_call_data_capability_bool_content_owner_id_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_call_data_capability_bool_content_owner_id_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct api_call_data_capability_bool_content_owner_id_option_triple api_call_data_capability_bool_content_owner_id_option_triple_clone(const struct api_call_data_capability_bool_content_owner_id_option_triple *x) {
    struct api_call_data_capability_bool_content_owner_id_option_triple copy = *x;
    copy.first = api_call_data_capability_clone(&copy.first);
    return copy;
}
bool api_call_data_capability_bool_content_owner_id_option_triple_equal(const struct api_call_data_capability_bool_content_owner_id_option_triple *a, const struct api_call_data_capability_bool_content_owner_id_option_triple *b) {
    return api_call_data_capability_equal(&a->first, &b->first) && a->second == b->second && content_owner_id_option_equal(a->third, b->third);
}
int api_call_data_capability_bool_content_owner_id_option_triple_compare(const struct api_call_data_capability_bool_content_owner_id_option_triple *a, const struct api_call_data_capability_bool_content_owner_id_option_triple *b) {
    int order = api_call_data_capability_compare(&a->first, &b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : content_owner_id_option_compare(a->third, b->third);
}
struct http_owner_option http_owner_option_clone(struct http_owner_option x) {
    return x;
}
bool http_owner_option_equal(struct http_owner_option a, struct http_owner_option b) {
    return a.some == b.some && (!a.some || http_owner_equal(a.value, b.value));
}
int http_owner_option_compare(struct http_owner_option a, struct http_owner_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return http_owner_compare(a.value, b.value);
}
struct structure_slot_list structure_slot_list_clone(struct structure_slot_list x) {
    struct structure_slot_list copy = COPY(x);
    return copy;
}
bool structure_slot_list_equal(struct structure_slot_list a, struct structure_slot_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(structure_slot_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int structure_slot_list_compare(struct structure_slot_list a, struct structure_slot_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = structure_slot_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct helpers_projection_ref_text_node_list_mut_pair helpers_projection_ref_text_node_list_mut_pair_clone(struct helpers_projection_ref_text_node_list_mut_pair x) {
    return x;
}
bool helpers_projection_ref_text_node_list_mut_pair_equal(struct helpers_projection_ref_text_node_list_mut_pair a, struct helpers_projection_ref_text_node_list_mut_pair b) {
    return (a.first == b.first || (a.first && b.first && helpers_projection_equal(a.first, b.first))) && (a.second == b.second || (a.second && b.second && text_node_list_equal((*a.second), (*b.second))));
}
int helpers_projection_ref_text_node_list_mut_pair_compare(struct helpers_projection_ref_text_node_list_mut_pair a, struct helpers_projection_ref_text_node_list_mut_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : helpers_projection_compare(a.first, b.first));
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : text_node_list_compare((*a.second), (*b.second)));
}
struct helpers_projection_ref_text_node_list_mut_pair_option helpers_projection_ref_text_node_list_mut_pair_option_clone(struct helpers_projection_ref_text_node_list_mut_pair_option x) {
    return x;
}
bool helpers_projection_ref_text_node_list_mut_pair_option_equal(struct helpers_projection_ref_text_node_list_mut_pair_option a, struct helpers_projection_ref_text_node_list_mut_pair_option b) {
    return a.some == b.some && (!a.some || helpers_projection_ref_text_node_list_mut_pair_equal(a.value, b.value));
}
int helpers_projection_ref_text_node_list_mut_pair_option_compare(struct helpers_projection_ref_text_node_list_mut_pair_option a, struct helpers_projection_ref_text_node_list_mut_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return helpers_projection_ref_text_node_list_mut_pair_compare(a.value, b.value);
}
struct range_commit_option range_commit_option_clone(struct range_commit_option x) {
    return x;
}
bool range_commit_option_equal(struct range_commit_option a, struct range_commit_option b) {
    return a.some == b.some && (!a.some || range_commit_equal(&a.value, &b.value));
}
int range_commit_option_compare(struct range_commit_option a, struct range_commit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return range_commit_compare(&a.value, &b.value);
}
struct feeds_reading_option feeds_reading_option_clone(struct feeds_reading_option x) {
    struct feeds_reading_option copy = x;
    if (copy.some) copy.value = feeds_reading_clone(&copy.value);
    return copy;
}
bool feeds_reading_option_equal(struct feeds_reading_option a, struct feeds_reading_option b) {
    return a.some == b.some && (!a.some || feeds_reading_equal(&a.value, &b.value));
}
int feeds_reading_option_compare(struct feeds_reading_option a, struct feeds_reading_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return feeds_reading_compare(&a.value, &b.value);
}
struct wake_judged_option wake_judged_option_clone(struct wake_judged_option x) {
    struct wake_judged_option copy = x;
    if (copy.some) copy.value = wake_judged_clone(&copy.value);
    return copy;
}
bool wake_judged_option_equal(struct wake_judged_option a, struct wake_judged_option b) {
    return a.some == b.some && (!a.some || wake_judged_equal(&a.value, &b.value));
}
int wake_judged_option_compare(struct wake_judged_option a, struct wake_judged_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return wake_judged_compare(&a.value, &b.value);
}
struct refusal_reason_verdict_pair refusal_reason_verdict_pair_clone(const struct refusal_reason_verdict_pair *x) {
    struct refusal_reason_verdict_pair copy = *x;
    copy.first = refusal_reason_clone(&copy.first);
    return copy;
}
bool refusal_reason_verdict_pair_equal(const struct refusal_reason_verdict_pair *a, const struct refusal_reason_verdict_pair *b) {
    return refusal_reason_equal(&a->first, &b->first) && a->second == b->second;
}
int refusal_reason_verdict_pair_compare(const struct refusal_reason_verdict_pair *a, const struct refusal_reason_verdict_pair *b) {
    int order = refusal_reason_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct helpers_staged_option helpers_staged_option_clone(struct helpers_staged_option x) {
    struct helpers_staged_option copy = x;
    if (copy.some) copy.value = helpers_staged_clone(&copy.value);
    return copy;
}
bool helpers_staged_option_equal(struct helpers_staged_option a, struct helpers_staged_option b) {
    return a.some == b.some && (!a.some || helpers_staged_equal(&a.value, &b.value));
}
int helpers_staged_option_compare(struct helpers_staged_option a, struct helpers_staged_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return helpers_staged_compare(&a.value, &b.value);
}
struct widget_facts_option widget_facts_option_clone(struct widget_facts_option x) {
    return x;
}
bool widget_facts_option_equal(struct widget_facts_option a, struct widget_facts_option b) {
    return a.some == b.some && (!a.some || widget_facts_equal(&a.value, &b.value));
}
int widget_facts_option_compare(struct widget_facts_option a, struct widget_facts_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return widget_facts_compare(&a.value, &b.value);
}
struct data_capability_ref_action_fault_u32_event_error_trap_pair_list data_capability_ref_action_fault_u32_event_error_trap_pair_list_clone(struct data_capability_ref_action_fault_u32_event_error_trap_pair_list x) {
    struct data_capability_ref_action_fault_u32_event_error_trap_pair_list copy = COPY(x);
    EACH (item, copy) *item = data_capability_ref_action_fault_u32_event_error_trap_pair_clone(item);
    return copy;
}
bool data_capability_ref_action_fault_u32_event_error_trap_pair_list_equal(struct data_capability_ref_action_fault_u32_event_error_trap_pair_list a, struct data_capability_ref_action_fault_u32_event_error_trap_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(data_capability_ref_action_fault_u32_event_error_trap_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int data_capability_ref_action_fault_u32_event_error_trap_pair_list_compare(struct data_capability_ref_action_fault_u32_event_error_trap_pair_list a, struct data_capability_ref_action_fault_u32_event_error_trap_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = data_capability_ref_action_fault_u32_event_error_trap_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair_clone(const struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair *x) {
    struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair copy = *x;
    copy.second = data_capability_ref_action_fault_u32_event_error_trap_pair_list_clone(copy.second);
    return copy;
}
bool verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair_equal(const struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair *a, const struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair *b) {
    return a->first == b->first && data_capability_ref_action_fault_u32_event_error_trap_pair_list_equal(a->second, b->second);
}
int verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair_compare(const struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair *a, const struct verdict_data_capability_ref_action_fault_u32_event_error_trap_pair_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : data_capability_ref_action_fault_u32_event_error_trap_pair_list_compare(a->second, b->second);
}
struct data_capability_ref_action_fault_u32_event_error_trap_pair data_capability_ref_action_fault_u32_event_error_trap_pair_clone(const struct data_capability_ref_action_fault_u32_event_error_trap_pair *x) {
    struct data_capability_ref_action_fault_u32_event_error_trap_pair copy = *x;
    copy.second = action_fault_u32_event_error_trap_clone(&copy.second);
    return copy;
}
bool data_capability_ref_action_fault_u32_event_error_trap_pair_equal(const struct data_capability_ref_action_fault_u32_event_error_trap_pair *a, const struct data_capability_ref_action_fault_u32_event_error_trap_pair *b) {
    return (a->first == b->first || (a->first && b->first && data_capability_equal(a->first, b->first))) && action_fault_u32_event_error_trap_equal(&a->second, &b->second);
}
int data_capability_ref_action_fault_u32_event_error_trap_pair_compare(const struct data_capability_ref_action_fault_u32_event_error_trap_pair *a, const struct data_capability_ref_action_fault_u32_event_error_trap_pair *b) {
    int order = (!a->first || !b->first ? !!a->first - !!b->first : data_capability_compare(a->first, b->first));
    return order ? order : action_fault_u32_event_error_trap_compare(&a->second, &b->second);
}
struct accented_option accented_option_clone(struct accented_option x) {
    struct accented_option copy = x;
    if (copy.some) copy.value = accented_clone(&copy.value);
    return copy;
}
bool accented_option_equal(struct accented_option a, struct accented_option b) {
    return a.some == b.some && (!a.some || accented_equal(&a.value, &b.value));
}
int accented_option_compare(struct accented_option a, struct accented_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return accented_compare(&a.value, &b.value);
}
struct list_anchor_option list_anchor_option_clone(struct list_anchor_option x) {
    struct list_anchor_option copy = x;
    if (copy.some) copy.value = list_anchor_clone(&copy.value);
    return copy;
}
bool list_anchor_option_equal(struct list_anchor_option a, struct list_anchor_option b) {
    return a.some == b.some && (!a.some || list_anchor_equal(&a.value, &b.value));
}
int list_anchor_option_compare(struct list_anchor_option a, struct list_anchor_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return list_anchor_compare(&a.value, &b.value);
}
struct list_destination_option list_destination_option_clone(struct list_destination_option x) {
    return x;
}
bool list_destination_option_equal(struct list_destination_option a, struct list_destination_option b) {
    return a.some == b.some && (!a.some || list_destination_equal(&a.value, &b.value));
}
int list_destination_option_compare(struct list_destination_option a, struct list_destination_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return list_destination_compare(&a.value, &b.value);
}
struct surface_message_option surface_message_option_clone(struct surface_message_option x) {
    return x;
}
bool surface_message_option_equal(struct surface_message_option a, struct surface_message_option b) {
    return a.some == b.some && (!a.some || surface_message_equal(&a.value, &b.value));
}
int surface_message_option_compare(struct surface_message_option a, struct surface_message_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return surface_message_compare(&a.value, &b.value);
}
struct opener_option opener_option_clone(struct opener_option x) {
    return x;
}
bool opener_option_equal(struct opener_option a, struct opener_option b) {
    return a.some == b.some && (!a.some || opener_equal(&a.value, &b.value));
}
int opener_option_compare(struct opener_option a, struct opener_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return opener_compare(&a.value, &b.value);
}
struct markdown_pieces_piece_list_pills_pair markdown_pieces_piece_list_pills_pair_clone(const struct markdown_pieces_piece_list_pills_pair *x) {
    struct markdown_pieces_piece_list_pills_pair copy = *x;
    copy.first = markdown_pieces_piece_list_clone(copy.first);
    copy.second = pills_clone(&copy.second);
    return copy;
}
bool markdown_pieces_piece_list_pills_pair_equal(const struct markdown_pieces_piece_list_pills_pair *a, const struct markdown_pieces_piece_list_pills_pair *b) {
    return markdown_pieces_piece_list_equal(a->first, b->first) && pills_equal(&a->second, &b->second);
}
int markdown_pieces_piece_list_pills_pair_compare(const struct markdown_pieces_piece_list_pills_pair *a, const struct markdown_pieces_piece_list_pills_pair *b) {
    int order = markdown_pieces_piece_list_compare(a->first, b->first);
    return order ? order : pills_compare(&a->second, &b->second);
}
struct helpers_projection_node_numbers_pair helpers_projection_node_numbers_pair_clone(const struct helpers_projection_node_numbers_pair *x) {
    struct helpers_projection_node_numbers_pair copy = *x;
    copy.first = helpers_projection_clone(&copy.first);
    copy.second = node_numbers_clone(&copy.second);
    return copy;
}
bool helpers_projection_node_numbers_pair_equal(const struct helpers_projection_node_numbers_pair *a, const struct helpers_projection_node_numbers_pair *b) {
    return helpers_projection_equal(&a->first, &b->first) && node_numbers_equal(&a->second, &b->second);
}
int helpers_projection_node_numbers_pair_compare(const struct helpers_projection_node_numbers_pair *a, const struct helpers_projection_node_numbers_pair *b) {
    int order = helpers_projection_compare(&a->first, &b->first);
    return order ? order : node_numbers_compare(&a->second, &b->second);
}
struct orientation_option orientation_option_clone(struct orientation_option x) {
    return x;
}
bool orientation_option_equal(struct orientation_option a, struct orientation_option b) {
    return a.some == b.some && (!a.some || orientation_equal(a.value, b.value));
}
int orientation_option_compare(struct orientation_option a, struct orientation_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return orientation_compare(a.value, b.value);
}
struct slice_command_target_map slice_command_target_map_clone(struct slice_command_target_map x) {
    struct slice_command_target_map copy = COPY(x);
    return copy;
}
bool slice_command_target_map_equal(struct slice_command_target_map a, struct slice_command_target_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && command_target_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_command_target_map_compare(struct slice_command_target_map a, struct slice_command_target_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = command_target_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct accents_option accents_option_clone(struct accents_option x) {
    struct accents_option copy = x;
    if (copy.some) copy.value = accents_clone(&copy.value);
    return copy;
}
bool accents_option_equal(struct accents_option a, struct accents_option b) {
    return a.some == b.some && (!a.some || accents_equal(&a.value, &b.value));
}
int accents_option_compare(struct accents_option a, struct accents_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return accents_compare(&a.value, &b.value);
}
struct form_state_option form_state_option_clone(struct form_state_option x) {
    return x;
}
bool form_state_option_equal(struct form_state_option a, struct form_state_option b) {
    return a.some == b.some && (!a.some || form_state_equal(&a.value, &b.value));
}
int form_state_option_compare(struct form_state_option a, struct form_state_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return form_state_compare(&a.value, &b.value);
}
struct structure_built_option structure_built_option_clone(struct structure_built_option x) {
    struct structure_built_option copy = x;
    if (copy.some) copy.value = structure_built_clone(&copy.value);
    return copy;
}
bool structure_built_option_equal(struct structure_built_option a, struct structure_built_option b) {
    return a.some == b.some && (!a.some || structure_built_equal(&a.value, &b.value));
}
int structure_built_option_compare(struct structure_built_option a, struct structure_built_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return structure_built_compare(&a.value, &b.value);
}
struct spec_option spec_option_clone(struct spec_option x) {
    return x;
}
bool spec_option_equal(struct spec_option a, struct spec_option b) {
    return a.some == b.some && (!a.some || spec_equal(&a.value, &b.value));
}
int spec_option_compare(struct spec_option a, struct spec_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return spec_compare(&a.value, &b.value);
}
struct menu_row_list menu_row_list_clone(struct menu_row_list x) {
    struct menu_row_list copy = COPY(x);
    return copy;
}
bool menu_row_list_equal(struct menu_row_list a, struct menu_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(menu_row_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int menu_row_list_compare(struct menu_row_list a, struct menu_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = menu_row_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct desktop_choices_option desktop_choices_option_clone(struct desktop_choices_option x) {
    struct desktop_choices_option copy = x;
    if (copy.some) copy.value = desktop_choices_clone(&copy.value);
    return copy;
}
bool desktop_choices_option_equal(struct desktop_choices_option a, struct desktop_choices_option b) {
    return a.some == b.some && (!a.some || desktop_choices_equal(&a.value, &b.value));
}
int desktop_choices_option_compare(struct desktop_choices_option a, struct desktop_choices_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return desktop_choices_compare(&a.value, &b.value);
}
struct loaded_loaded_core_engine_core_engine_callback_option loaded_loaded_core_engine_core_engine_callback_option_clone(struct loaded_loaded_core_engine_core_engine_callback_option x) {
    struct loaded_loaded_core_engine_core_engine_callback_option copy = x;
    if (copy.some) copy.value = loaded_loaded_core_engine_core_engine_callback_clone(&copy.value);
    return copy;
}
bool loaded_loaded_core_engine_core_engine_callback_option_equal(struct loaded_loaded_core_engine_core_engine_callback_option a, struct loaded_loaded_core_engine_core_engine_callback_option b) {
    return a.some == b.some && (!a.some || loaded_loaded_core_engine_core_engine_callback_equal(&a.value, &b.value));
}
int loaded_loaded_core_engine_core_engine_callback_option_compare(struct loaded_loaded_core_engine_core_engine_callback_option a, struct loaded_loaded_core_engine_core_engine_callback_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return loaded_loaded_core_engine_core_engine_callback_compare(&a.value, &b.value);
}
struct core_engine_core_engine_slice_option_pair core_engine_core_engine_slice_option_pair_clone(const struct core_engine_core_engine_slice_option_pair *x) {
    struct core_engine_core_engine_slice_option_pair copy = *x;
    copy.first = core_engine_core_engine_clone(&copy.first);
    return copy;
}
bool core_engine_core_engine_slice_option_pair_equal(const struct core_engine_core_engine_slice_option_pair *a, const struct core_engine_core_engine_slice_option_pair *b) {
    return core_engine_core_engine_equal(&a->first, &b->first) && slice_option_equal(a->second, b->second);
}
int core_engine_core_engine_slice_option_pair_compare(const struct core_engine_core_engine_slice_option_pair *a, const struct core_engine_core_engine_slice_option_pair *b) {
    int order = core_engine_core_engine_compare(&a->first, &b->first);
    return order ? order : slice_option_compare(a->second, b->second);
}
struct data_capability_api_reply_pair_list data_capability_api_reply_pair_list_clone(struct data_capability_api_reply_pair_list x) {
    struct data_capability_api_reply_pair_list copy = COPY(x);
    EACH (item, copy) *item = data_capability_api_reply_pair_clone(item);
    return copy;
}
bool data_capability_api_reply_pair_list_equal(struct data_capability_api_reply_pair_list a, struct data_capability_api_reply_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(data_capability_api_reply_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int data_capability_api_reply_pair_list_compare(struct data_capability_api_reply_pair_list a, struct data_capability_api_reply_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = data_capability_api_reply_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct data_capability_api_reply_pair data_capability_api_reply_pair_clone(const struct data_capability_api_reply_pair *x) {
    struct data_capability_api_reply_pair copy = *x;
    copy.second = api_reply_clone(&copy.second);
    return copy;
}
bool data_capability_api_reply_pair_equal(const struct data_capability_api_reply_pair *a, const struct data_capability_api_reply_pair *b) {
    return data_capability_equal(&a->first, &b->first) && api_reply_equal(&a->second, &b->second);
}
int data_capability_api_reply_pair_compare(const struct data_capability_api_reply_pair *a, const struct data_capability_api_reply_pair *b) {
    int order = data_capability_compare(&a->first, &b->first);
    return order ? order : api_reply_compare(&a->second, &b->second);
}
struct drawing_capability_api_reply_pair_list drawing_capability_api_reply_pair_list_clone(struct drawing_capability_api_reply_pair_list x) {
    struct drawing_capability_api_reply_pair_list copy = COPY(x);
    EACH (item, copy) *item = drawing_capability_api_reply_pair_clone(item);
    return copy;
}
bool drawing_capability_api_reply_pair_list_equal(struct drawing_capability_api_reply_pair_list a, struct drawing_capability_api_reply_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(drawing_capability_api_reply_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int drawing_capability_api_reply_pair_list_compare(struct drawing_capability_api_reply_pair_list a, struct drawing_capability_api_reply_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = drawing_capability_api_reply_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct drawing_capability_api_reply_pair drawing_capability_api_reply_pair_clone(const struct drawing_capability_api_reply_pair *x) {
    struct drawing_capability_api_reply_pair copy = *x;
    copy.first = drawing_capability_clone(&copy.first);
    copy.second = api_reply_clone(&copy.second);
    return copy;
}
bool drawing_capability_api_reply_pair_equal(const struct drawing_capability_api_reply_pair *a, const struct drawing_capability_api_reply_pair *b) {
    return drawing_capability_equal(&a->first, &b->first) && api_reply_equal(&a->second, &b->second);
}
int drawing_capability_api_reply_pair_compare(const struct drawing_capability_api_reply_pair *a, const struct drawing_capability_api_reply_pair *b) {
    int order = drawing_capability_compare(&a->first, &b->first);
    return order ? order : api_reply_compare(&a->second, &b->second);
}
struct api_call_drawing_capability_list api_call_drawing_capability_list_clone(struct api_call_drawing_capability_list x) {
    struct api_call_drawing_capability_list copy = COPY(x);
    EACH (item, copy) *item = api_call_drawing_capability_clone(item);
    return copy;
}
bool api_call_drawing_capability_list_equal(struct api_call_drawing_capability_list a, struct api_call_drawing_capability_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_call_drawing_capability_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_call_drawing_capability_list_compare(struct api_call_drawing_capability_list a, struct api_call_drawing_capability_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_call_drawing_capability_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct loaded_loaded_core_drawing_callback_option loaded_loaded_core_drawing_callback_option_clone(struct loaded_loaded_core_drawing_callback_option x) {
    struct loaded_loaded_core_drawing_callback_option copy = x;
    if (copy.some) copy.value = loaded_loaded_core_drawing_callback_clone(&copy.value);
    return copy;
}
bool loaded_loaded_core_drawing_callback_option_equal(struct loaded_loaded_core_drawing_callback_option a, struct loaded_loaded_core_drawing_callback_option b) {
    return a.some == b.some && (!a.some || loaded_loaded_core_drawing_callback_equal(&a.value, &b.value));
}
int loaded_loaded_core_drawing_callback_option_compare(struct loaded_loaded_core_drawing_callback_option a, struct loaded_loaded_core_drawing_callback_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return loaded_loaded_core_drawing_callback_compare(&a.value, &b.value);
}
struct size_size_structure_slot_list_triple size_size_structure_slot_list_triple_clone(const struct size_size_structure_slot_list_triple *x) {
    struct size_size_structure_slot_list_triple copy = *x;
    copy.third = structure_slot_list_clone(copy.third);
    return copy;
}
bool size_size_structure_slot_list_triple_equal(const struct size_size_structure_slot_list_triple *a, const struct size_size_structure_slot_list_triple *b) {
    return a->first == b->first && a->second == b->second && structure_slot_list_equal(a->third, b->third);
}
int size_size_structure_slot_list_triple_compare(const struct size_size_structure_slot_list_triple *a, const struct size_size_structure_slot_list_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : structure_slot_list_compare(a->third, b->third);
}
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
static struct plan_value_option shared_settings_shared_as_root_settings__load(void *self, const struct plan *plan, uint32_t id);
static void shared_settings_shared_as_root_settings__save(void *self, const struct plan *plan, uint32_t id, const struct plan_value *value);

static struct plan_value_option shared_settings_shared_as_root_settings__load(void *self, const struct plan *plan, uint32_t id) {
    return shared_settings_shared_load(self, plan, id);
}

static void shared_settings_shared_as_root_settings__save(void *self, const struct plan *plan, uint32_t id, const struct plan_value *value) {
    shared_settings_shared_save(self, plan, id, value);
}

struct root_settings shared_settings_shared_as_root_settings(const struct shared_settings_shared *self) {
    return (struct root_settings){
        .self = (void *)self,
        .load = shared_settings_shared_as_root_settings__load,
        .save = shared_settings_shared_as_root_settings__save,
    };
}

#endif
