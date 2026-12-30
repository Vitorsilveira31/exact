// Copies, equality and order of the types of core-regions.h.
#include "core-regions.h"

struct ungated ungated_clone(const struct ungated *x) {
    return *x;
}
bool ungated_equal(const struct ungated *a, const struct ungated *b) {
    (void)a;
    (void)b;
    return true;
}
int ungated_compare(const struct ungated *a, const struct ungated *b) {
    (void)a;
    (void)b;
    return 0;
}
struct arm arm_clone(const struct arm *x) {
    return *x;
}
bool arm_equal(const struct arm *a, const struct arm *b) {
    return a->region == b->region && a->branch == b->branch && slice_equal(a->prefix, b->prefix) && a->subject_pc == b->subject_pc;
}
int arm_compare(const struct arm *a, const struct arm *b) {
    int order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = (a->branch > b->branch) - (a->branch < b->branch);
    if (!order) order = slice_compare(a->prefix, b->prefix);
    return order ? order : (a->subject_pc > b->subject_pc) - (a->subject_pc < b->subject_pc);
}
struct gated_list gated_list_clone(const struct gated_list *x) {
    struct gated_list copy = *x;
    copy.prior = SHARE(copy.prior);
    copy.next = siblings_leaves_plan_value_refreshed_plan_value_option_pair_option_clone(copy.next);
    return copy;
}
bool gated_list_equal(const struct gated_list *a, const struct gated_list *b) {
    return (a->prior == b->prior || (a->prior && b->prior && siblings_leaves_plan_value_equal(a->prior, b->prior))) && siblings_leaves_plan_value_refreshed_plan_value_option_pair_option_equal(a->next, b->next);
}
int gated_list_compare(const struct gated_list *a, const struct gated_list *b) {
    int order = (!a->prior || !b->prior ? !!a->prior - !!b->prior : siblings_leaves_plan_value_compare(a->prior, b->prior));
    return order ? order : siblings_leaves_plan_value_refreshed_plan_value_option_pair_option_compare(a->next, b->next);
}
struct gated_list_option gated_list_option_clone(struct gated_list_option x) {
    struct gated_list_option copy = x;
    if (copy.some) copy.value = gated_list_clone(&copy.value);
    return copy;
}
bool gated_list_option_equal(struct gated_list_option a, struct gated_list_option b) {
    return a.some == b.some && (!a.some || gated_list_equal(&a.value, &b.value));
}
int gated_list_option_compare(struct gated_list_option a, struct gated_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return gated_list_compare(&a.value, &b.value);
}
struct gated_walk_ungated gated_walk_ungated_clone(const struct gated_walk_ungated *x) {
    struct gated_walk_ungated copy = *x;
    copy.writes = slice_u32_plan_value_map_map_clone(copy.writes);
    copy.list = gated_list_option_clone(copy.list);
    return copy;
}
bool gated_walk_ungated_equal(const struct gated_walk_ungated *a, const struct gated_walk_ungated *b) {
    return (a->forest == b->forest || (a->forest && b->forest && forest_equal(a->forest, b->forest))) && (a->p == b->p || (a->p && b->p && plan_equal(a->p, b->p))) && (a->previous == b->previous || (a->previous && b->previous && instances_instances_plan_value_equal(a->previous, b->previous))) && slice_u32_plan_value_map_map_equal(a->writes, b->writes) && (a->live == b->live || (a->live && b->live && instances_instances_plan_value_equal(a->live, b->live))) && (a->gate == b->gate || (a->gate && b->gate && ungated_equal(a->gate, b->gate))) && a->inside_panel == b->inside_panel && a->depth == b->depth && size_option_equal(a->first_branch, b->first_branch) && u32_option_equal(a->row_region, b->row_region) && size_option_equal(a->holder, b->holder) && size_option_equal(a->least, b->least) && gated_list_option_equal(a->list, b->list);
}
int gated_walk_ungated_compare(const struct gated_walk_ungated *a, const struct gated_walk_ungated *b) {
    int order = (!a->forest || !b->forest ? !!a->forest - !!b->forest : forest_compare(a->forest, b->forest));
    if (!order) order = (!a->p || !b->p ? !!a->p - !!b->p : plan_compare(a->p, b->p));
    if (!order) order = (!a->previous || !b->previous ? !!a->previous - !!b->previous : instances_instances_plan_value_compare(a->previous, b->previous));
    if (!order) order = slice_u32_plan_value_map_map_compare(a->writes, b->writes);
    if (!order) order = (!a->live || !b->live ? !!a->live - !!b->live : instances_instances_plan_value_compare(a->live, b->live));
    if (!order) order = (!a->gate || !b->gate ? !!a->gate - !!b->gate : ungated_compare(a->gate, b->gate));
    if (!order) order = (a->inside_panel > b->inside_panel) - (a->inside_panel < b->inside_panel);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = size_option_compare(a->first_branch, b->first_branch);
    if (!order) order = u32_option_compare(a->row_region, b->row_region);
    if (!order) order = size_option_compare(a->holder, b->holder);
    if (!order) order = size_option_compare(a->least, b->least);
    return order ? order : gated_list_option_compare(a->list, b->list);
}
struct direct_op direct_op_clone(struct direct_op x) {
    return x;
}
bool direct_op_equal(struct direct_op a, struct direct_op b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case DIRECT_OP_ITEM:
        return a.item == b.item;
    case DIRECT_OP_INDEX:
        return a.index == b.index;
    case DIRECT_OP_BOUND:
        return a.bound == b.bound;
    case DIRECT_OP_SLOT:
        return a.slot == b.slot;
    case DIRECT_OP_DERIVE:
        return a.derive == b.derive;
    case DIRECT_OP_PROP:
        return a.prop == b.prop;
    case DIRECT_OP_RESOURCE:
        return a.resource.first == b.resource.first && a.resource.second == b.resource.second;
    default:
        return true;
    }
}
int direct_op_compare(struct direct_op a, struct direct_op b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case DIRECT_OP_ITEM: {
        return (a.item > b.item) - (a.item < b.item);
    }
    case DIRECT_OP_INDEX: {
        return (a.index > b.index) - (a.index < b.index);
    }
    case DIRECT_OP_BOUND: {
        return (a.bound > b.bound) - (a.bound < b.bound);
    }
    case DIRECT_OP_SLOT: {
        return (a.slot > b.slot) - (a.slot < b.slot);
    }
    case DIRECT_OP_DERIVE: {
        return (a.derive > b.derive) - (a.derive < b.derive);
    }
    case DIRECT_OP_PROP: {
        return (a.prop > b.prop) - (a.prop < b.prop);
    }
    case DIRECT_OP_RESOURCE: {
        int order = (a.resource.first > b.resource.first) - (a.resource.first < b.resource.first);
        return order ? order : (a.resource.second > b.resource.second) - (a.resource.second < b.resource.second);
    }
    default:
        return 0;
    }
}
struct exec_body exec_body_clone(const struct exec_body *x) {
    struct exec_body copy = *x;
    switch (copy.kind) {
    case EXEC_BODY_STEPS:
        copy.steps = core_eval_step_list_clone(copy.steps);
        break;
    default:
        break;
    }
    return copy;
}
bool exec_body_equal(const struct exec_body *a, const struct exec_body *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EXEC_BODY_LITERAL:
        return plan_code_equal(a->literal, b->literal);
    case EXEC_BODY_DIRECT:
        return direct_op_equal(a->direct.first, b->direct.first) && u16_option_equal(a->direct.second, b->direct.second);
    case EXEC_BODY_STEPS:
        return core_eval_step_list_equal(a->steps, b->steps);
    default:
        return true;
    }
}
int exec_body_compare(const struct exec_body *a, const struct exec_body *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EXEC_BODY_LITERAL: {
        return plan_code_compare(a->literal, b->literal);
    }
    case EXEC_BODY_DIRECT: {
        int order = direct_op_compare(a->direct.first, b->direct.first);
        return order ? order : u16_option_compare(a->direct.second, b->direct.second);
    }
    case EXEC_BODY_STEPS: {
        return core_eval_step_list_compare(a->steps, b->steps);
    }
    default:
        return 0;
    }
}
struct lists_bound lists_bound_clone(const struct lists_bound *x) {
    struct lists_bound copy = *x;
    copy.body = exec_body_clone(&copy.body);
    copy.pixels = pixels_option_clone(copy.pixels);
    return copy;
}
bool lists_bound_equal(const struct lists_bound *a, const struct lists_bound *b) {
    return a->at == b->at && properties_field_equal(a->field, b->field) && a->binding == b->binding && exec_body_equal(&a->body, &b->body) && a->again == b->again && pixels_option_equal(a->pixels, b->pixels);
}
int lists_bound_compare(const struct lists_bound *a, const struct lists_bound *b) {
    int order = (a->at > b->at) - (a->at < b->at);
    if (!order) order = properties_field_compare(a->field, b->field);
    if (!order) order = (a->binding > b->binding) - (a->binding < b->binding);
    if (!order) order = exec_body_compare(&a->body, &b->body);
    if (!order) order = (a->again > b->again) - (a->again < b->again);
    return order ? order : pixels_option_compare(a->pixels, b->pixels);
}
struct core_regions_region_u32 core_regions_region_u32_clone(const struct core_regions_region_u32 *x) {
    return *x;
}
bool core_regions_region_u32_equal(const struct core_regions_region_u32 *a, const struct core_regions_region_u32 *b) {
    return a->subject == b->subject && u32_option_equal(a->key, b->key) && a->computed == b->computed;
}
int core_regions_region_u32_compare(const struct core_regions_region_u32 *a, const struct core_regions_region_u32 *b) {
    int order = (a->subject > b->subject) - (a->subject < b->subject);
    if (!order) order = u32_option_compare(a->key, b->key);
    return order ? order : (a->computed > b->computed) - (a->computed < b->computed);
}
struct exec_body_option exec_body_option_clone(struct exec_body_option x) {
    struct exec_body_option copy = x;
    if (copy.some) copy.value = exec_body_clone(&copy.value);
    return copy;
}
bool exec_body_option_equal(struct exec_body_option a, struct exec_body_option b) {
    return a.some == b.some && (!a.some || exec_body_equal(&a.value, &b.value));
}
int exec_body_option_compare(struct exec_body_option a, struct exec_body_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return exec_body_compare(&a.value, &b.value);
}
struct core_regions_region core_regions_region_clone(const struct core_regions_region *x) {
    struct core_regions_region copy = *x;
    copy.subject = exec_body_clone(&copy.subject);
    copy.key = exec_body_option_clone(copy.key);
    return copy;
}
bool core_regions_region_equal(const struct core_regions_region *a, const struct core_regions_region *b) {
    return exec_body_equal(&a->subject, &b->subject) && exec_body_option_equal(a->key, b->key) && a->computed == b->computed;
}
int core_regions_region_compare(const struct core_regions_region *a, const struct core_regions_region *b) {
    int order = exec_body_compare(&a->subject, &b->subject);
    if (!order) order = exec_body_option_compare(a->key, b->key);
    return order ? order : (a->computed > b->computed) - (a->computed < b->computed);
}
struct core_regions_item core_regions_item_clone(const struct core_regions_item *x) {
    struct core_regions_item copy = *x;
    copy.context = instances_context_plan_value_clone(&copy.context);
    copy.initializing = u32_plan_value_map_clone(copy.initializing);
    copy.shared = cache_shared_clone(&copy.shared);
    return copy;
}
bool core_regions_item_equal(const struct core_regions_item *a, const struct core_regions_item *b) {
    return u32_option_equal(a->region, b->region) && (a->value == b->value || (a->value && b->value && plan_value_equal(a->value, b->value))) && size_option_equal(a->index, b->index) && a->outer == b->outer && instances_context_plan_value_equal(&a->context, &b->context) && u32_plan_value_map_equal(a->initializing, b->initializing) && a->track_owned == b->track_owned && a->forward_siblings == b->forward_siblings && a->track == b->track && cache_shared_equal(&a->shared, &b->shared);
}
int core_regions_item_compare(const struct core_regions_item *a, const struct core_regions_item *b) {
    int order = u32_option_compare(a->region, b->region);
    if (!order) order = (!a->value || !b->value ? !!a->value - !!b->value : plan_value_compare(a->value, b->value));
    if (!order) order = size_option_compare(a->index, b->index);
    if (!order) order = 0;
    if (!order) order = instances_context_plan_value_compare(&a->context, &b->context);
    if (!order) order = u32_plan_value_map_compare(a->initializing, b->initializing);
    if (!order) order = (a->track_owned > b->track_owned) - (a->track_owned < b->track_owned);
    if (!order) order = (a->forward_siblings > b->forward_siblings) - (a->forward_siblings < b->forward_siblings);
    if (!order) order = 0;
    return order ? order : cache_shared_compare(&a->shared, &b->shared);
}
struct exec_body_list exec_body_list_clone(struct exec_body_list x) {
    struct exec_body_list copy = COPY(x);
    EACH (item, copy) *item = exec_body_clone(item);
    return copy;
}
bool exec_body_list_equal(struct exec_body_list a, struct exec_body_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exec_body_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int exec_body_list_compare(struct exec_body_list a, struct exec_body_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exec_body_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct props props_clone(const struct props *x) {
    struct props copy = *x;
    switch (copy.kind) {
    case PROPS_CAPTURED:
        copy.captured = plan_value_list_clone(copy.captured);
        break;
    case PROPS_LAZY:
        copy.lazy.args = exec_body_list_clone(copy.lazy.args);
        copy.lazy.cache = plan_value_size_set_pair_option_list_clone(copy.lazy.cache);
        break;
    default:
        break;
    }
    return copy;
}
bool props_equal(const struct props *a, const struct props *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case PROPS_CAPTURED:
        return plan_value_list_equal(a->captured, b->captured);
    case PROPS_LAZY:
        return exec_body_list_equal(a->lazy.args, b->lazy.args) && plan_value_size_set_pair_option_list_equal(a->lazy.cache, b->lazy.cache);
    default:
        return true;
    }
}
int props_compare(const struct props *a, const struct props *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case PROPS_CAPTURED: {
        return plan_value_list_compare(a->captured, b->captured);
    }
    case PROPS_LAZY: {
        int order = exec_body_list_compare(a->lazy.args, b->lazy.args);
        return order ? order : plan_value_size_set_pair_option_list_compare(a->lazy.cache, b->lazy.cache);
    }
    default:
        return 0;
    }
}
struct component_frame component_frame_clone(const struct component_frame *x) {
    struct component_frame copy = *x;
    copy.props = props_clone(&copy.props);
    copy.context = instances_context_plan_value_clone(&copy.context);
    copy.initializing = u32_plan_value_map_clone(copy.initializing);
    copy.shared = cache_shared_clone(&copy.shared);
    return copy;
}
bool component_frame_equal(const struct component_frame *a, const struct component_frame *b) {
    return a->carrier_region == b->carrier_region && a->props_start == b->props_start && props_equal(&a->props, &b->props) && instances_context_plan_value_equal(&a->context, &b->context) && u32_plan_value_map_equal(a->initializing, b->initializing) && a->outer == b->outer && a->track_owned == b->track_owned && a->forward_siblings == b->forward_siblings && cache_shared_equal(&a->shared, &b->shared);
}
int component_frame_compare(const struct component_frame *a, const struct component_frame *b) {
    int order = (a->carrier_region > b->carrier_region) - (a->carrier_region < b->carrier_region);
    if (!order) order = (a->props_start > b->props_start) - (a->props_start < b->props_start);
    if (!order) order = props_compare(&a->props, &b->props);
    if (!order) order = instances_context_plan_value_compare(&a->context, &b->context);
    if (!order) order = u32_plan_value_map_compare(a->initializing, b->initializing);
    if (!order) order = 0;
    if (!order) order = (a->track_owned > b->track_owned) - (a->track_owned < b->track_owned);
    if (!order) order = (a->forward_siblings > b->forward_siblings) - (a->forward_siblings < b->forward_siblings);
    return order ? order : cache_shared_compare(&a->shared, &b->shared);
}
struct core_regions_budget core_regions_budget_clone(const struct core_regions_budget *x) {
    return *x;
}
bool core_regions_budget_equal(const struct core_regions_budget *a, const struct core_regions_budget *b) {
    return a->value == b->value;
}
int core_regions_budget_compare(const struct core_regions_budget *a, const struct core_regions_budget *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct core_regions_run core_regions_run_clone(const struct core_regions_run *x) {
    struct core_regions_run copy = *x;
    copy.scratch = core_eval_scratch_clone(&copy.scratch);
    copy.props = plan_value_size_set_pair_option_list_clone(copy.props);
    copy.args = plan_value_list_clone(copy.args);
    return copy;
}
bool core_regions_run_equal(const struct core_regions_run *a, const struct core_regions_run *b) {
    return core_eval_scratch_equal(&a->scratch, &b->scratch) && plan_value_size_set_pair_option_list_equal(a->props, b->props) && plan_value_list_equal(a->args, b->args) && core_regions_budget_equal(&a->budget, &b->budget) && a->hook == b->hook;
}
int core_regions_run_compare(const struct core_regions_run *a, const struct core_regions_run *b) {
    int order = core_eval_scratch_compare(&a->scratch, &b->scratch);
    if (!order) order = plan_value_size_set_pair_option_list_compare(a->props, b->props);
    if (!order) order = plan_value_list_compare(a->args, b->args);
    if (!order) order = core_regions_budget_compare(&a->budget, &b->budget);
    return order ? order : 0;
}
struct own own_clone(const struct own *x) {
    struct own copy = *x;
    copy.frame = core_regions_item_clone(&copy.frame);
    return copy;
}
bool own_equal(const struct own *a, const struct own *b) {
    return core_regions_item_equal(&a->frame, &b->frame) && a->beyond == b->beyond;
}
int own_compare(const struct own *a, const struct own *b) {
    int order = core_regions_item_compare(&a->frame, &b->frame);
    return order ? order : (a->beyond > b->beyond) - (a->beyond < b->beyond);
}
struct core_regions_keys core_regions_keys_clone(const struct core_regions_keys *x) {
    struct core_regions_keys copy = *x;
    copy.ends = size_list_clone(copy.ends);
    return copy;
}
bool core_regions_keys_equal(const struct core_regions_keys *a, const struct core_regions_keys *b) {
    return slice_equal(a->text, b->text) && size_list_equal(a->ends, b->ends);
}
int core_regions_keys_compare(const struct core_regions_keys *a, const struct core_regions_keys *b) {
    int order = slice_compare(a->text, b->text);
    return order ? order : size_list_compare(a->ends, b->ends);
}
struct body_cache body_cache_clone(const struct body_cache *x) {
    struct body_cache copy = *x;
    copy.by_span = u32_u32_pair_core_eval_step_list_map_clone(copy.by_span);
    copy.by_hash = u64_u32_u32_pair_map_clone(copy.by_hash);
    copy.order = u32_u32_pair_u64_pair_list_clone(copy.order);
    return copy;
}
bool body_cache_equal(const struct body_cache *a, const struct body_cache *b) {
    return u32_u32_pair_core_eval_step_list_map_equal(a->by_span, b->by_span) && u64_u32_u32_pair_map_equal(a->by_hash, b->by_hash) && u32_u32_pair_u64_pair_list_equal(a->order, b->order) && a->steps == b->steps;
}
int body_cache_compare(const struct body_cache *a, const struct body_cache *b) {
    int order = u32_u32_pair_core_eval_step_list_map_compare(a->by_span, b->by_span);
    if (!order) order = u64_u32_u32_pair_map_compare(a->by_hash, b->by_hash);
    if (!order) order = u32_u32_pair_u64_pair_list_compare(a->order, b->order);
    return order ? order : (a->steps > b->steps) - (a->steps < b->steps);
}
struct mounted_bodies mounted_bodies_clone(const struct mounted_bodies *x) {
    struct mounted_bodies copy = *x;
    copy.cache = body_cache_clone(&copy.cache);
    return copy;
}
bool mounted_bodies_equal(const struct mounted_bodies *a, const struct mounted_bodies *b) {
    return a->lower == b->lower && body_cache_equal(&a->cache, &b->cache);
}
int mounted_bodies_compare(const struct mounted_bodies *a, const struct mounted_bodies *b) {
    int order = 0;
    return order ? order : body_cache_compare(&a->cache, &b->cache);
}
struct mounted_sites mounted_sites_clone(const struct mounted_sites *x) {
    struct mounted_sites copy = *x;
    copy.names = scene_names_names_clone(&copy.names);
    copy.nodes = paged_column_u32_str_id_option_pair_clone(&copy.nodes);
    copy.arguments = mounted_bodies_clone(&copy.arguments);
    return copy;
}
bool mounted_sites_equal(const struct mounted_sites *a, const struct mounted_sites *b) {
    return scene_names_names_equal(&a->names, &b->names) && paged_column_u32_str_id_option_pair_equal(&a->nodes, &b->nodes) && mounted_bodies_equal(&a->arguments, &b->arguments);
}
int mounted_sites_compare(const struct mounted_sites *a, const struct mounted_sites *b) {
    int order = scene_names_names_compare(&a->names, &b->names);
    if (!order) order = paged_column_u32_str_id_option_pair_compare(&a->nodes, &b->nodes);
    return order ? order : mounted_bodies_compare(&a->arguments, &b->arguments);
}
struct mounted_sites mounted_sites_default(void) {
    return (struct mounted_sites){.names = scene_names_names_default(), .nodes = paged_column_u32_str_id_option_pair_default()};
}
struct event_error event_error_clone(const struct event_error *x) {
    struct event_error copy = *x;
    switch (copy.kind) {
    case EVENT_ERROR_ARGUMENT:
        copy.argument = trap_clone(&copy.argument);
        break;
    default:
        break;
    }
    return copy;
}
bool event_error_equal(const struct event_error *a, const struct event_error *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case EVENT_ERROR_UNKNOWN_TARGET:
        return slot_id_equal(a->unknown_target, b->unknown_target);
    case EVENT_ERROR_MISSING_HANDLER:
        return a->missing_handler == b->missing_handler;
    case EVENT_ERROR_CONTROL_PAYLOAD:
        return slice_equal(a->control_payload, b->control_payload);
    case EVENT_ERROR_VIEW_PAYLOAD:
        return slice_equal(a->view_payload, b->view_payload);
    case EVENT_ERROR_ARGUMENT:
        return trap_equal(&a->argument, &b->argument);
    default:
        return true;
    }
}
int event_error_compare(const struct event_error *a, const struct event_error *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case EVENT_ERROR_UNKNOWN_TARGET: {
        return slot_id_compare(a->unknown_target, b->unknown_target);
    }
    case EVENT_ERROR_MISSING_HANDLER: {
        return (a->missing_handler > b->missing_handler) - (a->missing_handler < b->missing_handler);
    }
    case EVENT_ERROR_CONTROL_PAYLOAD: {
        return slice_compare(a->control_payload, b->control_payload);
    }
    case EVENT_ERROR_VIEW_PAYLOAD: {
        return slice_compare(a->view_payload, b->view_payload);
    }
    case EVENT_ERROR_ARGUMENT: {
        return trap_compare(&a->argument, &b->argument);
    }
    default:
        return 0;
    }
}
struct component_scope_list component_scope_list_clone(struct component_scope_list x) {
    struct component_scope_list copy = COPY(x);
    return copy;
}
bool component_scope_list_equal(struct component_scope_list a, struct component_scope_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(component_scope_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int component_scope_list_compare(struct component_scope_list a, struct component_scope_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = component_scope_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct template_template template_template_clone(const struct template_template *x) {
    struct template_template copy = *x;
    copy.tree = topology_clone(&copy.tree);
    copy.scopes = component_scope_list_clone(copy.scopes);
    return copy;
}
bool template_template_equal(const struct template_template *a, const struct template_template *b) {
    return topology_equal(&a->tree, &b->tree) && component_scope_list_equal(a->scopes, b->scopes) && a->unread == b->unread && a->resolver == b->resolver;
}
int template_template_compare(const struct template_template *a, const struct template_template *b) {
    int order = topology_compare(&a->tree, &b->tree);
    if (!order) order = component_scope_list_compare(a->scopes, b->scopes);
    if (!order) order = 0;
    return order ? order : 0;
}
struct plan_code_exec_body_pair_list plan_code_exec_body_pair_list_clone(struct plan_code_exec_body_pair_list x) {
    struct plan_code_exec_body_pair_list copy = COPY(x);
    EACH (item, copy) *item = plan_code_exec_body_pair_clone(item);
    return copy;
}
bool plan_code_exec_body_pair_list_equal(struct plan_code_exec_body_pair_list a, struct plan_code_exec_body_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(plan_code_exec_body_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int plan_code_exec_body_pair_list_compare(struct plan_code_exec_body_pair_list a, struct plan_code_exec_body_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = plan_code_exec_body_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct step_arena step_arena_clone(const struct step_arena *x) {
    struct step_arena copy = *x;
    copy.bodies = plan_code_exec_body_pair_list_clone(copy.bodies);
    copy.by_span = u32_u32_pair_u32_map_clone(copy.by_span);
    copy.by_hash = u64_u32_map_clone(copy.by_hash);
    return copy;
}
bool step_arena_equal(const struct step_arena *a, const struct step_arena *b) {
    return a->lower == b->lower && plan_code_exec_body_pair_list_equal(a->bodies, b->bodies) && u32_u32_pair_u32_map_equal(a->by_span, b->by_span) && u64_u32_map_equal(a->by_hash, b->by_hash);
}
int step_arena_compare(const struct step_arena *a, const struct step_arena *b) {
    int order = 0;
    if (!order) order = plan_code_exec_body_pair_list_compare(a->bodies, b->bodies);
    if (!order) order = u32_u32_pair_u32_map_compare(a->by_span, b->by_span);
    return order ? order : u64_u32_map_compare(a->by_hash, b->by_hash);
}
struct core_regions_region_u32_list core_regions_region_u32_list_clone(struct core_regions_region_u32_list x) {
    struct core_regions_region_u32_list copy = COPY(x);
    return copy;
}
bool core_regions_region_u32_list_equal(struct core_regions_region_u32_list a, struct core_regions_region_u32_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(core_regions_region_u32_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int core_regions_region_u32_list_compare(struct core_regions_region_u32_list a, struct core_regions_region_u32_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = core_regions_region_u32_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tree_sparse_core_regions_region_u32 tree_sparse_core_regions_region_u32_clone(const struct tree_sparse_core_regions_region_u32 *x) {
    struct tree_sparse_core_regions_region_u32 copy = *x;
    copy.index = tree_paged_u32_clone(&copy.index);
    copy.entries = core_regions_region_u32_list_clone(copy.entries);
    return copy;
}
bool tree_sparse_core_regions_region_u32_equal(const struct tree_sparse_core_regions_region_u32 *a, const struct tree_sparse_core_regions_region_u32 *b) {
    return tree_paged_u32_equal(&a->index, &b->index) && core_regions_region_u32_list_equal(a->entries, b->entries);
}
int tree_sparse_core_regions_region_u32_compare(const struct tree_sparse_core_regions_region_u32 *a, const struct tree_sparse_core_regions_region_u32 *b) {
    int order = tree_paged_u32_compare(&a->index, &b->index);
    return order ? order : core_regions_region_u32_list_compare(a->entries, b->entries);
}
struct components_call_shared_list components_call_shared_list_clone(struct components_call_shared_list x) {
    struct components_call_shared_list copy = COPY(x);
    EACH (item, copy) *item = SHARE((*item));
    return copy;
}
bool components_call_shared_list_equal(struct components_call_shared_list a, struct components_call_shared_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && components_call_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int components_call_shared_list_compare(struct components_call_shared_list a, struct components_call_shared_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : components_call_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct tree_sparse_components_call_shared tree_sparse_components_call_shared_clone(const struct tree_sparse_components_call_shared *x) {
    struct tree_sparse_components_call_shared copy = *x;
    copy.index = tree_paged_u32_clone(&copy.index);
    copy.entries = components_call_shared_list_clone(copy.entries);
    return copy;
}
bool tree_sparse_components_call_shared_equal(const struct tree_sparse_components_call_shared *a, const struct tree_sparse_components_call_shared *b) {
    return tree_paged_u32_equal(&a->index, &b->index) && components_call_shared_list_equal(a->entries, b->entries);
}
int tree_sparse_components_call_shared_compare(const struct tree_sparse_components_call_shared *a, const struct tree_sparse_components_call_shared *b) {
    int order = tree_paged_u32_compare(&a->index, &b->index);
    return order ? order : components_call_shared_list_compare(a->entries, b->entries);
}
struct arm_flags arm_flags_clone(const struct arm_flags *x) {
    struct arm_flags copy = *x;
    copy.rest = u64_list_clone(copy.rest);
    return copy;
}
bool arm_flags_equal(const struct arm_flags *a, const struct arm_flags *b) {
    return a->first == b->first && u64_list_equal(a->rest, b->rest);
}
int arm_flags_compare(const struct arm_flags *a, const struct arm_flags *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u64_list_compare(a->rest, b->rest);
}
struct forest forest_clone(const struct forest *x) {
    struct forest copy = *x;
    copy.tree = topology_clone(&copy.tree);
    copy.bodies = step_arena_clone(&copy.bodies);
    copy.nodes = tree_declarations_u32_clone(&copy.nodes);
    copy.regions = tree_sparse_core_regions_region_u32_clone(&copy.regions);
    copy.selectors = u32_size_pair_bool_map_box_option_clone(copy.selectors);
    copy.scopes = u32_list_clone(copy.scopes);
    copy.calls = tree_sparse_components_call_shared_clone(&copy.calls);
    copy.initializers = u32_u32_pair_list_clone(copy.initializers);
    copy.arms = arm_flags_clone(&copy.arms);
    return copy;
}
bool forest_equal(const struct forest *a, const struct forest *b) {
    return topology_equal(&a->tree, &b->tree) && u32_option_equal(a->root_rows_region, b->root_rows_region) && a->resolver == b->resolver && step_arena_equal(&a->bodies, &b->bodies) && tree_declarations_u32_equal(&a->nodes, &b->nodes) && tree_sparse_core_regions_region_u32_equal(&a->regions, &b->regions) && u32_size_pair_bool_map_box_option_equal(a->selectors, b->selectors) && u32_list_equal(a->scopes, b->scopes) && tree_sparse_components_call_shared_equal(&a->calls, &b->calls) && u32_u32_pair_list_equal(a->initializers, b->initializers) && arm_flags_equal(&a->arms, &b->arms) && a->unread == b->unread;
}
int forest_compare(const struct forest *a, const struct forest *b) {
    int order = topology_compare(&a->tree, &b->tree);
    if (!order) order = u32_option_compare(a->root_rows_region, b->root_rows_region);
    if (!order) order = 0;
    if (!order) order = step_arena_compare(&a->bodies, &b->bodies);
    if (!order) order = tree_declarations_u32_compare(&a->nodes, &b->nodes);
    if (!order) order = tree_sparse_core_regions_region_u32_compare(&a->regions, &b->regions);
    if (!order) order = u32_size_pair_bool_map_box_option_compare(a->selectors, b->selectors);
    if (!order) order = u32_list_compare(a->scopes, b->scopes);
    if (!order) order = tree_sparse_components_call_shared_compare(&a->calls, &b->calls);
    if (!order) order = u32_u32_pair_list_compare(a->initializers, b->initializers);
    if (!order) order = arm_flags_compare(&a->arms, &b->arms);
    return order ? order : 0;
}
struct template_keyed template_keyed_clone(const struct template_keyed *x) {
    struct template_keyed copy = *x;
    copy.key = plan_value_clone(&copy.key);
    copy.item = plan_value_clone(&copy.item);
    return copy;
}
bool template_keyed_equal(const struct template_keyed *a, const struct template_keyed *b) {
    return slice_equal(a->identity, b->identity) && plan_value_equal(&a->key, &b->key) && plan_value_equal(&a->item, &b->item) && a->bytes == b->bytes && a->own == b->own;
}
int template_keyed_compare(const struct template_keyed *a, const struct template_keyed *b) {
    int order = slice_compare(a->identity, b->identity);
    if (!order) order = plan_value_compare(&a->key, &b->key);
    if (!order) order = plan_value_compare(&a->item, &b->item);
    if (!order) order = (a->bytes > b->bytes) - (a->bytes < b->bytes);
    return order ? order : (a->own > b->own) - (a->own < b->own);
}
struct template_occurrence template_occurrence_clone(const struct template_occurrence *x) {
    struct template_occurrence copy = *x;
    copy.writes = slice_u32_plan_value_map_map_clone(copy.writes);
    return copy;
}
bool template_occurrence_equal(const struct template_occurrence *a, const struct template_occurrence *b) {
    return (a->plan == b->plan || (a->plan && b->plan && plan_equal(a->plan, b->plan))) && u32_slice_instances_context_plan_value_ref_triple_equal(a->at, b->at) && a->depth == b->depth && (a->previous == b->previous || (a->previous && b->previous && instances_instances_plan_value_equal(a->previous, b->previous))) && slice_u32_plan_value_map_map_equal(a->writes, b->writes) && (a->keyed == b->keyed || (a->keyed && b->keyed && template_keyed_equal(a->keyed, b->keyed))) && a->index == b->index && a->charged == b->charged;
}
int template_occurrence_compare(const struct template_occurrence *a, const struct template_occurrence *b) {
    int order = (!a->plan || !b->plan ? !!a->plan - !!b->plan : plan_compare(a->plan, b->plan));
    if (!order) order = u32_slice_instances_context_plan_value_ref_triple_compare(a->at, b->at);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = (!a->previous || !b->previous ? !!a->previous - !!b->previous : instances_instances_plan_value_compare(a->previous, b->previous));
    if (!order) order = slice_u32_plan_value_map_map_compare(a->writes, b->writes);
    if (!order) order = (!a->keyed || !b->keyed ? !!a->keyed - !!b->keyed : template_keyed_compare(a->keyed, b->keyed));
    if (!order) order = (a->index > b->index) - (a->index < b->index);
    return order ? order : (a->charged > b->charged) - (a->charged < b->charged);
}
struct template_fresh template_fresh_clone(const struct template_fresh *x) {
    return *x;
}
bool template_fresh_equal(const struct template_fresh *a, const struct template_fresh *b) {
    return a->value == b->value;
}
int template_fresh_compare(const struct template_fresh *a, const struct template_fresh *b) {
    return (a->value > b->value) - (a->value < b->value);
}
struct size_template_keyed_pair_list size_template_keyed_pair_list_clone(struct size_template_keyed_pair_list x) {
    struct size_template_keyed_pair_list copy = COPY(x);
    EACH (item, copy) *item = size_template_keyed_pair_clone(item);
    return copy;
}
bool size_template_keyed_pair_list_equal(struct size_template_keyed_pair_list a, struct size_template_keyed_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(size_template_keyed_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int size_template_keyed_pair_list_compare(struct size_template_keyed_pair_list a, struct size_template_keyed_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = size_template_keyed_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct occurrences occurrences_clone(const struct occurrences *x) {
    struct occurrences copy = *x;
    copy.keyed = size_template_keyed_pair_list_clone(copy.keyed);
    copy.runs = size_size_size_triple_list_option_clone(copy.runs);
    return copy;
}
bool occurrences_equal(const struct occurrences *a, const struct occurrences *b) {
    return a->len == b->len && size_template_keyed_pair_list_equal(a->keyed, b->keyed) && size_size_size_triple_list_option_equal(a->runs, b->runs);
}
int occurrences_compare(const struct occurrences *a, const struct occurrences *b) {
    int order = (a->len > b->len) - (a->len < b->len);
    if (!order) order = size_template_keyed_pair_list_compare(a->keyed, b->keyed);
    return order ? order : size_size_size_triple_list_option_compare(a->runs, b->runs);
}
struct scope_path scope_path_clone(struct scope_path x) {
    return x;
}
bool scope_path_equal(struct scope_path a, struct scope_path b) {
    return (a.chain == b.chain || (a.chain && b.chain && template_link_equal(a.chain, b.chain))) && (a.call == b.call || (a.call && b.call && slot_link_equal(a.call, b.call)));
}
int scope_path_compare(struct scope_path a, struct scope_path b) {
    int order = (!a.chain || !b.chain ? !!a.chain - !!b.chain : template_link_compare(a.chain, b.chain));
    return order ? order : (!a.call || !b.call ? !!a.call - !!b.call : slot_link_compare(a.call, b.call));
}
struct slot_link slot_link_clone(const struct slot_link *x) {
    return *x;
}
bool slot_link_equal(const struct slot_link *a, const struct slot_link *b) {
    return a->def == b->def && a->use_id == b->use_id && u32_option_equal(a->slot_arm, b->slot_arm) && (a->context == b->context || (a->context && b->context && instances_context_plan_value_equal(a->context, b->context))) && scope_path_equal(a->caller, b->caller);
}
int slot_link_compare(const struct slot_link *a, const struct slot_link *b) {
    int order = (a->def > b->def) - (a->def < b->def);
    if (!order) order = (a->use_id > b->use_id) - (a->use_id < b->use_id);
    if (!order) order = u32_option_compare(a->slot_arm, b->slot_arm);
    if (!order) order = (!a->context || !b->context ? !!a->context - !!b->context : instances_context_plan_value_compare(a->context, b->context));
    return order ? order : scope_path_compare(a->caller, b->caller);
}
struct enclosing enclosing_clone(const struct enclosing *x) {
    struct enclosing copy = *x;
    copy.value = plan_value_option_clone(copy.value);
    copy.context = instances_context_plan_value_clone(&copy.context);
    copy.lazy = SHARE(copy.lazy);
    return copy;
}
bool enclosing_equal(const struct enclosing *a, const struct enclosing *b) {
    return a->region == b->region && plan_value_option_equal(a->value, b->value) && size_option_equal(a->index, b->index) && instances_context_plan_value_equal(&a->context, &b->context) && (a->lazy == b->lazy || (a->lazy && b->lazy && components_call_equal(a->lazy, b->lazy)));
}
int enclosing_compare(const struct enclosing *a, const struct enclosing *b) {
    int order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = plan_value_option_compare(a->value, b->value);
    if (!order) order = size_option_compare(a->index, b->index);
    if (!order) order = instances_context_plan_value_compare(&a->context, &b->context);
    return order ? order : (!a->lazy || !b->lazy ? !!a->lazy - !!b->lazy : components_call_compare(a->lazy, b->lazy));
}
struct template_link template_link_clone(const struct template_link *x) {
    struct template_link copy = *x;
    copy.frame = enclosing_clone(&copy.frame);
    return copy;
}
bool template_link_equal(const struct template_link *a, const struct template_link *b) {
    return enclosing_equal(&a->frame, &b->frame) && (a->up == b->up || (a->up && b->up && template_link_equal(a->up, b->up)));
}
int template_link_compare(const struct template_link *a, const struct template_link *b) {
    int order = enclosing_compare(&a->frame, &b->frame);
    return order ? order : (!a->up || !b->up ? !!a->up - !!b->up : template_link_compare(a->up, b->up));
}
struct slot_link_option slot_link_option_clone(struct slot_link_option x) {
    return x;
}
bool slot_link_option_equal(struct slot_link_option a, struct slot_link_option b) {
    return a.some == b.some && (!a.some || slot_link_equal(&a.value, &b.value));
}
int slot_link_option_compare(struct slot_link_option a, struct slot_link_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return slot_link_compare(&a.value, &b.value);
}
struct component_link component_link_clone(const struct component_link *x) {
    struct component_link copy = *x;
    copy.frame = template_link_clone(&copy.frame);
    return copy;
}
bool component_link_equal(const struct component_link *a, const struct component_link *b) {
    return template_link_equal(&a->frame, &b->frame) && slot_link_option_equal(a->call, b->call);
}
int component_link_compare(const struct component_link *a, const struct component_link *b) {
    int order = template_link_compare(&a->frame, &b->frame);
    return order ? order : slot_link_option_compare(a->call, b->call);
}
struct component_call component_call_clone(const struct component_call *x) {
    struct component_call copy = *x;
    copy.frame = component_frame_clone(&copy.frame);
    copy.link = component_link_clone(&copy.link);
    return copy;
}
bool component_call_equal(const struct component_call *a, const struct component_call *b) {
    return schedule_group_equal(a->body, b->body) && slice_equal(a->path, b->path) && component_frame_equal(&a->frame, &b->frame) && component_link_equal(&a->link, &b->link) && a->can_split == b->can_split;
}
int component_call_compare(const struct component_call *a, const struct component_call *b) {
    int order = schedule_group_compare(a->body, b->body);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = component_frame_compare(&a->frame, &b->frame);
    if (!order) order = component_link_compare(&a->link, &b->link);
    return order ? order : (a->can_split > b->can_split) - (a->can_split < b->can_split);
}
struct caller_scope caller_scope_clone(const struct caller_scope *x) {
    return *x;
}
bool caller_scope_equal(const struct caller_scope *a, const struct caller_scope *b) {
    return (a->context == b->context || (a->context && b->context && instances_context_plan_value_equal(a->context, b->context))) && a->base == b->base && a->track_owned == b->track_owned;
}
int caller_scope_compare(const struct caller_scope *a, const struct caller_scope *b) {
    int order = (!a->context || !b->context ? !!a->context - !!b->context : instances_context_plan_value_compare(a->context, b->context));
    if (!order) order = 0;
    return order ? order : (a->track_owned > b->track_owned) - (a->track_owned < b->track_owned);
}
struct enclosing_list enclosing_list_clone(struct enclosing_list x) {
    struct enclosing_list copy = COPY(x);
    EACH (item, copy) *item = enclosing_clone(item);
    return copy;
}
bool enclosing_list_equal(struct enclosing_list a, struct enclosing_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(enclosing_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int enclosing_list_compare(struct enclosing_list a, struct enclosing_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = enclosing_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sole_site sole_site_clone(const struct sole_site *x) {
    struct sole_site copy = *x;
    copy.frames = enclosing_list_clone(copy.frames);
    copy.context = instances_context_plan_value_clone(&copy.context);
    return copy;
}
bool sole_site_equal(const struct sole_site *a, const struct sole_site *b) {
    return a->region == b->region && a->depth == b->depth && slice_equal(a->node, b->node) && a->before == b->before && a->charged == b->charged && slice_equal(a->path, b->path) && enclosing_list_equal(a->frames, b->frames) && instances_context_plan_value_equal(&a->context, &b->context) && u32_option_equal(a->call, b->call);
}
int sole_site_compare(const struct sole_site *a, const struct sole_site *b) {
    int order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = (a->depth > b->depth) - (a->depth < b->depth);
    if (!order) order = slice_compare(a->node, b->node);
    if (!order) order = (a->before > b->before) - (a->before < b->before);
    if (!order) order = (a->charged > b->charged) - (a->charged < b->charged);
    if (!order) order = slice_compare(a->path, b->path);
    if (!order) order = enclosing_list_compare(a->frames, b->frames);
    if (!order) order = instances_context_plan_value_compare(&a->context, &b->context);
    return order ? order : u32_option_compare(a->call, b->call);
}
struct window_read window_read_clone(const struct window_read *x) {
    return *x;
}
bool window_read_equal(const struct window_read *a, const struct window_read *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case WINDOW_READ_PROP:
        return a->prop == b->prop;
    default:
        return true;
    }
}
int window_read_compare(const struct window_read *a, const struct window_read *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case WINDOW_READ_PROP: {
        return (a->prop > b->prop) - (a->prop < b->prop);
    }
    default:
        return 0;
    }
}
struct exec_body_plan_value_pair_list exec_body_plan_value_pair_list_clone(struct exec_body_plan_value_pair_list x) {
    struct exec_body_plan_value_pair_list copy = COPY(x);
    EACH (item, copy) *item = exec_body_plan_value_pair_clone(item);
    return copy;
}
bool exec_body_plan_value_pair_list_equal(struct exec_body_plan_value_pair_list a, struct exec_body_plan_value_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(exec_body_plan_value_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int exec_body_plan_value_pair_list_compare(struct exec_body_plan_value_pair_list a, struct exec_body_plan_value_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = exec_body_plan_value_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct row_style row_style_clone(const struct row_style *x) {
    struct row_style copy = *x;
    copy.checks = exec_body_plan_value_pair_list_clone(copy.checks);
    copy.reads = size_set_clone(copy.reads);
    return copy;
}
bool row_style_equal(const struct row_style *a, const struct row_style *b) {
    return exec_body_plan_value_pair_list_equal(a->checks, b->checks) && size_set_equal(a->reads, b->reads);
}
int row_style_compare(const struct row_style *a, const struct row_style *b) {
    int order = exec_body_plan_value_pair_list_compare(a->checks, b->checks);
    return order ? order : size_set_compare(a->reads, b->reads);
}
struct rendered rendered_clone(const struct rendered *x) {
    struct rendered copy = *x;
    copy.nodes = core_tree_node_plan_value_list_clone(copy.nodes);
    copy.reads = size_set_clone(copy.reads);
    return copy;
}
bool rendered_equal(const struct rendered *a, const struct rendered *b) {
    return a->first_else == b->first_else && core_tree_node_plan_value_list_equal(a->nodes, b->nodes) && size_set_equal(a->reads, b->reads) && a->bytes == b->bytes;
}
int rendered_compare(const struct rendered *a, const struct rendered *b) {
    int order = (a->first_else > b->first_else) - (a->first_else < b->first_else);
    if (!order) order = core_tree_node_plan_value_list_compare(a->nodes, b->nodes);
    if (!order) order = size_set_compare(a->reads, b->reads);
    return order ? order : (a->bytes > b->bytes) - (a->bytes < b->bytes);
}
struct component_scope component_scope_clone(struct component_scope x) {
    return x;
}
bool component_scope_equal(struct component_scope a, struct component_scope b) {
    return a.captured == b.captured && u32_option_equal(a.slot_arm, b.slot_arm);
}
int component_scope_compare(struct component_scope a, struct component_scope b) {
    int order = (a.captured > b.captured) - (a.captured < b.captured);
    return order ? order : u32_option_compare(a.slot_arm, b.slot_arm);
}
struct components_call components_call_clone(const struct components_call *x) {
    struct components_call copy = *x;
    copy.args = exec_body_list_clone(copy.args);
    return copy;
}
bool components_call_equal(const struct components_call *a, const struct components_call *b) {
    return component_scope_equal(a->scope, b->scope) && a->start == b->start && exec_body_list_equal(a->args, b->args);
}
int components_call_compare(const struct components_call *a, const struct components_call *b) {
    int order = component_scope_compare(a->scope, b->scope);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    return order ? order : exec_body_list_compare(a->args, b->args);
}
struct properties_field_u32_exec_body_option_triple_list properties_field_u32_exec_body_option_triple_list_clone(struct properties_field_u32_exec_body_option_triple_list x) {
    struct properties_field_u32_exec_body_option_triple_list copy = COPY(x);
    EACH (item, copy) *item = properties_field_u32_exec_body_option_triple_clone(item);
    return copy;
}
bool properties_field_u32_exec_body_option_triple_list_equal(struct properties_field_u32_exec_body_option_triple_list a, struct properties_field_u32_exec_body_option_triple_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(properties_field_u32_exec_body_option_triple_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int properties_field_u32_exec_body_option_triple_list_compare(struct properties_field_u32_exec_body_option_triple_list a, struct properties_field_u32_exec_body_option_triple_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = properties_field_u32_exec_body_option_triple_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct leaves_styles leaves_styles_clone(const struct leaves_styles *x) {
    struct leaves_styles copy = *x;
    copy.fields = properties_field_u32_exec_body_option_triple_list_clone(copy.fields);
    copy.dynamic = size_list_clone(copy.dynamic);
    copy.scratch = core_eval_scratch_clone(&copy.scratch);
    return copy;
}
bool leaves_styles_equal(const struct leaves_styles *a, const struct leaves_styles *b) {
    return a->region == b->region && properties_field_u32_exec_body_option_triple_list_equal(a->fields, b->fields) && size_list_equal(a->dynamic, b->dynamic) && core_eval_scratch_equal(&a->scratch, &b->scratch);
}
int leaves_styles_compare(const struct leaves_styles *a, const struct leaves_styles *b) {
    int order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = properties_field_u32_exec_body_option_triple_list_compare(a->fields, b->fields);
    if (!order) order = size_list_compare(a->dynamic, b->dynamic);
    return order ? order : core_eval_scratch_compare(&a->scratch, &b->scratch);
}
struct u32_exec_body_pair u32_exec_body_pair_clone(const struct u32_exec_body_pair *x) {
    struct u32_exec_body_pair copy = *x;
    copy.second = exec_body_clone(&copy.second);
    return copy;
}
bool u32_exec_body_pair_equal(const struct u32_exec_body_pair *a, const struct u32_exec_body_pair *b) {
    return a->first == b->first && exec_body_equal(&a->second, &b->second);
}
int u32_exec_body_pair_compare(const struct u32_exec_body_pair *a, const struct u32_exec_body_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : exec_body_compare(&a->second, &b->second);
}
struct retained_label retained_label_clone(const struct retained_label *x) {
    struct retained_label copy = *x;
    copy.fields = properties_field_list_clone(copy.fields);
    copy.text = u32_exec_body_pair_clone(&copy.text);
    copy.scratch = core_eval_scratch_clone(&copy.scratch);
    return copy;
}
bool retained_label_equal(const struct retained_label *a, const struct retained_label *b) {
    return a->region == b->region && a->declaration == b->declaration && properties_field_list_equal(a->fields, b->fields) && u32_exec_body_pair_equal(&a->text, &b->text) && core_eval_scratch_equal(&a->scratch, &b->scratch);
}
int retained_label_compare(const struct retained_label *a, const struct retained_label *b) {
    int order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = (a->declaration > b->declaration) - (a->declaration < b->declaration);
    if (!order) order = properties_field_list_compare(a->fields, b->fields);
    if (!order) order = u32_exec_body_pair_compare(&a->text, &b->text);
    return order ? order : core_eval_scratch_compare(&a->scratch, &b->scratch);
}
struct empty_guard empty_guard_clone(const struct empty_guard *x) {
    struct empty_guard copy = *x;
    copy.subject = exec_body_clone(&copy.subject);
    copy.scratch = core_eval_scratch_clone(&copy.scratch);
    copy.reads = size_set_clone(copy.reads);
    return copy;
}
bool empty_guard_equal(const struct empty_guard *a, const struct empty_guard *b) {
    return a->region == b->region && exec_body_equal(&a->subject, &b->subject) && core_eval_scratch_equal(&a->scratch, &b->scratch) && size_set_equal(a->reads, b->reads);
}
int empty_guard_compare(const struct empty_guard *a, const struct empty_guard *b) {
    int order = (a->region > b->region) - (a->region < b->region);
    if (!order) order = exec_body_compare(&a->subject, &b->subject);
    if (!order) order = core_eval_scratch_compare(&a->scratch, &b->scratch);
    return order ? order : size_set_compare(a->reads, b->reads);
}
struct leaf_binding leaf_binding_clone(struct leaf_binding x) {
    return x;
}
bool leaf_binding_equal(struct leaf_binding a, struct leaf_binding b) {
    return a.field_index == b.field_index && properties_field_equal(a.field, b.field) && a.reuses_previous == b.reuses_previous;
}
int leaf_binding_compare(struct leaf_binding a, struct leaf_binding b) {
    int order = (a.field_index > b.field_index) - (a.field_index < b.field_index);
    if (!order) order = properties_field_compare(a.field, b.field);
    return order ? order : (a.reuses_previous > b.reuses_previous) - (a.reuses_previous < b.reuses_previous);
}
struct leaf_binding_list leaf_binding_list_clone(struct leaf_binding_list x) {
    struct leaf_binding_list copy = COPY(x);
    return copy;
}
bool leaf_binding_list_equal(struct leaf_binding_list a, struct leaf_binding_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(leaf_binding_equal(a.at[i], b.at[i]))) return false;
    return true;
}
int leaf_binding_list_compare(struct leaf_binding_list a, struct leaf_binding_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = leaf_binding_compare(a.at[i], b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_exec_body_pair_list u32_exec_body_pair_list_clone(struct u32_exec_body_pair_list x) {
    struct u32_exec_body_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_exec_body_pair_clone(item);
    return copy;
}
bool u32_exec_body_pair_list_equal(struct u32_exec_body_pair_list a, struct u32_exec_body_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_exec_body_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_exec_body_pair_list_compare(struct u32_exec_body_pair_list a, struct u32_exec_body_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_exec_body_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct leaf_binding_plan leaf_binding_plan_clone(const struct leaf_binding_plan *x) {
    struct leaf_binding_plan copy = *x;
    copy.branch_regions = u32_list_clone(copy.branch_regions);
    copy.bindings = leaf_binding_list_clone(copy.bindings);
    copy.primary_bodies = u32_exec_body_pair_list_clone(copy.primary_bodies);
    return copy;
}
bool leaf_binding_plan_equal(const struct leaf_binding_plan *a, const struct leaf_binding_plan *b) {
    return u32_list_equal(a->branch_regions, b->branch_regions) && a->stored_len == b->stored_len && a->primary_count == b->primary_count && leaf_binding_list_equal(a->bindings, b->bindings) && u32_exec_body_pair_list_equal(a->primary_bodies, b->primary_bodies);
}
int leaf_binding_plan_compare(const struct leaf_binding_plan *a, const struct leaf_binding_plan *b) {
    int order = u32_list_compare(a->branch_regions, b->branch_regions);
    if (!order) order = (a->stored_len > b->stored_len) - (a->stored_len < b->stored_len);
    if (!order) order = (a->primary_count > b->primary_count) - (a->primary_count < b->primary_count);
    if (!order) order = leaf_binding_list_compare(a->bindings, b->bindings);
    return order ? order : u32_exec_body_pair_list_compare(a->primary_bodies, b->primary_bodies);
}
struct selectors_deferred selectors_deferred_clone(const struct selectors_deferred *x) {
    struct selectors_deferred copy = *x;
    copy.defs = u32_set_clone(copy.defs);
    copy.entered = u32_list_clone(copy.entered);
    copy.cold = u32_list_clone(copy.cold);
    copy.args = plan_code_u32_option_pair_list_clone(copy.args);
    return copy;
}
bool selectors_deferred_equal(const struct selectors_deferred *a, const struct selectors_deferred *b) {
    return u32_set_equal(a->defs, b->defs) && u32_list_equal(a->entered, b->entered) && u32_list_equal(a->cold, b->cold) && plan_code_u32_option_pair_list_equal(a->args, b->args);
}
int selectors_deferred_compare(const struct selectors_deferred *a, const struct selectors_deferred *b) {
    int order = u32_set_compare(a->defs, b->defs);
    if (!order) order = u32_list_compare(a->entered, b->entered);
    if (!order) order = u32_list_compare(a->cold, b->cold);
    return order ? order : plan_code_u32_option_pair_list_compare(a->args, b->args);
}
struct action_fault_u32_event_error_trap action_fault_u32_event_error_trap_clone(const struct action_fault_u32_event_error_trap *x) {
    struct action_fault_u32_event_error_trap copy = *x;
    switch (copy.kind) {
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT:
        copy.event = event_error_clone(&copy.event);
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP:
        copy.trap = trap_clone(&copy.trap);
        break;
    default:
        break;
    }
    return copy;
}
bool action_fault_u32_event_error_trap_equal(const struct action_fault_u32_event_error_trap *a, const struct action_fault_u32_event_error_trap *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_UNKNOWN_ACTION:
        return a->unknown_action == b->unknown_action;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT:
        return event_error_equal(&a->event, &b->event);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP:
        return trap_equal(&a->trap, &b->trap);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE:
        return core_verdict_equal(a->core, b->core);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE:
        return a->malformed_style.binding == b->malformed_style.binding;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARITY:
        return slice_equal(a->arity.action, b->arity.action) && a->arity.expected == b->arity.expected && a->arity.actual == b->arity.actual;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARGUMENT_TYPE:
        return slice_equal(a->argument_type.action, b->argument_type.action) && slice_equal(a->argument_type.param, b->argument_type.param);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_VALUE:
        return slice_equal(a->non_finite_value.name, b->non_finite_value.name);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_DERIVE:
        return slice_equal(a->non_finite_derive.name, b->non_finite_derive.name);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_SLOT_TYPE:
        return slice_equal(a->slot_type.slot, b->slot_type.slot);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_STRING_TOO_LONG:
        return slice_equal(a->string_too_long.name, b->string_too_long.name);
    default:
        return true;
    }
}
int action_fault_u32_event_error_trap_compare(const struct action_fault_u32_event_error_trap *a, const struct action_fault_u32_event_error_trap *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_UNKNOWN_ACTION: {
        return (a->unknown_action > b->unknown_action) - (a->unknown_action < b->unknown_action);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT: {
        return event_error_compare(&a->event, &b->event);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP: {
        return trap_compare(&a->trap, &b->trap);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE: {
        return core_verdict_compare(a->core, b->core);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE: {
        return (a->malformed_style.binding > b->malformed_style.binding) - (a->malformed_style.binding < b->malformed_style.binding);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARITY: {
        int order = slice_compare(a->arity.action, b->arity.action);
        if (!order) order = (a->arity.expected > b->arity.expected) - (a->arity.expected < b->arity.expected);
        return order ? order : (a->arity.actual > b->arity.actual) - (a->arity.actual < b->arity.actual);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARGUMENT_TYPE: {
        int order = slice_compare(a->argument_type.action, b->argument_type.action);
        return order ? order : slice_compare(a->argument_type.param, b->argument_type.param);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_VALUE: {
        return slice_compare(a->non_finite_value.name, b->non_finite_value.name);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_DERIVE: {
        return slice_compare(a->non_finite_derive.name, b->non_finite_derive.name);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_SLOT_TYPE: {
        return slice_compare(a->slot_type.slot, b->slot_type.slot);
    }
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_STRING_TOO_LONG: {
        return slice_compare(a->string_too_long.name, b->string_too_long.name);
    }
    default:
        return 0;
    }
}
struct template_keyed_list template_keyed_list_clone(struct template_keyed_list x) {
    struct template_keyed_list copy = COPY(x);
    EACH (item, copy) *item = template_keyed_clone(item);
    return copy;
}
bool template_keyed_list_equal(struct template_keyed_list a, struct template_keyed_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(template_keyed_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int template_keyed_list_compare(struct template_keyed_list a, struct template_keyed_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = template_keyed_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct size_template_keyed_pair size_template_keyed_pair_clone(const struct size_template_keyed_pair *x) {
    struct size_template_keyed_pair copy = *x;
    copy.second = template_keyed_clone(&copy.second);
    return copy;
}
bool size_template_keyed_pair_equal(const struct size_template_keyed_pair *a, const struct size_template_keyed_pair *b) {
    return a->first == b->first && template_keyed_equal(&a->second, &b->second);
}
int size_template_keyed_pair_compare(const struct size_template_keyed_pair *a, const struct size_template_keyed_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : template_keyed_compare(&a->second, &b->second);
}
struct size_row_style_shared_pair size_row_style_shared_pair_clone(struct size_row_style_shared_pair x) {
    struct size_row_style_shared_pair copy = x;
    copy.second = SHARE(copy.second);
    return copy;
}
bool size_row_style_shared_pair_equal(struct size_row_style_shared_pair a, struct size_row_style_shared_pair b) {
    return a.first == b.first && (a.second == b.second || (a.second && b.second && row_style_equal(a.second, b.second)));
}
int size_row_style_shared_pair_compare(struct size_row_style_shared_pair a, struct size_row_style_shared_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : (!a.second || !b.second ? !!a.second - !!b.second : row_style_compare(a.second, b.second));
}
struct size_row_style_shared_pair_option size_row_style_shared_pair_option_clone(struct size_row_style_shared_pair_option x) {
    struct size_row_style_shared_pair_option copy = x;
    if (copy.some) copy.value = size_row_style_shared_pair_clone(copy.value);
    return copy;
}
bool size_row_style_shared_pair_option_equal(struct size_row_style_shared_pair_option a, struct size_row_style_shared_pair_option b) {
    return a.some == b.some && (!a.some || size_row_style_shared_pair_equal(a.value, b.value));
}
int size_row_style_shared_pair_option_compare(struct size_row_style_shared_pair_option a, struct size_row_style_shared_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_row_style_shared_pair_compare(a.value, b.value);
}
struct exec_body_plan_value_pair exec_body_plan_value_pair_clone(const struct exec_body_plan_value_pair *x) {
    struct exec_body_plan_value_pair copy = *x;
    copy.first = exec_body_clone(&copy.first);
    copy.second = plan_value_clone(&copy.second);
    return copy;
}
bool exec_body_plan_value_pair_equal(const struct exec_body_plan_value_pair *a, const struct exec_body_plan_value_pair *b) {
    return exec_body_equal(&a->first, &b->first) && plan_value_equal(&a->second, &b->second);
}
int exec_body_plan_value_pair_compare(const struct exec_body_plan_value_pair *a, const struct exec_body_plan_value_pair *b) {
    int order = exec_body_compare(&a->first, &b->first);
    return order ? order : plan_value_compare(&a->second, &b->second);
}
struct row_style_option row_style_option_clone(struct row_style_option x) {
    struct row_style_option copy = x;
    if (copy.some) copy.value = row_style_clone(&copy.value);
    return copy;
}
bool row_style_option_equal(struct row_style_option a, struct row_style_option b) {
    return a.some == b.some && (!a.some || row_style_equal(&a.value, &b.value));
}
int row_style_option_compare(struct row_style_option a, struct row_style_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return row_style_compare(&a.value, &b.value);
}
struct plan_code_exec_body_pair plan_code_exec_body_pair_clone(const struct plan_code_exec_body_pair *x) {
    struct plan_code_exec_body_pair copy = *x;
    copy.second = exec_body_clone(&copy.second);
    return copy;
}
bool plan_code_exec_body_pair_equal(const struct plan_code_exec_body_pair *a, const struct plan_code_exec_body_pair *b) {
    return plan_code_equal(a->first, b->first) && exec_body_equal(&a->second, &b->second);
}
int plan_code_exec_body_pair_compare(const struct plan_code_exec_body_pair *a, const struct plan_code_exec_body_pair *b) {
    int order = plan_code_compare(a->first, b->first);
    return order ? order : exec_body_compare(&a->second, &b->second);
}
struct occurrences_option occurrences_option_clone(struct occurrences_option x) {
    struct occurrences_option copy = x;
    if (copy.some) copy.value = occurrences_clone(&copy.value);
    return copy;
}
bool occurrences_option_equal(struct occurrences_option a, struct occurrences_option b) {
    return a.some == b.some && (!a.some || occurrences_equal(&a.value, &b.value));
}
int occurrences_option_compare(struct occurrences_option a, struct occurrences_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return occurrences_compare(&a.value, &b.value);
}
struct slot_id_sole_site_pair_list slot_id_sole_site_pair_list_clone(struct slot_id_sole_site_pair_list x) {
    struct slot_id_sole_site_pair_list copy = COPY(x);
    EACH (item, copy) *item = slot_id_sole_site_pair_clone(item);
    return copy;
}
bool slot_id_sole_site_pair_list_equal(struct slot_id_sole_site_pair_list a, struct slot_id_sole_site_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slot_id_sole_site_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int slot_id_sole_site_pair_list_compare(struct slot_id_sole_site_pair_list a, struct slot_id_sole_site_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slot_id_sole_site_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct slot_id_sole_site_pair slot_id_sole_site_pair_clone(const struct slot_id_sole_site_pair *x) {
    struct slot_id_sole_site_pair copy = *x;
    copy.second = sole_site_clone(&copy.second);
    return copy;
}
bool slot_id_sole_site_pair_equal(const struct slot_id_sole_site_pair *a, const struct slot_id_sole_site_pair *b) {
    return slot_id_equal(a->first, b->first) && sole_site_equal(&a->second, &b->second);
}
int slot_id_sole_site_pair_compare(const struct slot_id_sole_site_pair *a, const struct slot_id_sole_site_pair *b) {
    int order = slot_id_compare(a->first, b->first);
    return order ? order : sole_site_compare(&a->second, &b->second);
}
struct sole_site_option sole_site_option_clone(struct sole_site_option x) {
    struct sole_site_option copy = x;
    if (copy.some) copy.value = sole_site_clone(&copy.value);
    return copy;
}
bool sole_site_option_equal(struct sole_site_option a, struct sole_site_option b) {
    return a.some == b.some && (!a.some || sole_site_equal(&a.value, &b.value));
}
int sole_site_option_compare(struct sole_site_option a, struct sole_site_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sole_site_compare(&a.value, &b.value);
}
struct lists_bound_list lists_bound_list_clone(struct lists_bound_list x) {
    struct lists_bound_list copy = COPY(x);
    EACH (item, copy) *item = lists_bound_clone(item);
    return copy;
}
bool lists_bound_list_equal(struct lists_bound_list a, struct lists_bound_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(lists_bound_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int lists_bound_list_compare(struct lists_bound_list a, struct lists_bound_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = lists_bound_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct lists_bound_list_option lists_bound_list_option_clone(struct lists_bound_list_option x) {
    struct lists_bound_list_option copy = x;
    if (copy.some) copy.value = lists_bound_list_clone(copy.value);
    return copy;
}
bool lists_bound_list_option_equal(struct lists_bound_list_option a, struct lists_bound_list_option b) {
    return a.some == b.some && (!a.some || lists_bound_list_equal(a.value, b.value));
}
int lists_bound_list_option_compare(struct lists_bound_list_option a, struct lists_bound_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return lists_bound_list_compare(a.value, b.value);
}
struct u32_slice_scope_path_triple u32_slice_scope_path_triple_clone(const struct u32_slice_scope_path_triple *x) {
    return *x;
}
bool u32_slice_scope_path_triple_equal(const struct u32_slice_scope_path_triple *a, const struct u32_slice_scope_path_triple *b) {
    return a->first == b->first && slice_equal(a->second, b->second) && scope_path_equal(a->third, b->third);
}
int u32_slice_scope_path_triple_compare(const struct u32_slice_scope_path_triple *a, const struct u32_slice_scope_path_triple *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    if (!order) order = slice_compare(a->second, b->second);
    return order ? order : scope_path_compare(a->third, b->third);
}
struct properties_field_u32_exec_body_option_triple properties_field_u32_exec_body_option_triple_clone(const struct properties_field_u32_exec_body_option_triple *x) {
    struct properties_field_u32_exec_body_option_triple copy = *x;
    copy.third = exec_body_option_clone(copy.third);
    return copy;
}
bool properties_field_u32_exec_body_option_triple_equal(const struct properties_field_u32_exec_body_option_triple *a, const struct properties_field_u32_exec_body_option_triple *b) {
    return properties_field_equal(a->first, b->first) && a->second == b->second && exec_body_option_equal(a->third, b->third);
}
int properties_field_u32_exec_body_option_triple_compare(const struct properties_field_u32_exec_body_option_triple *a, const struct properties_field_u32_exec_body_option_triple *b) {
    int order = properties_field_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : exec_body_option_compare(a->third, b->third);
}
struct size_template_keyed_pair_list_option size_template_keyed_pair_list_option_clone(struct size_template_keyed_pair_list_option x) {
    struct size_template_keyed_pair_list_option copy = x;
    if (copy.some) copy.value = size_template_keyed_pair_list_clone(copy.value);
    return copy;
}
bool size_template_keyed_pair_list_option_equal(struct size_template_keyed_pair_list_option a, struct size_template_keyed_pair_list_option b) {
    return a.some == b.some && (!a.some || size_template_keyed_pair_list_equal(a.value, b.value));
}
int size_template_keyed_pair_list_option_compare(struct size_template_keyed_pair_list_option a, struct size_template_keyed_pair_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return size_template_keyed_pair_list_compare(a.value, b.value);
}
struct empty_guard_option empty_guard_option_clone(struct empty_guard_option x) {
    struct empty_guard_option copy = x;
    if (copy.some) copy.value = empty_guard_clone(&copy.value);
    return copy;
}
bool empty_guard_option_equal(struct empty_guard_option a, struct empty_guard_option b) {
    return a.some == b.some && (!a.some || empty_guard_equal(&a.value, &b.value));
}
int empty_guard_option_compare(struct empty_guard_option a, struct empty_guard_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return empty_guard_compare(&a.value, &b.value);
}
struct leaves_styles_option leaves_styles_option_clone(struct leaves_styles_option x) {
    struct leaves_styles_option copy = x;
    if (copy.some) copy.value = leaves_styles_clone(&copy.value);
    return copy;
}
bool leaves_styles_option_equal(struct leaves_styles_option a, struct leaves_styles_option b) {
    return a.some == b.some && (!a.some || leaves_styles_equal(&a.value, &b.value));
}
int leaves_styles_option_compare(struct leaves_styles_option a, struct leaves_styles_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return leaves_styles_compare(&a.value, &b.value);
}
struct leaf_binding_plan_option leaf_binding_plan_option_clone(struct leaf_binding_plan_option x) {
    struct leaf_binding_plan_option copy = x;
    if (copy.some) copy.value = leaf_binding_plan_clone(&copy.value);
    return copy;
}
bool leaf_binding_plan_option_equal(struct leaf_binding_plan_option a, struct leaf_binding_plan_option b) {
    return a.some == b.some && (!a.some || leaf_binding_plan_equal(&a.value, &b.value));
}
int leaf_binding_plan_option_compare(struct leaf_binding_plan_option a, struct leaf_binding_plan_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return leaf_binding_plan_compare(&a.value, &b.value);
}
struct retained_label_option retained_label_option_clone(struct retained_label_option x) {
    struct retained_label_option copy = x;
    if (copy.some) copy.value = retained_label_clone(&copy.value);
    return copy;
}
bool retained_label_option_equal(struct retained_label_option a, struct retained_label_option b) {
    return a.some == b.some && (!a.some || retained_label_equal(&a.value, &b.value));
}
int retained_label_option_compare(struct retained_label_option a, struct retained_label_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return retained_label_compare(&a.value, &b.value);
}
struct instances_context_plan_value_ref_u32_scope_path_triple instances_context_plan_value_ref_u32_scope_path_triple_clone(struct instances_context_plan_value_ref_u32_scope_path_triple x) {
    return x;
}
bool instances_context_plan_value_ref_u32_scope_path_triple_equal(struct instances_context_plan_value_ref_u32_scope_path_triple a, struct instances_context_plan_value_ref_u32_scope_path_triple b) {
    return (a.first == b.first || (a.first && b.first && instances_context_plan_value_equal(a.first, b.first))) && a.second == b.second && scope_path_equal(a.third, b.third);
}
int instances_context_plan_value_ref_u32_scope_path_triple_compare(struct instances_context_plan_value_ref_u32_scope_path_triple a, struct instances_context_plan_value_ref_u32_scope_path_triple b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : instances_context_plan_value_compare(a.first, b.first));
    if (!order) order = (a.second > b.second) - (a.second < b.second);
    return order ? order : scope_path_compare(a.third, b.third);
}
struct instances_context_plan_value_ref_u32_scope_path_triple_option instances_context_plan_value_ref_u32_scope_path_triple_option_clone(struct instances_context_plan_value_ref_u32_scope_path_triple_option x) {
    return x;
}
bool instances_context_plan_value_ref_u32_scope_path_triple_option_equal(struct instances_context_plan_value_ref_u32_scope_path_triple_option a, struct instances_context_plan_value_ref_u32_scope_path_triple_option b) {
    return a.some == b.some && (!a.some || instances_context_plan_value_ref_u32_scope_path_triple_equal(a.value, b.value));
}
int instances_context_plan_value_ref_u32_scope_path_triple_option_compare(struct instances_context_plan_value_ref_u32_scope_path_triple_option a, struct instances_context_plan_value_ref_u32_scope_path_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return instances_context_plan_value_ref_u32_scope_path_triple_compare(a.value, b.value);
}
struct action_fault_u32_event_error_trap_option action_fault_u32_event_error_trap_option_clone(struct action_fault_u32_event_error_trap_option x) {
    struct action_fault_u32_event_error_trap_option copy = x;
    if (copy.some) copy.value = action_fault_u32_event_error_trap_clone(&copy.value);
    return copy;
}
bool action_fault_u32_event_error_trap_option_equal(struct action_fault_u32_event_error_trap_option a, struct action_fault_u32_event_error_trap_option b) {
    return a.some == b.some && (!a.some || action_fault_u32_event_error_trap_equal(&a.value, &b.value));
}
int action_fault_u32_event_error_trap_option_compare(struct action_fault_u32_event_error_trap_option a, struct action_fault_u32_event_error_trap_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return action_fault_u32_event_error_trap_compare(&a.value, &b.value);
}
struct sole_site_list sole_site_list_clone(struct sole_site_list x) {
    struct sole_site_list copy = COPY(x);
    EACH (item, copy) *item = sole_site_clone(item);
    return copy;
}
bool sole_site_list_equal(struct sole_site_list a, struct sole_site_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(sole_site_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int sole_site_list_compare(struct sole_site_list a, struct sole_site_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = sole_site_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct sole_site_list_option sole_site_list_option_clone(struct sole_site_list_option x) {
    struct sole_site_list_option copy = x;
    if (copy.some) copy.value = sole_site_list_clone(copy.value);
    return copy;
}
bool sole_site_list_option_equal(struct sole_site_list_option a, struct sole_site_list_option b) {
    return a.some == b.some && (!a.some || sole_site_list_equal(a.value, b.value));
}
int sole_site_list_option_compare(struct sole_site_list_option a, struct sole_site_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return sole_site_list_compare(a.value, b.value);
}
struct occurrences_size_set_pair occurrences_size_set_pair_clone(const struct occurrences_size_set_pair *x) {
    struct occurrences_size_set_pair copy = *x;
    copy.first = occurrences_clone(&copy.first);
    copy.second = size_set_clone(copy.second);
    return copy;
}
bool occurrences_size_set_pair_equal(const struct occurrences_size_set_pair *a, const struct occurrences_size_set_pair *b) {
    return occurrences_equal(&a->first, &b->first) && size_set_equal(a->second, b->second);
}
int occurrences_size_set_pair_compare(const struct occurrences_size_set_pair *a, const struct occurrences_size_set_pair *b) {
    int order = occurrences_compare(&a->first, &b->first);
    return order ? order : size_set_compare(a->second, b->second);
}
struct u32_option_action_fault_u32_event_error_trap_pair u32_option_action_fault_u32_event_error_trap_pair_clone(const struct u32_option_action_fault_u32_event_error_trap_pair *x) {
    struct u32_option_action_fault_u32_event_error_trap_pair copy = *x;
    copy.second = action_fault_u32_event_error_trap_clone(&copy.second);
    return copy;
}
bool u32_option_action_fault_u32_event_error_trap_pair_equal(const struct u32_option_action_fault_u32_event_error_trap_pair *a, const struct u32_option_action_fault_u32_event_error_trap_pair *b) {
    return u32_option_equal(a->first, b->first) && action_fault_u32_event_error_trap_equal(&a->second, &b->second);
}
int u32_option_action_fault_u32_event_error_trap_pair_compare(const struct u32_option_action_fault_u32_event_error_trap_pair *a, const struct u32_option_action_fault_u32_event_error_trap_pair *b) {
    int order = u32_option_compare(a->first, b->first);
    return order ? order : action_fault_u32_event_error_trap_compare(&a->second, &b->second);
}
struct u32_option_action_fault_u32_event_error_trap_pair_option u32_option_action_fault_u32_event_error_trap_pair_option_clone(struct u32_option_action_fault_u32_event_error_trap_pair_option x) {
    struct u32_option_action_fault_u32_event_error_trap_pair_option copy = x;
    if (copy.some) copy.value = u32_option_action_fault_u32_event_error_trap_pair_clone(&copy.value);
    return copy;
}
bool u32_option_action_fault_u32_event_error_trap_pair_option_equal(struct u32_option_action_fault_u32_event_error_trap_pair_option a, struct u32_option_action_fault_u32_event_error_trap_pair_option b) {
    return a.some == b.some && (!a.some || u32_option_action_fault_u32_event_error_trap_pair_equal(&a.value, &b.value));
}
int u32_option_action_fault_u32_event_error_trap_pair_option_compare(struct u32_option_action_fault_u32_event_error_trap_pair_option a, struct u32_option_action_fault_u32_event_error_trap_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_option_action_fault_u32_event_error_trap_pair_compare(&a.value, &b.value);
}
struct u32_leaf_binding_plan_pair_list u32_leaf_binding_plan_pair_list_clone(struct u32_leaf_binding_plan_pair_list x) {
    struct u32_leaf_binding_plan_pair_list copy = COPY(x);
    EACH (item, copy) *item = u32_leaf_binding_plan_pair_clone(item);
    return copy;
}
bool u32_leaf_binding_plan_pair_list_equal(struct u32_leaf_binding_plan_pair_list a, struct u32_leaf_binding_plan_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u32_leaf_binding_plan_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u32_leaf_binding_plan_pair_list_compare(struct u32_leaf_binding_plan_pair_list a, struct u32_leaf_binding_plan_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u32_leaf_binding_plan_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u32_leaf_binding_plan_pair u32_leaf_binding_plan_pair_clone(const struct u32_leaf_binding_plan_pair *x) {
    struct u32_leaf_binding_plan_pair copy = *x;
    copy.second = leaf_binding_plan_clone(&copy.second);
    return copy;
}
bool u32_leaf_binding_plan_pair_equal(const struct u32_leaf_binding_plan_pair *a, const struct u32_leaf_binding_plan_pair *b) {
    return a->first == b->first && leaf_binding_plan_equal(&a->second, &b->second);
}
int u32_leaf_binding_plan_pair_compare(const struct u32_leaf_binding_plan_pair *a, const struct u32_leaf_binding_plan_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : leaf_binding_plan_compare(&a->second, &b->second);
}
struct u32_list_action_fault_u32_event_error_trap_option_pair u32_list_action_fault_u32_event_error_trap_option_pair_clone(const struct u32_list_action_fault_u32_event_error_trap_option_pair *x) {
    struct u32_list_action_fault_u32_event_error_trap_option_pair copy = *x;
    copy.first = u32_list_clone(copy.first);
    copy.second = action_fault_u32_event_error_trap_option_clone(copy.second);
    return copy;
}
bool u32_list_action_fault_u32_event_error_trap_option_pair_equal(const struct u32_list_action_fault_u32_event_error_trap_option_pair *a, const struct u32_list_action_fault_u32_event_error_trap_option_pair *b) {
    return u32_list_equal(a->first, b->first) && action_fault_u32_event_error_trap_option_equal(a->second, b->second);
}
int u32_list_action_fault_u32_event_error_trap_option_pair_compare(const struct u32_list_action_fault_u32_event_error_trap_option_pair *a, const struct u32_list_action_fault_u32_event_error_trap_option_pair *b) {
    int order = u32_list_compare(a->first, b->first);
    return order ? order : action_fault_u32_event_error_trap_option_compare(a->second, b->second);
}
struct unit_action_fault_u32_event_error_trap_result unit_action_fault_u32_event_error_trap_result_clone(const struct unit_action_fault_u32_event_error_trap_result *x) {
    struct unit_action_fault_u32_event_error_trap_result copy = *x;
    if (!copy.ok) copy.error = action_fault_u32_event_error_trap_clone(&copy.error);
    return copy;
}
bool unit_action_fault_u32_event_error_trap_result_equal(const struct unit_action_fault_u32_event_error_trap_result *a, const struct unit_action_fault_u32_event_error_trap_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? true : action_fault_u32_event_error_trap_equal(&a->error, &b->error);
}
int unit_action_fault_u32_event_error_trap_result_compare(const struct unit_action_fault_u32_event_error_trap_result *a, const struct unit_action_fault_u32_event_error_trap_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? 0 : action_fault_u32_event_error_trap_compare(&a->error, &b->error);
}
struct u32_list_action_fault_u32_event_error_trap_result u32_list_action_fault_u32_event_error_trap_result_clone(const struct u32_list_action_fault_u32_event_error_trap_result *x) {
    struct u32_list_action_fault_u32_event_error_trap_result copy = *x;
    if (copy.ok) copy.value = u32_list_clone(copy.value);
    if (!copy.ok) copy.error = action_fault_u32_event_error_trap_clone(&copy.error);
    return copy;
}
bool u32_list_action_fault_u32_event_error_trap_result_equal(const struct u32_list_action_fault_u32_event_error_trap_result *a, const struct u32_list_action_fault_u32_event_error_trap_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? u32_list_equal(a->value, b->value) : action_fault_u32_event_error_trap_equal(&a->error, &b->error);
}
int u32_list_action_fault_u32_event_error_trap_result_compare(const struct u32_list_action_fault_u32_event_error_trap_result *a, const struct u32_list_action_fault_u32_event_error_trap_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? u32_list_compare(a->value, b->value) : action_fault_u32_event_error_trap_compare(&a->error, &b->error);
}
struct u32_u32_list_action_fault_u32_event_error_trap_result_pair u32_u32_list_action_fault_u32_event_error_trap_result_pair_clone(const struct u32_u32_list_action_fault_u32_event_error_trap_result_pair *x) {
    struct u32_u32_list_action_fault_u32_event_error_trap_result_pair copy = *x;
    copy.second = u32_list_action_fault_u32_event_error_trap_result_clone(&copy.second);
    return copy;
}
bool u32_u32_list_action_fault_u32_event_error_trap_result_pair_equal(const struct u32_u32_list_action_fault_u32_event_error_trap_result_pair *a, const struct u32_u32_list_action_fault_u32_event_error_trap_result_pair *b) {
    return a->first == b->first && u32_list_action_fault_u32_event_error_trap_result_equal(&a->second, &b->second);
}
int u32_u32_list_action_fault_u32_event_error_trap_result_pair_compare(const struct u32_u32_list_action_fault_u32_event_error_trap_result_pair *a, const struct u32_u32_list_action_fault_u32_event_error_trap_result_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : u32_list_action_fault_u32_event_error_trap_result_compare(&a->second, &b->second);
}
struct u32_action_fault_u32_event_error_trap_result u32_action_fault_u32_event_error_trap_result_clone(const struct u32_action_fault_u32_event_error_trap_result *x) {
    struct u32_action_fault_u32_event_error_trap_result copy = *x;
    if (!copy.ok) copy.error = action_fault_u32_event_error_trap_clone(&copy.error);
    return copy;
}
bool u32_action_fault_u32_event_error_trap_result_equal(const struct u32_action_fault_u32_event_error_trap_result *a, const struct u32_action_fault_u32_event_error_trap_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? a->value == b->value : action_fault_u32_event_error_trap_equal(&a->error, &b->error);
}
int u32_action_fault_u32_event_error_trap_result_compare(const struct u32_action_fault_u32_event_error_trap_result *a, const struct u32_action_fault_u32_event_error_trap_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? (a->value > b->value) - (a->value < b->value) : action_fault_u32_event_error_trap_compare(&a->error, &b->error);
}
struct u32_action_fault_u32_event_error_trap_result_option u32_action_fault_u32_event_error_trap_result_option_clone(struct u32_action_fault_u32_event_error_trap_result_option x) {
    struct u32_action_fault_u32_event_error_trap_result_option copy = x;
    if (copy.some) copy.value = u32_action_fault_u32_event_error_trap_result_clone(&copy.value);
    return copy;
}
bool u32_action_fault_u32_event_error_trap_result_option_equal(struct u32_action_fault_u32_event_error_trap_result_option a, struct u32_action_fault_u32_event_error_trap_result_option b) {
    return a.some == b.some && (!a.some || u32_action_fault_u32_event_error_trap_result_equal(&a.value, &b.value));
}
int u32_action_fault_u32_event_error_trap_result_option_compare(struct u32_action_fault_u32_event_error_trap_result_option a, struct u32_action_fault_u32_event_error_trap_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_action_fault_u32_event_error_trap_result_compare(&a.value, &b.value);
}
struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option u32_u32_list_action_fault_u32_event_error_trap_result_pair_option_clone(struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option x) {
    struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option copy = x;
    if (copy.some) copy.value = u32_u32_list_action_fault_u32_event_error_trap_result_pair_clone(&copy.value);
    return copy;
}
bool u32_u32_list_action_fault_u32_event_error_trap_result_pair_option_equal(struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option a, struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option b) {
    return a.some == b.some && (!a.some || u32_u32_list_action_fault_u32_event_error_trap_result_pair_equal(&a.value, &b.value));
}
int u32_u32_list_action_fault_u32_event_error_trap_result_pair_option_compare(struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option a, struct u32_u32_list_action_fault_u32_event_error_trap_result_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u32_u32_list_action_fault_u32_event_error_trap_result_pair_compare(&a.value, &b.value);
}
static bool caller_scope_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__indexes_derives(void *self);
static struct core_route_routes *caller_scope_as_core_eval_scope__routes(void *self);
static void caller_scope_as_core_eval_scope__note_route_reset(void *self);
static struct f64_option caller_scope_as_core_eval_scope__clock(void *self);
static bool caller_scope_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
static struct bindings_source_plan_value_list_size_plan_value_map_pair_option caller_scope_as_core_eval_scope__slot_changes(void *self);
static bool caller_scope_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
static struct core_eval_step_list_option caller_scope_as_core_eval_scope__executable(void *self, uint32_t id);
static struct shareable *caller_scope_as_core_eval_scope__shareable(void *self);
static struct cache_shared *caller_scope_as_core_eval_scope__values(void *self, struct u32_option region);
static struct u16_option caller_scope_as_core_eval_scope__cut(void *self, struct u32_option region);
static bool caller_scope_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error);
static bool caller_scope_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error);
static bool caller_scope_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool caller_scope_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
static bool caller_scope_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error);
static bool caller_scope_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error);
static bool caller_scope_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error);
static void caller_scope_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message);
static struct siblings_plan_value_mut_size_set_mut_pair_option caller_scope_as_core_eval_scope__siblings(void *self);
static struct size_set *caller_scope_as_core_eval_scope__reads(void *self);

static bool caller_scope_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error) {
    return caller_scope_component_prop(self, plan, derive, pc, depth, out, error);
}

static bool caller_scope_as_core_eval_scope__indexes_derives(void *self) {
    (void)self;
    return false;
}

static struct core_route_routes *caller_scope_as_core_eval_scope__routes(void *self) {
    return caller_scope_routes(self);
}

static void caller_scope_as_core_eval_scope__note_route_reset(void *self) {
    (void)self;
}

static struct f64_option caller_scope_as_core_eval_scope__clock(void *self) {
    return caller_scope_clock(self);
}

static bool caller_scope_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)op;
    (void)args;
    (void)out;
    *error = (struct trap){TRAP_MISSING_CAPABILITY, .missing_capability = {.pc = pc, .capability = TEXT("geometry")}};
    return false;
}

static bool caller_scope_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error) {
    (void)self;
    (void)entry;
    (void)out;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
    return false;
}

static bool caller_scope_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_slot(self, slot, pc, out, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option caller_scope_as_core_eval_scope__slot_changes(void *self) {
    return caller_scope_slot_changes(self);
}

static bool caller_scope_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_derive(self, index, pc, out, error);
}

static bool caller_scope_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_resource(self, index, part, pc, out, error);
}

static struct core_eval_step_list_option caller_scope_as_core_eval_scope__executable(void *self, uint32_t id) {
    return caller_scope_executable(self, id);
}

static struct shareable *caller_scope_as_core_eval_scope__shareable(void *self) {
    return caller_scope_shareable(self);
}

static struct cache_shared *caller_scope_as_core_eval_scope__values(void *self, struct u32_option region) {
    return caller_scope_values(self, region);
}

static struct u16_option caller_scope_as_core_eval_scope__cut(void *self, struct u32_option region) {
    return caller_scope_cut(self, region);
}

static bool caller_scope_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_PARAM, .bad_param = {.pc = pc, .index = index}};
    return false;
}

static bool caller_scope_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_index(self, depth, pc, out, error);
}

static bool caller_scope_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_bound(self, depth, pc, out, error);
}

static bool caller_scope_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_item(self, depth, pc, out, error);
}

static bool caller_scope_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error) {
    (void)self;
    (void)arg2;
    *error = (struct trap){TRAP_WRITE_NOT_DECLARED, .write_not_declared = {.pc = pc, .slot = slot}};
    return false;
}

static bool caller_scope_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error) {
    (void)self;
    (void)resource;
    (void)demand;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool caller_scope_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_mutation(self, index, failed, pc, out, error);
}

static bool caller_scope_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_resource_failure(self, index, pc, out, error);
}

static bool caller_scope_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return caller_scope_mutation_failure(self, index, pc, out, error);
}

static bool caller_scope_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)index;
    (void)source;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool caller_scope_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error) {
    (void)self;
    (void)key;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool caller_scope_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)name;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool caller_scope_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)prop;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static void caller_scope_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message) {
    caller_scope_refuse(self, intent, message);
}

static struct siblings_plan_value_mut_size_set_mut_pair_option caller_scope_as_core_eval_scope__siblings(void *self) {
    (void)self;
    return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
}

static struct size_set *caller_scope_as_core_eval_scope__reads(void *self) {
    return caller_scope_reads(self);
}

struct core_eval_scope caller_scope_as_core_eval_scope(const struct caller_scope *self) {
    return (struct core_eval_scope){
        .self = (void *)self,
        .component_prop = caller_scope_as_core_eval_scope__component_prop,
        .indexes_derives = caller_scope_as_core_eval_scope__indexes_derives,
        .routes = caller_scope_as_core_eval_scope__routes,
        .note_route_reset = caller_scope_as_core_eval_scope__note_route_reset,
        .clock = caller_scope_as_core_eval_scope__clock,
        .geometry = caller_scope_as_core_eval_scope__geometry,
        .enter_visit = caller_scope_as_core_eval_scope__enter_visit,
        .slot = caller_scope_as_core_eval_scope__slot,
        .slot_changes = caller_scope_as_core_eval_scope__slot_changes,
        .derive = caller_scope_as_core_eval_scope__derive,
        .resource = caller_scope_as_core_eval_scope__resource,
        .executable = caller_scope_as_core_eval_scope__executable,
        .shareable = caller_scope_as_core_eval_scope__shareable,
        .values = caller_scope_as_core_eval_scope__values,
        .cut = caller_scope_as_core_eval_scope__cut,
        .param = caller_scope_as_core_eval_scope__param,
        .index = caller_scope_as_core_eval_scope__index,
        .bound = caller_scope_as_core_eval_scope__bound,
        .item = caller_scope_as_core_eval_scope__item,
        .store = caller_scope_as_core_eval_scope__store,
        .demand = caller_scope_as_core_eval_scope__demand,
        .mutation = caller_scope_as_core_eval_scope__mutation,
        .resource_failure = caller_scope_as_core_eval_scope__resource_failure,
        .mutation_failure = caller_scope_as_core_eval_scope__mutation_failure,
        .send = caller_scope_as_core_eval_scope__send,
        .send_key = caller_scope_as_core_eval_scope__send_key,
        .command = caller_scope_as_core_eval_scope__command,
        .call_action_prop = caller_scope_as_core_eval_scope__call_action_prop,
        .refuse = caller_scope_as_core_eval_scope__refuse,
        .siblings = caller_scope_as_core_eval_scope__siblings,
        .reads = caller_scope_as_core_eval_scope__reads,
    };
}

static bool component_frame_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
static bool component_frame_as_core_eval_scope__indexes_derives(void *self);
static struct core_route_routes *component_frame_as_core_eval_scope__routes(void *self);
static void component_frame_as_core_eval_scope__note_route_reset(void *self);
static struct f64_option component_frame_as_core_eval_scope__clock(void *self);
static bool component_frame_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error);
static bool component_frame_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
static struct bindings_source_plan_value_list_size_plan_value_map_pair_option component_frame_as_core_eval_scope__slot_changes(void *self);
static bool component_frame_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
static struct core_eval_step_list_option component_frame_as_core_eval_scope__executable(void *self, uint32_t id);
static struct shareable *component_frame_as_core_eval_scope__shareable(void *self);
static struct cache_shared *component_frame_as_core_eval_scope__values(void *self, struct u32_option region);
static struct u16_option component_frame_as_core_eval_scope__cut(void *self, struct u32_option region);
static bool component_frame_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error);
static bool component_frame_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error);
static bool component_frame_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool component_frame_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
static bool component_frame_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error);
static bool component_frame_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error);
static bool component_frame_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error);
static void component_frame_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message);
static struct siblings_plan_value_mut_size_set_mut_pair_option component_frame_as_core_eval_scope__siblings(void *self);
static struct size_set *component_frame_as_core_eval_scope__reads(void *self);

static bool component_frame_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error) {
    return component_frame_component_prop(self, plan, derive, pc, depth, out, error);
}

static bool component_frame_as_core_eval_scope__indexes_derives(void *self) {
    (void)self;
    return false;
}

static struct core_route_routes *component_frame_as_core_eval_scope__routes(void *self) {
    return component_frame_routes(self);
}

static void component_frame_as_core_eval_scope__note_route_reset(void *self) {
    (void)self;
}

static struct f64_option component_frame_as_core_eval_scope__clock(void *self) {
    return component_frame_clock(self);
}

static bool component_frame_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)op;
    (void)args;
    (void)out;
    *error = (struct trap){TRAP_MISSING_CAPABILITY, .missing_capability = {.pc = pc, .capability = TEXT("geometry")}};
    return false;
}

static bool component_frame_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error) {
    (void)self;
    (void)entry;
    (void)out;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
    return false;
}

static bool component_frame_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_slot(self, slot, pc, out, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option component_frame_as_core_eval_scope__slot_changes(void *self) {
    return component_frame_slot_changes(self);
}

static bool component_frame_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_derive(self, index, pc, out, error);
}

static bool component_frame_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_resource(self, index, part, pc, out, error);
}

static struct core_eval_step_list_option component_frame_as_core_eval_scope__executable(void *self, uint32_t id) {
    return component_frame_executable(self, id);
}

static struct shareable *component_frame_as_core_eval_scope__shareable(void *self) {
    return component_frame_shareable(self);
}

static struct cache_shared *component_frame_as_core_eval_scope__values(void *self, struct u32_option region) {
    return component_frame_values(self, region);
}

static struct u16_option component_frame_as_core_eval_scope__cut(void *self, struct u32_option region) {
    return component_frame_cut(self, region);
}

static bool component_frame_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_PARAM, .bad_param = {.pc = pc, .index = index}};
    return false;
}

static bool component_frame_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_index(self, depth, pc, out, error);
}

static bool component_frame_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_bound(self, depth, pc, out, error);
}

static bool component_frame_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_item(self, depth, pc, out, error);
}

static bool component_frame_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error) {
    (void)self;
    (void)arg2;
    *error = (struct trap){TRAP_WRITE_NOT_DECLARED, .write_not_declared = {.pc = pc, .slot = slot}};
    return false;
}

static bool component_frame_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error) {
    (void)self;
    (void)resource;
    (void)demand;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool component_frame_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_mutation(self, index, failed, pc, out, error);
}

static bool component_frame_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_resource_failure(self, index, pc, out, error);
}

static bool component_frame_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return component_frame_mutation_failure(self, index, pc, out, error);
}

static bool component_frame_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)index;
    (void)source;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool component_frame_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error) {
    (void)self;
    (void)key;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool component_frame_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)name;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool component_frame_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)prop;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static void component_frame_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message) {
    component_frame_refuse(self, intent, message);
}

static struct siblings_plan_value_mut_size_set_mut_pair_option component_frame_as_core_eval_scope__siblings(void *self) {
    return component_frame_siblings(self);
}

static struct size_set *component_frame_as_core_eval_scope__reads(void *self) {
    return component_frame_reads(self);
}

struct core_eval_scope component_frame_as_core_eval_scope(const struct component_frame *self) {
    return (struct core_eval_scope){
        .self = (void *)self,
        .component_prop = component_frame_as_core_eval_scope__component_prop,
        .indexes_derives = component_frame_as_core_eval_scope__indexes_derives,
        .routes = component_frame_as_core_eval_scope__routes,
        .note_route_reset = component_frame_as_core_eval_scope__note_route_reset,
        .clock = component_frame_as_core_eval_scope__clock,
        .geometry = component_frame_as_core_eval_scope__geometry,
        .enter_visit = component_frame_as_core_eval_scope__enter_visit,
        .slot = component_frame_as_core_eval_scope__slot,
        .slot_changes = component_frame_as_core_eval_scope__slot_changes,
        .derive = component_frame_as_core_eval_scope__derive,
        .resource = component_frame_as_core_eval_scope__resource,
        .executable = component_frame_as_core_eval_scope__executable,
        .shareable = component_frame_as_core_eval_scope__shareable,
        .values = component_frame_as_core_eval_scope__values,
        .cut = component_frame_as_core_eval_scope__cut,
        .param = component_frame_as_core_eval_scope__param,
        .index = component_frame_as_core_eval_scope__index,
        .bound = component_frame_as_core_eval_scope__bound,
        .item = component_frame_as_core_eval_scope__item,
        .store = component_frame_as_core_eval_scope__store,
        .demand = component_frame_as_core_eval_scope__demand,
        .mutation = component_frame_as_core_eval_scope__mutation,
        .resource_failure = component_frame_as_core_eval_scope__resource_failure,
        .mutation_failure = component_frame_as_core_eval_scope__mutation_failure,
        .send = component_frame_as_core_eval_scope__send,
        .send_key = component_frame_as_core_eval_scope__send_key,
        .command = component_frame_as_core_eval_scope__command,
        .call_action_prop = component_frame_as_core_eval_scope__call_action_prop,
        .refuse = component_frame_as_core_eval_scope__refuse,
        .siblings = component_frame_as_core_eval_scope__siblings,
        .reads = component_frame_as_core_eval_scope__reads,
    };
}

static bool core_regions_item_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__indexes_derives(void *self);
static struct core_route_routes *core_regions_item_as_core_eval_scope__routes(void *self);
static void core_regions_item_as_core_eval_scope__note_route_reset(void *self);
static struct f64_option core_regions_item_as_core_eval_scope__clock(void *self);
static bool core_regions_item_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
static struct bindings_source_plan_value_list_size_plan_value_map_pair_option core_regions_item_as_core_eval_scope__slot_changes(void *self);
static bool core_regions_item_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
static struct core_eval_step_list_option core_regions_item_as_core_eval_scope__executable(void *self, uint32_t id);
static struct shareable *core_regions_item_as_core_eval_scope__shareable(void *self);
static struct cache_shared *core_regions_item_as_core_eval_scope__values(void *self, struct u32_option region);
static struct u16_option core_regions_item_as_core_eval_scope__cut(void *self, struct u32_option region);
static bool core_regions_item_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error);
static bool core_regions_item_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error);
static bool core_regions_item_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool core_regions_item_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
static bool core_regions_item_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error);
static bool core_regions_item_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error);
static bool core_regions_item_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error);
static void core_regions_item_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message);
static struct siblings_plan_value_mut_size_set_mut_pair_option core_regions_item_as_core_eval_scope__siblings(void *self);
static struct size_set *core_regions_item_as_core_eval_scope__reads(void *self);

static bool core_regions_item_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error) {
    return core_regions_item_component_prop(self, plan, derive, pc, depth, out, error);
}

static bool core_regions_item_as_core_eval_scope__indexes_derives(void *self) {
    (void)self;
    return false;
}

static struct core_route_routes *core_regions_item_as_core_eval_scope__routes(void *self) {
    return core_regions_item_routes(self);
}

static void core_regions_item_as_core_eval_scope__note_route_reset(void *self) {
    (void)self;
}

static struct f64_option core_regions_item_as_core_eval_scope__clock(void *self) {
    return core_regions_item_clock(self);
}

static bool core_regions_item_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)op;
    (void)args;
    (void)out;
    *error = (struct trap){TRAP_MISSING_CAPABILITY, .missing_capability = {.pc = pc, .capability = TEXT("geometry")}};
    return false;
}

static bool core_regions_item_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error) {
    (void)self;
    (void)entry;
    (void)out;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
    return false;
}

static bool core_regions_item_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_slot(self, slot, pc, out, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option core_regions_item_as_core_eval_scope__slot_changes(void *self) {
    return core_regions_item_slot_changes(self);
}

static bool core_regions_item_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_derive(self, index, pc, out, error);
}

static bool core_regions_item_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_resource(self, index, part, pc, out, error);
}

static struct core_eval_step_list_option core_regions_item_as_core_eval_scope__executable(void *self, uint32_t id) {
    return core_regions_item_executable(self, id);
}

static struct shareable *core_regions_item_as_core_eval_scope__shareable(void *self) {
    return core_regions_item_shareable(self);
}

static struct cache_shared *core_regions_item_as_core_eval_scope__values(void *self, struct u32_option region) {
    return core_regions_item_values(self, region);
}

static struct u16_option core_regions_item_as_core_eval_scope__cut(void *self, struct u32_option region) {
    return core_regions_item_cut(self, region);
}

static bool core_regions_item_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)out;
    *error = (struct trap){TRAP_BAD_PARAM, .bad_param = {.pc = pc, .index = index}};
    return false;
}

static bool core_regions_item_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_index(self, depth, pc, out, error);
}

static bool core_regions_item_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_bound(self, depth, pc, out, error);
}

static bool core_regions_item_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_item(self, depth, pc, out, error);
}

static bool core_regions_item_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error) {
    (void)self;
    (void)arg2;
    *error = (struct trap){TRAP_WRITE_NOT_DECLARED, .write_not_declared = {.pc = pc, .slot = slot}};
    return false;
}

static bool core_regions_item_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error) {
    (void)self;
    (void)resource;
    (void)demand;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool core_regions_item_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_mutation(self, index, failed, pc, out, error);
}

static bool core_regions_item_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_resource_failure(self, index, pc, out, error);
}

static bool core_regions_item_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return core_regions_item_mutation_failure(self, index, pc, out, error);
}

static bool core_regions_item_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)index;
    (void)source;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool core_regions_item_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error) {
    (void)self;
    (void)key;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool core_regions_item_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)name;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool core_regions_item_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)prop;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static void core_regions_item_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message) {
    core_regions_item_refuse(self, intent, message);
}

static struct siblings_plan_value_mut_size_set_mut_pair_option core_regions_item_as_core_eval_scope__siblings(void *self) {
    return core_regions_item_siblings(self);
}

static struct size_set *core_regions_item_as_core_eval_scope__reads(void *self) {
    return core_regions_item_reads(self);
}

struct core_eval_scope core_regions_item_as_core_eval_scope(const struct core_regions_item *self) {
    return (struct core_eval_scope){
        .self = (void *)self,
        .component_prop = core_regions_item_as_core_eval_scope__component_prop,
        .indexes_derives = core_regions_item_as_core_eval_scope__indexes_derives,
        .routes = core_regions_item_as_core_eval_scope__routes,
        .note_route_reset = core_regions_item_as_core_eval_scope__note_route_reset,
        .clock = core_regions_item_as_core_eval_scope__clock,
        .geometry = core_regions_item_as_core_eval_scope__geometry,
        .enter_visit = core_regions_item_as_core_eval_scope__enter_visit,
        .slot = core_regions_item_as_core_eval_scope__slot,
        .slot_changes = core_regions_item_as_core_eval_scope__slot_changes,
        .derive = core_regions_item_as_core_eval_scope__derive,
        .resource = core_regions_item_as_core_eval_scope__resource,
        .executable = core_regions_item_as_core_eval_scope__executable,
        .shareable = core_regions_item_as_core_eval_scope__shareable,
        .values = core_regions_item_as_core_eval_scope__values,
        .cut = core_regions_item_as_core_eval_scope__cut,
        .param = core_regions_item_as_core_eval_scope__param,
        .index = core_regions_item_as_core_eval_scope__index,
        .bound = core_regions_item_as_core_eval_scope__bound,
        .item = core_regions_item_as_core_eval_scope__item,
        .store = core_regions_item_as_core_eval_scope__store,
        .demand = core_regions_item_as_core_eval_scope__demand,
        .mutation = core_regions_item_as_core_eval_scope__mutation,
        .resource_failure = core_regions_item_as_core_eval_scope__resource_failure,
        .mutation_failure = core_regions_item_as_core_eval_scope__mutation_failure,
        .send = core_regions_item_as_core_eval_scope__send,
        .send_key = core_regions_item_as_core_eval_scope__send_key,
        .command = core_regions_item_as_core_eval_scope__command,
        .call_action_prop = core_regions_item_as_core_eval_scope__call_action_prop,
        .refuse = core_regions_item_as_core_eval_scope__refuse,
        .siblings = core_regions_item_as_core_eval_scope__siblings,
        .reads = core_regions_item_as_core_eval_scope__reads,
    };
}

static bool own_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error);
static bool own_as_core_eval_scope__indexes_derives(void *self);
static struct core_route_routes *own_as_core_eval_scope__routes(void *self);
static void own_as_core_eval_scope__note_route_reset(void *self);
static struct f64_option own_as_core_eval_scope__clock(void *self);
static bool own_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error);
static bool own_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error);
static struct bindings_source_plan_value_list_size_plan_value_map_pair_option own_as_core_eval_scope__slot_changes(void *self);
static bool own_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error);
static struct core_eval_step_list_option own_as_core_eval_scope__executable(void *self, uint32_t id);
static struct shareable *own_as_core_eval_scope__shareable(void *self);
static struct cache_shared *own_as_core_eval_scope__values(void *self, struct u32_option region);
static struct u16_option own_as_core_eval_scope__cut(void *self, struct u32_option region);
static bool own_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error);
static bool own_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error);
static bool own_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error);
static bool own_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error);
static bool own_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error);
static bool own_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error);
static bool own_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error);
static void own_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message);
static struct siblings_plan_value_mut_size_set_mut_pair_option own_as_core_eval_scope__siblings(void *self);
static struct size_set *own_as_core_eval_scope__reads(void *self);

static bool own_as_core_eval_scope__component_prop(void *self, const struct plan *plan, uint32_t derive, size_t pc, size_t depth, struct plan_value_option *out, struct trap *error) {
    return own_component_prop(self, plan, derive, pc, depth, out, error);
}

static bool own_as_core_eval_scope__indexes_derives(void *self) {
    (void)self;
    return false;
}

static struct core_route_routes *own_as_core_eval_scope__routes(void *self) {
    return own_routes(self);
}

static void own_as_core_eval_scope__note_route_reset(void *self) {
    (void)self;
}

static struct f64_option own_as_core_eval_scope__clock(void *self) {
    return own_clock(self);
}

static bool own_as_core_eval_scope__geometry(void *self, enum stdlib op, struct plan_value_list args, size_t pc, struct plan_value *out, struct trap *error) {
    (void)self;
    (void)op;
    (void)args;
    (void)out;
    *error = (struct trap){TRAP_MISSING_CAPABILITY, .missing_capability = {.pc = pc, .capability = TEXT("geometry")}};
    return false;
}

static bool own_as_core_eval_scope__enter_visit(void *self, const struct plan_value *entry, bool *out, struct trap *error) {
    (void)self;
    (void)entry;
    (void)out;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
    return false;
}

static bool own_as_core_eval_scope__slot(void *self, uint32_t slot, size_t pc, struct plan_value *out, struct trap *error) {
    return own_slot(self, slot, pc, out, error);
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option own_as_core_eval_scope__slot_changes(void *self) {
    return own_slot_changes(self);
}

static bool own_as_core_eval_scope__derive(void *self, uint32_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return own_derive(self, index, pc, out, error);
}

static bool own_as_core_eval_scope__resource(void *self, uint32_t index, enum resource_part part, size_t pc, struct plan_value *out, struct trap *error) {
    return own_resource(self, index, part, pc, out, error);
}

static struct core_eval_step_list_option own_as_core_eval_scope__executable(void *self, uint32_t id) {
    return own_executable(self, id);
}

static struct shareable *own_as_core_eval_scope__shareable(void *self) {
    return own_shareable(self);
}

static struct cache_shared *own_as_core_eval_scope__values(void *self, struct u32_option region) {
    return own_values(self, region);
}

static struct u16_option own_as_core_eval_scope__cut(void *self, struct u32_option region) {
    return own_cut(self, region);
}

static bool own_as_core_eval_scope__param(void *self, uint16_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return own_param(self, index, pc, out, error);
}

static bool own_as_core_eval_scope__index(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return own_index(self, depth, pc, out, error);
}

static bool own_as_core_eval_scope__bound(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return own_bound(self, depth, pc, out, error);
}

static bool own_as_core_eval_scope__item(void *self, uint16_t depth, size_t pc, struct plan_value *out, struct trap *error) {
    return own_item(self, depth, pc, out, error);
}

static bool own_as_core_eval_scope__store(void *self, uint32_t slot, struct plan_value arg2, size_t pc, struct trap *error) {
    return own_store(self, slot, arg2, pc, error);
}

static bool own_as_core_eval_scope__demand(void *self, size_t resource, enum demand demand, size_t pc, struct trap *error) {
    return own_demand(self, resource, demand, pc, error);
}

static bool own_as_core_eval_scope__mutation(void *self, size_t index, bool failed, size_t pc, struct plan_value *out, struct trap *error) {
    return own_mutation(self, index, failed, pc, out, error);
}

static bool own_as_core_eval_scope__resource_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return own_resource_failure(self, index, pc, out, error);
}

static bool own_as_core_eval_scope__mutation_failure(void *self, size_t index, size_t pc, struct plan_value *out, struct trap *error) {
    return own_mutation_failure(self, index, pc, out, error);
}

static bool own_as_core_eval_scope__send(void *self, size_t index, struct str_id source, struct plan_value_list args, size_t pc, struct trap *error) {
    return own_send(self, index, source, args, pc, error);
}

static bool own_as_core_eval_scope__send_key(void *self, struct plan_value key, size_t pc, struct trap *error) {
    (void)self;
    (void)key;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool own_as_core_eval_scope__command(void *self, struct str_id name, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)name;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static bool own_as_core_eval_scope__call_action_prop(void *self, uint32_t prop, struct plan_value_list args, size_t pc, struct trap *error) {
    (void)self;
    (void)prop;
    (void)args;
    *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
    return false;
}

static void own_as_core_eval_scope__refuse(void *self, struct slice intent, struct slice message) {
    own_refuse(self, intent, message);
}

static struct siblings_plan_value_mut_size_set_mut_pair_option own_as_core_eval_scope__siblings(void *self) {
    (void)self;
    return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
}

static struct size_set *own_as_core_eval_scope__reads(void *self) {
    return own_reads(self);
}

struct core_eval_scope own_as_core_eval_scope(const struct own *self) {
    return (struct core_eval_scope){
        .self = (void *)self,
        .component_prop = own_as_core_eval_scope__component_prop,
        .indexes_derives = own_as_core_eval_scope__indexes_derives,
        .routes = own_as_core_eval_scope__routes,
        .note_route_reset = own_as_core_eval_scope__note_route_reset,
        .clock = own_as_core_eval_scope__clock,
        .geometry = own_as_core_eval_scope__geometry,
        .enter_visit = own_as_core_eval_scope__enter_visit,
        .slot = own_as_core_eval_scope__slot,
        .slot_changes = own_as_core_eval_scope__slot_changes,
        .derive = own_as_core_eval_scope__derive,
        .resource = own_as_core_eval_scope__resource,
        .executable = own_as_core_eval_scope__executable,
        .shareable = own_as_core_eval_scope__shareable,
        .values = own_as_core_eval_scope__values,
        .cut = own_as_core_eval_scope__cut,
        .param = own_as_core_eval_scope__param,
        .index = own_as_core_eval_scope__index,
        .bound = own_as_core_eval_scope__bound,
        .item = own_as_core_eval_scope__item,
        .store = own_as_core_eval_scope__store,
        .demand = own_as_core_eval_scope__demand,
        .mutation = own_as_core_eval_scope__mutation,
        .resource_failure = own_as_core_eval_scope__resource_failure,
        .mutation_failure = own_as_core_eval_scope__mutation_failure,
        .send = own_as_core_eval_scope__send,
        .send_key = own_as_core_eval_scope__send_key,
        .command = own_as_core_eval_scope__command,
        .call_action_prop = own_as_core_eval_scope__call_action_prop,
        .refuse = own_as_core_eval_scope__refuse,
        .siblings = own_as_core_eval_scope__siblings,
        .reads = own_as_core_eval_scope__reads,
    };
}

static struct slice_option template_fresh_as_template_kept__identity(void *self, size_t index, const struct plan_value *key);
static struct size_option template_fresh_as_template_kept__stands(void *self, size_t index, const struct plan_value *item);
static struct slice template_fresh_as_template_kept__at(void *self, size_t index);
static struct size_option template_fresh_as_template_kept__unique_len(void *self, bool appending);
static struct size_option template_fresh_as_template_kept__identity_index(void *self, struct slice arg1);
static size_t template_fresh_as_template_kept__charged(void *self);

static struct slice_option template_fresh_as_template_kept__identity(void *self, size_t index, const struct plan_value *key) {
    return template_fresh_identity(self, index, key);
}

static struct size_option template_fresh_as_template_kept__stands(void *self, size_t index, const struct plan_value *item) {
    return template_fresh_stands(self, index, item);
}

static struct slice template_fresh_as_template_kept__at(void *self, size_t index) {
    return template_fresh_at(self, index);
}

static struct size_option template_fresh_as_template_kept__unique_len(void *self, bool appending) {
    (void)self;
    (void)appending;
    return (struct size_option){};
}

static struct size_option template_fresh_as_template_kept__identity_index(void *self, struct slice arg1) {
    (void)self;
    (void)arg1;
    return (struct size_option){};
}

static size_t template_fresh_as_template_kept__charged(void *self) {
    return template_fresh_charged(self);
}

struct template_kept template_fresh_as_template_kept(const struct template_fresh *self) {
    return (struct template_kept){
        .self = (void *)self,
        .identity = template_fresh_as_template_kept__identity,
        .stands = template_fresh_as_template_kept__stands,
        .at = template_fresh_as_template_kept__at,
        .unique_len = template_fresh_as_template_kept__unique_len,
        .identity_index = template_fresh_as_template_kept__identity_index,
        .charged = template_fresh_as_template_kept__charged,
    };
}
